#include "stdafx.h"
#include "CProgressSync.h"
#include "CCutsceneRoam.h"
#include <CCutsceneMgr.h>
#include <CWeaponInfo.h>
#include <CStats.h>

static constexpr DWORD SEND_EVERY_MS = 10000;
static constexpr DWORD RESTORE_DELAY_MS = 2500;    // let the join spawn settle before moving the player
static constexpr DWORD NO_SAVE_WAIT_MS = 10000;   // nothing came back by then: a first-time player

static const uint16_t SAVED_STATS[] = {
    STAT_PISTOL_SKILL, STAT_SILENCED_PISTOL_SKILL, STAT_DESERT_EAGLE_SKILL, STAT_SHOTGUN_SKILL,
    STAT_SAWN_OFF_SHOTGUN_SKILL, STAT_COMBAT_SHOTGUN_SKILL, STAT_MACHINE_PISTOL_SKILL, STAT_SMG_SKILL,
    STAT_AK_47_SKILL, STAT_M4_SKILL, STAT_RIFLE_SKILL,
    STAT_FAT, STAT_STAMINA, STAT_MUSCLE, STAT_MAX_HEALTH, STAT_SEX_APPEAL, STAT_RESPECT, STAT_GAMBLING,
    STAT_DRIVING_SKILL, STAT_FLYING_SKILL, STAT_LUNG_CAPACITY, STAT_BIKE_SKILL, 230 /* cycling skill */};

static bool s_bWasAuthenticated = false;
static DWORD s_nAuthenticatedAt = 0;
static bool s_bHavePending = false;
static bool s_bSettled = false;  // restored, or there was nothing to restore: safe to start saving
static DWORD s_nLastSend = 0;
static Packets::Players::PlayerProgress s_pending{};

static void Collect(CPlayerPed* ped, Packets::Players::PlayerProgress& out)
{
    CVector pos = ped->GetPosition();
    out.x = pos.x, out.y = pos.y, out.z = pos.z;
    out.heading = ped->m_fCurrentRotation;
    out.area = (uint8_t)ped->m_nAreaCode;
    out.health = ped->m_fHealth;
    out.armour = ped->m_fArmour;
    out.money = CWorld::Players[0].m_nMoney;

    out.weaponCount = 0;
    for (int slot = 0; slot < Packets::Players::PlayerProgress::MAX_WEAPONS; slot++)
    {
        const CWeapon& weapon = ped->m_aWeapons[slot];
        if (weapon.m_eWeaponType == WEAPON_UNARMED || (weapon.m_nTotalAmmo == 0 && weapon.m_eWeaponType >= WEAPON_PISTOL))
            continue;
        out.weapons[out.weaponCount].type = (uint8_t)weapon.m_eWeaponType;
        out.weapons[out.weaponCount].ammo = weapon.m_nTotalAmmo;
        out.weaponCount++;
    }

    out.statCount = 0;
    for (uint16_t stat : SAVED_STATS)
    {
        if (out.statCount >= Packets::Players::PlayerProgress::MAX_STATS)
            break;
        out.stats[out.statCount].id = stat;
        out.stats[out.statCount].value = CStats::GetStatValue(stat);
        out.statCount++;
    }
}

