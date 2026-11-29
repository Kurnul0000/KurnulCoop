#pragma once
#include <cstdint>
#include <string>

// Publishes the server through a free Cloudflare quick tunnel (https://xxxx.trycloudflare.com).
//
// Cloudflare only forwards HTTP/WebSocket, but the game speaks UDP (ENet). So:
//   player's game --UDP--> launcher-side relay --WebSocket/TLS--> Cloudflare --> cloudflared
//   --> this bridge (127.0.0.1:<bridge port>) --UDP--> the normal ENet server on <game port>
// Each WebSocket binary message is one UDP datagram. Every tunnelled player gets its own UDP
// socket here, so ENet sees them as separate peers on 127.0.0.1.
class CTunnel
{
public:
    // Starts the WebSocket bridge and, unless `bridgeOnly`, launches cloudflared in front of it.
    static bool Start(uint16_t gamePort, uint16_t bridgePort, const std::string& cloudflaredPath, bool bridgeOnly);
    static void Stop();

    static std::string GetPublicLink();
    static bool IsActive() { return ms_bActive; }

    // called from the main loop, prints the link box once cloudflared reported it
    static void Update();

private:
    inline static bool ms_bActive = false;
};
