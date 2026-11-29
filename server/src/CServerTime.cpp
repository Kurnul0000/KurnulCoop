#include "stdafx.h"
#include <chrono>

// milliseconds since an arbitrary point, like TickCountMs() but portable
static uint32_t TickCountMs()
{
    using namespace std::chrono;
    return (uint32_t)duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

server_time_t g_serverTime = 0;

uint32_t CServerTime::m_serverStartedAt = 0;

void CServerTime::Init()
{
    m_serverStartedAt = TickCountMs();
}

void CServerTime::Update()
{
    g_serverTime = TickCountMs() - m_serverStartedAt;
}

PACKET_HANDLER(ePacketType::SERVER_TIME_REQUEST, Packets::System::ServerTimeRequest* pServerTimeRequest,
    CNetworkPlayer* pNetworkPlayer)
{
    pServerTimeRequest->serverTimeRespond = g_serverTime;
    GetPacketFactory().Send(*pServerTimeRequest, pNetworkPlayer);
}