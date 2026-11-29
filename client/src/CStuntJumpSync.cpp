#include "stdafx.h"
#include "CStuntJumpSync.h"
#include <CStats.h>

// CStuntJumpManager isn't in plugin-sdk. Layout checked against the 1.0 US exe (0x49C490):
// a CPool of 0x44 byte jumps, start area box first, reward at +0x3C, done flag at +0x40.
namespace
{
struct JumpPool
{
    uint8_t* objects;
    uint8_t* flags;  // bit 7 set = empty slot
    int size;
};

constexpr uintptr_t POOL_PTR = 0xA9A888;
constexpr uintptr_t NUM_COMPLETED = 0xA9A8A0;
constexpr uintptr_t NUM_JUMPS = 0xA9A89C;
constexpr int JUMP_SIZE = 0x44;
constexpr int DONE_OFFSET = 0x40;
constexpr unsigned short STAT_ID_UNIQUE_JUMPS = 0x91;  // STAT_UNIQUE_JUMPS_DONE
constexpr int MAX_JUMPS = 256;

JumpPool* Pool()
{
    return *(JumpPool**)POOL_PTR;
}

bool IsValid(JumpPool* pool, int i)
{
    return pool && i >= 0 && i < pool->size && i < MAX_JUMPS && !(pool->flags[i] & 0x80);
}

uint8_t* Jump(JumpPool* pool, int i)
{
    return pool->objects + i * JUMP_SIZE;
}

bool g_known[MAX_JUMPS];
bool g_initialised = false;
}  // namespace

void CStuntJumpSync::Process()
{
    static unsigned int lastCheck = 0;
    if (GetTickCount() - lastCheck < 500)
        return;
    lastCheck = GetTickCount();

    JumpPool* pool = Pool();
    if (!pool)
        return;

    for (int i = 0; i < pool->size && i < MAX_JUMPS; i++)
    {
        bool done = IsValid(pool, i) && Jump(pool, i)[DONE_OFFSET];
        if (!g_initialised)
        {
            g_known[i] = done;  // whatever the save already had, nothing to announce
            continue;
        }
        if (done && !g_known[i])
        {
            g_known[i] = true;
            const float* start = (const float*)Jump(pool, i);
            Packets::World::StuntJumpDone packet{};
            packet.index = (uint16_t)i;
            packet.x = start[0], packet.y = start[1], packet.z = start[2];
            GetPacketFactory().Send(packet);
        }
    }
    g_initialised = true;
}

void CStuntJumpSync::HandlePacket(Packets::World::StuntJumpDone* packet)
{
    JumpPool* pool = Pool();
    int i = packet->index;
    if (!IsValid(pool, i))
        return;

    const float* start = (const float*)Jump(pool, i);
    if (fabsf(start[0] - packet->x) > 1.0f || fabsf(start[1] - packet->y) > 1.0f || fabsf(start[2] - packet->z) > 1.0f)
        return;  // different jump list, don't touch anything

    uint8_t& done = Jump(pool, i)[DONE_OFFSET];
    g_known[i] = true;
    if (done)
        return;

    done = 1;
    *(int*)NUM_COMPLETED += 1;
    CStats::IncrementStat(STAT_ID_UNIQUE_JUMPS, 1.0f);

    std::string who = "Someone";
    if (auto player = CNetworkPlayerManager::GetPlayer(packet->senderPlayerid))
        who = player->GetName();
    CChat::AddMessage("{c7a6ff}[Stunt] {d6dce8}%s landed a unique stunt jump (%d of %d)", who.c_str(),
        *(int*)NUM_COMPLETED, *(int*)NUM_JUMPS);
}
