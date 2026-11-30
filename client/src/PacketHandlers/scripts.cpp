#include "network/packets/scripts.h"
#include "network/packet_types.h"
#include "stdafx.h"
#include <CNetworkCheckpoint.h>
#include <CEntryExitMarkerSync.h>
#include <COpCodeSync.h>
#include <CTaskSequenceSync.h>
#include <CRadarSync.h>
#include <COnscreenTimerSync.h>

PACKET_HANDLER(ePacketType::ON_MISSION_FLAG_SYNC, Packets::Scripts::OnMissionFlagSync* pOnMissionFlagSync)
{
	if (CLocalPlayer::m_bIsHost)
		return;

	if (CTheScripts::OnAMissionFlag)
	{
        bool bWasOnMission = (bool)CTheScripts::ScriptSpace[CTheScripts::OnAMissionFlag];
		CTheScripts::ScriptSpace[CTheScripts::OnAMissionFlag] = pOnMissionFlagSync->bOnMission;
        if (bWasOnMission && pOnMissionFlagSync->bOnMission == false)
		{
			// cleanup
			CNetworkCheckpoint::Remove();
			TheCamera.SetWideScreenOff();
			CPad::GetPad(0)->SetDrunkInputDelay(0);
			CPad::GetPad(0)->DisablePlayerControls = 0;
			CPad::GetPad(0)->bApplyBrakes = 0;
			CPad::GetPad(0)->bDisablePlayerEnterCar = 0;
			CPad::GetPad(0)->bDisablePlayerDuck = 0;
			CPad::GetPad(0)->bDisablePlayerFireWeapon = 0;
			CPad::GetPad(0)->bDisablePlayerFireWeaponWithL1 = 0;
			CPad::GetPad(0)->bDisablePlayerCycleWeapon = 0;
			CPad::GetPad(0)->bDisablePlayerJump = 0;
			CPad::GetPad(0)->bDisablePlayerDisplayVitalStats = 0;
			CDraw::FadeValue = 0;
		}
	}
}

PACKET_HANDLER(ePacketType::ENEX_SYNC, Packets::Scripts::EnExSync* pEnExSync)
{
	if (CLocalPlayer::m_bIsHost)
		return;

	CEntryExitMarkerSync::Receive(*pEnExSync);
}

PACKET_HANDLER(ePacketType::ADD_MESSAGE_GXT, Packets::Scripts::AddMessageGXT* pAddMessageGXT)
{
	if (CLocalPlayer::m_bIsHost)
		return;

	char gxt[8];
	strncpy_s(gxt, pAddMessageGXT->gxt, 8);
	gxt[7] = '\0';

	if (pAddMessageGXT->type == Packets::Scripts::AddMessageGXT::eGXTMsgType::sync_COMMAND_PRINT)
	{
		Command<Commands::PRINT>(gxt, pAddMessageGXT->time, pAddMessageGXT->flag);
	}
	else if (pAddMessageGXT->type == Packets::Scripts::AddMessageGXT::eGXTMsgType::sync_COMMAND_PRINT_BIG)
	{
		Command<Commands::PRINT_BIG>(gxt, pAddMessageGXT->time, pAddMessageGXT->flag);
	}
	else if (pAddMessageGXT->type == Packets::Scripts::AddMessageGXT::eGXTMsgType::sync_COMMAND_PRINT_NOW)
	{
		Command<Commands::PRINT_NOW>(gxt, pAddMessageGXT->time, pAddMessageGXT->flag);
	}
	else if (pAddMessageGXT->type == Packets::Scripts::AddMessageGXT::eGXTMsgType::sync_COMMAND_PRINT_HELP)
	{
		Command<Commands::PRINT_HELP>(gxt);
	}
	//CChat::AddMessage("%s %d %d %d", gxt, pAddMessageGXT->type, pAddMessageGXT->time, pAddMessageGXT->flag);
}

PACKET_HANDLER(ePacketType::REMOVE_MESSAGE_GXT, Packets::Scripts::RemoveMessageGXT* pRemoveMessageGXT)
{
	if (CLocalPlayer::m_bIsHost)
		return;

	char gxt[8];
	strncpy_s(gxt, pRemoveMessageGXT->gxt, 8);
	gxt[7] = '\0';

	Command<Commands::CLEAR_THIS_PRINT>(gxt);
	Command<Commands::CLEAR_THIS_BIG_PRINT>(gxt);
}

#if 0 // controlled with SCM
PACKET_HANDLER(ePacketType::START_CUTSCENE, Packets::Scripts::StartCutscene* pStartCutscene)
{
	if (CCutsceneMgr::ms_cutsceneLoadStatus == 2)
	{
		CCutsceneMgr::FinishCutscene();
		CCutsceneMgr::DeleteCutsceneData();
	}
	if (CCutsceneMgr::ms_cutsceneLoadStatus != 2)
	{
		CCutsceneMgr::LoadCutsceneData(pStartCutscene->name);
	}
	CGame::currArea = pStartCutscene->currArea;
	CCutsceneMgr::StartCutscene();
}

