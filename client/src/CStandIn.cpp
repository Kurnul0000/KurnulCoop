#include "stdafx.h"
#include "CStandIn.h"
#include <CCutsceneMgr.h>
#include <CPad.h>
#include <unordered_map>

// A player takes a story partner's place when the host's car is full. The partner stays in their
// seat but hidden (so the mission still finds them in the car), and the player rides in that spot,
// attached to the car and free to aim and shoot. It ends, and everything goes back to normal, when
// the player presses F, the mission ends, the partner gets out or dies, the car is gone or a
// cutscene starts.

namespace
{
struct Local
{
    bool active = false;
    vehicleid_t vehicle{};
    pedid_t partner{};
    CPed* partnerPed = nullptr;
} g_me;

struct Remote
{
    bool active = false;
    CPed* partnerPed = nullptr;
};
std::unordered_map<CNetworkPlayer*, Remote> g_others;

DWORD g_noAutoUntil = 0;   // after leaving on purpose, don't jump back in straight away
DWORD g_fullSince = 0;

bool OnMission()
{
    return CTheScripts::OnAMissionFlag && CTheScripts::ScriptSpace[CTheScripts::OnAMissionFlag];
}

CNetworkPlayer* Host()
{
    for (auto* p : CNetworkPlayerManager::m_pPlayers)
        if (p->m_bIsHost)
            return p;
    return nullptr;
}

int WeaponOf(CPed* ped)
{
    return ped ? (int)ped->m_aWeapons[ped->m_nActiveWeaponSlot].m_eWeaponType : 0;
}

// a partner (a synced story ped, not a player) sitting in the car, rearmost first
CPed* FindPartner(CVehicle* car)
{
    for (int seat = std::min<int>(car->m_nMaxPassengers, 8) - 1; seat >= 0; seat--)
    {
        CPed* ped = car->m_apPassengers[seat];
        if (ped && !ped->IsPlayer() && CNetworkPedManager::GetPed(ped))
            return ped;
    }
    return nullptr;
}

bool IsFull(CVehicle* car)
{
    for (int seat = 0; seat < car->m_nMaxPassengers && seat < 8; seat++)
        if (!car->m_apPassengers[seat])
            return false;
    return car->m_nMaxPassengers > 0;
}

// where the partner sits, in the car's own space, raised so the player rides up through the roof
// (their camera is clear of the cabin and they can aim all round)
CVector SeatOffset(CVehicle* car, CPed* partner)
{
    CVector d = partner->GetPosition() - car->GetPosition();
    CMatrix& m = *car->m_matrix;
    auto dot = [](const CVector& a, const CVector& b) { return a.x * b.x + a.y * b.y + a.z * b.z; };
    return CVector(dot(d, m.GetRight()), dot(d, m.GetForward()), dot(d, m.GetUp()) + 0.45f);
}

void Attach(CPed* ped, CVehicle* car, const CVector& at)
{
    Command<Commands::ATTACH_CHAR_TO_CAR>(CPools::GetPedRef(ped), CPools::GetVehicleRef(car), at.x, at.y, at.z, 0,
        360.0f, WeaponOf(ped));
}

void Detach(CPed* ped, CVehicle* car)
{
    Command<Commands::DETACH_CHAR_FROM_CAR>(CPools::GetPedRef(ped));
    if (car)
    {
        CVector beside = car->GetPosition() + car->m_matrix->GetRight() * 2.5f + CVector(0.0f, 0.0f, 0.5f);
        ped->Teleport(beside, false);
    }
}

void Send(bool on, vehicleid_t vehicle, pedid_t partner, const CVector& at)
{
    Packets::Players::StandIn packet{};
    packet.on = on;
    packet.vehicleid = vehicle;
    packet.pedid = partner;
    packet.x = at.x, packet.y = at.y, packet.z = at.z;
    GetPacketFactory().Send(packet);
}

void Stop(const char* why)
{
    if (!g_me.active)
        return;
    g_me.active = false;
    CPlayerPed* me = FindPlayerPed(0);
    CNetworkVehicle* car = CNetworkVehicleManager::GetVehicle(g_me.vehicle);
    if (me)
        Detach(me, car ? car->m_pVehicle : nullptr);
    if (g_me.partnerPed && CNetworkPedManager::GetPed(g_me.partnerPed))
        g_me.partnerPed->m_bIsVisible = true;
    Send(false, g_me.vehicle, g_me.partner, CVector());
    logger::info("stopped standing in for a partner (%s)", why);
}
}  // namespace

bool CStandIn::IsActive()
{
    return g_me.active;
}

