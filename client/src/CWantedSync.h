#pragma once

// One wanted level for the whole crew. Whatever changes it for one player through normal play
// (a crime, losing the cops, a Pay 'n' Spray, a mission script) is sent to everyone else.
class CWantedSync
{
public:
    static void Process();
    static void HandlePacket(uint8_t level);

private:
    inline static int ms_nLastKnown = 0;
};
