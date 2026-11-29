#pragma once

// When the local player takes a pickup, everyone else's copy of it goes too: weapons, health and
// armour start the same respawn timer, one-time pickups disappear, and horseshoes / oysters count
// for the whole crew.
class CPickupSync
{
public:
    static void InstallHooks();
    static void HandlePacket(Packets::World::PickupCollected* packet);
};
