#include "stdafx.h"
#include <CLaunchManager.h>
#include <shellapi.h>
#include "CTunnelClient.h"
#include "CSkinManager.h"
#include "../shared/player_code.h"

static std::string Narrow(const wchar_t* w)
{
    if (!w)
        return {};
    int size = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    std::string out(size > 0 ? size - 1 : 0, '\0');
    if (size > 1)
        WideCharToMultiByte(CP_UTF8, 0, w, -1, out.data(), size, nullptr, nullptr);
    return out;
}

void CLaunchManager::CollectCommandLineArgs()
{
    // CommandLineToArgvW handles quotes, so nicknames/passwords with spaces survive
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv)
    {
        for (int i = 1; i < argc; i++)
        {
            std::string arg = Narrow(argv[i]);
            bool hasValue = i + 1 < argc;

            if (arg == "-name" && hasValue)
                ms_sName = Narrow(argv[++i]);
            else if (arg == "-server" && hasValue)
                ms_sServer = Narrow(argv[++i]);
            else if (arg == "-port" && hasValue)
                ms_nPort = _wtoi(argv[++i]);
            else if (arg == "-password" && hasValue)
                ms_sRoomPassword = Narrow(argv[++i]);
            else if (arg == "-skin" && hasValue)
            {
                std::string skin = Narrow(argv[++i]);
                bool ok = !skin.empty() && skin.size() <= Config::MAX_SKIN_NAME_LENGTH;
                for (char c : skin)
                    ok = ok && ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_');
                if (ok)
                    CSkinManager::SetLocalSkin(skin);
            }
            else if (arg == "-code" && hasValue)
                ms_sPlayerCode = PlayerCode::Normalize(Narrow(argv[++i]));
        }
        LocalFree(argv);
    }

    // started without the launcher (or an old launcher): use / create the code saved on this PC
    if (ms_sPlayerCode.empty())
    {
        ms_sPlayerCode = PlayerCode::GetOrCreate(nullptr);
    }

    if (ms_sRoomPassword.size() > Config::MAX_ROOM_PASSWORD_LENGTH)
        ms_sRoomPassword.resize(Config::MAX_ROOM_PASSWORD_LENGTH);
}

void CLaunchManager::ApplyToSession()
{
    if (!ms_sName.empty())
    {
        strncpy(CLocalPlayer::m_Name, ms_sName.c_str(), Config::MAX_NICKNAME_LENGTH);
        CLocalPlayer::m_Name[Config::MAX_NICKNAME_LENGTH] = '\0';
    }

    if (ms_sServer.empty())
        return;

    if (CTunnelClient::LooksLikeTunnelLink(ms_sServer))
    {
        std::string error;
        uint16_t localPort = CTunnelClient::Start(ms_sServer, error);
        if (localPort == 0)
        {
            MessageBoxA(nullptr, ("Couldn't set up the connection to the server link:\n" + error).c_str(),
                "CoopAndreas", MB_OK | MB_ICONWARNING);
            return;
        }

        // ENet talks to our local relay, which forwards everything through the tunnel
        ms_bUsingTunnel = true;
        strcpy_s(CNetwork::m_IpAddress, "127.0.0.1");
        CNetwork::m_nPort = localPort;
        logger::info("Using tunnel %s via 127.0.0.1:%d", ms_sServer.c_str(), localPort);
    }
    else
    {
        std::string address = ms_sServer;
        int port = ms_nPort;

        // allow "1.2.3.4:6767" in the address field
        size_t colon = address.find(':');
        if (colon != std::string::npos)
        {
            port = atoi(address.c_str() + colon + 1);
            address = address.substr(0, colon);
        }

        strncpy(CNetwork::m_IpAddress, address.c_str(), sizeof(CNetwork::m_IpAddress) - 1);
        if (port > 0 && port <= 65535)
            CNetwork::m_nPort = (unsigned short)port;
    }
}
