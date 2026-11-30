#pragma once

// Mission objectives the other players can do too. The host's mission scripts ask things about
// CJ ("was this damaged by the player?"); here they also count what the other players did:
//  * HAS_CHAR_BEEN_DAMAGED_BY_CHAR / HAS_CAR_BEEN_DAMAGED_BY_CHAR asked about the host's player
//    are also true when another player (or the car they're in) did the damage.
// (Mission pickups another player takes count as collected in CPickupSync.)
class CMissionCoop
{
public:
    static void InstallHooks();
};
