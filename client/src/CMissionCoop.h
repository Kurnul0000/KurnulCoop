#pragma once

// Mission objectives the other players can do too. The host's mission scripts ask things about
// CJ ("was this damaged by the player?"); here they also count what the other players did:
//  * HAS_CHAR_BEEN_DAMAGED_BY_CHAR / HAS_CAR_BEEN_DAMAGED_BY_CHAR asked about the host's player
//    are also true when another player (or the car they're in) did the damage.
//  * GET_GROUP_SIZE of the host's own group counts the other players as members, so a player
//    in a seat stands in for a recruit.
// (Mission pickups another player takes count as collected in CPickupSync.)
class CMissionCoop
{
public:
    static void InstallHooks();
    static void Process();  // every frame
    // the host's mission wants this player in a seat of a car (-1 driver, 7 rearmost free)
    static void RequestSeat(vehicleid_t vehicleid, int seat);
};
