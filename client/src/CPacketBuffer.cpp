#include "CServerTime.h"
#include "network/packet.h"
#include "network/packet_types.h"
#include "network/packets/system.h"
#include "stdafx.h"
#include "CPacketBuffer.h"

void CPacketBuffer::Receive(Packet* pPacket)
{
    if (pPacket->GetChannel() == ePacketChannel::SYSTEM)
    {
        GetPacketHandler().ProcessPacket(pPacket);
        delete pPacket;
        return;
    }

    if (m_packets.empty() || pPacket->serverTime >= m_packets.back()->serverTime)
    {
        m_packets.push_back(pPacket);
        return;
    }

    auto it = std::upper_bound(m_packets.begin(), m_packets.end(), pPacket->serverTime,
        [](server_time_t time, const Packet* snapshot) { return time < snapshot->serverTime; });

    m_packets.insert(it, pPacket);
}

void CPacketBuffer::Process()
{
    // Joining from the main menu means packets arrive while the game is still loading. Starting a
    // game tears the entity pools down and builds them again, so a vehicle spawned from a packet in
    // between lands in a pool that's half gone (crashed in CAutomobile's constructor with this=0xCA0).
    // Keep everything buffered until the game is really running.
    constexpr int GS_PLAYING_GAME = 9;
    if (*reinterpret_cast<int*>(0xC8D4C0) != GS_PLAYING_GAME || !FindPlayerPed(0) || !CPools::ms_pVehiclePool)
        return;

    uint32_t renderTime = GetRenderTime(g_serverTime);

    for (auto it = m_packets.begin(); it != m_packets.end();)
    {
        Packet* pPacket = *it;
        if (pPacket->serverTime > renderTime)
        {
            break;
        }

        it = m_packets.erase(it);

        GetPacketHandler().ProcessPacket(pPacket);

        SPacketRecord packetRecord{};
        packetRecord.m_nSize = pPacket->GetBytesRead();
        packetRecord.m_bInbound = true;
        packetRecord.m_bOutbound = false;
        packetRecord.m_packetType = pPacket->GetType();
        packetRecord.m_serverTime = pPacket->serverTime;
        packetRecord.m_sContent = pPacket->ToString();
        GetPacketFactory().AddPacketRecord(packetRecord, renderTime);

        delete pPacket;
    }
}