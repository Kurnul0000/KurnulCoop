#include "stdafx.h"
#include "CPoolWatch.h"
#include <tlhelp32.h>

// KURNULCOOP_POOLWATCH=1: hardware write breakpoints on the vehicle pool pointer and the pool's
// own fields, on every thread of the game. Whatever writes there gets logged with its address and
// the return addresses found on the stack. For tracking down memory being overwritten.

static uintptr_t s_watch[4];
static int s_nWatch = 0;
static uintptr_t s_dllBase = 0, s_dllEnd = 0;
static volatile LONG s_nFirstFreeHits = 0;  // proof the breakpoints fire at all

static void LogStack(const CONTEXT* ctx)
{
    const uint32_t* sp = reinterpret_cast<const uint32_t*>(ctx->Esp);
    char line[512];
    int len = snprintf(line, sizeof(line), "  stack:");
    for (int i = 0; i < 96 && len < (int)sizeof(line) - 16; i++)
    {
        uint32_t v = sp[i];
        bool game = v >= 0x401000 && v < 0x857000;
        bool dll = v >= s_dllBase && v < s_dllEnd;
        if (game)
            len += snprintf(line + len, sizeof(line) - len, " %08X", v);
        else if (dll)
            len += snprintf(line + len, sizeof(line) - len, " dll+%X", (unsigned)(v - s_dllBase));
    }
    logger::info("%s", line);
}

static LONG CALLBACK Handler(EXCEPTION_POINTERS* e)
{
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_SINGLE_STEP)
        return EXCEPTION_CONTINUE_SEARCH;
    CONTEXT* ctx = e->ContextRecord;
    DWORD hit = ctx->Dr6 & 0xF;
    if (!hit)
        return EXCEPTION_CONTINUE_SEARCH;

    for (int i = 0; i < s_nWatch; i++)
    {
        if (hit & (1u << i))
        {
            if (i == 3)
            {
                // m_nFirstFree changes all the time; only a value outside the pool is interesting
                InterlockedIncrement(&s_nFirstFreeHits);
                int value = *reinterpret_cast<int*>(s_watch[3]);
                int size = *reinterpret_cast<int*>(s_watch[3] - 4);
                if (value >= -1 && value < size)
                    continue;
            }
            uintptr_t eip = ctx->Eip;
            bool dll = eip >= s_dllBase && eip < s_dllEnd;
            if (i == 3 && ctx->Eip == 0x6E2DBF)
            {
                // inside the vehicle operator delete: [esp] = caller's esi, [esp+8] = the pointer freed
                const uint32_t* sp = reinterpret_cast<const uint32_t*>(ctx->Esp);
                logger::info("POOLWATCH operator delete(%08X), pool objects %08X", sp[2],
                    *reinterpret_cast<uint32_t*>(s_watch[1]));
            }
            logger::info("POOLWATCH write to %08X (now %08X) by %s%X thread %u", (unsigned)s_watch[i],
                *reinterpret_cast<uint32_t*>(s_watch[i]), dll ? "dll+" : "", (unsigned)(dll ? eip - s_dllBase : eip),
                (unsigned)GetCurrentThreadId());
            LogStack(ctx);
        }
    }
    ctx->Dr6 = 0;
    fflush(stdout);
    return EXCEPTION_CONTINUE_EXECUTION;
}

static void ArmThread(DWORD threadId)
{
    HANDLE thread = OpenThread(THREAD_GET_CONTEXT | THREAD_SET_CONTEXT | THREAD_SUSPEND_RESUME, FALSE, threadId);
    if (!thread)
        return;
    SuspendThread(thread);
    CONTEXT ctx{};
    ctx.ContextFlags = CONTEXT_DEBUG_REGISTERS;
    if (GetThreadContext(thread, &ctx))
    {
        DWORD dr7 = 0;
        for (int i = 0; i < s_nWatch; i++)
        {
            (&ctx.Dr0)[i] = s_watch[i];
            dr7 |= 1u << (i * 2);              // local enable
            dr7 |= 0x1u << (16 + i * 4);       // break on write
            dr7 |= 0x3u << (18 + i * 4);       // 4 bytes
        }
        ctx.Dr7 = dr7;
        if (!SetThreadContext(thread, &ctx))
            logger::info("POOLWATCH: SetThreadContext failed on thread %u (%u)", (unsigned)threadId, (unsigned)GetLastError());
    }
    ResumeThread(thread);
    CloseHandle(thread);
}

static DWORD WINAPI ArmAllThreads(LPVOID)
{
    DWORD self = GetCurrentThreadId(), pid = GetCurrentProcessId();
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snap == INVALID_HANDLE_VALUE)
        return 0;
    THREADENTRY32 te{sizeof(te)};
    int armed = 0;
    for (BOOL ok = Thread32First(snap, &te); ok; ok = Thread32Next(snap, &te))
    {
        if (te.th32OwnerProcessID == pid && te.th32ThreadID != self)
        {
            ArmThread(te.th32ThreadID);
            armed++;
        }
    }
    CloseHandle(snap);
    logger::info("POOLWATCH armed on %d threads", armed);
    return 0;
}

void CPoolWatch::Process()
{
    static DWORD lastReport = 0;
    if (s_nWatch && GetTickCount() - lastReport > 5000)
    {
        lastReport = GetTickCount();
        logger::info("POOLWATCH alive: %ld first-free writes so far, first free now %d", s_nFirstFreeHits,
            *reinterpret_cast<int*>(s_watch[3]));
    }
    static bool enabled = [] {
        const char* v = getenv("KURNULCOOP_POOLWATCH");
        return v && v[0] == '1';
    }();
    static bool armed = false;
    if (!enabled || armed || !CPools::ms_pVehiclePool || *reinterpret_cast<int*>(0xC8D4C0) != 9)
        return;
    armed = true;

    HMODULE self = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCSTR>(&CPoolWatch::Process), &self);
    s_dllBase = reinterpret_cast<uintptr_t>(self);
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(s_dllBase + reinterpret_cast<IMAGE_DOS_HEADER*>(s_dllBase)->e_lfanew);
    s_dllEnd = s_dllBase + nt->OptionalHeader.SizeOfImage;

    uintptr_t pool = reinterpret_cast<uintptr_t>(CPools::ms_pVehiclePool);
    s_watch[0] = 0xB74494;     // CPools::ms_pVehiclePool itself
    s_watch[1] = pool + 0x0;   // m_pObjects
    s_watch[2] = pool + 0x8;   // m_nSize
    s_watch[3] = pool + 0xC;   // m_nFirstFree (only bad values are logged)
    s_nWatch = 4;
    logger::info("POOLWATCH vehicle pool at %08X: objects %08X map %08X size %d", (unsigned)pool,
        *reinterpret_cast<uint32_t*>(pool), *reinterpret_cast<uint32_t*>(pool + 4), *reinterpret_cast<int*>(pool + 8));

    AddVectoredExceptionHandler(1, Handler);
    HANDLE t = CreateThread(nullptr, 0, ArmAllThreads, nullptr, 0, nullptr);
    if (t)
    {
        WaitForSingleObject(t, 5000);
        CloseHandle(t);
    }
}
