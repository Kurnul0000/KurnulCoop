#pragma once
#include <cstdint>
#include <string>

// Lets the game reach a server that is published through a Cloudflare quick tunnel.
//
// Cloudflare tunnels carry HTTP/WebSocket traffic, not raw UDP. The host's server runs the other
// half of this bridge (see server/src/CTunnel.cpp). Here we open a UDP socket on 127.0.0.1, point
// ENet at it, and forward every datagram as one binary WebSocket message (and back).
//
// No game code in here on purpose, so tools/tunnel-test can reuse it.
class CTunnelClient
{
public:
    // "https://foo.trycloudflare.com", "wss://...", "foo.trycloudflare.com", "http://127.0.0.1:6768" ...
    static bool LooksLikeTunnelLink(const std::string& address);

    // Starts the local relay and returns its UDP port on 127.0.0.1 (0 on failure, see `error`).
    // The WebSocket itself is opened lazily when the game sends its first packet and reopened
    // if it drops.
    static uint16_t Start(const std::string& link, std::string& error);
    static void Stop();

    static bool IsRunning();

    // Opens the WebSocket right now (normally done lazily). Handy to check a link up front.
    static bool TestConnection(const std::string& link, std::string& error);
};
