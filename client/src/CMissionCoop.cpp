#include "stdafx.h"
#include "CMissionCoop.h"
#include "CStandIn.h"
#include <CCutsceneMgr.h>
#include <CPad.h>

namespace
{
using Handler = uint8_t(__thiscall*)(CRunningScript*, unsigned short);
Handler g_original1300 = nullptr;
unsigned short g_command = 0;  // the command the 1300-1399 handler is running

// the game's 1300-1399 command handler, noting which command it runs
uint8_t __fastcall Commands1300(CRunningScript* script, int, unsigned short command)
{
    g_command = command;
    uint8_t result = g_original1300(script, command);
    g_command = 0;
    return result;
}

// the entity that last damaged a ped / car (what the game itself compares against)
CEntity* LastDamagedBy(unsigned short command, int handle)
{
    if (command == COMMAND_HAS_CHAR_BEEN_DAMAGED_BY_CHAR)
    {
        if (CPed* ped = CPools::GetPed(handle))
            return *reinterpret_cast<CEntity**>(reinterpret_cast<uintptr_t>(ped) + 0x764);
    }
    else if (CVehicle* vehicle = CPools::GetVehicle(handle))
    {
        return *reinterpret_cast<CEntity**>(reinterpret_cast<uintptr_t>(vehicle) + 0x50C);
    }
    return nullptr;
}

bool IsAnotherPlayerOrTheirCar(CEntity* entity)
{
    for (auto* player : CNetworkPlayerManager::m_pPlayers)
    {
        CPed* ped = player->m_pPed;
        if (!ped)
            continue;
        if (entity == ped || (ped->m_nPedFlags.bInVehicle && entity == ped->m_pVehicle))
            return true;
    }
    return false;
}

// where the "damaged by" commands give their answer (0x48D07E, shared by 0x051A-0x051C)
void __fastcall DamagedBy_UpdateCompareFlag(CRunningScript* script, int, bool result)
{
    bool askedAboutHost = g_command == COMMAND_HAS_CHAR_BEEN_DAMAGED_BY_CHAR ||
                          g_command == COMMAND_HAS_CAR_BEEN_DAMAGED_BY_CHAR;
    if (!result && askedAboutHost && CLocalPlayer::m_bIsHost && CNetwork::m_bAuthenticated)
    {
        CPlayerPed* host = FindPlayerPed(0);
        if (host && ScriptParams[1] == CPools::GetPedRef(host))
        {
            CEntity* by = LastDamagedBy(g_command, ScriptParams[0]);
            if (by && IsAnotherPlayerOrTheirCar(by))
                result = true;
        }
    }
    script->UpdateCompareFlag(result);
}
// GET_GROUP_SIZE counts the members of a group (0x472F98 calls the counter). The other players
// count as members of the host's own group: missions that want N recruits in the car are happy
// with fewer when a player takes a seat ("you need 3 homies" = 2 homies and your friend).
int __fastcall CountGroupMembers_Hook(void* group)
{
    int count = plugin::CallMethodAndReturn<int, 0x5F6AA0>(group);
    if (!CLocalPlayer::m_bIsHost || !CNetwork::m_bAuthenticated)
        return count;
    CPlayerPed* host = FindPlayerPed(0);
    if (!host || !host->m_pPlayerData)
        return count;
    uintptr_t hostGroup = 0xC09928 + host->m_pPlayerData->m_nPlayerGroup * 0x2D4;
    if (reinterpret_cast<uintptr_t>(group) != hostGroup)
        return count;
    for (auto* player : CNetworkPlayerManager::m_pPlayers)
        if (player->m_pPed)
            count++;
    return count;
}
}  // namespace

void CMissionCoop::InstallHooks()
{
    Handler* table = reinterpret_cast<Handler*>(0x8A6168);
    g_original1300 = table[13];
    patch::SetPointer(reinterpret_cast<uintptr_t>(&table[13]), reinterpret_cast<void*>(&Commands1300));
    patch::RedirectCall(0x48D07E, DamagedBy_UpdateCompareFlag);
    patch::RedirectCall(0x472F98, CountGroupMembers_Hook);
}

// ---- the host's mission putting this player into a car seat (Coop.WarpNetworkPlayerIntoCar) ----
static bool g_bSeatPending = false;
static vehicleid_t g_seatVehicle{};
static int g_seatWanted = 0;
static DWORD g_seatSince = 0;

void CMissionCoop::RequestSeat(vehicleid_t vehicleid, int seat)
{
    // done in Process: a cutscene ending puts the player back where they were before it,
    // which would take them straight out of the car again
    g_bSeatPending = true;
    g_seatVehicle = vehicleid;
    g_seatWanted = seat;
    g_seatSince = GetTickCount();
}

