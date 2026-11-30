#pragma once

// Lowrider hydraulics. The driver's right stick (which wheels bounce) already arrives with their
// synced keys, but the raise / lower toggle is a single horn press that key syncing can miss or
// repeat, so the raised state is sent on its own and forced on the other games.
class CHydraulicsSync
{
public:
    // every frame: tell the others when the car we drive raises or lowers its hydraulics
    static void Process();
    static void HandlePacket(Packets::Vehicles::VehicleHydraulics* packet);

    // called around a remote player's car update (with their keys applied)
    static void BeforeRemoteDriverUpdate(CVehicle* vehicle);

    static bool HasHydraulics(CVehicle* vehicle);
};
