#include "stdafx.h"

CVector2D GetPlayerMarkerPosition()
{
	CVector2D vec = FindPlayerCoors(-1) - CRadar::vec2DRadarOrigin;
	CVector2D playerDirection = 
	{ 
		vec.x / CRadar::m_radarRange, 
		vec.y / CRadar::m_radarRange 
	};

	CVector2D rotatedPos = {
		CRadar::cachedSin * playerDirection.y + CRadar::cachedCos * playerDirection.x,
		CRadar::cachedCos * playerDirection.y - CRadar::cachedSin * playerDirection.x
	};
	CRadar::LimitRadarPoint(rotatedPos);

	CVector2D ret{};
	
	CRadar::TransformRadarPointToScreenSpace(ret, rotatedPos);

	return ret;
};

float CalculateMarkerAngle(CNetworkPlayer* player)
{
	float baseAngle = player->m_pPed->m_nPhysicalFlags.bOnSolidSurface ? player->m_pPed->GetHeading() : player->m_onFootSnapshotInterpolated.currentRotation.m_angle;

	if (player->m_pPed->m_pVehicle && player->m_pPed->m_nPedFlags.bInVehicle)
	{
		baseAngle = player->m_pPed->m_pVehicle->GetHeading();
	}

	if (!FrontEndMenuManager.m_bDrawRadarOrMap)
	{
		return baseAngle - CRadar::m_fRadarOrientation - (float)M_PI;
	}
	else
	{
		return baseAngle - CRadar::m_fRadarOrientation + (float)M_PI;
	}
}

void CNetworkPlayerMapPin::Process()
{
	for (auto player : CNetworkPlayerManager::m_pPlayers)
	{
		CWorld::PlayerInFocus = player->GetInternalId();

		if (CWorld::PlayerInFocus == -1)
			continue;

		CVector2D pos = GetPlayerMarkerPosition();
		float angle = CalculateMarkerAngle(player);

		// same size as the game's own player arrow (CRadar::DrawBlips, 0x5886C0): square, 8 px at 640 wide.
		// It used to be 5*W/640 by 5*H/360, which came out stretched and smaller than ours.
		unsigned int size = (unsigned int)(RsGlobal.maximumWidth * (1.0f / 640.0f) * 8.0f);
		CRadar::DrawRotatingRadarSprite(
			&CRadar::RadarBlipSprites[RADAR_SPRITE_CENTRE],
			pos.x,
			pos.y,
			angle,
			size,
			size,
			player->m_pPed->IsHidden() ? CRGBA{ 50, 50, 50, 255 } : CRGBA{ 255, 255, 255, 255 }
		);
	}

	CWorld::PlayerInFocus = 0;
}