bool CStandIn::TryStart()
{
    if (g_me.active || CLocalPlayer::m_bIsHost || !CNetwork::m_bAuthenticated || CCutsceneMgr::ms_running)
        return false;
    CPlayerPed* me = FindPlayerPed(0);
    CNetworkPlayer* host = Host();
    if (!me || !host || !host->m_pPed || !host->m_pPed->m_nPedFlags.bInVehicle || !host->m_pPed->m_pVehicle)
        return false;
    CVehicle* car = host->m_pPed->m_pVehicle;
    CNetworkVehicle* networkCar = CNetworkVehicleManager::GetVehicle(car);
    CPed* partner = FindPartner(car);
    CNetworkPed* networkPartner = partner ? CNetworkPedManager::GetPed(partner) : nullptr;
    if (!networkCar || !networkPartner)
        return false;

    if (me->m_nPedFlags.bInVehicle && me->m_pVehicle)
        Command<Commands::WARP_CHAR_FROM_CAR_TO_COORD>(CPools::GetPedRef(me), me->GetPosition().x, me->GetPosition().y,
            me->GetPosition().z);
    CVector at = SeatOffset(car, partner);
    partner->m_bIsVisible = false;
    Attach(me, car, at);

    g_me.active = true;
    g_me.vehicle = networkCar->m_vehicleId;
    g_me.partner = networkPartner->m_pedId;
    g_me.partnerPed = partner;
    Send(true, g_me.vehicle, g_me.partner, at);
    CChat::AddMessage("{c7a6ff}[Car] {d6dce8}You're riding in a partner's place. F to get out.");
    logger::info("standing in for a partner at %.2f %.2f %.2f", at.x, at.y, at.z);
    return true;
}

void CStandIn::Process()
{
    if (CLocalPlayer::m_bIsHost || !CNetwork::m_bAuthenticated)
    {
        g_me.active = false;
        return;
    }
    CPlayerPed* me = FindPlayerPed(0);
    if (!me)
        return;
    bool focused = GetForegroundWindow() == RsGlobal.ps->window && !CChat::m_bInputActive;

    if (g_me.active)
    {
        CNetworkVehicle* car = CNetworkVehicleManager::GetVehicle(g_me.vehicle);
        bool partnerHere = g_me.partnerPed && CNetworkPedManager::GetPed(g_me.partnerPed) && car && car->m_pVehicle &&
                           g_me.partnerPed->m_nPedFlags.bInVehicle && g_me.partnerPed->m_pVehicle == car->m_pVehicle &&
                           g_me.partnerPed->m_fHealth > 0.0f;
        if (focused && ((GetAsyncKeyState('F') & 0x8000) || CPad::GetPad(0)->ExitVehicleJustDown()))
        {
            Stop("got out");
            g_noAutoUntil = GetTickCount() + 30000;
        }
        else if (!OnMission())
            Stop("the mission is over");
        else if (!partnerHere)
            Stop("the partner left the car");
        else if (CCutsceneMgr::ms_running)
            Stop("cutscene");
        else if (g_me.partnerPed->m_bIsVisible)
            g_me.partnerPed->m_bIsVisible = false;  // something showed them again
        return;
    }

    // on its own during missions: the host drives a car full of partners and we're on foot nearby
    CNetworkPlayer* host = Host();
    bool wanted = OnMission() && !CCutsceneMgr::ms_running && GetTickCount() > g_noAutoUntil && host && host->m_pPed &&
                  host->m_pPed->m_nPedFlags.bInVehicle && host->m_pPed->m_pVehicle &&
                  host->m_pPed->m_pVehicle->m_pDriver == host->m_pPed && !me->m_nPedFlags.bInVehicle &&
                  IsFull(host->m_pPed->m_pVehicle) && FindPartner(host->m_pPed->m_pVehicle) &&
                  (host->m_pPed->m_pVehicle->GetPosition() - me->GetPosition()).Magnitude() < 40.0f;
    if (!wanted)
    {
        g_fullSince = 0;
        return;
    }
    if (!g_fullSince)
        g_fullSince = GetTickCount();
    if (GetTickCount() - g_fullSince > 3000)
    {
        g_fullSince = 0;
        TryStart();
    }
}

void CStandIn::HandlePacket(Packets::Players::StandIn* packet)
{
    CNetworkPlayer* player = CNetworkPlayerManager::GetPlayer(packet->senderPlayerid);
    if (!player || !player->m_pPed)
        return;
    Remote& r = g_others[player];
    CNetworkVehicle* car = CNetworkVehicleManager::GetVehicle(packet->vehicleid);
    CNetworkPed* partner = CNetworkPedManager::GetPed(packet->pedid);

    if (packet->on)
    {
        if (!car || !car->m_pVehicle)
            return;
        if (partner && partner->m_pPed)
        {
            partner->m_pPed->m_bIsVisible = false;
            r.partnerPed = partner->m_pPed;
        }
        Attach(player->m_pPed, car->m_pVehicle, CVector(packet->x, packet->y, packet->z));
        r.active = true;
    }
    else
    {
        if (r.active)
            Command<Commands::DETACH_CHAR_FROM_CAR>(CPools::GetPedRef(player->m_pPed));
        if (r.partnerPed && CNetworkPedManager::GetPed(r.partnerPed))
            r.partnerPed->m_bIsVisible = true;
        r = Remote{};
    }
}

PACKET_HANDLER(ePacketType::STAND_IN, Packets::Players::StandIn* pStandIn)
{
    CStandIn::HandlePacket(pStandIn);
}
