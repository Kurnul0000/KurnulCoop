#include "stdafx.h"
#include "CSkinManager.h"
#include "Hooks/PedHooks.h"
#include <CCutsceneMgr.h>
#include <CClothes.h>
#include <CAnimManager.h>
#include <CKeyGen.h>
#include <CPedModelInfo.h>
#include <map>
#include <set>
#include <CAnimBlock.h>
#include <CAnimBlendAssocGroup.h>

static constexpr int SPECIAL_MODEL_FIRST = 290;  // SPECIAL01..SPECIAL10
static constexpr int SPECIAL_SLOTS = 10;

// which special slots we loaded story characters into (missions usually take the low ones,
// so we hand them out from the top)
static std::string g_specialSlotSkin[SPECIAL_SLOTS];

// How a launcher character should sound and move.
struct SkinProfile
{
    const char* skin;
    const char* voiceName;   // name the game's own special-voice table knows it by, or nullptr
    const char* voiceDonor;  // regular ped to borrow a voice from when the game has none for it
    // Walk style. Players can only use the player animation groups ("player", "fat" = fat,
    // "muscular"): ped walk cycles lack anims the player's on-foot task asks for, and the
    // game calls through a null pointer. nullptr = keep CJ's normal walk.
    const char* walk;
    bool female;
};

// Story characters. The ones with a voiceName really have their own lines in the game's audio
// (gang / girlfriend banks); the others get the closest regular voice.
static const SkinProfile g_profiles[] = {
    {"sweet", "sweet", nullptr, nullptr, false},
    {"smoke", "smoke", nullptr, "fat", false},
    {"smokev", "smokev", nullptr, "fat", false},
    {"ryder", "ryder", nullptr, nullptr, false},
    {"ryder2", "ryder2", nullptr, nullptr, false},
    {"cesar", "cesar", nullptr, nullptr, false},
    {"ogloc", "ogloc", nullptr, nullptr, false},
    {"tbone", "tbone", nullptr, "muscular", false},
    {"truth", "truth", nullptr, nullptr, false},
    {"wuzimu", "wuzimu", nullptr, nullptr, false},
    {"torino", "torino", nullptr, nullptr, false},
    {"jizzy", "jizzy", nullptr, nullptr, false},
    {"maccer", "macca", nullptr, nullptr, false},
    {"dwayne", "dwayne", nullptr, nullptr, false},
    {"bbthin", "bbthin", nullptr, nullptr, false},
    {"pulaski", "pulaski", nullptr, nullptr, false},
    {"cat", "cat", nullptr, nullptr, true},
    {"kendl", nullptr, "bfyri", nullptr, true},
    {"tenpen", nullptr, "lapd1", nullptr, false},
    {"hern", nullptr, "lapd1", nullptr, false},
    {"maddogg", nullptr, "bmydj", nullptr, false},
    {"jethro", nullptr, "wmyconb", nullptr, false},
    {"paul", nullptr, "wmyst", nullptr, false},
    {"rose", nullptr, "wmori", nullptr, false},
    {"claude", nullptr, "wmyst", nullptr, false},
    {"emmet", nullptr, "bmori", nullptr, false},
    {"andre", nullptr, "bmyst", nullptr, false},
    {"sindaco", nullptr, "wmori", nullptr, false},
    {"forelli", nullptr, "wmori", nullptr, false},
    {"suzie", nullptr, "dnmylc", nullptr, false},
    {"zero", nullptr, "wmygol1", nullptr, false},
};

static const SkinProfile* FindProfile(const std::string& skin)
{
    for (auto& p : g_profiles)
        if (skin == p.skin)
            return &p;
    return nullptr;
}

static int FindAnimGroup(const char* name)
{
    if (!name)
        return -1;
    for (int i = 0; i < CAnimManager::ms_numAnimAssocDefinitions; i++)
    {
        const char* group = CAnimManager::GetAnimGroupName(i);
        if (group && _stricmp(group, name) == 0)
            return i;
    }
    return -1;
}

struct Persona
{
    short voiceType = -1, voiceId = -1, gender = 0;
    int animGroup = -1;
};

