#include "stdafx.h"
#include "CSkinManager.h"
#include "CPickupSync.h"
#include "CCheatSync.h"
#include "CFireSync.h"
#include "CMarkerSync.h"
#include "CCrashLog.h"
#include "Commands/CCustomCommandRegistrar.h"
#include "CDiscordRPC.h"
#include <COpCodeSync.h>
#include <CCustomMenuManager.h>
#include <winuser.h>
#include <CLaunchManager.h>
#include <Debug/CImGui.h>

semver_t CCore::Version;

WNDPROC prevWndProc;

LRESULT CALLBACK WindowProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    CChat::WndProc(hWnd, message, wParam, lParam);
    CCustomMenuManager::WndProc(hWnd, message, wParam, lParam);
    if (CImGui::WndProc(hWnd, message, wParam, lParam))
    {
        return TRUE;
    }
    return CallWindowProcW(prevWndProc, hWnd, message, wParam, lParam);
}

void InitWndProc()
{
    HWND hWnd = *(HWND*)0xC97C1C;

    SetWindowTextW(hWnd, L"KurnulCoop");
    RsGlobal.appName = "KurnulCoop";

    if (hWnd)
    {
        prevWndProc = (WNDPROC)GetWindowLongW(hWnd, GWL_WNDPROC);
        SetWindowLongW(hWnd, GWL_WNDPROC, (LONG)WindowProc);
        return;
    }
}

uintptr_t WinMain_AfterWindowInit_ptr = 0x0;
void WinMain_AfterWindowInit()
{
    InitWndProc();
    plugin::CallDyn(WinMain_AfterWindowInit_ptr);
}

// GTA SA's streaming thread (the one reading gta3.img) has a race with the main thread: when a read
// finishes at the wrong moment the main thread waits forever, usually seen as a freeze on a full
// loading bar. It needs the two threads running on separate cores at the same instant, so keep the
// game on one core. The game barely uses more than one anyway. KURNULCOOP_ALL_CORES=1 turns it off.
static void PinToOneCore()
{
    if (const char* all = getenv("KURNULCOOP_ALL_CORES"); all && all[0] == '1')
        return;

    DWORD_PTR processMask = 0, systemMask = 0;
    if (!GetProcessAffinityMask(GetCurrentProcess(), &processMask, &systemMask) || !processMask)
        return;

    DWORD_PTR chosen = 0;

    // KURNULCOOP_CORE=n picks the core, e.g. to run two games side by side for testing
    if (const char* core = getenv("KURNULCOOP_CORE"); core && *core)
    {
        int bit = atoi(core);
        if (bit >= 0 && bit < (int)(sizeof(DWORD_PTR) * 8) && (processMask & ((DWORD_PTR)1 << bit)))
            chosen = (DWORD_PTR)1 << bit;
    }

    // prefer the second core if there is one, the first tends to be busiest
    for (int bit = 1; bit < (int)(sizeof(DWORD_PTR) * 8) && !chosen; bit++)
        if (processMask & ((DWORD_PTR)1 << bit))
            chosen = (DWORD_PTR)1 << bit;
    if (!chosen)
        chosen = processMask & (~processMask + 1);  // lowest available

    SetProcessAffinityMask(GetCurrentProcess(), chosen);
}

// KURNULCOOP_BACKGROUND=1: keep running when the window loses focus instead of minimizing and
// pausing. Meant for testing two games on one PC; the window procedure (0x747EB0) otherwise
// treats WM_ACTIVATE(inactive) as "minimize, mute, ForegroundApp = 0" and stops the game loop.
static void KeepRunningInBackground()
{
    const char* background = getenv("KURNULCOOP_BACKGROUND");
    if (!background || background[0] != '1')
        return;

    patch::SetUChar(0x747FA3, 0xEB);  // jne -> jmp: deactivating takes the "activated" path
    patch::Nop(0x748054, 10);         // mov ForegroundApp, 0
}

void CCore::Init()
{
    PinToOneCore();
    KeepRunningInBackground();

    CCrashLog::ms_lpPreviousFilter = SetUnhandledExceptionFilter(CCrashLog::ExceptionHandler);

    LPTSTR cmd = GetCommandLine();
    if (strstr(cmd, "--coopd0") != nullptr)
    {
        ms_bDebug = true;
        ms_nRunIndex = 0;
    }
    if (strstr(cmd, "--coopd1") != nullptr)
    {
        ms_bDebug = true;
        ms_nRunIndex = 1;
    }

    gvm.Detect();
#ifdef _DEV
    CCore::AllocateConsole();
#endif
    CImGui::Init();
    CLaunchManager::CollectCommandLineArgs();
    WinMain_AfterWindowInit_ptr = injector::GetBranchDestination(0x748995).as_int();
    patch::RedirectCall(0x748995, WinMain_AfterWindowInit);
    CCustomMenuManager::Init();
    CPatch::ApplyPatches();
    CHook::Init();
    CSkinManager::InstallHooks();
    CPickupSync::InstallHooks();
    CCheatSync::InstallHooks();
    CFireSync::InstallHooks();
    CMarkerSync::InstallHooks();
    CCustomCommandRegistrar::Register();
    CDXFont::Init();
    CDiscordRPC::Init();
    COpCodeSync::Init();
    Events::initGameEvent.after += []
    {
        CPatch::TemporaryPatches();
        // init CNetworking async
        CNetwork::Start();
    };
    Events::initRwEvent += [] { CPatch::PatchFramerate(); };

    /*Events::initScriptsEvent.after += []
    {
        CPatch::TemporaryPatches();
    };*/
    gameShutdownEvent.before += []
    {
        // disconnect from server
        CDiscordRPC::Destroy();
        CNetwork::Disconnect();
    };
    semver_parse(COOPANDREAS_VERSION, &CCore::Version);
}

void CCore::AllocateConsole()
{
    // COOP_LOG=<file> sends the log to a file instead of a console window (handy under Wine)
    if (const char* logFile = getenv("COOP_LOG"))
    {
        if (freopen(logFile, "w", stdout))
        {
            setvbuf(stdout, nullptr, _IONBF, 0);
            return;
        }
    }

    AllocConsole();
    freopen("CONOUT$", "w", stdout);
    freopen("CONIN$", "r", stdin);

    DWORD dwMode = 0;
    HANDLE hOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    GetConsoleMode(hOutput, &dwMode);
    dwMode |= ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING;
    SetConsoleMode(hOutput, dwMode);

    HWND hWnd = GetConsoleWindow();
    ShowWindow(hWnd, SW_SHOWMINIMIZED);
}
