#pragma once
#include <string>

// Reads what the launcher passed on the command line:
//   --coop -name <nickname> -server <address or tunnel link> -port <port> -password <room password> -code <player code>
// Everything is optional; missing values fall back to the saved config.
class CLaunchManager
{
public:
    static void CollectCommandLineArgs();

    // called right after the saved config was loaded, so launcher values win
    static void ApplyToSession();

    static bool IsUsingTunnel() { return ms_bUsingTunnel; }

    inline static std::string ms_sPlayerCode;
    inline static std::string ms_sRoomPassword;

private:
    inline static std::string ms_sName;
    inline static std::string ms_sServer;
    inline static int ms_nPort = 0;
    inline static bool ms_bUsingTunnel = false;
};
