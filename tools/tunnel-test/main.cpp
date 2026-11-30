// Headless join test: does the real handshake through a server address or tunnel link,
// using the same relay code as the game. Exit code 0 = joined, otherwise the reason.
//
//   tunnel-test.exe <address or link> <name> [password] [code] [--hold <seconds>]
#include <winsock2.h>
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "enet/enet.h"

// the packet headers expect these from the game/server precompiled headers
#define ARRAY_SIZE(a) (sizeof(a) / sizeof(a[0]))
class CEntity;
#include "network/packets/system.h"
#include "network/packets/players.h"
#include "network/packets/world.h"
#include "network/packets/scripts.h"
#include "network/packets/vehicles.h"
#include "network/packets/blips.h"
#include "../../client/src/CTunnelClient.h"
#include "../../shared/semver.h"

void RegisterPacketWithFactory(Packet*) {}  // no factory needed here

// non-SYSTEM packets carry a server-time field after the type
static void SendEvent(ENetPeer* peer, Packet& p)
{
    uint8_t buffer[512]{};
    serialize::WriteStream ws(buffer, sizeof(buffer));
    uint16_t type = (uint16_t)p.GetType();
    uint32_t serverTime = 0;
    ws.SerializeBits(type, 16);
    ws.SerializeBits(serverTime, 32);
    p.SerializeWrite(ws);
    ws.Flush();
    enet_peer_send(peer, (uint8_t)p.GetChannel(), enet_packet_create(buffer, ws.GetBytesProcessed(), ENET_PACKET_FLAG_RELIABLE));
}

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
    std::string skin;
    int wantedToSend = -1, wantedAfterMs = 0;
    // scripted actions for sync tests (needs this client to be the host, i.e. joined first)
    struct Timed
    {
        int atMs = -1;
        float x = 0, y = 0, z = 0;
        int model = 0;
        bool done = false;
    } pickup, stunt, cheat, fire;
    std::vector<Timed> tps, scenes;
    bool sendOnFoot = false;
    float footPos[3] = {};
    DWORD lastFoot = 0;
    uint32_t otherPlayer = 0;
    bool sendProgress = false, progressSent = false;
    bool followCheckpoints = false;  // walk onto every checkpoint the host gives us (fake racing)
    DWORD checkpointAt = 0;
    float checkpointPos[3] = {};
    float progressPos[3] = {};
    for (int i = 1; i < argc; i++)  // flags without a value can be last
        if (strcmp(argv[i], "--follow-checkpoints") == 0)
            followCheckpoints = true;
    for (int i = 1; i + 1 < argc; i++)
    {
        if (strcmp(argv[i], "--progress") == 0 && i + 3 < argc)  // save a made-up progress at x y z on the server
        {
            sendProgress = true;
            progressPos[0] = (float)atof(argv[i + 1]), progressPos[1] = (float)atof(argv[i + 2]), progressPos[2] = (float)atof(argv[i + 3]);
        }
        if (strcmp(argv[i], "--hold") == 0)
            holdSeconds = atoi(argv[i + 1]);
        if (strcmp(argv[i], "--skin") == 0)
            skin = argv[i + 1];
        if (strcmp(argv[i], "--wanted") == 0)
            wantedToSend = atoi(argv[i + 1]);
        if (strcmp(argv[i], "--wanted-after") == 0)
            wantedAfterMs = atoi(argv[i + 1]);
        if (strcmp(argv[i], "--tp-after") == 0 && i + 4 < argc)
            tps.push_back({atoi(argv[i + 1]), (float)atof(argv[i + 2]), (float)atof(argv[i + 3]), (float)atof(argv[i + 4])});
        if (strcmp(argv[i], "--onfoot") == 0 && i + 3 < argc)  // stand at x y z (sends movement updates)
        {
            sendOnFoot = true;
            footPos[0] = (float)atof(argv[i + 1]), footPos[1] = (float)atof(argv[i + 2]), footPos[2] = (float)atof(argv[i + 3]);
        }
        if (strcmp(argv[i], "--scene-after") == 0 && i + 5 < argc)  // ms kind x y z
            scenes.push_back({atoi(argv[i + 1]), (float)atof(argv[i + 3]), (float)atof(argv[i + 4]), (float)atof(argv[i + 5]),
                atoi(argv[i + 2])});
        if (strcmp(argv[i], "--fire-after") == 0 && i + 4 < argc)
            fire = {atoi(argv[i + 1]), (float)atof(argv[i + 2]), (float)atof(argv[i + 3]), (float)atof(argv[i + 4])};
        if (strcmp(argv[i], "--cheat-after") == 0 && i + 3 < argc)
            cheat = {atoi(argv[i + 1]), (float)atof(argv[i + 3]), 0, 0, atoi(argv[i + 2])};
        if (strcmp(argv[i], "--stunt-after") == 0 && i + 5 < argc)
            stunt = {atoi(argv[i + 1]), (float)atof(argv[i + 3]), (float)atof(argv[i + 4]), (float)atof(argv[i + 5]),
                atoi(argv[i + 2])};
        if (strcmp(argv[i], "--pickup-after") == 0 && i + 5 < argc)
            pickup = {atoi(argv[i + 1]), (float)atof(argv[i + 3]), (float)atof(argv[i + 4]), (float)atof(argv[i + 5]),
                atoi(argv[i + 2])};
    }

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
    uint32_t myId = 0;
    while (GetTickCount() - start < (DWORD)(joined ? holdSeconds * 1000 : 15000))
    {
        if (joined && wantedToSend >= 0 && GetTickCount() - start >= (DWORD)wantedAfterMs)
        {
            Packets::World::WantedLevel wl{};
            wl.level = (uint8_t)wantedToSend;
            SendEvent(peer, wl);
            printf("sent wanted level %d\n", wantedToSend);
            wantedToSend = -1;
        }
        DWORD since = GetTickCount() - start;
        if (followCheckpoints && checkpointAt && GetTickCount() - checkpointAt >= 1500)
        {
            checkpointAt = 0;
            footPos[0] = checkpointPos[0], footPos[1] = checkpointPos[1], footPos[2] = checkpointPos[2];
            printf("walking onto the checkpoint at %.1f %.1f %.1f\n", footPos[0], footPos[1], footPos[2]);
        }
        if (joined && sendOnFoot && GetTickCount() - lastFoot >= 100)
        {
            lastFoot = GetTickCount();
            Packets::Players::OnFootUpdate of{};
            of.vecPos.x = footPos[0], of.vecPos.y = footPos[1], of.vecPos.z = footPos[2];
            of.healthSnapshot.iHealth = 100;
            uint8_t fb[256]{};
            serialize::WriteStream fw(fb, sizeof(fb));
            uint16_t ft = (uint16_t)static_cast<Packet&>(of).GetType();
            uint32_t st = 0;
            fw.SerializeBits(ft, 16);
            fw.SerializeBits(st, 32);
            static_cast<Packet&>(of).SerializeWrite(fw);
            fw.Flush();
            enet_peer_send(peer, (uint8_t)static_cast<Packet&>(of).GetChannel(), enet_packet_create(fb, fw.GetBytesProcessed(), 0));
        }
        if (joined && sendProgress && !progressSent && since >= 1000)
        {
            progressSent = true;
            Packets::Players::PlayerProgress pp{};
            pp.x = progressPos[0], pp.y = progressPos[1], pp.z = progressPos[2], pp.heading = 1.5f;
            pp.health = 77.0f, pp.armour = 33.0f, pp.money = 4242;
            pp.weaponCount = 2;
            pp.weapons[0] = {22, 99};   // pistol
            pp.weapons[1] = {25, 12};   // shotgun
            pp.statCount = 1;
            pp.stats[0] = {24, 700.0f};  // max health
            uint8_t pb[512]{};
            serialize::WriteStream pw(pb, sizeof(pb));
            uint16_t ptype = (uint16_t)static_cast<Packet&>(pp).GetType();
            uint32_t pst = 0;
            pw.SerializeBits(ptype, 16);
            pw.SerializeBits(pst, 32);
            static_cast<Packet&>(pp).SerializeWrite(pw);
            pw.Flush();
            enet_peer_send(peer, (uint8_t)static_cast<Packet&>(pp).GetChannel(), enet_packet_create(pb, pw.GetBytesProcessed(), ENET_PACKET_FLAG_RELIABLE));
            printf("sent progress %.1f %.1f %.1f\n", pp.x, pp.y, pp.z);
        }
        if (joined && pickup.atMs >= 0 && !pickup.done && since >= (DWORD)pickup.atMs)
        {
            Packets::World::PickupCollected pc{};
            pc.index = 1023;  // unknown slot: the receiver matches by model + position
            pc.model = (int16_t)pickup.model;
            pc.x = pickup.x, pc.y = pickup.y, pc.z = pickup.z;
            pc.removed = false;
            pc.regenMs = 60000;
            SendEvent(peer, pc);
            printf("sent: took pickup model %d at %.1f %.1f %.1f\n", pickup.model, pickup.x, pickup.y, pickup.z);
            pickup.done = true;
        }
        if (joined && stunt.atMs >= 0 && !stunt.done && since >= (DWORD)stunt.atMs)
        {
            Packets::World::StuntJumpDone sj{};
            sj.index = (uint16_t)stunt.model;
            sj.x = stunt.x, sj.y = stunt.y, sj.z = stunt.z;
            SendEvent(peer, sj);
            printf("sent: landed stunt jump #%d\n", stunt.model);
            stunt.done = true;
        }
        if (joined && cheat.atMs >= 0 && !cheat.done && since >= (DWORD)cheat.atMs)
        {
            Packets::World::CheatUsed cu{};
            cu.index = (uint8_t)cheat.model;
            cu.active = cheat.x != 0;
            SendEvent(peer, cu);
            printf("sent: cheat #%d %s\n", cheat.model, cu.active ? "on" : "");
            cheat.done = true;
        }
        if (joined && fire.atMs >= 0 && !fire.done && since >= (DWORD)fire.atMs)
        {
            Packets::World::FireUpdate fu{};
            fu.x = fire.x, fu.y = fire.y, fu.z = fire.z;
            fu.size = 1.0f;
            fu.lifeMs = 20000;
            fu.generations = 2;
            SendEvent(peer, fu);
            printf("sent: fire at %.1f %.1f %.1f\n", fire.x, fire.y, fire.z);
            fire.done = true;
        }
        for (auto& sc : scenes)
        {
            if (!joined || sc.done || since < (DWORD)sc.atMs)
                continue;
            Packets::World::SceneState ss{};
            ss.kind = (uint8_t)sc.model;
            ss.x = sc.x, ss.y = sc.y, ss.z = sc.z;
            SendEvent(peer, ss);
            printf("sent: scene %s, host at %.1f %.1f %.1f\n", sc.model ? "started" : "ended", sc.x, sc.y, sc.z);
            sc.done = true;
        }
        for (auto& tp : tps)
        {
            if (!joined || tp.done || !otherPlayer || since < (DWORD)tp.atMs)
                continue;
            Packets::Scripts::TeleportPlayerScripted t{};
            t.playerid = playerid_t(otherPlayer);
            t.pos.x = tp.x, t.pos.y = tp.y, t.pos.z = tp.z;
            SendEvent(peer, t);
            printf("sent: teleport player %u to %.1f %.1f %.1f\n", otherPlayer, tp.x, tp.y, tp.z);
            tp.done = true;
        }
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
            myId = hs.yourid.value();
            printf("OK joined as player %u (%u ms after hello)\n", (unsigned)hs.yourid.value(),
                (unsigned)(GetTickCount() - start));
            joined = true;
            result = 0;
            if (!skin.empty())
            {
                Packets::Players::PlayerSkin sp{};
                strncpy(sp.skin, skin.c_str(), Config::MAX_SKIN_NAME_LENGTH);
                uint8_t sb[256]{};
                serialize::WriteStream sw(sb, sizeof(sb));
                uint16_t st = (uint16_t)static_cast<Packet&>(sp).GetType();
                uint32_t serverTime = 0;
                sw.SerializeBits(st, 16);
                sw.SerializeBits(serverTime, 32);  // non-SYSTEM channels carry a timestamp
                static_cast<Packet&>(sp).SerializeWrite(sw);
                sw.Flush();
                enet_peer_send(peer, (uint8_t)static_cast<Packet&>(sp).GetChannel(),
                    enet_packet_create(sb, sw.GetBytesProcessed(), ENET_PACKET_FLAG_RELIABLE));
                printf("sent skin %s\n", skin.c_str());
            }
            start = GetTickCount();
            if (holdSeconds == 0)
            {
                enet_packet_destroy(ev.packet);
                break;
            }
        }
        else if (t == (uint32_t)ePacketType::PLAYER_SKIN)
        {
            uint32_t serverTime = 0;
            rs.SerializeBits(serverTime, 32);
            Packets::Players::PlayerSkin sp;
            if (static_cast<Packet&>(sp).SerializeRead(rs))
                printf("player %u uses skin %s\n", (unsigned)sp.senderPlayerid.value.value(), sp.skin);
        }
        else if (t == (uint32_t)ePacketType::PLAYER_CONNECTED)
        {
            Packets::System::PlayerConnected pc;
            if (static_cast<Packet&>(pc).SerializeRead(rs))
            {
                otherPlayer = pc.payload.GetPlayerId().value();
                printf("player %u (%s) joined\n", otherPlayer, pc.payload.name);
            }
        }
        else if (t == (uint32_t)ePacketType::PICKUP_COLLECTED)
        {
            uint32_t serverTime = 0;
            rs.SerializeBits(serverTime, 32);
            Packets::World::PickupCollected pc;
            if (static_cast<Packet&>(pc).SerializeRead(rs))
                printf("other player took pickup #%u model %d at %.1f %.1f %.1f (%s)\n", pc.index, pc.model, pc.x, pc.y,
                    pc.z, pc.removed ? "gone" : "respawns");
        }
        else if (t == (uint32_t)ePacketType::STUNT_JUMP_DONE)
        {
            uint32_t serverTime = 0;
            rs.SerializeBits(serverTime, 32);
            Packets::World::StuntJumpDone sj;
            if (static_cast<Packet&>(sj).SerializeRead(rs))
                printf("player %u landed stunt jump #%u\n", (unsigned)sj.senderPlayerid.value.value(), sj.index);
        }
        else if (t == (uint32_t)ePacketType::CHEAT_USED)
        {
            uint32_t serverTime = 0;
            rs.SerializeBits(serverTime, 32);
            Packets::World::CheatUsed cu;
            if (static_cast<Packet&>(cu).SerializeRead(rs))
                printf("player %u used cheat #%u (%s)\n", (unsigned)cu.senderPlayerid.value.value(), cu.index,
                    cu.active ? "on" : "off/once");
        }
        else if (t == (uint32_t)ePacketType::SCENE_STATE)
        {
            uint32_t serverTime = 0;
            rs.SerializeBits(serverTime, 32);
            Packets::World::SceneState ss;
            if (static_cast<Packet&>(ss).SerializeRead(rs))
            {
                printf("host scene %s, host at %.1f %.1f %.1f area %u\n",
                    ss.kind == 3 ? "WATCHING (garage)" : ss.kind == 2 ? "CUTSCENE started" : ss.kind == 1 ? "SCRIPTED scene started" : "ENDED",
                    ss.x, ss.y, ss.z, ss.area);
                if (ss.kind == 3)
                    printf("  host camera %.1f %.1f %.1f looking at %.1f %.1f %.1f\n", ss.camX, ss.camY, ss.camZ, ss.lookX,
                        ss.lookY, ss.lookZ);
            }
        }
        else if (t == (uint32_t)ePacketType::ADD_MESSAGE_GXT)
        {
            uint32_t serverTime = 0;
            rs.SerializeBits(serverTime, 32);
            Packets::Scripts::AddMessageGXT msg;
            if (static_cast<Packet&>(msg).SerializeRead(rs))
                printf("mission text %s (type %d, %u ms)\n", msg.gxt, (int)msg.type, msg.time);
        }
        else if (t == (uint32_t)ePacketType::TELEPORT_PLAYER_SCRIPTED)
        {
            uint32_t serverTime = 0;
            rs.SerializeBits(serverTime, 32);
            Packets::Scripts::TeleportPlayerScripted tp;
            if (static_cast<Packet&>(tp).SerializeRead(rs))
            {
                CVector p = tp.pos;
                printf("host teleports player %u to %.1f %.1f %.1f\n", tp.playerid.value(), p.x, p.y, p.z);
                if (tp.playerid.value() == myId && sendOnFoot)
                {
                    // stand where the host's script put us from now on
                    footPos[0] = p.x, footPos[1] = p.y, footPos[2] = p.z;
                }
            }
        }
        else if (t == (uint32_t)ePacketType::OPCODE_SYNC)
        {
            uint32_t serverTime = 0;
            rs.SerializeBits(serverTime, 32);
            Packets::Scripts::OpCodeSync os;
            if (static_cast<Packet&>(os).SerializeRead(rs) && os.size >= 2)
            {
                uint16_t op = os.buffer[0] | os.buffer[1] << 8;
                static const uint16_t scene[] = {0x02E4, 0x02E7, 0x02EA, 0x016A, 0x02A3, 0x015F, 0x0160, 0x02EB, 0x0373,
                    0x0920, 0x0925, 0x092F, 0x0930, 0x0936, 0x0A0B, 0x03EF};
                bool skipped = false;
                for (uint16_t s : scene)
                    skipped = skipped || s == op;
                printf("host script command %04X%s\n", op, skipped ? "  (scene command, other players skip it)" : "");
            }
        }
        else if (t == (uint32_t)ePacketType::FIRE_UPDATE)
        {
            uint32_t serverTime = 0;
            rs.SerializeBits(serverTime, 32);
            Packets::World::FireUpdate fu;
            if (static_cast<Packet&>(fu).SerializeRead(rs))
                printf("player %u %s at %.1f %.1f %.1f\n", (unsigned)fu.senderPlayerid.value.value(),
                    fu.extinguish ? "sprayed water" : "started a fire", fu.x, fu.y, fu.z);
        }
        else if (t == (uint32_t)ePacketType::WANTED_LEVEL)
        {
            uint32_t serverTime = 0;
            rs.SerializeBits(serverTime, 32);
            Packets::World::WantedLevel wl;
            if (static_cast<Packet&>(wl).SerializeRead(rs))
                printf("crew wanted level is now %u\n", (unsigned)wl.level);
        }
        else if (t == (uint32_t)ePacketType::UPDATE_CHECKPOINT)
        {
            uint32_t serverTime = 0;
            rs.SerializeBits(serverTime, 32);
            Packets::Blips::UpdateCheckpoint uc;
            if (static_cast<Packet&>(uc).SerializeRead(rs))
            {
                CVector pos = uc.position;
                printf("checkpoint for player %u at %.1f %.1f %.1f\n", uc.forWhoPlayerId.value(), pos.x, pos.y, pos.z);
                if (followCheckpoints && uc.forWhoPlayerId.value() == myId)
                {
                    checkpointPos[0] = pos.x, checkpointPos[1] = pos.y, checkpointPos[2] = pos.z;
                    checkpointAt = GetTickCount();
                }
            }
        }
        else if (t == (uint32_t)ePacketType::ANNOUNCEMENT)
        {
            uint32_t serverTime = 0;
            rs.SerializeBits(serverTime, 32);
            Packets::World::Announcement an;
            if (static_cast<Packet&>(an).SerializeRead(rs))
                printf("ANNOUNCEMENT: %s\n", an.text);
        }
        else if (t == (uint32_t)ePacketType::VEHICLE_RADIO)
        {
            uint32_t serverTime = 0;
            rs.SerializeBits(serverTime, 32);
            Packets::Vehicles::VehicleRadio vr;
            if (static_cast<Packet&>(vr).SerializeRead(rs))
                printf("driver's radio station %d\n", (int)vr.station);
        }
        else if (t == (uint32_t)ePacketType::VEHICLE_HYDRAULICS)
        {
            uint32_t serverTime = 0;
            rs.SerializeBits(serverTime, 32);
            Packets::Vehicles::VehicleHydraulics vh;
            if (static_cast<Packet&>(vh).SerializeRead(rs))
                printf("hydraulics %s\n", vh.raised ? "raised" : "lowered");
        }
        else if (t == (uint32_t)ePacketType::PLAYER_PROGRESS)
        {
            uint32_t serverTime = 0;
            rs.SerializeBits(serverTime, 32);
            Packets::Players::PlayerProgress pp;
            if (static_cast<Packet&>(pp).SerializeRead(rs))
                printf("saved progress came back: %.1f %.1f %.1f area %u, health %.0f armour %.0f $%d, %d weapons, %d stats\n",
                    pp.x, pp.y, pp.z, pp.area, pp.health, pp.armour, pp.money, pp.weaponCount, pp.statCount);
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