static void Apply(CPlayerPed* ped, const Packets::Players::PlayerProgress& p)
{
    for (int i = 0; i < p.statCount; i++)
        CStats::SetStatValue(p.stats[i].id, p.stats[i].value);

    CWorld::Players[0].m_nMoney = p.money;
    CWorld::Players[0].m_nDisplayMoney = p.money;

    // weapon models have to be loaded before a ped can hold them
    for (int i = 0; i < p.weaponCount; i++)
    {
        CWeaponInfo* info = CWeaponInfo::GetWeaponInfo((eWeaponType)p.weapons[i].type, 1);
        if (info && info->m_nModelId1 > 0)
            CStreaming::RequestModel(info->m_nModelId1, GAME_REQUIRED);
        if (info && info->m_nModelId2 > 0)
            CStreaming::RequestModel(info->m_nModelId2, GAME_REQUIRED);
    }
    CStreaming::LoadAllRequestedModels(false);

    ped->ClearWeapons();
    for (int i = 0; i < p.weaponCount; i++)
    {
        if (p.weapons[i].type > WEAPON_UNARMED && p.weapons[i].type <= WEAPON_PARACHUTE)
            ped->GiveWeapon((eWeaponType)p.weapons[i].type, p.weapons[i].ammo, true);
    }
    ped->SetCurrentWeapon(0);

    // During the host's mission the player belongs next to the host, not where they last saved
    bool onMission = CTheScripts::OnAMissionFlag && CTheScripts::ScriptSpace[CTheScripts::OnAMissionFlag];
    if (!onMission)
    {
        int pedRef = CPools::GetPedRef(ped);
        if (ped->m_pVehicle && ped->m_nPedFlags.bInVehicle)
            Command<Commands::WARP_CHAR_FROM_CAR_TO_COORD>(pedRef, p.x, p.y, p.z);
        Command<Commands::SET_AREA_VISIBLE>((int)p.area);
        Command<Commands::SET_CHAR_AREA_VISIBLE>(pedRef, (int)p.area);
        CVector target(p.x, p.y, p.z);
        CStreaming::LoadScene(&target);
        ped->Teleport(CVector(p.x, p.y, p.z), false);
        ped->m_fCurrentRotation = ped->m_fAimingRotation = p.heading;
        ped->SetHeading(p.heading);
    }

    ped->m_fHealth = p.health > 1.0f ? p.health : 100.0f;
    ped->m_fArmour = p.armour;

    logger::info("restored saved progress: %.1f %.1f %.1f area %d%s, %d weapons, $%d", p.x, p.y, p.z, p.area,
        onMission ? " (position kept: the host is on a mission)" : "", p.weaponCount, p.money);
    CChat::AddMessage("{d6dce8}Welcome back, your progress was loaded.");
}

void CProgressSync::HandlePacket(Packets::Players::PlayerProgress* packet)
{
    if (CLocalPlayer::m_bIsHost)
        return;  // the host plays from their game save
    s_pending = *packet;
    s_bHavePending = true;
}

void CProgressSync::Process()
{
    DWORD now = GetTickCount();

    if (!CNetwork::m_bAuthenticated)
    {
        s_bWasAuthenticated = false;
        s_bHavePending = false;
        s_bSettled = false;
        return;
    }
    if (!s_bWasAuthenticated)
    {
        s_bWasAuthenticated = true;
        s_nAuthenticatedAt = now;
    }

    if (CLocalPlayer::m_bIsHost)
        return;

    CPlayerPed* ped = FindPlayerPed(0);
    if (!ped)
        return;

    if (!s_bSettled)
    {
        // never in the middle of a cutscene or scene: putting the player back where they were
        // also switches the visible area, which left the cutscene dark on this screen
        if (CCutsceneMgr::ms_running || CCutsceneMgr::ms_cutsceneLoadStatus != 0 || CCutsceneRoam::IsWatchingFromOutside())
            return;
        if (s_bHavePending && now - s_nAuthenticatedAt >= RESTORE_DELAY_MS)
        {
            Apply(ped, s_pending);
            s_bHavePending = false;
            s_bSettled = true;
            s_nLastSend = now;
        }
        else if (!s_bHavePending && now - s_nAuthenticatedAt >= NO_SAVE_WAIT_MS)
        {
            s_bSettled = true;
        }
        return;
    }

    // don't save a dead or busted player, or the middle of a cutscene
    if (ped->m_fHealth <= 0.0f || ped->m_ePedState == PEDSTATE_DIE || ped->m_ePedState == PEDSTATE_DEAD ||
        ped->m_ePedState == PEDSTATE_ARRESTED || CCutsceneMgr::ms_running)
        return;

    if (now - s_nLastSend < SEND_EVERY_MS)
        return;
    s_nLastSend = now;

    Packets::Players::PlayerProgress packet{};
    Collect(ped, packet);
    GetPacketFactory().Send(packet);
}