PACKET_HANDLER(ePacketType::SKIP_CUTSCENE, Packets::Scripts::SkipCutscene* pSkipCutscene)
{
	CHud::m_BigMessage[1][0] = 0;
	CCutsceneMgr::ms_wasCutsceneSkipped = 1;
	CCutsceneMgr::FinishCutscene();
}
#endif

PACKET_HANDLER(ePacketType::PLAY_MISSION_AUDIO, Packets::Scripts::PlayMissionAudio* pPlayMissionAudio)
{	
	if (CLocalPlayer::m_bIsHost)
		return;

	plugin::CallMethod<0x507290>(&AudioEngine, pPlayMissionAudio->slotid, pPlayMissionAudio->audioid); // CAudioEngine__PreloadMissionAudio
	COpCodeSync::ms_abLoadingMissionAudio[pPlayMissionAudio->slotid] = true;
}

PACKET_HANDLER(ePacketType::TELEPORT_PLAYER_SCRIPTED, Packets::Scripts::TeleportPlayerScripted* pTeleportPlayerScripted)
{
	auto pPlayerPed = FindPlayerPed(0);
	pPlayerPed->Teleport(pTeleportPlayerScripted->pos, false);
	pPlayerPed->m_fCurrentRotation = pTeleportPlayerScripted->heading.m_angle;
	pPlayerPed->m_fAimingRotation = pTeleportPlayerScripted->heading.m_angle;
	pPlayerPed->SetHeading(pTeleportPlayerScripted->heading.m_angle);
	pPlayerPed->UpdateRwMatrix();
}

PACKET_HANDLER(ePacketType::OPCODE_SYNC, Packets::Scripts::OpCodeSync* pOpCodeSync)
{
	/*if (CLocalPlayer::m_bIsHost)
		return;*/

	COpCodeSync::HandlePacket(pOpCodeSync->buffer, pOpCodeSync->size);
}


PACKET_HANDLER(ePacketType::PERFORM_TASK_SEQUENCE, Packets::Scripts::PerformTaskSequence* pPerformTaskSequence)
{
	CTaskSequenceSync::HandlePacket(pPerformTaskSequence->buffer, pPerformTaskSequence->size);
}

PACKET_HANDLER(ePacketType::RADAR_TRACE_UPDATE, Packets::Scripts::RadarTraceUpdate* pRadarTraceUpdate)
{
	CRadarSync::HandlePacket(*pRadarTraceUpdate);
}

PACKET_HANDLER(ePacketType::UPDATE_ALL_RADAR_TRACES, Packets::Scripts::UpdateAllRadarTraces* pUpdateAllRadarTraces)
{
	CRadarSync::HandlePacket(*pUpdateAllRadarTraces);
}

PACKET_HANDLER(ePacketType::ONSCREEN_TIMER_SYNC, Packets::Scripts::OnscreenTimerSync* pOnscreenTimerSync)
{
	COnscreenTimerSync::HandlePacket(*pOnscreenTimerSync);
}

PACKET_HANDLER(ePacketType::PLAYER_BUSTED, Packets::Scripts::PlayerBusted* pPlayerBusted)
{
	if (!CLocalPlayer::m_bIsHost)
		return;

	if (auto pNetworkPlayer = CNetworkPlayerManager::GetPlayer(pPlayerBusted->senderPlayerid))
	{
		pNetworkPlayer->m_bBusted = true;
	}
}

PACKET_HANDLER(ePacketType::WARP_PLAYER_INTO_CAR, Packets::Scripts::WarpPlayerIntoCar* pWarp)
{
    // the host's mission puts this player into a car seat
    CPlayerPed* me = FindPlayerPed(0);
    CNetworkVehicle* networkVehicle = CNetworkVehicleManager::GetVehicle(pWarp->vehicleid);
    if (!me || !networkVehicle || !networkVehicle->m_pVehicle)
    {
        logger::info("mission wanted us in a car that isn't here (yet)");
        return;
    }
    CVehicle* vehicle = networkVehicle->m_pVehicle;
    if (me->m_nPedFlags.bInVehicle && me->m_pVehicle == vehicle)
        return;  // already in it
    int pedRef = CPools::GetPedRef(me), carRef = CPools::GetVehicleRef(vehicle);
    if (me->m_nPedFlags.bInVehicle && me->m_pVehicle)
        Command<Commands::WARP_CHAR_FROM_CAR_TO_COORD>(pedRef, me->GetPosition().x, me->GetPosition().y, me->GetPosition().z);
    if (pWarp->seat < 0)
        Command<Commands::WARP_CHAR_INTO_CAR>(pedRef, carRef);
    else if (pWarp->seat < vehicle->m_nMaxPassengers && !vehicle->m_apPassengers[pWarp->seat])
        Command<Commands::WARP_CHAR_INTO_CAR_AS_PASSENGER>(pedRef, carRef, (int)pWarp->seat);
    else
    {
        // that seat is taken here: any free one
        for (int seat = 0; seat < vehicle->m_nMaxPassengers && seat < 8; seat++)
        {
            if (!vehicle->m_apPassengers[seat])
            {
                Command<Commands::WARP_CHAR_INTO_CAR_AS_PASSENGER>(pedRef, carRef, seat);
                break;
            }
        }
    }
}
