#include "stdafx.h"
#include "CPlayerAnimSync.h"
#include <CAnimManager.h>
#include <CAnimBlendAssociation.h>
#include <CAnimBlendStaticAssociation.h>
#include <CAnimBlendHierarchy.h>
#include <CAnimBlock.h>
#include <CStreaming.h>
#include <unordered_map>

// Idle animations (CJ stretching, checking the time...), skydiving and the parachute are played on
// a player by their own game only: the idle ones by the on-foot code, the others by the parachute
// script. Each game sends which of those its player is playing and whether the parachute is on;
// the others play the same animation on that player and attach a parachute to them.

namespace
{
constexpr int IFP_MODEL_BASE = 25575;  // streaming index of the first animation file

// Animations are named by their file (animation block) and their place in it, which works for
// the idle ones and for the ones the parachute script plays straight from its file alike.
struct Blocks
{
    int playIdles = -1, parachute = -1, ped = -1;
    CAnimBlendHierarchy* skydive[3]{};  // ped-file skydive animations the parachute script uses
    bool found = false;
} g;

void FindBlocks()
{
    if (g.found)
        return;
    g.playIdles = CAnimManager::GetAnimationBlockIndex("playidles");
    g.parachute = CAnimManager::GetAnimationBlockIndex("parachute");
    g.ped = CAnimManager::GetAnimationBlockIndex("ped");
    if (g.ped >= 0)
    {
        const char* names[3] = {"FALL_SKYDIVE", "FALL_SKYDIVE_ACCEL", "FALL_FALL"};
        for (int i = 0; i < 3; i++)
            g.skydive[i] = CAnimManager::GetAnimation(names[i], &CAnimManager::ms_aAnimBlocks[g.ped]);
    }
    g.found = true;
    logger::info("player anims: idle file %d, parachute file %d, ped file %d", g.playIdles, g.parachute, g.ped);
}

bool IsMirrored(const CAnimBlendAssociation* assoc)
{
    CAnimBlendHierarchy* h = assoc->m_pHierarchy;
    if (!h)
        return false;
    if (h->m_nAnimBlockId >= 0 && (h->m_nAnimBlockId == g.playIdles || h->m_nAnimBlockId == g.parachute))
        return true;
    for (auto* sky : g.skydive)
        if (sky && h == sky)
            return true;
    return false;
}

// which file and which animation in it
bool Encode(const CAnimBlendAssociation* assoc, int& block, int& index)
{
    CAnimBlendHierarchy* h = assoc->m_pHierarchy;
    block = h == g.skydive[0] || h == g.skydive[1] || h == g.skydive[2] ? g.ped : h->m_nAnimBlockId;
    if (block < 0)
        return false;
    index = (int)(h - CAnimManager::ms_aAnimations) - CAnimManager::ms_aAnimBlocks[block].startAnimation;
    return index >= 0 && index < CAnimManager::ms_aAnimBlocks[block].animationCount;
}

// the mirrored animation the ped is mostly showing, or nullptr
CAnimBlendAssociation* CurrentMirrored(CPed* ped)
{
    if (!ped || !ped->m_pRwClump)
        return nullptr;
    CAnimBlendAssociation* best = nullptr;
    for (auto* a = RpAnimBlendClumpGetFirstAssociation(ped->m_pRwClump); a; a = RpAnimBlendGetNextAssociation(a))
    {
        if (IsMirrored(a) && a->m_fBlendAmount > 0.3f && (!best || a->m_fBlendAmount > best->m_fBlendAmount))
            best = a;
    }
    return best;
}

bool HasParachuteOn(CPed* ped)
{
    for (int i = 0; i < CPools::ms_pObjectPool->m_nSize; i++)
    {
        CObject* obj = CPools::ms_pObjectPool->GetAt(i);
        if (obj && obj->m_nModelIndex == MODEL_PARACHUTE && obj->m_pAttachedTo == ped)
            return true;
    }
    return false;
}

bool EnsureBlockLoaded(int block)
{
    if (block < 0 || block >= 180)
        return false;
    if (!CAnimManager::ms_aAnimBlocks[block].bLoaded)
    {
        CStreaming::RequestModel(IFP_MODEL_BASE + block, GAME_REQUIRED);
        CStreaming::LoadAllRequestedModels(false);
    }
    return CAnimManager::ms_aAnimBlocks[block].bLoaded;
}

// what each other player is showing here
struct Shown
{
    CAnimBlendHierarchy* anim = nullptr;
    int parachute = 0;  // object handle, 0 = none
};
std::unordered_map<CNetworkPlayer*, Shown> g_shown;

void SetParachute(CNetworkPlayer* player, Shown& shown, bool on)
{
    CPed* ped = player->m_pPed;
    if (on && !shown.parachute && ped)
    {
        CStreaming::RequestModel(MODEL_PARACHUTE, GAME_REQUIRED);
        CStreaming::LoadAllRequestedModels(false);
        CVector p = ped->GetPosition();
        Command<Commands::CREATE_OBJECT>(MODEL_PARACHUTE, p.x, p.y, p.z, &shown.parachute);
        if (shown.parachute)
            Command<Commands::ATTACH_OBJECT_TO_CHAR>(shown.parachute, CPools::GetPedRef(ped), 0.0f, 0.0f, 0.0f, 0.0f,
                0.0f, 0.0f);
    }
    else if (!on && shown.parachute)
    {
        if (CPools::GetObject(shown.parachute))
            Command<Commands::DELETE_OBJECT>(shown.parachute);
        shown.parachute = 0;
    }
}
}  // namespace

