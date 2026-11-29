#include "stdafx.h"
#include "CAccessControl.h"
#include "CConsole.h"
#include "CTunnel.h"

#if defined(_WIN32)
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "winmm.lib")
#endif

#if defined(_WIN32)
#include <windows.h>
#elif defined(__linux__)
#include <unistd.h>
#endif

std::filesystem::path GetExecutableDir()
{
#if defined(_WIN32)
    wchar_t buffer[MAX_PATH];
    GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    return std::filesystem::path(buffer).parent_path();
#elif defined(__linux__)
    char buffer[4096];
    ssize_t len = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
    if (len != -1)
    {
        buffer[len] = '\0';
        return std::filesystem::path(buffer).parent_path();
    }
    return std::filesystem::current_path();
#endif
}

int main(int argc, char* argv[])
{
#if defined(_WIN32)
    SetConsoleTitleW(L"CoopAndreas Server");
#endif

    // show log lines right away, also when the output goes to a file or a pipe
    setvbuf(stdout, nullptr, _IONBF, 0);

    bool tunnelArg = false, noTunnelArg = false, bridgeOnly = false;
    std::string passwordArg;
    bool hasPasswordArg = false;
    for (int i = 1; i < argc; i++)
    {
        std::string a = argv[i];
        if (a == "--tunnel" || a == "-tunnel")
            tunnelArg = true;
        else if (a == "--no-tunnel")
            noTunnelArg = true;
        else if (a == "--bridge-only")  // WebSocket bridge without cloudflared, for testing / own reverse proxy
            tunnelArg = bridgeOnly = true;
        else if ((a == "--password" || a == "-password") && i + 1 < argc)
        {
            passwordArg = argv[++i];
            hasPasswordArg = true;
        }
        else if (a == "--help" || a == "-h")
        {
            printf("usage: %s [--tunnel] [--no-tunnel] [--password <text>|auto|none] [--bridge-only]\n", argv[0]);
            return 0;
        }
    }

    std::filesystem::path exeDir = GetExecutableDir();
    std::error_code ec;
    std::filesystem::current_path(exeDir, ec);

    printf("[!] : CoopAndreas Server \n");
#ifdef _DEBUG
    char config[] = "Debug";
#else
    char config[] = "Release";
#endif

    printf("[!] : Version : %s, %s %s %s %s\n", COOPANDREAS_VERSION, config, sizeof(void*) == 8 ? "x64" : "x86",
        __DATE__, __TIME__);
#if defined(_WIN32)
    printf("[!] : Platform : Microsoft Windows \n");
#else
    printf("[!] : Platform : GNU/Linux | BSD \n");
#endif

    CConfigManager::Init();
    CServerTime::Init();

    CAccessControl::Init(hasPasswordArg ? passwordArg : CConfigManager::GetPassword());

    bool useTunnel = (tunnelArg || CConfigManager::GetTunnelEnabled()) && !noTunnelArg;
    if (useTunnel)
    {
        CTunnel::Start(CConfigManager::GetConfigPort(), CConfigManager::GetTunnelPort(),
            CConfigManager::GetCloudflaredPath(), bridgeOnly);
    }
    if (!useTunnel || bridgeOnly)
    {
        printf("[!] : Room password: %s\n",
            CAccessControl::HasPassword() ? CAccessControl::GetPassword().c_str() : "(none)");
    }

    CConsole::Start();
    printf("[!] : Type `help` for host commands.\n");

    CNetwork::Init(CConfigManager::GetConfigPort());
    CTunnel::Stop();
    return 0;
}