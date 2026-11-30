#pragma once

// Gang wars run on the host's game only. The others don't start wars of their own (each game
// used to run its own, with different attackers), they see the host's attackers through the ped
// sync, get the host's territory map, and a line on screen when a war starts, at every wave and
// when it's won or lost.
class CGangWarSync
{
public:
    static void InstallHooks();
    static void Process();  // every frame
    static void HandlePacket(Packets::World::ZoneGangDensities* packet);
};
