#pragma once

// Spinning 3D preview of a character, drawn with plain OpenGL 1.1 (works on Windows and Wine).
// Drag with the mouse to turn it, it slowly rotates on its own otherwise.

#include <windows.h>
#include <GL/gl.h>
#include <cmath>
#include <map>
#include <string>
#include <vector>
#include "gtamodel.h"

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

class SkinPreview
{
public:
    bool Create(HWND parent, int x, int y, int w, int h)
    {
        WNDCLASSA wc{};
        wc.style = CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = &SkinPreview::WndProc;
        wc.hInstance = GetModuleHandle(nullptr);
        wc.hCursor = LoadCursor(nullptr, IDC_SIZEWE);
        wc.lpszClassName = "CoopSkinPreview";
        RegisterClassA(&wc);

        m_hwnd = CreateWindowExA(WS_EX_CLIENTEDGE, "CoopSkinPreview", "", WS_CHILD | WS_VISIBLE, x, y, w, h, parent,
            nullptr, wc.hInstance, this);
        if (!m_hwnd)
            return false;
        SetWindowLongPtrA(m_hwnd, GWLP_USERDATA, (LONG_PTR)this);

        m_dc = GetDC(m_hwnd);
        PIXELFORMATDESCRIPTOR pfd{};
        pfd.nSize = sizeof(pfd);
        pfd.nVersion = 1;
        pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
        pfd.iPixelType = PFD_TYPE_RGBA;
        pfd.cColorBits = 32;
        pfd.cDepthBits = 24;
        int pf = ChoosePixelFormat(m_dc, &pfd);
        if (!pf || !SetPixelFormat(m_dc, pf, &pfd))
            return false;
        m_gl = wglCreateContext(m_dc);
        if (!m_gl)
            return false;

        SetTimer(m_hwnd, 1, 16, nullptr);
        return true;
    }

    HWND Handle() const { return m_hwnd; }

    void SetMessage(const std::string& text)
    {
        m_message = text;
        InvalidateRect(m_hwnd, nullptr, FALSE);
    }

    void SetModel(gta::Model&& model, std::map<std::string, gta::Image>&& textures)
    {
        MakeCurrent();
        for (auto& [name, id] : m_textures)
            glDeleteTextures(1, &id);
        m_textures.clear();
        m_alphaTextures.clear();

        for (auto& [name, img] : textures)
        {
            GLuint id = 0;
            glGenTextures(1, &id);
            glBindTexture(GL_TEXTURE_2D, id);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, img.width, img.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, img.rgba.data());
            m_textures[name] = id;
            if (img.hasAlpha)
                m_alphaTextures[name] = true;
        }
        m_model = std::move(model);
        m_hasModel = !m_model.meshes.empty();
        m_message.clear();
        InvalidateRect(m_hwnd, nullptr, FALSE);
    }

    void Clear(const std::string& message)
    {
        m_hasModel = false;
        SetMessage(message);
    }

    // test helper: draw one frame at `yawDeg` and save it as a 24-bit BMP
    bool RenderToBmp(const std::string& path, float yawDeg)
    {
        m_yaw = yawDeg;
        Render(false);
        RECT rc;
        GetClientRect(m_hwnd, &rc);
        int w = rc.right, h = rc.bottom;
        std::vector<uint8_t> px((size_t)w * h * 3);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadBuffer(GL_BACK);
        glReadPixels(0, 0, w, h, GL_BGR_EXT, GL_UNSIGNED_BYTE, px.data());

        FILE* f = fopen(path.c_str(), "wb");
        if (!f)
            return false;
        int rowSize = (w * 3 + 3) & ~3;
        BITMAPFILEHEADER bf{0x4D42, (DWORD)(54 + rowSize * h), 0, 0, 54};
        BITMAPINFOHEADER bi{sizeof(bi), w, h, 1, 24, BI_RGB};
        fwrite(&bf, sizeof(bf), 1, f);
        fwrite(&bi, sizeof(bi), 1, f);
        std::vector<uint8_t> pad(rowSize - w * 3, 0);
        for (int y = 0; y < h; y++)
        {
            fwrite(&px[(size_t)y * w * 3], 1, (size_t)w * 3, f);
            fwrite(pad.data(), 1, pad.size(), f);
        }
        fclose(f);
        return true;
    }

