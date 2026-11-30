#include "stdafx.h"
#include "CHydraulicsSync.h"

// CAutomobile::HydraulicControl (0x6A07A0) keeps its state in a 16-bit counter at +0x86C:
// a horn press sets it to 500 (raised, it then counts up to 504) or to 60 (lowering,
// it then counts down to 0). So 500 and above means "raised".
static constexpr int HYDRAULICS_STATE_OFFSET = 0x86C;
static constexpr uint16_t STATE_RAISED = 500;
static constexpr uint16_t STATE_LOWERING = 60;
static constexpr DWORD RESEND_MS = 3000;  // repeat while raised, for anyone who missed it

static uint16_t& State(CVehicle* vehicle)
{
    return *reinterpret_cast<uint16_t*>(reinterpret_cast<uint8_t*>(vehicle) + HYDRAULICS_STATE_OFFSET);
}

bool CHydraulicsSync::HasHydraulics(CVehicle* vehicle)
{
    // plain CAutomobile (not bikes, boats, monster trucks...) with bHydraulicInst in its handling flags,
    // which the hydraulics upgrade (and the SET_CAR_HYDRAULICS script command) turns on
    return vehicle && *reinterpret_cast<DWORD*>(vehicle) == 0x871120 &&
           (vehicle->m_nHandlingFlagsIntValue & 0x20000) != 0;
}

void CHydraulicsSync::Process()
{
    static CVehicle* lastVehicle = nullptr;
    static bool lastRaised = false;
    static DWORD lastSend = 0;

    if (!CNetwork::m_bAuthenticated)
        return;

    CPlayerPed* ped = FindPlayerPed(0);
    CVehicle* vehicle = ped ? FindPlayerVehicle(0, false) : nullptr;
    if (!vehicle || vehicle->m_pDriver != ped || !HasHydraulics(vehicle))
    {
        lastVehicle = nullptr;
        return;
    }

    CNetworkVehicle* networkVehicle = CNetworkVehicleManager::GetVehicle(vehicle);
    if (!networkVehicle)
        return;

    bool raised = State(vehicle) >= STATE_RAISED;
    DWORD now = GetTickCount();
    if (vehicle == lastVehicle && raised == lastRaised && (!raised || now - lastSend < RESEND_MS))
        return;

    Packets::Vehicles::VehicleHydraulics packet{};
    packet.vehicleid = networkVehicle->m_vehicleId;
    packet.raised = raised;
    GetPacketFactory().Send(packet);

    lastVehicle = vehicle;
    lastRaised = raised;
    lastSend = now;
}

void CHydraulicsSync::HandlePacket(Packets::Vehicles::VehicleHydraulics* packet)
{
    if (CNetworkVehicle* networkVehicle = CNetworkVehicleManager::GetVehicle(packet->vehicleid))
        networkVehicle->m_nHydraulicsRaised = packet->raised ? 1 : 0;
}

void CHydraulicsSync::BeforeRemoteDriverUpdate(CVehicle* vehicle)
{
    if (!HasHydraulics(vehicle))
        return;

    CNetworkVehicle* networkVehicle = CNetworkVehicleManager::GetVehicle(vehicle);
    if (!networkVehicle || networkVehicle->m_nHydraulicsRaised < 0)
        return;  // nothing heard yet: leave it to the synced keys

    // the remote horn would toggle it again here, the driver's own game already did that
    CPad* pad = CPad::GetPad(0);
    pad->NewState.ShockButtonL = 0;
    pad->OldState.ShockButtonL = 0;

    uint16_t& state = State(vehicle);
    if (networkVehicle->m_nHydraulicsRaised && state < STATE_RAISED)
        state = STATE_RAISED;
    else if (!networkVehicle->m_nHydraulicsRaised && state >= STATE_RAISED)
        state = STATE_LOWERING;
}
