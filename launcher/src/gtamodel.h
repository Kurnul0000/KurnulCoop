#pragma once

// Just enough of GTA:SA's file formats to show a character in the launcher:
// IMG v2 archives, peds.ide, RenderWare DFF geometry and TXD textures (DXT1/3/5, 8888, 888, 1555,
// 565, 4444, 8-bit palettes). Read-only and dependency free, so it also builds on Linux for tests.

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <vector>

namespace gta
{
inline std::string Lower(std::string s)
{
    for (char& c : s)
        if (c >= 'A' && c <= 'Z')
            c = (char)(c - 'A' + 'a');
    return s;
}

// ---------------------------------------------------------------------------------------------
// IMG v2 ("VER2", one file, 2048-byte sectors)
// ---------------------------------------------------------------------------------------------
class ImgArchive
{
public:
    bool Open(const std::string& path)
    {
        m_file.open(path, std::ios::binary);
        if (!m_file)
            return false;
        char magic[4];
        uint32_t count = 0;
        m_file.read(magic, 4);
        m_file.read((char*)&count, 4);
        if (memcmp(magic, "VER2", 4) != 0 || count > 200000)
            return false;

        for (uint32_t i = 0; i < count; i++)
        {
            uint32_t offset, sizes;
            char name[25]{};
            m_file.read((char*)&offset, 4);
            m_file.read((char*)&sizes, 4);
            m_file.read(name, 24);
            uint16_t streaming = sizes & 0xFFFF, archive = sizes >> 16;
            m_entries[Lower(name)] = {offset, streaming ? streaming : archive};
        }
        return (bool)m_file;
    }

    bool Has(const std::string& name) const { return m_entries.count(Lower(name)) != 0; }

    bool Read(const std::string& name, std::vector<uint8_t>& out)
    {
        auto it = m_entries.find(Lower(name));
        if (it == m_entries.end())
            return false;
        out.resize((size_t)it->second.second * 2048);
        m_file.clear();
        m_file.seekg((std::streamoff)it->second.first * 2048);
        m_file.read((char*)out.data(), (std::streamsize)out.size());
        return (bool)m_file;
    }

private:
    std::ifstream m_file;
    std::map<std::string, std::pair<uint32_t, uint32_t>> m_entries;  // offset, size (sectors)
};

// ---------------------------------------------------------------------------------------------
// peds.ide
// ---------------------------------------------------------------------------------------------
struct PedDef
{
    int id = 0;
    std::string model, txd, pedType;
};

inline std::vector<PedDef> ReadPedsIde(const std::string& path)
{
    std::vector<PedDef> peds;
    std::ifstream f(path);
    std::string line;
    bool inPeds = false;
    while (std::getline(f, line))
    {
        size_t hash = line.find('#');
        if (hash != std::string::npos)
            line = line.substr(0, hash);
        std::string t = Lower(line);
        t.erase(0, t.find_first_not_of(" \t\r"));
        t.erase(t.find_last_not_of(" \t\r") + 1 == 0 ? 0 : t.find_last_not_of(" \t\r") + 1);
        if (t == "peds")
        {
            inPeds = true;
            continue;
        }
        if (t == "end")
        {
            inPeds = false;
            continue;
        }
        if (!inPeds || t.empty())
            continue;

        std::vector<std::string> cols;
        size_t start = 0;
        while (true)
        {
            size_t comma = line.find(',', start);
            std::string col = line.substr(start, comma == std::string::npos ? std::string::npos : comma - start);
            col.erase(0, col.find_first_not_of(" \t\r"));
            size_t e = col.find_last_not_of(" \t\r");
            col = e == std::string::npos ? "" : col.substr(0, e + 1);
            cols.push_back(col);
            if (comma == std::string::npos)
                break;
            start = comma + 1;
        }
        if (cols.size() < 4)
            continue;
        PedDef p;
        p.id = atoi(cols[0].c_str());
        p.model = Lower(cols[1]);
        p.txd = Lower(cols[2]);
        p.pedType = cols.size() > 11 ? cols[11] : cols[3];
        peds.push_back(p);
    }
    return peds;
}

// ---------------------------------------------------------------------------------------------
// RenderWare stream helpers
// ---------------------------------------------------------------------------------------------
struct Reader
{
    const uint8_t* data;
    size_t size, pos = 0;

