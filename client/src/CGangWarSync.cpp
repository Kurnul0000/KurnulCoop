#include "stdafx.h"
#include "CGangWarSync.h"
#include "CAnnounce.h"
#include <CGangWars.h>
#include <CZoneInfo.h>

namespace
{
constexpr int MAX_ZONE_INFOS = 650;  // CTheZones::ZoneInfoArray
using Zones = Packets::World::ZoneGangDensities;

CZoneInfo* ZoneInfos()
{
    return reinterpret_cast<CZoneInfo*>(0xBA3798);
}

// what the others were last told (host)
uint8_t g_sent[MAX_ZONE_INFOS][14]{};
bool g_sentOnce = false;
size_t g_lastPlayerCount = 0;

void Snapshot(int zone, uint8_t out[14])
{
    const CZoneInfo& info = ZoneInfos()[zone];
    memcpy(out, info.m_nGangDensity, 10);
    out[10] = info.m_ZoneColor.r, out[11] = info.m_ZoneColor.g, out[12] = info.m_ZoneColor.b, out[13] = info.m_ZoneColor.a;
}

void SendZones(bool everything)
{
    for (int first = 0; first < MAX_ZONE_INFOS; first += Zones::MAX_ZONES)
    {
        int count = std::min(Zones::MAX_ZONES, MAX_ZONE_INFOS - first);
        bool changed = everything;
        uint8_t now[Zones::MAX_ZONES][14];
        for (int i = 0; i < count; i++)
        {
            Snapshot(first + i, now[i]);
            changed = changed || memcmp(now[i], g_sent[first + i], 14) != 0;
        }
        if (!changed)
            continue;

        Zones packet{};
        packet.first = (uint16_t)first;
        packet.count = (uint8_t)count;
        for (int i = 0; i < count; i++)
        {
            memcpy(packet.density[i], now[i], 10);
            memcpy(packet.colour[i], now[i] + 10, 4);
            memcpy(g_sent[first + i], now[i], 14);
        }
        GetPacketFactory().Send(packet);
    }
}

// the others get a line on screen as the host's war goes on
void AnnounceWar()
{
    static int s_state = NOT_IN_WAR, s_attack = NO_ATTACK;
    int state = CGangWars::State, attack = CGangWars::State2;

    if (attack != s_attack && attack == WAR_NOTIFIED)
        CAnnounce::Broadcast("Our territory is under attack!", false, false);

    if (state != s_state)
    {
        switch (state)
        {
            case PREFIRST_WAVE: CAnnounce::Broadcast("Gang war!", false, false); break;
            case FIRST_WAVE: CAnnounce::Broadcast("Gang war: wave 1 of 3", true, false); break;
            case SECOND_WAVE: CAnnounce::Broadcast("Gang war: wave 2 of 3", true, false); break;
            case THIRD_WAVE: CAnnounce::Broadcast("Gang war: wave 3 of 3", true, false); break;
            case NOT_IN_WAR:
                if (s_state == THIRD_WAVE || s_state == PRETHIRD_WAVE)
                    CAnnounce::Broadcast("Territory taken!", false, false);
                else
                    CAnnounce::Broadcast("The gang war is over", true, false);
                break;
        }
    }
    s_state = state, s_attack = attack;
}

void __cdecl GangWarsUpdate_Hook()
{
    // the others don't run gang wars of their own
    if (CNetwork::m_bAuthenticated && !CLocalPlayer::m_bIsHost)
        return;
    CGangWars::Update();
}
}  // namespace

void CGangWarSync::InstallHooks()
{
    patch::RedirectCall(0x53C122, GangWarsUpdate_Hook);
}

void CGangWarSync::Process()
{
    if (!CNetwork::m_bAuthenticated || !CLocalPlayer::m_bIsHost)
    {
        g_sentOnce = false;
        g_lastPlayerCount = 0;
        return;
    }
    if (CNetworkPlayerManager::m_pPlayers.empty())
        return;

    static DWORD s_last = 0;
    bool newPlayer = CNetworkPlayerManager::m_pPlayers.size() > g_lastPlayerCount;
    g_lastPlayerCount = CNetworkPlayerManager::m_pPlayers.size();
    if (newPlayer || !g_sentOnce || GetTickCount() - s_last > 1000)
    {
        SendZones(newPlayer || !g_sentOnce);
        g_sentOnce = true;
        s_last = GetTickCount();
    }
    AnnounceWar();
}

void CGangWarSync::HandlePacket(Packets::World::ZoneGangDensities* packet)
{
    if (CLocalPlayer::m_bIsHost)
        return;
    for (int i = 0; i < packet->count && packet->first + i < MAX_ZONE_INFOS; i++)
    {
        CZoneInfo& info = ZoneInfos()[packet->first + i];
        memcpy(info.m_nGangDensity, packet->density[i], 10);
        info.m_ZoneColor = CRGBA(packet->colour[i][0], packet->colour[i][1], packet->colour[i][2], packet->colour[i][3]);
    }
}

PACKET_HANDLER(ePacketType::ZONE_GANG_DENSITIES, Packets::World::ZoneGangDensities* pZones)
{
    CGangWarSync::HandlePacket(pZones);
}
