#include "stdafx.h"
#include "CWantedSync.h"
#include <CWanted.h>

static CWanted* GetLocalWanted()
{
    CPlayerPed* player = FindPlayerPed(0);
    if (!player || !player->m_pPlayerData)
        return nullptr;
    return player->m_pPlayerData->m_pWanted;
}

void CWantedSync::Process()
{
    CWanted* wanted = GetLocalWanted();
    if (!wanted)
        return;

    int level = (int)wanted->m_nWantedLevel;
    if (level == ms_nLastKnown)
        return;

    ms_nLastKnown = level;
    Packets::World::WantedLevel packet{};
    packet.level = (uint8_t)std::clamp(level, 0, 6);
    GetPacketFactory().Send(packet);
}

void CWantedSync::HandlePacket(uint8_t level)
{
    CWanted* wanted = GetLocalWanted();
    if (!wanted)
        return;

    // remember it first so Process() doesn't send it straight back
    ms_nLastKnown = level;
    if (level == 0)
    {
        wanted->ClearQdCrimes();
        wanted->SetWantedLevel(0);
    }
    else
    {
        wanted->SetWantedLevel(level);
    }
    ms_nLastKnown = (int)wanted->m_nWantedLevel;  // a mission may cap it, don't echo the capped value
}