private:
    void MakeCurrent() { wglMakeCurrent(m_dc, m_gl); }

    void Render(bool swap = true)
    {
        MakeCurrent();
        RECT rc;
        GetClientRect(m_hwnd, &rc);
        int w = rc.right > 0 ? rc.right : 1, h = rc.bottom > 0 ? rc.bottom : 1;
        glViewport(0, 0, w, h);

        // soft vertical gradient background
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_LIGHTING);
        glDisable(GL_TEXTURE_2D);
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
        glBegin(GL_QUADS);
        glColor3f(0.20f, 0.22f, 0.26f);
        glVertex2f(-1, 1);
        glVertex2f(1, 1);
        glColor3f(0.08f, 0.09f, 0.11f);
        glVertex2f(1, -1);
        glVertex2f(-1, -1);
        glEnd();

        if (m_hasModel)
            DrawModel(w, h);

        if (swap)
            SwapBuffers(m_dc);

        if (!m_message.empty() || !m_hasModel)
        {
            // text over the GL surface: GDI after the swap is fine for a static message
            HDC dc = GetDC(m_hwnd);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, RGB(200, 205, 215));
            HFONT font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
            HGDIOBJ old = SelectObject(dc, font);
            RECT tr = rc;
            InflateRect(&tr, -8, -8);
            DrawTextA(dc, m_message.c_str(), -1, &tr, DT_CENTER | DT_VCENTER | DT_WORDBREAK);
            SelectObject(dc, old);
            ReleaseDC(m_hwnd, dc);
        }
    }

    void DrawModel(int w, int h)
    {
        const gta::Model& m = m_model;
        float cx = (m.minX + m.maxX) * 0.5f, cy = (m.minY + m.maxY) * 0.5f, cz = (m.minZ + m.maxZ) * 0.5f;
        float height = m.maxY - m.minY;
        if (height < 0.01f)
            height = 1.0f;

        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        float aspect = (float)w / (float)h, nearZ = 0.1f, farZ = 50.0f, fovY = 30.0f * 3.14159265f / 180.0f;
        float top = nearZ * tanf(fovY * 0.5f);
        glFrustum(-top * aspect, top * aspect, -top, top, nearZ, farZ);

        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
        float distance = height * 0.5f / tanf(fovY * 0.5f) * 1.15f;
        glTranslatef(0, 0, -distance);
        glRotatef(8.0f, 1, 0, 0);
        glRotatef(m_yaw, 0, 1, 0);
        glTranslatef(-cx, -cy, -cz);

        glEnable(GL_DEPTH_TEST);
        glClear(GL_DEPTH_BUFFER_BIT);
        glDisable(GL_CULL_FACE);

        glEnable(GL_LIGHTING);
        glEnable(GL_LIGHT0);
        glEnable(GL_COLOR_MATERIAL);
        glEnable(GL_NORMALIZE);
        GLfloat ambient[] = {0.55f, 0.55f, 0.58f, 1}, diffuse[] = {0.65f, 0.63f, 0.6f, 1};
        GLfloat dir[] = {0.4f, 0.6f, 1.0f, 0};  // set after the model transform: light turns with the model
        glLightfv(GL_LIGHT0, GL_AMBIENT, ambient);
        glLightfv(GL_LIGHT0, GL_DIFFUSE, diffuse);
        glPushMatrix();
        glLoadIdentity();
        glLightfv(GL_LIGHT0, GL_POSITION, dir);  // fixed relative to the camera
        glPopMatrix();

        glEnable(GL_ALPHA_TEST);
        glAlphaFunc(GL_GREATER, 0.5f);

        for (const auto& mesh : m.meshes)
        {
            bool hasUV = mesh.uvs.size() / 2 == mesh.positions.size() / 3;
            bool hasNormals = mesh.normals.size() == mesh.positions.size();
            int currentMat = -1;
            for (const auto& t : mesh.triangles)
            {
                if (t.material != currentMat)
                {
                    if (currentMat != -1)
                        glEnd();
                    currentMat = t.material;
                    std::string tex = currentMat < (int)mesh.materialTextures.size() ? mesh.materialTextures[currentMat] : "";
                    auto it = m_textures.find(tex);
                    if (it != m_textures.end() && hasUV)
                    {
                        glEnable(GL_TEXTURE_2D);
                        glBindTexture(GL_TEXTURE_2D, it->second);
                    }
                    else
                    {
                        glDisable(GL_TEXTURE_2D);
                    }
                    uint32_t c = currentMat < (int)mesh.materialColors.size() ? mesh.materialColors[currentMat] : 0xFFFFFFFF;
                    glColor4ub(c & 0xFF, (c >> 8) & 0xFF, (c >> 16) & 0xFF, 255);
                    glBegin(GL_TRIANGLES);
                }
                for (uint16_t v : {t.a, t.b, t.c})
                {
                    if (hasNormals)
                        glNormal3fv(&mesh.normals[(size_t)v * 3]);
                    if (hasUV)
                        glTexCoord2fv(&mesh.uvs[(size_t)v * 2]);
                    glVertex3fv(&mesh.positions[(size_t)v * 3]);
                }
            }
            if (currentMat != -1)
                glEnd();
        }
        glDisable(GL_ALPHA_TEST);
        glDisable(GL_LIGHTING);
        glDisable(GL_TEXTURE_2D);
    }

    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
    {
        auto* self = (SkinPreview*)GetWindowLongPtrA(hwnd, GWLP_USERDATA);
        switch (msg)
        {
            case WM_ERASEBKGND:
                return 1;
            case WM_PAINT:
            {
                PAINTSTRUCT ps;
                BeginPaint(hwnd, &ps);
                if (self && self->m_gl)
                    self->Render();
                EndPaint(hwnd, &ps);
                return 0;
            }
            case WM_TIMER:
                if (self && !self->m_dragging && self->m_hasModel)
                {
                    self->m_yaw += 0.6f;
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                return 0;
            case WM_LBUTTONDOWN:
                if (self)
                {
                    self->m_dragging = true;
                    self->m_lastX = (short)LOWORD(lp);
                    SetCapture(hwnd);
                }
                return 0;
            case WM_MOUSEMOVE:
                if (self && self->m_dragging)
                {
                    int x = (short)LOWORD(lp);
                    self->m_yaw += (x - self->m_lastX) * 0.8f;
                    self->m_lastX = x;
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                return 0;
            case WM_LBUTTONUP:
                if (self)
                {
                    self->m_dragging = false;
                    ReleaseCapture();
                }
                return 0;
        }
        return DefWindowProcA(hwnd, msg, wp, lp);
    }

    HWND m_hwnd = nullptr;
    HDC m_dc = nullptr;
    HGLRC m_gl = nullptr;
    gta::Model m_model;
    bool m_hasModel = false;
    std::map<std::string, GLuint> m_textures;
    std::map<std::string, bool> m_alphaTextures;
    std::string m_message;
    float m_yaw = 20.0f;  // slightly turned, facing the camera
    bool m_dragging = false;
    int m_lastX = 0;
};
