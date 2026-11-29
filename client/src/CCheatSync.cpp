#include "stdafx.h"
#include "CCheatSync.h"
#include <CCheat.h>
#include <utility>

namespace
{
constexpr int NUM_CHEATS = 92;

struct CheatInfo
{
    int index;
    const char* name;
};

// Function cheats that affect everyone (slots read from the 1.0 US cheat table, 0x8A5B58)
const CheatInfo kWorldFunctionCheats[] = {
    {6, "sunny weather"}, {7, "very sunny weather"}, {8, "overcast weather"}, {9, "rainy weather"},
    {10, "foggy weather"}, {12, "faster gameplay"}, {13, "slower gameplay"}, {14, "peds attack each other"},
    {15, "everyone attacks"}, {26, "blow up all cars"}, {32, "pink traffic"}, {33, "black traffic"},
    {39, "Elvis is everywhere"}, {40, "Village People"}, {41, "beach party"}, {42, "gangs everywhere"},
    {43, "gang land"}, {44, "ninja theme"}, {45, "slut magnet"}, {46, "cheap cars"}, {47, "fast cars"},
    {55, "always midnight"}, {56, "orange sky"}, {57, "thunderstorm"}, {58, "sandstorm"}, {69, "riot mode"},
    {70, "funhouse theme"}, {75, "country traffic"}};

// On/off cheats with no function, identified by the game code that reads them
const CheatInfo kWorldToggleCheats[] = {{11, "faster clock"}, {16, "everyone is armed"}, {28, "insane handling"},
    {30, "all green lights"}, {31, "aggressive drivers"}, {34, "cars on water"}, {35, "boats fly"},
    {74, "rural traffic"}};

using CheatFn = void (*)();
CheatFn g_original[NUM_CHEATS];
bool g_lastActive[NUM_CHEATS];
bool g_applyingRemote = false;

const char* NameOf(int index)
{
    for (auto& c : kWorldFunctionCheats)
        if (c.index == index)
            return c.name;
    for (auto& c : kWorldToggleCheats)
        if (c.index == index)
            return c.name;
    return nullptr;
}

void Report(int index)
{
    if (g_applyingRemote || !CNetwork::m_bAuthenticated)
        return;
    Packets::World::CheatUsed packet{};
    packet.index = (uint8_t)index;
    packet.active = CCheat::m_aCheatsActive[index];
    g_lastActive[index] = packet.active;
    GetPacketFactory().Send(packet);
}

// one stub per slot, so the stub knows which cheat it stands in for
template <int I>
void CheatStub()
{
    if (g_original[I])
        g_original[I]();
    Report(I);
}

template <int... I>
constexpr CheatFn MakeStub(int index, std::integer_sequence<int, I...>)
{
    CheatFn stubs[] = {&CheatStub<I>...};
    return stubs[index];
}
}  // namespace

void CCheatSync::InstallHooks()
{
    for (auto& c : kWorldFunctionCheats)
    {
        g_original[c.index] = CCheat::m_aCheatFunctions[c.index];
        if (g_original[c.index])
        {
            DWORD old;
            VirtualProtect(&CCheat::m_aCheatFunctions[c.index], sizeof(CheatFn), PAGE_READWRITE, &old);
            CCheat::m_aCheatFunctions[c.index] = MakeStub(c.index, std::make_integer_sequence<int, NUM_CHEATS>{});
            VirtualProtect(&CCheat::m_aCheatFunctions[c.index], sizeof(CheatFn), old, &old);
        }
    }
}

void CCheatSync::Process()
{
    // on/off cheats are flipped straight in m_aCheatsActive by the cheat code parser
    for (auto& c : kWorldToggleCheats)
    {
        bool active = CCheat::m_aCheatsActive[c.index];
        if (active != g_lastActive[c.index])
            Report(c.index);
    }
}

void CCheatSync::HandlePacket(Packets::World::CheatUsed* packet)
{
    int i = packet->index;
    const char* name = NameOf(i);
    if (!name)
        return;  // not a world cheat, ignore

    // one-shot cheats just run (weather, a game speed step, blowing up cars); everything else is
    // an on/off switch, matched to the sender's state instead of blindly flipped
    static const int kOneShot[] = {6, 7, 8, 9, 10, 12, 13, 26, 57, 58};
    bool oneShot = false;
    for (int s : kOneShot)
        oneShot = oneShot || s == i;

    g_applyingRemote = true;
    bool isToggle = !g_original[i];
    if (isToggle)
        CCheat::m_aCheatsActive[i] = packet->active;
    else if (oneShot)
        g_original[i]();
    else if (CCheat::m_aCheatsActive[i] != packet->active)
        g_original[i]();  // the cheat's own code flips its flag and does the setup / cleanup
    g_lastActive[i] = CCheat::m_aCheatsActive[i];
    g_applyingRemote = false;

    std::string who = "Someone";
    if (auto player = CNetworkPlayerManager::GetPlayer(packet->senderPlayerid))
        who = player->GetName();
    CChat::AddMessage("{c7a6ff}[Cheat] {d6dce8}%s used a cheat: %s%s", who.c_str(), name,
        oneShot ? "" : (packet->active ? " (on)" : " (off)"));
}
