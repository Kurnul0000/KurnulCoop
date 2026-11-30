#include "stdafx.h"
#include "CCommandAnnounceWinner.h"
#include "CAnnounce.h"

void CCommandAnnounceWinner::Process(CRunningScript* script)
{
	script->CollectParameters(1);

	if (!CLocalPlayer::m_bIsHost)
		return;

	CPed* ped = CPools::GetPed(ScriptParams[0]);
	if (!ped)
		return;

	std::string name;
	if (ped == FindPlayerPed(0))
		name = CLocalPlayer::m_Name;
	else if (CNetworkPlayer* player = CNetworkPlayerManager::GetPlayer(ped))
		name = player->GetName();
	else
		return;

	CAnnounce::Broadcast(name + " won the race!");
}
