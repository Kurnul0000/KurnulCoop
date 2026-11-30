#pragma once

// A joining player's progress (position, health, armour, money, weapons, skills) is kept on the
// host's server under their player code. We send it every few seconds, and when we come back the
// server hands the last copy back, which we put on our player once it's in the world.
// The host doesn't take part: their progress is in their own game save.
class CProgressSync
{
public:
    static void Process();
    static void HandlePacket(Packets::Players::PlayerProgress* packet);
};
