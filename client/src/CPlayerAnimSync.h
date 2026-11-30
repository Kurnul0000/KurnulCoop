#pragma once

// Idle animations, skydiving and the parachute: see CPlayerAnimSync.cpp.
class CPlayerAnimSync
{
public:
    static void Process();  // every frame
    static void HandlePacket(Packets::Players::PlayerAnim* packet);
};
