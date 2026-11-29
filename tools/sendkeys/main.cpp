// Test helper for driving the game under Wine without a keyboard:
//   sendkeys.exe enter 1500 down 300 "text:hello" esc ...
// Numbers are pauses in milliseconds. Keys: enter esc up down left right space tab back w a s d f g y n
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <climits>

static WORD VkFor(const std::string& k)
{
    if (k == "enter") return VK_RETURN;
    if (k == "esc") return VK_ESCAPE;
    if (k == "up") return VK_UP;
    if (k == "down") return VK_DOWN;
    if (k == "left") return VK_LEFT;
    if (k == "right") return VK_RIGHT;
    if (k == "space") return VK_SPACE;
    if (k == "tab") return VK_TAB;
    if (k == "back") return VK_BACK;
    if (k == "t") return 'T';
    if (k.size() == 1 && isalnum((unsigned char)k[0])) return (WORD)toupper((unsigned char)k[0]);
    return 0;
}

static void Tap(WORD vk, int holdMs = 120)
{
    INPUT in[2]{};
    in[0].type = in[1].type = INPUT_KEYBOARD;
    in[0].ki.wVk = in[1].ki.wVk = vk;
    in[0].ki.wScan = in[1].ki.wScan = (WORD)MapVirtualKeyA(vk, MAPVK_VK_TO_VSC);
    // arrows etc. are "extended" keys; without the flag DirectInput sees the numpad instead
    DWORD ext = (vk == VK_UP || vk == VK_DOWN || vk == VK_LEFT || vk == VK_RIGHT) ? KEYEVENTF_EXTENDEDKEY : 0;
    in[0].ki.dwFlags = ext;
    in[1].ki.dwFlags = ext | KEYEVENTF_KEYUP;
    SendInput(1, &in[0], sizeof(INPUT));
    Sleep(holdMs);
    SendInput(1, &in[1], sizeof(INPUT));
}

static std::vector<HWND> g_windows;

static BOOL CALLBACK Collect(HWND hwnd, LPARAM)
{
    char title[64]{};
    GetWindowTextA(hwnd, title, sizeof(title));
    if (IsWindowVisible(hwnd) && (strcmp(title, "KurnulCoop") == 0 || strcmp(title, "GTA: San Andreas") == 0))
        g_windows.push_back(hwnd);
    return TRUE;
}

// pick:left / pick:right focuses one of two game windows (two-instance tests)
static void Pick(bool right)
{
    g_windows.clear();
    EnumWindows(Collect, 0);
    HWND best = nullptr;
    LONG bestX = right ? LONG_MIN : LONG_MAX;
    for (HWND h : g_windows)
    {
        RECT rc;
        GetWindowRect(h, &rc);
        if (right ? rc.left > bestX : rc.left < bestX)
            bestX = rc.left, best = h;
    }
    if (best)
    {
        if (IsIconic(best))
            ShowWindow(best, SW_RESTORE);
        SetForegroundWindow(best);
        SetActiveWindow(best);
        SetFocus(best);
        Sleep(300);
    }
    printf("picked %s window at x=%ld (%zu found)\n", right ? "right" : "left", bestX, g_windows.size());
}

int main(int argc, char** argv)
{
    HWND game = FindWindowA(nullptr, "GTA: San Andreas");
    if (game)
        SetForegroundWindow(game);
    for (int i = 1; i < argc; i++)
    {
        std::string a = argv[i];
        if (a == "front")  // restore + focus the (only) game window in this desktop
        {
            Pick(false);
            continue;
        }
        if (a == "pick:left" || a == "pick:right")
        {
            Pick(a == "pick:right");
            continue;
        }
        if (isdigit((unsigned char)a[0]))
        {
            Sleep(atoi(a.c_str()));
            continue;
        }
        if (a.rfind("hold:", 0) == 0)  // hold:w:2000
        {
            size_t c = a.find(':', 5);
            WORD vk = VkFor(a.substr(5, c - 5));
            if (vk)
                Tap(vk, atoi(a.c_str() + c + 1));
            continue;
        }
        if (a.rfind("text:", 0) == 0)
        {
            for (char ch : a.substr(5))
            {
                INPUT in[2]{};
                in[0].type = in[1].type = INPUT_KEYBOARD;
                in[0].ki.wScan = in[1].ki.wScan = (WORD)(unsigned char)ch;
                in[0].ki.dwFlags = KEYEVENTF_UNICODE;
                in[1].ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
                SendInput(2, in, sizeof(INPUT));
                Sleep(40);
            }
            continue;
        }
        WORD vk = VkFor(a);
        if (vk)
            Tap(vk);
        else
            fprintf(stderr, "unknown key %s\n", a.c_str());
        Sleep(120);
    }
    printf("game window %s\n", game ? "found" : "not found");
    return 0;
}
