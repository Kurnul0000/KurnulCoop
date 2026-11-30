#include "network/packets/players.h"
#include "network/packet_types.h"
#include "stdafx.h"
#include "network/packet_handler.h"

PACKET_HANDLER(
    ePacketType::PLAYER_ONFOOT_UPDATE, Packets::Players::OnFootUpdate* pOnFootUpdate, CNetworkPlayer* pNetworkPlayer)
{
    // driver/passenger updates keep coming while the exit animation plays, so VEHICLE_EXIT isn't enough
    pNetworkPlayer->RemoveFromVehicle();

    pOnFootUpdate->senderPlayerid = pNetworkPlayer->m_playerId;
    GetPacketFactory().SendToAll(*pOnFootUpdate, pNetworkPlayer);
}

PACKET_HANDLER(ePacketType::PLAYER_KEY_SYNC, Packets::Players::KeyPressed* pKeyPressed, CNetworkPlayer* pNetworkPlayer)
{
    pKeyPressed->senderPlayerid = pNetworkPlayer->m_playerId;
    GetPacketFactory().SendToAll(*pKeyPressed, pNetworkPlayer);
}

PACKET_HANDLER(ePacketType::PLAYER_CAMERA_SYNC, Packets::Players::PlayerCameraSync* pPlayerCameraSync, CNetworkPlayer* pNetworkPlayer)
{
    pPlayerCameraSync->senderPlayerid = pNetworkPlayer->m_playerId;
    GetPacketFactory().SendToAll(*pPlayerCameraSync, pNetworkPlayer);
}

PACKET_HANDLER(ePacketType::SET_PLAYER_TASK, Packets::Players::SetPlayerTask* pSetPlayerTask, CNetworkPlayer* pNetworkPlayer)
{
    pSetPlayerTask->senderPlayerid = pNetworkPlayer->m_playerId;
    GetPacketFactory().SendToAll(*pSetPlayerTask, pNetworkPlayer);
}

PACKET_HANDLER(ePacketType::ENEX_TRANSITION, Packets::Players::EnExTransition* pEnExTransition,
    CNetworkPlayer* pNetworkPlayer)
{
    pEnExTransition->senderPlayerid = pNetworkPlayer->m_playerId;
    GetPacketFactory().SendToAll(*pEnExTransition, pNetworkPlayer);
}

PACKET_HANDLER(ePacketType::PLAYER_PLACE_WAYPOINT, Packets::Players::PlayerPlaceWaypoint* pPlayerPlaceWaypoint, CNetworkPlayer* pNetworkPlayer)
{
    pNetworkPlayer->m_waypointState = *pPlayerPlaceWaypoint;

    pPlayerPlaceWaypoint->senderPlayerid = pNetworkPlayer->m_playerId;
    GetPacketFactory().SendToAll(*pPlayerPlaceWaypoint, pNetworkPlayer);
}

PACKET_HANDLER(ePacketType::RESPAWN_PLAYER, Packets::Players::RespawnPlayer* pRespawnPlayer, CNetworkPlayer* pNetworkPlayer)
{
    pRespawnPlayer->senderPlayerid = pNetworkPlayer->m_playerId;
    GetPacketFactory().SendToAll(*pRespawnPlayer, pNetworkPlayer);
}

PACKET_HANDLER(ePacketType::PLAYER_BULLET_SHOT, Packets::Players::PlayerBulletShot* pPlayerBulletShot, CNetworkPlayer* pNetworkPlayer)
{
    pPlayerBulletShot->senderPlayerid = pNetworkPlayer->m_playerId;
    GetPacketFactory().SendToAll(*pPlayerBulletShot, pNetworkPlayer);
}

PACKET_HANDLER(ePacketType::ADD_PROJECTILE, Packets::Players::AddProjectile* pAddProjectile, CNetworkPlayer* pNetworkPlayer)
{
    GetPacketFactory().SendToAll(*pAddProjectile, pNetworkPlayer);
}

PACKET_HANDLER(ePacketType::PLAYER_STATS, Packets::Players::PlayerStats* pPlayerStats, CNetworkPlayer* pNetworkPlayer)
{
    for (size_t i = 0; i < ARRAY_SIZE(pNetworkPlayer->m_afStats); i++)
    {
        pNetworkPlayer->m_afStats[i] = pPlayerStats->stats[i];
    }

    pNetworkPlayer->m_ucSyncFlags.bStatsModified = true;
    pPlayerStats->senderPlayerid = pNetworkPlayer->m_playerId;
    GetPacketFactory().SendToAll(*pPlayerStats, pNetworkPlayer);
}

PACKET_HANDLER(ePacketType::REBUILD_PLAYER, Packets::Players::RebuildPlayer* pRebuildPlayer, CNetworkPlayer* pNetworkPlayer)
{
    pNetworkPlayer->m_pPedClothesDesc = pRebuildPlayer->clothesDesc;
    pNetworkPlayer->m_ucSyncFlags.bClothesModified = true;
    pRebuildPlayer->senderPlayerid = pNetworkPlayer->m_playerId;
    GetPacketFactory().SendToAll(*pRebuildPlayer, pNetworkPlayer);
}


PACKET_HANDLER(ePacketType::PLAYER_SKIN, Packets::Players::PlayerSkin* pPlayerSkin, CNetworkPlayer* pNetworkPlayer)
{
    pNetworkPlayer->m_sSkin = pPlayerSkin->skin;
    pPlayerSkin->senderPlayerid = pNetworkPlayer->m_playerId;
    GetPacketFactory().SendToAll(*pPlayerSkin, pNetworkPlayer);
}

#include "CPlayerSaves.h"

PACKET_HANDLER(ePacketType::PLAYER_PROGRESS, Packets::Players::PlayerProgress* pProgress, CNetworkPlayer* pNetworkPlayer)
{
    // the host's progress lives in their own game save
    if (!pNetworkPlayer->m_bIsHost && !pNetworkPlayer->m_sCode.empty())
        CPlayerSaves::Save(pNetworkPlayer->m_sCode, *pProgress);
}

PACKET_HANDLER(ePacketType::PLAYER_ANIM, Packets::Players::PlayerAnim* pPlayerAnim, CNetworkPlayer* pNetworkPlayer)
{
    pPlayerAnim->senderPlayerid = pNetworkPlayer->m_playerId;
    GetPacketFactory().SendToAll(*pPlayerAnim, pNetworkPlayer);
}

PACKET_HANDLER(ePacketType::STAND_IN, Packets::Players::StandIn* pStandIn, CNetworkPlayer* pNetworkPlayer)
{
    pStandIn->senderPlayerid = pNetworkPlayer->m_playerId;
    GetPacketFactory().SendToAll(*pStandIn, pNetworkPlayer);
}
