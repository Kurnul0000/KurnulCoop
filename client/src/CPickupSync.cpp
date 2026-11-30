#include "stdafx.h"
#include "CPickupSync.h"
#include <CPickups.h>
#include <CPickup.h>
#include <CTimer.h>

static bool s_bApplyingRemote = false;

static void ReportLocalPickup(CPickup* pickup, const CVector& pos, short model)
{
    Packets::World::PickupCollected packet{};
    packet.index = (uint16_t)(pickup - CPickups::aPickUps);
    packet.model = model;
    packet.x = pos.x;
    packet.y = pos.y;
    packet.z = pos.z;
    packet.removed = pickup->m_nPickupType == PICKUP_NONE;
    if (!packet.removed && pickup->m_nFlags.bDisabled && pickup->m_nRegenerationTime > CTimer::m_snTimeInMilliseconds)
        packet.regenMs = pickup->m_nRegenerationTime - CTimer::m_snTimeInMilliseconds;
    GetPacketFactory().Send(packet);
}

// CPickups::Update calls CPickup::Update for each pickup; it returns true when this frame took it
static bool __fastcall CPickup__Update_Hook(CPickup* This, SKIP_EDX, CPlayerPed* ped, CVehicle* vehicle, int playerId)
{
    bool wasAvailable = This->m_nPickupType != PICKUP_NONE && !This->m_nFlags.bDisabled;
    CVector pos = This->GetPosn();
    short model = This->m_nModelIndex;

    bool taken = This->Update(ped, vehicle, playerId);

    if (taken && wasAvailable && !s_bApplyingRemote && CNetwork::m_bAuthenticated)
        ReportLocalPickup(This, pos, model);
    return taken;
}

void CPickupSync::InstallHooks()
{
    patch::RedirectCall(0x45902E, CPickup__Update_Hook);  // in CPickups::Update, player 1
    patch::RedirectCall(0x459095, CPickup__Update_Hook);  // in CPickups::Update, player 2
}

static CPickup* FindMatching(const Packets::World::PickupCollected* p)
{
    CVector pos(p->x, p->y, p->z);
    auto matches = [&](CPickup& pickup)
    {
        return pickup.m_nPickupType != PICKUP_NONE && pickup.m_nModelIndex == p->model &&
               (pickup.GetPosn() - pos).Magnitude() < 1.0f;
    };

    if (p->index < MAX_NUM_PICKUPS && matches(CPickups::aPickUps[p->index]))
        return &CPickups::aPickUps[p->index];

    // pickups made by scripts can sit in a different slot on each PC
    for (unsigned int i = 0; i < MAX_NUM_PICKUPS; i++)
    {
        if (matches(CPickups::aPickUps[i]))
            return &CPickups::aPickUps[i];
    }
    return nullptr;
}

void CPickupSync::HandlePacket(Packets::World::PickupCollected* packet)
{
    CPickup* pickup = FindMatching(packet);
    if (!pickup || pickup->m_nFlags.bDisabled)
        return;

    s_bApplyingRemote = true;

    // A mission pickup another player took counts as collected for the mission script too
    // (HAS_PICKUP_BEEN_COLLECTED reads this list), or the mission would wait for it forever.
    int index = (int)(pickup - CPickups::aPickUps);
    CPickups::aPickUpsCollected[CPickups::CollectedPickUpIndex] = CPickups::GetUniquePickupIndex(index);
    CPickups::CollectedPickUpIndex = (CPickups::CollectedPickUpIndex + 1) % 20;

    if (packet->removed)
    {
        // collectibles count for everyone (the game shows the "x of 50" message and pays out too)
        if (packet->model == MODEL_CJ_HORSE_SHOE)
            CPickups::PickedUpHorseShoe();
        else if (packet->model == MODEL_CJ_OYSTER || packet->model == MODEL_CJ_OYSTER_2)
            CPickups::PickedUpOyster();
        pickup->Remove();
    }
    else
    {
        pickup->m_nFlags.bDisabled = true;
        pickup->m_nRegenerationTime = CTimer::m_snTimeInMilliseconds + (packet->regenMs ? packet->regenMs : 30000);
        pickup->GetRidOfObjects();
    }
    s_bApplyingRemote = false;
}
