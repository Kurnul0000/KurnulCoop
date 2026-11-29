// Headless join test: does the real handshake through a server address or tunnel link,
// using the same relay code as the game. Exit code 0 = joined, otherwise the reason.
//
//   tunnel-test.exe <address or link> <name> [password] [code] [--hold <seconds>]
#include <winsock2.h>
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>

#include "enet/enet.h"
#include "network/packets/system.h"
#include "../../client/src/CTunnelClient.h"
#include "../../shared/semver.h"

void RegisterPacketWithFactory(Packet*) {}  // no factory needed here

static const char* ReasonName(int r)
{
    switch (r)
    {
        case 0: return "nothing";
        case 1: return "version mismatch";
        case 2: return "name taken";
        case 3: return "wrong password";
        case 4: return "banned";
        case 5: return "kicked";
        case 6: return "server full";
        default: return "unknown";
    }
}

int main(int argc, char** argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 3)
    {
        printf("usage: %s <address|link> <name> [password] [code] [--hold seconds]\n", argv[0]);
        return 2;
    }
    std::string address = argv[1], name = argv[2];
    std::string password = argc > 3 ? argv[3] : "";
    std::string code = argc > 4 ? argv[4] : "TEST-2345";
    int holdSeconds = 0;
    for (int i = 1; i + 1 < argc; i++)
        if (strcmp(argv[i], "--hold") == 0)
            holdSeconds = atoi(argv[i + 1]);

    std::string host = address;
    uint16_t port = Config::DEFAULT_PORT;
    if (CTunnelClient::LooksLikeTunnelLink(address))
    {
        std::string error;
        port = CTunnelClient::Start(address, error);
        if (!port)
        {
            printf("FAIL relay: %s\n", error.c_str());
            return 3;
        }
        host = "127.0.0.1";
        printf("relay on 127.0.0.1:%d -> %s\n", port, address.c_str());
    }
    else if (address.find(':') != std::string::npos)
    {
        port = (uint16_t)atoi(address.c_str() + address.find(':') + 1);
        host = address.substr(0, address.find(':'));
    }

    enet_initialize();
    ENetHost* client = enet_host_create(nullptr, 1, (int)ePacketChannel::COUNT, 0, 0);
    ENetAddress addr{};
    enet_address_set_host(&addr, host.c_str());
    addr.port = port;
    ENetPeer* peer = enet_host_connect(client, &addr, (int)ePacketChannel::COUNT, 0);

    ENetEvent ev;
    DWORD start = GetTickCount();
    bool connected = false;
    while (GetTickCount() - start < 20000 && !connected)
    {
        if (enet_host_service(client, &ev, 100) > 0 && ev.type == ENET_EVENT_TYPE_CONNECT)
            connected = true;
    }
    if (!connected)
    {
        printf("FAIL no ENet connection within 20s\n");
        return 4;
    }
    printf("ENet connected (%u ms)\n", (unsigned)(GetTickCount() - start));

    Packets::System::PlayerConnected pc{};
    pc.payload.playerid = -1;
    pc.payload.isAlreadyConnected = false;
    pc.payload.version = semver_parse(COOPANDREAS_VERSION, nullptr);
    strncpy(pc.payload.name, name.c_str(), Config::MAX_NICKNAME_LENGTH);
    pc.auth.present = true;
    strncpy(pc.auth.code, code.c_str(), Config::PLAYER_CODE_LENGTH);
    strncpy(pc.auth.password, password.c_str(), Config::MAX_ROOM_PASSWORD_LENGTH);

    uint8_t buffer[1024]{};
    serialize::WriteStream ws(buffer, sizeof(buffer));
    uint16_t type = (uint16_t)pc.GetType();
    ws.SerializeBits(type, 16);
    pc.SerializeWrite(ws);
    ws.Flush();
    enet_peer_send(peer, (uint8_t)ePacketChannel::SYSTEM,
        enet_packet_create(buffer, ws.GetBytesProcessed(), ENET_PACKET_FLAG_RELIABLE));

    int result = 5;
    start = GetTickCount();
    bool joined = false;
    while (GetTickCount() - start < (DWORD)(joined ? holdSeconds * 1000 : 15000))
    {
        if (enet_host_service(client, &ev, 100) <= 0)
            continue;
        if (ev.type == ENET_EVENT_TYPE_DISCONNECT)
        {
            printf("server closed the connection\n");
            break;
        }
        if (ev.type != ENET_EVENT_TYPE_RECEIVE)
            continue;

        serialize::ReadStream rs(ev.packet->data, (int)ev.packet->dataLength);
        uint32_t t = 0;
        rs.SerializeBits(t, 16);
        if (t == (uint32_t)ePacketType::PLAYER_HANDSHAKE && !joined)
        {
            Packets::System::PlayerHandshake hs;
            static_cast<Packet&>(hs).SerializeRead(rs);
            printf("OK joined as player %u (%u ms after hello)\n", (unsigned)hs.yourid.value(),
                (unsigned)(GetTickCount() - start));
            joined = true;
            result = 0;
            start = GetTickCount();
            if (holdSeconds == 0)
            {
                enet_packet_destroy(ev.packet);
                break;
            }
        }
        else if (t == (uint32_t)ePacketType::PLAYER_DISCONNECTED)
        {
            Packets::System::PlayerDisconnected pd;
            static_cast<Packet&>(pd).SerializeRead(rs);
            if (pd.payload.playerid == -1)
            {
                printf("REJECTED: %s\n", ReasonName(pd.payload.reason));
                result = 10 + pd.payload.reason;
                enet_packet_destroy(ev.packet);
                break;
            }
        }
        enet_packet_destroy(ev.packet);
    }
    if (result == 5)
        printf("FAIL no answer to the hello\n");

    enet_peer_disconnect(peer, 0);
    enet_host_service(client, &ev, 500);
    enet_host_destroy(client);
    CTunnelClient::Stop();
    return result;
}
