#include "stdafx.h"
#include "CRadioSync.h"
#include <CAudioEngine.h>

static constexpr DWORD RESEND_MS = 10000;  // for anyone who got in (or joined) later

void CRadioSync::HandlePacket(Packets::Vehicles::VehicleRadio* packet)
{
    if (CNetworkVehicle* vehicle = CNetworkVehicleManager::GetVehicle(packet->vehicleid))
        vehicle->m_nRadioStation = packet->station;
}

void CRadioSync::Process()
{
    static CVehicle* lastVehicle = nullptr;
    static int lastStation = -100;
    static DWORD lastSend = 0;

    if (!CNetwork::m_bAuthenticated)
        return;

    CPlayerPed* ped = FindPlayerPed(0);
    CVehicle* vehicle = ped && ped->m_nPedFlags.bInVehicle ? ped->m_pVehicle : nullptr;
    if (!vehicle)
    {
        lastVehicle = nullptr;
        return;
    }

    CNetworkVehicle* networkVehicle = CNetworkVehicleManager::GetVehicle(vehicle);
    if (!networkVehicle)
        return;

    int station = (int)AudioEngine.GetCurrentRadioStationID();

    if (vehicle->m_pDriver == ped)
    {
        // we pick the station: tell the others when it changes
        DWORD now = GetTickCount();
        if (vehicle == lastVehicle && station == lastStation && now - lastSend < RESEND_MS)
            return;

        Packets::Vehicles::VehicleRadio packet{};
        packet.vehicleid = networkVehicle->m_vehicleId;
        packet.station = (int8_t)std::clamp(station, -1, 32);
        GetPacketFactory().Send(packet);

        lastVehicle = vehicle;
        lastStation = station;
        lastSend = now;
        networkVehicle->m_nRadioStation = station;
        return;
    }

    lastVehicle = nullptr;

    // a passenger with a player driving: follow the driver's station
    if (!vehicle->m_pDriver || !CNetworkPlayerManager::GetPlayer(vehicle->m_pDriver))
        return;
    if (networkVehicle->m_nRadioStation == -100 || station == networkVehicle->m_nRadioStation)
        return;

    static DWORD lastRetune = 0;
    if (GetTickCount() - lastRetune < 500)
        return;  // retuning takes a moment, don't hammer it
    lastRetune = GetTickCount();
    AudioEngine.RetuneRadio((char)networkVehicle->m_nRadioStation);
}
