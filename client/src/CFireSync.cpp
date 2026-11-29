#include "stdafx.h"
#include "CFireSync.h"
#include <CFireManager.h>
#include <CFire.h>

static bool s_bApplyingRemote = false;

static bool IsLocalPlayerEntity(CEntity* entity)
{
    CPlayerPed* local = FindPlayerPed(0);
    return entity && local && (entity == local || entity == local->m_pVehicle);
}

// CFireManager::StartFire(CVector point, float size, uchar, CEntity* creator, uint time, int8 generations, uchar)
static CFire* __fastcall CFireManager__StartFire_Point_Hook(CFireManager* This, SKIP_EDX, CVector point, float size,
    uint8_t a2, CEntity* creator, uint32_t time, int8_t generations, uint8_t a6)
{
    CFire* fire = plugin::CallMethodAndReturn<CFire*, 0x539F00, CFireManager*, CVector, float, uint8_t, CEntity*, uint32_t,
        int8_t, uint8_t>(This, point, size, a2, creator, time, generations, a6);

    if (fire && !s_bApplyingRemote && CNetwork::m_bAuthenticated && IsLocalPlayerEntity(creator))
    {
        Packets::World::FireUpdate packet{};
        packet.x = point.x, packet.y = point.y, packet.z = point.z;
        packet.size = size;
        packet.lifeMs = time;
        packet.generations = generations;
        GetPacketFactory().Send(packet);
    }
    return fire;
}

// CFireManager::ExtinguishPointWithWater(CVector point, float range, float strength), called by the
// fire extinguisher and the fire truck's water cannon
static bool __fastcall CFireManager__ExtinguishPointWithWater_Hook(
    CFireManager* This, SKIP_EDX, CVector point, float range, float strength)
{
    bool result = plugin::CallMethodAndReturn<bool, 0x5394C0, CFireManager*, CVector, float, float>(
        This, point, range, strength);

    // spraying calls this every frame: send a few per second at most, and only for real fires
    static unsigned int lastSent = 0;
    static CVector lastPoint;
    CPlayerPed* local = FindPlayerPed(0);
    if (result && !s_bApplyingRemote && CNetwork::m_bAuthenticated && local &&
        (local->GetPosition() - point).Magnitude() < 40.0f &&
        (GetTickCount() - lastSent > 250 || (point - lastPoint).Magnitude() > 2.0f))
    {
        lastSent = GetTickCount();
        lastPoint = point;
        Packets::World::FireUpdate packet{};
        packet.extinguish = true;
        packet.x = point.x, packet.y = point.y, packet.z = point.z;
        packet.size = range;
        packet.strength = strength;
        GetPacketFactory().Send(packet);
    }
    return result;
}

void CFireSync::InstallHooks()
{
    // every place the game starts a fire at a point
    for (int address : {0x53A544, 0x53B154, 0x56B9AA, 0x70765D, 0x70CB87, 0x70CC7C, 0x7373DA})
        patch::RedirectCall(address, CFireManager__StartFire_Point_Hook);

    patch::RedirectCall(0x72A36B, CFireManager__ExtinguishPointWithWater_Hook);
    patch::RedirectCall(0x73A1E1, CFireManager__ExtinguishPointWithWater_Hook);
}

void CFireSync::HandlePacket(Packets::World::FireUpdate* packet)
{
    CVector point(packet->x, packet->y, packet->z);
    s_bApplyingRemote = true;

    if (packet->extinguish)
    {
        plugin::CallMethodAndReturn<bool, 0x5394C0, CFireManager*, CVector, float, float>(
            &gFireManager, point, packet->size, packet->strength);
    }
    else
    {
        // explosions and molotovs are synced already and light their own fire, don't double it
        CFire* nearest = gFireManager.FindNearestFire(point, false, false);
        bool alreadyBurning = nearest && (nearest->m_vecPosition - point).Magnitude() < 1.5f;
        if (!alreadyBurning)
        {
            CEntity* creator = nullptr;
            if (auto player = CNetworkPlayerManager::GetPlayer(packet->senderPlayerid))
                creator = player->m_pPed;
            plugin::CallMethodAndReturn<CFire*, 0x539F00, CFireManager*, CVector, float, uint8_t, CEntity*, uint32_t,
                int8_t, uint8_t>(&gFireManager, point, packet->size, 1, creator, packet->lifeMs, packet->generations, 0);
        }
    }

    s_bApplyingRemote = false;
}