    bool Has(size_t n) const { return pos + n <= size; }
    template <typename T>
    T Get()
    {
        T v{};
        if (Has(sizeof(T)))
            memcpy(&v, data + pos, sizeof(T));
        pos += sizeof(T);
        return v;
    }
    void Skip(size_t n) { pos += n; }
};

struct Chunk
{
    uint32_t type = 0, size = 0, version = 0;
    size_t dataStart = 0;
    size_t End() const { return dataStart + size; }
};

inline bool ReadChunk(Reader& r, Chunk& c)
{
    if (!r.Has(12))
        return false;
    c.type = r.Get<uint32_t>();
    c.size = r.Get<uint32_t>();
    c.version = r.Get<uint32_t>();
    c.dataStart = r.pos;
    return c.End() <= r.size;
}

enum : uint32_t
{
    RW_STRUCT = 0x01,
    RW_STRING = 0x02,
    RW_EXTENSION = 0x03,
    RW_TEXTURE = 0x06,
    RW_MATERIAL = 0x07,
    RW_MATLIST = 0x08,
    RW_FRAMELIST = 0x0E,
    RW_GEOMETRY = 0x0F,
    RW_CLUMP = 0x10,
    RW_ATOMIC = 0x14,
    RW_TEXNATIVE = 0x15,
    RW_TEXDICT = 0x16,
    RW_GEOMLIST = 0x1A,
};

// ---------------------------------------------------------------------------------------------
// DFF
// ---------------------------------------------------------------------------------------------
struct Mesh
{
    std::vector<float> positions;  // xyz
    std::vector<float> normals;    // xyz (may be empty)
    std::vector<float> uvs;        // uv
    struct Tri
    {
        uint16_t a, b, c, material;
    };
    std::vector<Tri> triangles;
    std::vector<std::string> materialTextures;  // per material, lower case, "" = untextured
    std::vector<uint32_t> materialColors;       // RGBA
};

struct Model
{
    std::vector<Mesh> meshes;
    float minX = 1e9f, minY = 1e9f, minZ = 1e9f, maxX = -1e9f, maxY = -1e9f, maxZ = -1e9f;
};

inline void ReadMaterialList(Reader& r, const Chunk& listChunk, Mesh& mesh)
{
    Chunk st;
    if (!ReadChunk(r, st) || st.type != RW_STRUCT)
        return;
    int32_t count = r.Get<int32_t>();
    std::vector<int32_t> refs(count > 0 && count < 4096 ? count : 0);
    for (auto& v : refs)
        v = r.Get<int32_t>();
    r.pos = st.End();

    std::vector<std::string> unique;
    std::vector<uint32_t> uniqueColors;
    while (r.pos < listChunk.End())
    {
        Chunk mat;
        if (!ReadChunk(r, mat))
            break;
        if (mat.type != RW_MATERIAL)
        {
            r.pos = mat.End();
            continue;
        }
        Chunk ms;
        ReadChunk(r, ms);
        r.Get<int32_t>();  // flags
        uint32_t color = r.Get<uint32_t>();
        r.Get<int32_t>();
        int32_t textured = r.Get<int32_t>();
        r.pos = ms.End();

        std::string texName;
        if (textured)
        {
            Chunk tex;
            if (ReadChunk(r, tex) && tex.type == RW_TEXTURE)
            {
                Chunk ts, name;
                ReadChunk(r, ts);
                r.pos = ts.End();
                if (ReadChunk(r, name) && name.type == RW_STRING)
                    texName = Lower(std::string((const char*)r.data + name.dataStart, strnlen((const char*)r.data + name.dataStart, name.size)));
                r.pos = tex.End();
            }
        }
        unique.push_back(texName);
        uniqueColors.push_back(color);
        r.pos = mat.End();
    }

    // -1 = the next material stored in the stream, n >= 0 = same as list entry n
    size_t next = 0;
    for (size_t i = 0; i < refs.size(); i++)
    {
        int32_t ref = refs[i];
        if (ref < 0)
        {
            mesh.materialTextures.push_back(next < unique.size() ? unique[next] : "");
            mesh.materialColors.push_back(next < uniqueColors.size() ? uniqueColors[next] : 0xFFFFFFFF);
            next++;
        }
        else
        {
            size_t src = (size_t)ref < mesh.materialTextures.size() ? (size_t)ref : 0;
            mesh.materialTextures.push_back(src < mesh.materialTextures.size() ? mesh.materialTextures[src] : "");
            mesh.materialColors.push_back(src < mesh.materialColors.size() ? mesh.materialColors[src] : 0xFFFFFFFF);
        }
    }
}

inline bool ReadGeometry(Reader& r, const Chunk& geomChunk, Mesh& mesh)
{
    Chunk st;
    if (!ReadChunk(r, st) || st.type != RW_STRUCT)
        return false;
    uint16_t flags = r.Get<uint16_t>();
    uint8_t numUV = r.Get<uint8_t>();
    uint8_t native = r.Get<uint8_t>();
    int32_t numTris = r.Get<int32_t>();
    int32_t numVerts = r.Get<int32_t>();
    int32_t numMorph = r.Get<int32_t>();
    if (numVerts <= 0 || numVerts > 200000 || numTris < 0 || numTris > 400000 || native)
        return false;
    if (st.version < 0x34000)
        r.Skip(12);

    if (numUV == 0)
        numUV = (flags & 0x80) ? 2 : (flags & 0x04) ? 1 : 0;

    if (flags & 0x08)
        r.Skip((size_t)numVerts * 4);  // prelit colours
    for (int s = 0; s < numUV; s++)
    {
        if (s == 0)
        {
            mesh.uvs.resize((size_t)numVerts * 2);
            for (auto& f : mesh.uvs)
                f = r.Get<float>();
        }
        else
            r.Skip((size_t)numVerts * 8);
    }
    mesh.triangles.resize(numTris);
    for (auto& t : mesh.triangles)
    {
        t.b = r.Get<uint16_t>();
        t.a = r.Get<uint16_t>();
        t.material = r.Get<uint16_t>();
        t.c = r.Get<uint16_t>();
    }
    if (numMorph < 1)
        return false;
    r.Skip(16);  // bounding sphere
    int32_t hasVerts = r.Get<int32_t>();
    int32_t hasNormals = r.Get<int32_t>();
    if (hasVerts)
    {
        mesh.positions.resize((size_t)numVerts * 3);
        for (auto& f : mesh.positions)
            f = r.Get<float>();
    }
    if (hasNormals)
    {
        mesh.normals.resize((size_t)numVerts * 3);
        for (auto& f : mesh.normals)
            f = r.Get<float>();
    }
    if (!r.Has(0) || mesh.positions.empty())
        return false;
    r.pos = st.End();

    while (r.pos < geomChunk.End())
    {
        Chunk c;
        if (!ReadChunk(r, c))
            break;
        if (c.type == RW_MATLIST)
            ReadMaterialList(r, c, mesh);
        r.pos = c.End();
    }

    for (auto& t : mesh.triangles)
    {
        if (t.a >= numVerts || t.b >= numVerts || t.c >= numVerts)
            t.a = t.b = t.c = 0;
    }
    return true;
}

struct Frame
{
    float m[12];  // right(3) up(3) at(3) pos(3)
    int32_t parent;
};

// world = local * parent world, RenderWare row-vector convention
inline void FrameToWorld(const std::vector<Frame>& frames, int index, float out[12])
{
    float cur[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    int guard = 0;
    for (int i = index; i >= 0 && i < (int)frames.size() && guard < 64; i = frames[i].parent, guard++)
    {
        const float* f = frames[i].m;
        float r[12];
        for (int row = 0; row < 3; row++)
            for (int col = 0; col < 3; col++)
                r[row * 3 + col] = cur[row * 3 + 0] * f[0 * 3 + col] + cur[row * 3 + 1] * f[1 * 3 + col] +
                                   cur[row * 3 + 2] * f[2 * 3 + col];
        for (int col = 0; col < 3; col++)
            r[9 + col] = cur[9] * f[col] + cur[10] * f[3 + col] + cur[11] * f[6 + col] + f[9 + col];
        memcpy(cur, r, sizeof(r));
    }
    memcpy(out, cur, sizeof(cur));
}

inline bool ReadDff(const std::vector<uint8_t>& file, Model& model)
{
    Reader r{file.data(), file.size()};
    Chunk clump;
    if (!ReadChunk(r, clump) || clump.type != RW_CLUMP)
        return false;

    std::vector<Frame> frames;
    std::vector<Mesh> geometries;
    std::vector<std::pair<int, int>> atomics;  // frame, geometry

    while (r.pos < clump.End())
    {
        Chunk c;
        if (!ReadChunk(r, c))
            break;
        if (c.type == RW_FRAMELIST)
        {
            Chunk st;
            ReadChunk(r, st);
            int32_t n = r.Get<int32_t>();
            for (int32_t i = 0; i < n && i < 1024 && r.Has(56); i++)
            {
                Frame f;
                for (float& v : f.m)
                    v = r.Get<float>();
                f.parent = r.Get<int32_t>();
                r.Get<int32_t>();
                frames.push_back(f);
            }
        }
        else if (c.type == RW_GEOMLIST)
        {
            Chunk st;
            ReadChunk(r, st);
            r.pos = st.End();
            while (r.pos < c.End())
            {
                Chunk g;
                if (!ReadChunk(r, g))
                    break;
                if (g.type == RW_GEOMETRY)
                {
                    Mesh mesh;
                    ReadGeometry(r, g, mesh);  // keep the slot even if it failed, atomics index by position
                    geometries.push_back(std::move(mesh));
                }
                r.pos = g.End();
            }
        }
        else if (c.type == RW_ATOMIC)
        {
            Chunk st;
            ReadChunk(r, st);
            int32_t frame = r.Get<int32_t>();
            int32_t geom = r.Get<int32_t>();
            atomics.push_back({frame, geom});
        }
        r.pos = c.End();
    }

    if (atomics.empty())
        for (size_t i = 0; i < geometries.size(); i++)
            atomics.push_back({-1, (int)i});

    for (auto [frame, geom] : atomics)
    {
        if (geom < 0 || geom >= (int)geometries.size() || geometries[geom].positions.empty())
            continue;
        Mesh mesh = geometries[geom];
        float w[12];
        FrameToWorld(frames, frame, w);
        for (size_t i = 0; i + 2 < mesh.positions.size(); i += 3)
        {
            float x = mesh.positions[i], y = mesh.positions[i + 1], z = mesh.positions[i + 2];
            mesh.positions[i] = x * w[0] + y * w[3] + z * w[6] + w[9];
            mesh.positions[i + 1] = x * w[1] + y * w[4] + z * w[7] + w[10];
            mesh.positions[i + 2] = x * w[2] + y * w[5] + z * w[8] + w[11];
        }
        for (size_t i = 0; i + 2 < mesh.normals.size(); i += 3)
        {
            float x = mesh.normals[i], y = mesh.normals[i + 1], z = mesh.normals[i + 2];
            mesh.normals[i] = x * w[0] + y * w[3] + z * w[6];
            mesh.normals[i + 1] = x * w[1] + y * w[4] + z * w[7];
            mesh.normals[i + 2] = x * w[2] + y * w[5] + z * w[8];
        }
        model.meshes.push_back(std::move(mesh));
    }

    for (auto& m : model.meshes)
    {
        for (size_t i = 0; i + 2 < m.positions.size(); i += 3)
        {
            float x = m.positions[i], y = m.positions[i + 1], z = m.positions[i + 2];
            model.minX = std::min(model.minX, x), model.maxX = std::max(model.maxX, x);
            model.minY = std::min(model.minY, y), model.maxY = std::max(model.maxY, y);
            model.minZ = std::min(model.minZ, z), model.maxZ = std::max(model.maxZ, z);
        }
    }
    return !model.meshes.empty();
}

// ---------------------------------------------------------------------------------------------
// TXD
// ---------------------------------------------------------------------------------------------
struct Image
{
    int width = 0, height = 0;
    bool hasAlpha = false;
    std::vector<uint8_t> rgba;
};

inline void Unpack565(uint16_t c, uint8_t* out)
{
    out[0] = (uint8_t)(((c >> 11) & 31) * 255 / 31);
    out[1] = (uint8_t)(((c >> 5) & 63) * 255 / 63);
    out[2] = (uint8_t)((c & 31) * 255 / 31);
    out[3] = 255;
}

// DXT1 = 1, DXT3 = 3, DXT5 = 5
inline void DecodeDxt(const uint8_t* src, size_t srcSize, int w, int h, int type, std::vector<uint8_t>& out)
{
    out.assign((size_t)w * h * 4, 0);
    size_t blockSize = type == 1 ? 8 : 16;
    size_t pos = 0;
    for (int by = 0; by < (h + 3) / 4; by++)
    {
        for (int bx = 0; bx < (w + 3) / 4; bx++)
        {
            if (pos + blockSize > srcSize)
                return;
            const uint8_t* b = src + pos;
            pos += blockSize;
            const uint8_t* colorBlock = type == 1 ? b : b + 8;

            uint16_t c0 = colorBlock[0] | colorBlock[1] << 8, c1 = colorBlock[2] | colorBlock[3] << 8;
            uint8_t pal[4][4];
            Unpack565(c0, pal[0]);
            Unpack565(c1, pal[1]);
            for (int k = 0; k < 3; k++)
            {
                if (c0 > c1 || type != 1)
                {
                    pal[2][k] = (uint8_t)((2 * pal[0][k] + pal[1][k]) / 3);
                    pal[3][k] = (uint8_t)((pal[0][k] + 2 * pal[1][k]) / 3);
                }
                else
                {
                    pal[2][k] = (uint8_t)((pal[0][k] + pal[1][k]) / 2);
                    pal[3][k] = 0;
                }
            }
            pal[2][3] = 255;
            pal[3][3] = (c0 > c1 || type != 1) ? 255 : 0;
            uint32_t indices = colorBlock[4] | colorBlock[5] << 8 | colorBlock[6] << 16 | (uint32_t)colorBlock[7] << 24;

            uint8_t alpha[16];
            for (int i = 0; i < 16; i++)
                alpha[i] = 255;
            if (type == 3)
            {
                for (int i = 0; i < 16; i++)
                    alpha[i] = (uint8_t)(((b[i / 2] >> ((i & 1) * 4)) & 0xF) * 17);
            }
            else if (type == 5)
            {
                uint8_t a0 = b[0], a1 = b[1], ap[8] = {a0, a1};
                for (int i = 2; i < 8; i++)
                    ap[i] = a0 > a1 ? (uint8_t)(((8 - i) * a0 + (i - 1) * a1) / 7)
                                    : (i < 6 ? (uint8_t)(((6 - i) * a0 + (i - 1) * a1) / 5) : (i == 6 ? 0 : 255));
                uint64_t bits = 0;
                for (int i = 0; i < 6; i++)
                    bits |= (uint64_t)b[2 + i] << (8 * i);
                for (int i = 0; i < 16; i++)
                    alpha[i] = ap[(bits >> (3 * i)) & 7];
            }

            for (int py = 0; py < 4; py++)
            {
                for (int px = 0; px < 4; px++)
                {
                    int x = bx * 4 + px, y = by * 4 + py;
                    if (x >= w || y >= h)
                        continue;
                    int i = py * 4 + px;
                    uint8_t* d = &out[((size_t)y * w + x) * 4];
                    const uint8_t* p = pal[(indices >> (2 * i)) & 3];
                    d[0] = p[0], d[1] = p[1], d[2] = p[2];
                    d[3] = type == 1 ? p[3] : alpha[i];
                }
            }
        }
    }
}

inline bool ReadTexNative(Reader& r, const Chunk& texChunk, std::string& name, Image& img)
{
    Chunk st;
    if (!ReadChunk(r, st) || st.type != RW_STRUCT)
        return false;
    uint32_t platform = r.Get<uint32_t>();
    r.Get<uint32_t>();  // filter / addressing
    char nameBuf[33]{}, maskBuf[33]{};
    memcpy(nameBuf, r.data + r.pos, 32);
    r.Skip(32);
    memcpy(maskBuf, r.data + r.pos, 32);
    r.Skip(32);
    name = Lower(nameBuf);

    if (platform != 8 && platform != 9)
        return false;

    uint32_t rasterFormat = r.Get<uint32_t>();
    uint32_t d3dFormatOrAlpha = r.Get<uint32_t>();
    int w = r.Get<uint16_t>(), h = r.Get<uint16_t>();
    uint8_t depth = r.Get<uint8_t>();
    r.Get<uint8_t>();  // levels
    r.Get<uint8_t>();  // raster type
    uint8_t compression = r.Get<uint8_t>();
    if (w <= 0 || h <= 0 || w > 4096 || h > 4096)
        return false;

    int dxt = 0;
    if (platform == 9)
    {
        img.hasAlpha = compression & 1;
        if (d3dFormatOrAlpha == 0x31545844)
            dxt = 1;
        else if (d3dFormatOrAlpha == 0x33545844)
            dxt = 3;
        else if (d3dFormatOrAlpha == 0x35545844)
            dxt = 5;
    }
    else
    {
        img.hasAlpha = d3dFormatOrAlpha != 0;
        dxt = compression;  // 1 or 3
    }

    std::vector<uint8_t> palette;
    bool pal8 = rasterFormat & 0x2000, pal4 = rasterFormat & 0x4000;
    if (pal8 || pal4)
    {
        size_t entries = pal8 ? 256 : 16;
        palette.assign(r.data + r.pos, r.data + std::min(r.size, r.pos + entries * 4));
        r.Skip(entries * 4);
    }

    uint32_t dataSize = r.Get<uint32_t>();
    if (!r.Has(dataSize))
        return false;
    const uint8_t* px = r.data + r.pos;

    img.width = w;
    img.height = h;
    img.rgba.assign((size_t)w * h * 4, 255);

    if (dxt == 1 || dxt == 3 || dxt == 5)
    {
        DecodeDxt(px, dataSize, w, h, dxt, img.rgba);
        if (dxt != 1)
            img.hasAlpha = true;
    }
    else if (pal8 || pal4)
    {
        for (int i = 0; i < w * h; i++)
        {
            int idx = pal8 ? px[i] : ((px[i / 2] >> ((i & 1) * 4)) & 0xF);
            if ((size_t)idx * 4 + 3 < palette.size())
                memcpy(&img.rgba[(size_t)i * 4], &palette[(size_t)idx * 4], 4);
        }
    }
    else
    {
        uint32_t fmt = rasterFormat & 0xF00;
        for (int i = 0; i < w * h; i++)
        {
            uint8_t* d = &img.rgba[(size_t)i * 4];
            if (fmt == 0x500 || fmt == 0x600)  // 8888 / 888, stored as BGRA
            {
                d[0] = px[i * 4 + 2], d[1] = px[i * 4 + 1], d[2] = px[i * 4], d[3] = fmt == 0x500 ? px[i * 4 + 3] : 255;
            }
            else
            {
                uint16_t c = px[i * 2] | px[i * 2 + 1] << 8;
                if (fmt == 0x100)  // 1555
                {
                    d[0] = (uint8_t)(((c >> 10) & 31) * 255 / 31), d[1] = (uint8_t)(((c >> 5) & 31) * 255 / 31),
                    d[2] = (uint8_t)((c & 31) * 255 / 31), d[3] = (c & 0x8000) ? 255 : 0;
                }
                else if (fmt == 0x200)  // 565
                    Unpack565(c, d);
                else if (fmt == 0x300)  // 4444
                {
                    d[0] = (uint8_t)(((c >> 8) & 15) * 17), d[1] = (uint8_t)(((c >> 4) & 15) * 17),
                    d[2] = (uint8_t)((c & 15) * 17), d[3] = (uint8_t)(((c >> 12) & 15) * 17);
                }
                else if (fmt == 0x400)  // LUM8
                    d[0] = d[1] = d[2] = px[i];
            }
        }
        (void)depth;
    }
    r.pos = texChunk.End();
    return true;
}

inline bool ReadTxd(const std::vector<uint8_t>& file, std::map<std::string, Image>& out)
{
    Reader r{file.data(), file.size()};
    Chunk dict;
    if (!ReadChunk(r, dict) || dict.type != RW_TEXDICT)
        return false;
    while (r.pos < dict.End())
    {
        Chunk c;
        if (!ReadChunk(r, c))
            break;
        if (c.type == RW_TEXNATIVE)
        {
            std::string name;
            Image img;
            size_t end = c.End();
            if (ReadTexNative(r, c, name, img))
                out[name] = std::move(img);
            r.pos = end;
        }
        else
        {
            r.pos = c.End();
        }
    }
    return !out.empty();
}
}  // namespace gta