void CPlayerAnimSync::Process()
{
    if (!CNetwork::m_bAuthenticated)
        return;
    FindBlocks();

    // ours
    CPlayerPed* me = FindPlayerPed(0);
    if (!me)
        return;
    CAnimBlendAssociation* anim = CurrentMirrored(me);
    int group = -1, animId = -1;
    if (!anim || !Encode(anim, group, animId))
        group = -1, animId = -1;
    bool parachute = HasParachuteOn(me);

    static int s_group = -1, s_animId = -1;
    static bool s_parachute = false;
    static DWORD s_lastSent = 0;
    bool changed = group != s_group || animId != s_animId || parachute != s_parachute;
    bool refresh = (group >= 0 || parachute) && GetTickCount() - s_lastSent > 2000;  // late joiners
    if (changed || refresh)
    {
        Packets::Players::PlayerAnim packet{};
        packet.group = (int16_t)group;
        packet.animId = (int16_t)animId;
        packet.parachute = parachute;
        GetPacketFactory().Send(packet);
        s_group = group, s_animId = animId, s_parachute = parachute;
        s_lastSent = GetTickCount();
    }

    // players who left
    for (auto it = g_shown.begin(); it != g_shown.end();)
    {
        bool present = false;
        for (auto* p : CNetworkPlayerManager::m_pPlayers)
            present = present || p == it->first;
        if (!present)
        {
            if (it->second.parachute && CPools::GetObject(it->second.parachute))
                Command<Commands::DELETE_OBJECT>(it->second.parachute);
            it = g_shown.erase(it);
        }
        else
            ++it;
    }
}

void CPlayerAnimSync::HandlePacket(Packets::Players::PlayerAnim* packet)
{
    // packet->group = animation file, packet->animId = the animation's place in it
    CNetworkPlayer* player = CNetworkPlayerManager::GetPlayer(packet->senderPlayerid);
    if (!player || !player->m_pPed || !player->m_pPed->m_pRwClump)
        return;
    FindBlocks();
    Shown& shown = g_shown[player];
    RpClump* clump = player->m_pPed->m_pRwClump;

    CAnimBlendHierarchy* wanted = nullptr;
    if (packet->group >= 0 && packet->animId >= 0 && EnsureBlockLoaded(packet->group) &&
        packet->animId < CAnimManager::ms_aAnimBlocks[packet->group].animationCount)
        wanted = &CAnimManager::ms_aAnimations[CAnimManager::ms_aAnimBlocks[packet->group].startAnimation + packet->animId];

    if (wanted != shown.anim)
    {
        // let the old one go
        if (shown.anim)
        {
            for (auto* a = RpAnimBlendClumpGetFirstAssociation(clump); a; a = RpAnimBlendGetNextAssociation(a))
                if (a->m_pHierarchy == shown.anim)
                    a->m_fBlendDelta = -4.0f;
        }
        shown.anim = nullptr;
        if (wanted)
        {
            // the idle ones play once, skydiving and the parachute loop until told otherwise
            int flags = ANIMATION_STARTED | (packet->group == g.playIdles ? 0 : ANIMATION_LOOPED);
            CAnimManager::BlendAnimation(clump, wanted, flags, 4.0f);
            shown.anim = wanted;
        }
    }

    SetParachute(player, shown, packet->parachute);
}

PACKET_HANDLER(ePacketType::PLAYER_ANIM, Packets::Players::PlayerAnim* pPlayerAnim)
{
    CPlayerAnimSync::HandlePacket(pPlayerAnim);
}