// worked out once per skin and remembered
static Persona ResolvePersona(const std::string& skin, int modelIndex)
{
    static std::map<std::string, Persona> cache;
    auto it = cache.find(skin);
    if (it != cache.end())
        return it->second;

    Persona persona;
    const SkinProfile* profile = FindProfile(skin);

    // 1) the game's own table of story-character / girlfriend voices (0x4E4170)
    const char* voiceName = profile ? profile->voiceName : skin.c_str();
    if (voiceName)
    {
        // plain zeroed memory, the lookup only writes three shorts (0x92 type, 0x94 id, 0x96 gender)
        alignas(8) uint8_t probe[sizeof(CAEPedSpeechAudioEntity)]{};
        unsigned int hash = CKeyGen::GetUppercaseKey(voiceName);
        if (plugin::CallMethodAndReturn<bool, 0x4E4170, void*>(probe, hash))
        {
            persona.voiceType = *(short*)(probe + 0x92);
            persona.voiceId = *(short*)(probe + 0x94);
            persona.gender = *(short*)(probe + 0x96);
        }
    }

    // 2) otherwise a regular ped's voice: the donor, or the model itself for peds.ide characters
    if (persona.voiceType < 0)
    {
        int donor = modelIndex;
        if (profile && profile->voiceDonor)
        {
            char name[32];
            strncpy(name, profile->voiceDonor, sizeof(name) - 1);
            name[sizeof(name) - 1] = '\0';
            CModelInfo::GetModelInfo(name, &donor);
        }
        auto* info = donor > 0 ? (CPedModelInfo*)CModelInfo::GetModelInfo(donor) : nullptr;
        if (info && info->m_nPedAudioType >= 0 && info->m_nVoice1 >= 0)
        {
            persona.voiceType = info->m_nPedAudioType;
            persona.voiceId = info->m_nVoice1;
            persona.gender = (profile && profile->female) || info->m_nPedType == PED_TYPE_CIVFEMALE ||
                                     info->m_nPedType == PED_TYPE_PROSTITUTE ? 1 : 0;
        }
    }
    if (profile && profile->female)
        persona.gender = 1;

    // walk style
    persona.animGroup = FindAnimGroup(profile ? profile->walk : nullptr);

    logger::info("skin %s: voice type %d id %d %s, walk group %d", skin.c_str(), persona.voiceType, persona.voiceId,
        persona.gender ? "female" : "male", persona.animGroup);
    cache[skin] = persona;
    return persona;
}

// Walk groups like "fat" live in an animation file that's only streamed in when CJ actually gets
// fat. Switching to one before it's loaded makes the game look up a missing anim and crash, so
// request the block, keep a reference on it, and only report ready once the run anim is there.
static bool EnsureWalkGroupLoaded(int group)
{
    constexpr int IFP_RESOURCE_FIRST = 25575;  // streaming ids of the anim blocks start here

    const char* blockName = CAnimManager::ms_aAnimAssocDefinitions[group].blockName;
    int block = CAnimManager::GetAnimationBlockIndex(blockName);
    if (block < 0)
        return false;

    if (!CAnimManager::ms_aAnimBlocks[block].bLoaded)
    {
        CStreaming::RequestModel(IFP_RESOURCE_FIRST + block, GAME_REQUIRED | KEEP_IN_MEMORY);
        return false;
    }

    static std::set<int> referenced;
    if (!referenced.count(block))
    {
        CAnimManager::AddAnimBlockRef(block);  // keep it, the streamer would drop it otherwise
        referenced.insert(block);
    }

    // the group's anim table is built when its block loads; without it the game indexes off null
    const CAnimBlendAssocGroup& assoc = CAnimManager::ms_aAnimAssocGroups[group];
    return assoc.m_pAssociations != nullptr && assoc.m_nNumAnimations > 1;
}

// voice (lines + pain sounds) and walk style, put back whenever the game resets them
static void ApplyPersona(CPlayerPed* ped, const std::string& skin)
{
    Persona p = ResolvePersona(skin, ped->m_nModelIndex);
    if (p.voiceType >= 0 && (ped->m_pedSpeech.m_nVoiceType != p.voiceType || ped->m_pedSpeech.m_nVoiceID != p.voiceId))
    {
        ped->m_pedSpeech.m_nVoiceType = p.voiceType;
        ped->m_pedSpeech.m_nVoiceID = p.voiceId;
        ped->m_pedSpeech.m_nVoiceGender = p.gender;
    }
    if (p.animGroup >= 0 && ped->m_nAnimGroup != (unsigned int)p.animGroup && EnsureWalkGroupLoaded(p.animGroup))
    {
        ped->m_nAnimGroup = p.animGroup;  // the next walk / run / idle picks it up
    }
}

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
    // switching models in a car confuses the seat tasks, wait until on foot
    // (m_pVehicle alone isn't enough: it keeps pointing at the last car after getting out)
    if (!ped || (ped->m_pVehicle && ped->m_nPedFlags.bInVehicle))
        return false;

    int model = ResolveModel(skin);
    if (model == -1)
        return false;  // still loading
    if (model == -2)
        model = 0;

    if (ped->m_nModelIndex != model)
    {
        if (playerIndex != 0)
            logger::info("player slot %d now uses skin %s (model %d)", playerIndex, skin.c_str(), model);
        Command<Commands::SET_PLAYER_MODEL>(playerIndex, model);
        if (model == 0)
            CClothes::RebuildPlayer(ped, false);  // back to CJ: put his clothes back on
    }

    if (model != 0)
        ApplyPersona(ped, skin);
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
