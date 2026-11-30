#include "network/packet_types.h"
#include "stdafx.h"
#include "network/packet_handler.h"
#include "network/packets/world.h"

PACKET_HANDLER(
    ePacketType::GAME_WEATHER_TIME, Packets::World::GameWeatherTime* pGameWeatherTime, CNetworkPlayer* pNetworkPlayer)
{
	if (!pNetworkPlayer->m_bIsHost)
	{
		return;
	}

	GetPacketFactory().SendToAll(*pGameWeatherTime, pNetworkPlayer);
}

PACKET_HANDLER(ePacketType::ADD_EXPLOSION, Packets::World::AddExplosion* pAddExplosion, CNetworkPlayer* pNetworkPlayer)
{
	GetPacketFactory().SendToAll(*pAddExplosion, pNetworkPlayer);
}

PACKET_HANDLER(ePacketType::TAG_UPDATE, Packets::World::TagUpdate* pTagUpdate, CNetworkPlayer* pNetworkPlayer)
{
	GetPacketFactory().SendToAll(*pTagUpdate, pNetworkPlayer);
}

PACKET_HANDLER(ePacketType::UPDATE_ALL_TAGS, Packets::World::UpdateAllTags* pUpdateAllTags, CNetworkPlayer* pNetworkPlayer)
{
	if (pNetworkPlayer->m_bIsHost)
	{
		GetPacketFactory().SendToAll(*pUpdateAllTags, pNetworkPlayer);
	}
}

PACKET_HANDLER(ePacketType::UPDATE_MOON_SIZE, Packets::World::UpdateMoonSize* pUpdateMoonSize, CNetworkPlayer* pNetworkPlayer)
{
	GetPacketFactory().SendToAll(*pUpdateMoonSize, pNetworkPlayer);
}
uint8_t g_nCrewWantedLevel = 0;

PACKET_HANDLER(ePacketType::WANTED_LEVEL, Packets::World::WantedLevel* pWantedLevel, CNetworkPlayer* pNetworkPlayer)
{
    g_nCrewWantedLevel = pWantedLevel->level;
    GetPacketFactory().SendToAll(*pWantedLevel, pNetworkPlayer);
}

PACKET_HANDLER(ePacketType::PICKUP_COLLECTED, Packets::World::PickupCollected* pPickup, CNetworkPlayer* pNetworkPlayer)
{
    GetPacketFactory().SendToAll(*pPickup, pNetworkPlayer);
}

PACKET_HANDLER(ePacketType::STUNT_JUMP_DONE, Packets::World::StuntJumpDone* pJump, CNetworkPlayer* pNetworkPlayer)
{
    pJump->senderPlayerid = pNetworkPlayer->m_playerId;
    GetPacketFactory().SendToAll(*pJump, pNetworkPlayer);
}

PACKET_HANDLER(ePacketType::CHEAT_USED, Packets::World::CheatUsed* pCheat, CNetworkPlayer* pNetworkPlayer)
{
    pCheat->senderPlayerid = pNetworkPlayer->m_playerId;
    GetPacketFactory().SendToAll(*pCheat, pNetworkPlayer);
}

PACKET_HANDLER(ePacketType::FIRE_UPDATE, Packets::World::FireUpdate* pFire, CNetworkPlayer* pNetworkPlayer)
{
    pFire->senderPlayerid = pNetworkPlayer->m_playerId;
    GetPacketFactory().SendToAll(*pFire, pNetworkPlayer);
}

PACKET_HANDLER(ePacketType::SCENE_STATE, Packets::World::SceneState* pScene, CNetworkPlayer* pNetworkPlayer)
{
    if (pNetworkPlayer->m_bIsHost)  // only the host's story scenes count
        GetPacketFactory().SendToAll(*pScene, pNetworkPlayer);
}

PACKET_HANDLER(ePacketType::ANNOUNCEMENT, Packets::World::Announcement* pAnnouncement, CNetworkPlayer* pNetworkPlayer)
{
    if (pNetworkPlayer->m_bIsHost)  // only the host's story script announces
        GetPacketFactory().SendToAll(*pAnnouncement, pNetworkPlayer);
}

PACKET_HANDLER(ePacketType::ZONE_GANG_DENSITIES, Packets::World::ZoneGangDensities* pZones, CNetworkPlayer* pNetworkPlayer)
{
    if (pNetworkPlayer->m_bIsHost)  // gang wars run on the host's game only
        GetPacketFactory().SendToAll(*pZones, pNetworkPlayer);
}
