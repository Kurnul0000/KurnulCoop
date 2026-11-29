#pragma once
#include <string>

class CNetworkPlayer;

// Host commands typed into the server window (list, kick, ban, password ...).
// Lines are read on a background thread and run on the network thread in Process().
class CConsole
{
public:
    static void Start();
    static void Process();

    static bool ShouldQuit() { return ms_bQuit; }

    // used by the console and by the handshake when a banned code shows up
    static void DisconnectPlayer(CNetworkPlayer* player, uint8_t reason);

private:
    static void Execute(const std::string& line);
    static CNetworkPlayer* FindPlayer(const std::string& who);

    inline static bool ms_bQuit = false;
};
