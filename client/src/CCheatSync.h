#pragma once

// Cheats that change the world (weather, game speed, riots, pink traffic, blow up all cars...)
// happen for everyone. Cheats for your own player (weapons, health, jetpack, car spawns, fat /
// muscle...) stay with whoever typed them.
class CCheatSync
{
public:
    static void InstallHooks();
    static void Process();
    static void HandlePacket(Packets::World::CheatUsed* packet);
};