static bool TakeSeat()
{
    // the host's mission puts this player into a car seat
    CPlayerPed* me = FindPlayerPed(0);
    CNetworkVehicle* networkVehicle = CNetworkVehicleManager::GetVehicle(g_seatVehicle);
    if (!me || !networkVehicle || !networkVehicle->m_pVehicle)
    {
        logger::info("mission wanted us in a car that isn't here (yet)");
        return false;
    }
    CVehicle* vehicle = networkVehicle->m_pVehicle;
    if (me->m_nPedFlags.bInVehicle && me->m_pVehicle == vehicle)
        return true;  // already in it
    int pedRef = CPools::GetPedRef(me), carRef = CPools::GetVehicleRef(vehicle);
    if (me->m_nPedFlags.bInVehicle && me->m_pVehicle)
        Command<Commands::WARP_CHAR_FROM_CAR_TO_COORD>(pedRef, me->GetPosition().x, me->GetPosition().y, me->GetPosition().z);
    int seat = g_seatWanted;
    if (seat < 0)
    {
        Command<Commands::WARP_CHAR_INTO_CAR>(pedRef, carRef);
        logger::info("put in the driver's seat");
        Packets::Vehicles::VehicleEnter packet{};
        packet.vehicleid = g_seatVehicle;
        packet.seatid = 0;
        packet.bForce = true;
        packet.bPassenger = false;
        GetPacketFactory().Send(packet);
        return true;
    }
    if (seat < 7 && (seat >= vehicle->m_nMaxPassengers || vehicle->m_apPassengers[seat]))
    {
        // the seat the mission picked isn't there or is taken: stay out rather than take a
        // partner's seat (they'd pull us out again)
        logger::info("seat %d isn't free, we stay out", seat);
        return false;
    }
    if (seat == 7)
    {
        // the rearmost free one, so the story partners keep the front
        seat = -1;
        for (int s = std::min<int>(vehicle->m_nMaxPassengers, 8) - 1; s >= 0; s--)
        {
            if (!vehicle->m_apPassengers[s])
            {
                seat = s;
                break;
            }
        }
    }
    if (seat < 0)
    {
        logger::info("the car is full, we stay out");
        return false;
    }
    Command<Commands::WARP_CHAR_INTO_CAR_AS_PASSENGER>(pedRef, carRef, seat);
    logger::info("put in passenger seat %d", seat);
    // the others' games put us in the same seat
    Packets::Vehicles::VehicleEnter packet{};
    packet.vehicleid = g_seatVehicle;
    packet.seatid = (uint8_t)seat;
    packet.bForce = true;
    packet.bPassenger = true;
    GetPacketFactory().Send(packet);
    return true;
}

// Ctrl+Z: into the host's car, and stay there (put back if knocked off or pulled out) until
// you leave it yourself with F / the exit button. Aiming and shooting from the seat work as usual.
static bool g_bGlued = false;
static vehicleid_t g_gluedVehicle{};

static CNetworkPlayer* HostPlayer()
{
    for (auto* p : CNetworkPlayerManager::m_pPlayers)
        if (p->m_bIsHost)
            return p;
    return nullptr;
}

static void ProcessGlue()
{
    if (CLocalPlayer::m_bIsHost || !CNetwork::m_bAuthenticated)
    {
        g_bGlued = false;
        return;
    }
    CPlayerPed* me = FindPlayerPed(0);
    if (!me)
        return;
    bool focused = GetForegroundWindow() == RsGlobal.ps->window && !CChat::m_bInputActive;

    static bool s_keyWasDown = false;
    bool keyDown = focused && (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState('Z') & 0x8000);
    if (keyDown && !s_keyWasDown && !CStandIn::IsActive())
    {
        CNetworkPlayer* host = HostPlayer();
        CNetworkVehicle* car = nullptr;
        if (host && host->m_pPed && host->m_pPed->m_nPedFlags.bInVehicle && host->m_pPed->m_pVehicle)
            car = CNetworkVehicleManager::GetVehicle(host->m_pPed->m_pVehicle);
        if (!car)
        {
            CChat::AddMessage("{c7a6ff}[Car] {d6dce8}The host isn't in a car.");
        }
        else
        {
            g_bGlued = true;
            g_gluedVehicle = car->m_vehicleId;
            g_seatVehicle = car->m_vehicleId;
            g_seatWanted = car->m_pVehicle->m_pDriver ? 7 : -1;
            if (TakeSeat())
                CChat::AddMessage("{c7a6ff}[Car] {d6dce8}You're riding with the host. F to get out.");
            else
            {
                g_bGlued = false;
                if (!CStandIn::TryStart())  // full of partners: take one's place
                    CChat::AddMessage("{c7a6ff}[Car] {d6dce8}There's no free seat.");
            }
        }
    }
    s_keyWasDown = keyDown;

    if (!g_bGlued || CStandIn::IsActive())
        return;
    CNetworkVehicle* car = CNetworkVehicleManager::GetVehicle(g_gluedVehicle);
    if (!car || !car->m_pVehicle)
    {
        g_bGlued = false;  // the car is gone
        return;
    }
    bool inIt = me->m_nPedFlags.bInVehicle && me->m_pVehicle == car->m_pVehicle;
    bool leaving = inIt && focused && ((GetAsyncKeyState('F') & 0x8000) || CPad::GetPad(0)->ExitVehicleJustDown());
    if (leaving)
    {
        g_bGlued = false;  // leaving on purpose
        return;
    }
    static DWORD s_lastTry = 0;
    if (!inIt && GetTickCount() - s_lastTry > 1000 && !CCutsceneMgr::ms_running)
    {
        s_lastTry = GetTickCount();
        g_seatVehicle = g_gluedVehicle;
        g_seatWanted = car->m_pVehicle->m_pDriver ? 7 : -1;
        if (!TakeSeat())  // knocked off or pulled out: back in, unless a partner took the seat
            g_bGlued = false;
    }
}

void CMissionCoop::Process()
{
    ProcessGlue();
    if (!g_bSeatPending)
        return;
    static DWORD s_cutsceneOver = 0;
    if (CCutsceneMgr::ms_running || CCutsceneMgr::ms_cutsceneLoadStatus != 0)
    {
        s_cutsceneOver = 0;
        return;
    }
    if (!s_cutsceneOver)
        s_cutsceneOver = GetTickCount();
    if (GetTickCount() - s_cutsceneOver < 1000)
        return;  // let the game finish putting things back after a cutscene
    g_bSeatPending = false;
    if (GetTickCount() - g_seatSince > 60000)
        return;  // too old
    TakeSeat();
}
