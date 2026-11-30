#include "stdafx.h"
#include "CMissionCoop.h"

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
}  // namespace

void CMissionCoop::InstallHooks()
{
    Handler* table = reinterpret_cast<Handler*>(0x8A6168);
    g_original1300 = table[13];
    patch::SetPointer(reinterpret_cast<uintptr_t>(&table[13]), reinterpret_cast<void*>(&Commands1300));
    patch::RedirectCall(0x48D07E, DamagedBy_UpdateCompareFlag);
}
