#include "stdafx.h"
#include "CSkinManager.h"
#include "Hooks/PedHooks.h"
#include <CCutsceneMgr.h>
#include <CClothes.h>

static constexpr int SPECIAL_MODEL_FIRST = 290;  // SPECIAL01..SPECIAL10
static constexpr int SPECIAL_SLOTS = 10;

// which special slots we loaded story characters into (missions usually take the low ones,
// so we hand them out from the top)
static std::string g_specialSlotSkin[SPECIAL_SLOTS];

static std::string Upper(std::string s)
{
    for (char& c : s)
        c = (char)toupper((unsigned char)c);
    return s;
}

// CJ's look is built from clothing pieces. If the game rebuilds that onto a player who wears another
// model, CJ's clothes end up on the other skeleton and the body gets torn apart, so only let it
// run for players that are actually CJ.
static bool __cdecl CClothes_ShouldRebuildPlayer(CPlayerPed* player)
{
    return player && player->m_nModelIndex == 0;
}

static void __declspec(naked) CClothes__RebuildPlayer_Hook()
{
    __asm
    {
        mov eax, [esp + 4]
        push eax
        call CClothes_ShouldRebuildPlayer
        add esp, 4
        test al, al
        jz skip

        push esi            // the 5 bytes we overwrote at 0x5A82C0
        mov esi, [esp + 8]
        push 0x5A82C5
        ret

    skip:
        ret
    }
}

void CSkinManager::InstallHooks()
{
    patch::RedirectJump(0x5A82C0, CClothes__RebuildPlayer_Hook);  // CClothes::RebuildPlayer
}

void CSkinManager::SetLocalSkin(const std::string& skin)
{
    LocalSkin() = skin.empty() ? "cj" : skin;
}

void CSkinManager::SendLocalSkin()
{
    Packets::Players::PlayerSkin packet{};
    strncpy(packet.skin, LocalSkin().c_str(), Config::MAX_SKIN_NAME_LENGTH);
    GetPacketFactory().Send(packet);
}

int CSkinManager::ResolveModel(const std::string& skin)
{
    if (skin.empty() || skin == "cj")
        return 0;

    // a regular ped from peds.ide?
    int index = -1;
    char name[32];
    strncpy(name, skin.c_str(), sizeof(name) - 1);
    name[sizeof(name) - 1] = '\0';
    if (CModelInfo::GetModelInfo(name, &index) && index > 0 && index < SPECIAL_MODEL_FIRST)
    {
        if (CStreaming::ms_aInfoForModel[index].m_nLoadState != LOADSTATE_LOADED)
        {
            CStreaming::RequestModel(index, GAME_REQUIRED | KEEP_IN_MEMORY);
            return -1;
        }
        return index;
    }

    // a story character: find it in a special slot, or load it into a free one
    std::string upper = Upper(skin).substr(0, 7);
    for (int slot = SPECIAL_SLOTS - 1; slot >= 0; slot--)
    {
        if (upper == PedHooks::ms_aszLoadedSpecialModels[slot])
        {
            int model = SPECIAL_MODEL_FIRST + slot;
            return CStreaming::ms_aInfoForModel[model].m_nLoadState == LOADSTATE_LOADED ? model : -1;
        }
    }

    for (int slot = SPECIAL_SLOTS - 1; slot >= 0; slot--)
    {
        int model = SPECIAL_MODEL_FIRST + slot;
        bool free = PedHooks::ms_aszLoadedSpecialModels[slot][0] == '\0' ||
                    CStreaming::ms_aInfoForModel[model].m_nLoadState == LOADSTATE_NOT_LOADED;
        if (free && g_specialSlotSkin[slot].empty())
        {
            g_specialSlotSkin[slot] = skin;
            CStreaming::RequestSpecialChar(slot, skin.c_str(), GAME_REQUIRED | KEEP_IN_MEMORY);
            return -1;
        }
    }
    return -2;  // every slot is busy with mission characters, stay CJ for now
}

bool CSkinManager::Apply(CPlayerPed* ped, int playerIndex, const std::string& skin)
{
    if (!ped || ped->m_pVehicle)
        return false;  // switching models in a car confuses the seat tasks, wait until on foot

    int model = ResolveModel(skin);
    if (model == -1)
        return false;  // still loading
    if (model == -2)
        model = 0;

    if (ped->m_nModelIndex == model)
        return true;

    Command<Commands::SET_PLAYER_MODEL>(playerIndex, model);
    if (model == 0)
        CClothes::RebuildPlayer(ped, false);  // back to CJ: put his clothes back on
    return true;
}

void CSkinManager::Process()
{
    // the game owns the player during cutscenes and puts CJ back afterwards
    if (CCutsceneMgr::ms_running)
        return;

    static unsigned int lastCheck = 0;
    if (GetTickCount() - lastCheck < 250)
        return;
    lastCheck = GetTickCount();

    if (CPlayerPed* local = FindPlayerPed(0))
        Apply(local, 0, LocalSkin());

    for (auto* player : CNetworkPlayerManager::m_pPlayers)
    {
        if (player->m_pPed && !player->m_sSkin.empty())
            Apply(player->m_pPed, player->m_nSlot + 2, player->m_sSkin);
    }

    // let go of story characters nobody uses anymore
    for (int slot = 0; slot < SPECIAL_SLOTS; slot++)
    {
        if (g_specialSlotSkin[slot].empty())
            continue;
        bool used = g_specialSlotSkin[slot] == LocalSkin();
        for (auto* player : CNetworkPlayerManager::m_pPlayers)
            used = used || g_specialSlotSkin[slot] == player->m_sSkin;
        if (!used)
            g_specialSlotSkin[slot].clear();
    }
}
