#pragma once

// Taking a story partner's place in the host's full car: see CStandIn.cpp.
class CStandIn
{
public:
    static void Process();  // every frame
    static bool TryStart(); // Ctrl+Z when the host's car has no free seat
    static bool IsActive();
    static void HandlePacket(Packets::Players::StandIn* packet);
};
