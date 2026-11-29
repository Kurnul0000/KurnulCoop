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

    // Function-local statics on purpose: CollectCommandLineArgs runs from a global constructor,
    // before other files' global std::strings are built (which would wipe what we stored).
    static std::string& PlayerCode() { static std::string s; return s; }
    static std::string& RoomPassword() { static std::string s; return s; }

private:
    static std::string& Name() { static std::string s; return s; }
    static std::string& Server() { static std::string s; return s; }
    inline static int ms_nPort = 0;            // plain ints are set before any code runs
    inline static bool ms_bUsingTunnel = false;
};
