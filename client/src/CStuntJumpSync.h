#pragma once

// Unique stunt jumps count for the whole crew: when someone lands one, it's marked done for
// everyone (the money only goes to whoever did it).
class CStuntJumpSync
{
public:
    static void Process();
    static void HandlePacket(Packets::World::StuntJumpDone* packet);
};
