#include "stdafx.h"
#include "CCommandWarpNetworkPlayerIntoCar.h"

void CCommandWarpNetworkPlayerIntoCar::Process(CRunningScript* script)
{
	script->CollectParameters(3);

	if (!CLocalPlayer::m_bIsHost)
		return;

	CPed* ped = CPools::GetPed(ScriptParams[0]);
	CVehicle* vehicle = CPools::GetVehicle(ScriptParams[1]);
	if (!ped || !vehicle)
		return;
	CNetworkPlayer* player = CNetworkPlayerManager::GetPlayer(ped);
	CNetworkVehicle* networkVehicle = CNetworkVehicleManager::GetVehicle(vehicle);
	if (!player || !networkVehicle)
		return;

	Packets::Scripts::WarpPlayerIntoCar packet{};
	packet.playerid = player->m_playerId;
	packet.vehicleid = networkVehicle->m_vehicleId;
	packet.seat = (int8_t)std::clamp(ScriptParams[2], -1, 7);
	GetPacketFactory().Send(packet);
}
