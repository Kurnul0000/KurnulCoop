#include "stdafx.h"
#include "CBeatDisplaySync.h"

static bool s_bRequested = false;
static DWORD s_nRequestedAt = 0;

static constexpr int BEAT_TRACK_PLAYING = 3;

static bool IsRunning(const char* name)
{
    for (CRunningScript* script = CTheScripts::pActiveScripts; script; script = script->m_pNext)
        if (_strnicmp(script->m_szName, name, 8) == 0)
            return true;
    return false;
}

// where BDISPLY starts in the main script: its first command is script_name 'BDISPLY'
static unsigned char* FindBeatDisplayScript()
{
    static int s_nOffset = -2;
    if (s_nOffset == -2)
    {
        s_nOffset = -1;
        const unsigned char* space = reinterpret_cast<const unsigned char*>(CTheScripts::ScriptSpace);
        // script_name, then the 8-byte string type (09) and the name
        static const unsigned char pattern[] = {0xA4, 0x03, 0x09, 'B', 'D', 'I', 'S', 'P', 'L', 'Y', 0};
        for (unsigned int i = 0; i + sizeof(pattern) < CTheScripts::MainScriptSize; i++)
        {
            if (memcmp(space + i, pattern, sizeof(pattern)) == 0)
            {
                s_nOffset = (int)i;
                break;
            }
        }
        logger::info("beat display script %s (offset %d)", s_nOffset >= 0 ? "found" : "NOT found", s_nOffset);
    }
    return s_nOffset >= 0 ? reinterpret_cast<unsigned char*>(CTheScripts::ScriptSpace) + s_nOffset : nullptr;
}

void CBeatDisplaySync::OnSyncedPlay()
{
    if (CLocalPlayer::m_bIsHost)
        return;
    s_bRequested = true;
    s_nRequestedAt = GetTickCount();
}

void CBeatDisplaySync::Process()
{
    if (!s_bRequested)
        return;
    if (CLocalPlayer::m_bIsHost || GetTickCount() - s_nRequestedAt > 15000)
    {
        s_bRequested = false;  // the track never started here
        return;
    }

    int status = 0;
    Command<Commands::GET_BEAT_TRACK_STATUS>(&status);
    if (status != BEAT_TRACK_PLAYING)
        return;

    s_bRequested = false;
    if (IsRunning("bdisply"))
        return;
    if (unsigned char* start = FindBeatDisplayScript())
    {
        CTheScripts::StartNewScript(start);
        logger::info("beat track playing, beat display started");
    }
}
