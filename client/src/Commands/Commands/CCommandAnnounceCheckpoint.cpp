#include "stdafx.h"
#include "CCommandAnnounceCheckpoint.h"
#include "CAnnounce.h"

void CCommandAnnounceCheckpoint::Process(CRunningScript* script)
{
	script->CollectParameters(3);

	if (!CLocalPlayer::m_bIsHost)
		return;

	CPed* ped = CPools::GetPed(ScriptParams[0]);
	if (!ped)
		return;

	bool isHost = ped == FindPlayerPed(0);
	std::string name;
	if (isHost)
		name = CLocalPlayer::m_Name;
	else if (CNetworkPlayer* player = CNetworkPlayerManager::GetPlayer(ped))
		name = player->GetName();
	else
		return;

	std::string text = name + ": checkpoint " + std::to_string(ScriptParams[1]) + "/" + std::to_string(ScriptParams[2]);
	// the host doesn't need to be told about their own checkpoints
	CAnnounce::Broadcast(text, true, !isHost);
}
