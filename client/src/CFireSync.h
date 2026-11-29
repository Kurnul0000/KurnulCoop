#pragma once

// Fires a player starts (flamethrower, molotov) and water they spray on fires (extinguisher,
// fire truck) happen on everyone's game. Explosions were already synced, so a fire that already
// burns at the spot isn't started twice.
class CFireSync
{
public:
    static void InstallHooks();
    static void HandlePacket(Packets::World::FireUpdate* packet);
};
