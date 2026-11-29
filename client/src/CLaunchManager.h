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

    // Started from the launcher with a server to join: "Start Game" goes straight into the game.
    static bool IsQuickJoin() { return ms_bHasServer; }
    // The host keeps the New Game / Load Game page to pick which story save to play.
    static bool IsHosting() { return ms_bHost; }

    // testing aid: -devtp x y z puts the player there once, right after joining
    static void ProcessDevTeleport();

    // Function-local statics on purpose: CollectCommandLineArgs runs from a global constructor,
    // before other files' global std::strings are built (which would wipe what we stored).
    static std::string& PlayerCode() { static std::string s; return s; }
    static std::string& RoomPassword() { static std::string s; return s; }

private:
    static std::string& Name() { static std::string s; return s; }
    static std::string& Server() { static std::string s; return s; }
    inline static int ms_nPort = 0;            // plain ints are set before any code runs
    inline static bool ms_bUsingTunnel = false;
    inline static bool ms_bHasServer = false;
    inline static bool ms_bHost = false;
    inline static bool ms_bDevTeleport = false;
    inline static float ms_afDevTeleport[3] = {};
};
