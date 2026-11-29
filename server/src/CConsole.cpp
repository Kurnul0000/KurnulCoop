#include "stdafx.h"
#include "CConsole.h"
#include "CAccessControl.h"
#include "CTunnel.h"

#include <deque>
#include <mutex>
#include <sstream>
#include <thread>

static std::mutex g_queueMutex;
static std::deque<std::string> g_queue;

void CConsole::Start()
{
    std::thread(
        []()
        {
            std::string line;
            while (std::getline(std::cin, line))
            {
                std::lock_guard<std::mutex> lock(g_queueMutex);
                g_queue.push_back(line);
            }
            // stdin closed (running as a service / in the background): that's fine, just no console
        })
        .detach();
}

void CConsole::Process()
{
    std::deque<std::string> lines;
    {
        std::lock_guard<std::mutex> lock(g_queueMutex);
        lines.swap(g_queue);
    }
    for (auto& line : lines)
        Execute(line);
}

void CConsole::DisconnectPlayer(CNetworkPlayer* player, uint8_t reason)
{
    Packets::System::PlayerDisconnected packet{};
    packet.payload.playerid = -1;
    packet.payload.reason = reason;
    GetPacketFactory().SendPacketNoAuth_ENet(packet, player->m_pPeer);
    // the usual disconnect event cleans everything up once ENet is done
    enet_peer_disconnect_later(player->m_pPeer, 0);
}

CNetworkPlayer* CConsole::FindPlayer(const std::string& who)
{
    for (auto* p : CNetworkPlayerManager::m_pPlayers)
    {
        if (to_string(p->m_playerId) == who || strcasecmp(p->m_Name, who.c_str()) == 0 ||
            strcasecmp(p->m_sCode.c_str(), who.c_str()) == 0)
        {
            return p;
        }
    }
    return nullptr;
}

void CConsole::Execute(const std::string& line)
{
    std::istringstream in(line);
    std::string cmd, arg;
    in >> cmd;
    std::getline(in, arg);
    arg.erase(0, arg.find_first_not_of(" \t"));
    while (!arg.empty() && isspace((unsigned char)arg.back()))
        arg.pop_back();

    for (char& c : cmd)
        c = (char)tolower((unsigned char)c);

    if (cmd.empty())
        return;

    if (cmd == "help" || cmd == "?")
    {
        printf("  list                     players online (id, name, code)\n"
               "  kick <id|name|code>      kick a player\n"
               "  ban <id|name|code>       ban a player's code (kicks them if online)\n"
               "  unban <code>             remove a ban\n"
               "  bans                     show banned codes\n"
               "  password                 show the room password\n"
               "  password <new>|none|new  change it (new = random)\n"
               "  link                     show the tunnel link again\n"
               "  quit                     stop the server\n");
    }
    else if (cmd == "list" || cmd == "players")
    {
        if (CNetworkPlayerManager::m_pPlayers.empty())
        {
            printf("  nobody is online\n");
            return;
        }
        for (auto* p : CNetworkPlayerManager::m_pPlayers)
        {
            printf("  [%s] %-24s code %-9s ping %ums%s\n", to_string(p->m_playerId).c_str(), p->m_Name,
                p->m_sCode.empty() ? "-" : p->m_sCode.c_str(), p->m_pPeer ? p->m_pPeer->roundTripTime : 0,
                p->m_bIsHost ? "  (game host)" : "");
        }
    }
    else if (cmd == "kick" || cmd == "ban")
    {
        if (arg.empty())
        {
            printf("  usage: %s <id|name|code>\n", cmd.c_str());
            return;
        }
        CNetworkPlayer* p = FindPlayer(arg);
        if (cmd == "ban")
        {
            std::string code = p ? p->m_sCode : arg;
            if (code.empty())
            {
                printf("  %s has no player code (old client), kick them instead\n", p->m_Name);
                return;
            }
            CAccessControl::Ban(code, p ? std::string(p->m_Name) : "");
            printf("  banned %s\n", code.c_str());
        }
        if (p)
        {
            DisconnectPlayer(p, cmd == "ban" ? Packets::System::PlayerDisconnected::DISCONNECTION_REASON_BANNED
                                             : Packets::System::PlayerDisconnected::DISCONNECTION_REASON_KICKED);
            printf("  %s removed\n", p->m_Name);
        }
        else if (cmd == "kick")
        {
            printf("  no player matches '%s' (try `list`)\n", arg.c_str());
        }
    }
    else if (cmd == "unban")
    {
        printf(CAccessControl::Unban(arg) ? "  unbanned %s\n" : "  %s isn't banned\n", arg.c_str());
    }
    else if (cmd == "bans")
    {
        auto bans = CAccessControl::GetBans();
        if (bans.empty())
            printf("  no bans\n");
        for (auto& [code, note] : bans)
            printf("  %s  %s\n", code.c_str(), note.c_str());
    }
    else if (cmd == "password")
    {
        if (!arg.empty())
        {
            std::string lower = arg;
            for (char& c : lower)
                c = (char)tolower((unsigned char)c);
            if (lower == "none" || lower == "off")
                CAccessControl::SetPassword("");
            else if (lower == "new" || lower == "auto")
                CAccessControl::SetPassword(CAccessControl::GeneratePassword());
            else
                CAccessControl::SetPassword(arg.substr(0, Config::MAX_ROOM_PASSWORD_LENGTH));
            printf("  players already in stay connected; new players need the new password\n");
        }
        printf("  password: %s\n", CAccessControl::HasPassword() ? CAccessControl::GetPassword().c_str() : "(none)");
    }
    else if (cmd == "link")
    {
        std::string link = CTunnel::GetPublicLink();
        printf("  %s\n", !link.empty()              ? link.c_str()
                         : CTunnel::IsActive()      ? "(still waiting for cloudflared)"
                                                    : "(tunnel is off, start with --tunnel or set tunnel = 1)");
    }
    else if (cmd == "quit" || cmd == "exit" || cmd == "stop")
    {
        ms_bQuit = true;
    }
    else
    {
        printf("  unknown command '%s', type `help`\n", cmd.c_str());
    }
    fflush(stdout);
}
