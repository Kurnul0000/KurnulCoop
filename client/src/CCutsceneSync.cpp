#include "stdafx.h"
#include "CCutsceneSync.h"
#include "UI/CDXFont.h"
#include "CServerTime.h"
#include <CCutsceneMgr.h>
#include <CWeather.h>
#include <CClock.h>
#include <vector>
#include <CPedPlacement.h>
#include <CStreaming.h>
#include <CTimeCycle.h>
#include <CTimer.h>
#include <unordered_map>

namespace
{
constexpr unsigned int COUNTDOWN_MS = 5000;  // once everyone is ready
constexpr unsigned int MAX_WAIT_MS = 30000;  // a player who never finishes loading can't hold everyone up
constexpr unsigned int LOADED = 2;

std::unordered_map<playerid_t, std::string> g_loaded;  // what each other player has loaded
std::string g_reported;                                // the cutscene this game said it had loaded
std::string g_current;                                 // the cutscene being got ready for
DWORD g_waitStart = 0;
DWORD g_allReadyAt = 0;  // 0 while someone is still loading

// keeping pace with the host's cutscene
std::string g_hostCutscene;   // the cutscene the host's clock below is for
float g_hostSeconds = 0.0f;   // the host's clock ...
DWORD g_hostSecondsAt = 0;    // ... as of this tick
bool g_bPacing = false;       // the time scale is ours to put back

std::string CurrentName()
{
    char name[9]{};
    memcpy(name, CCutsceneMgr::ms_cutsceneName, 8);
    return name;
}

bool IsLoadedHere()
{
    return CCutsceneMgr::ms_cutsceneLoadStatus == LOADED;
}

bool IsReady(CNetworkPlayer* player, const std::string& name)
{
    auto it = g_loaded.find(player->m_playerId);
    return it != g_loaded.end() && _stricmp(it->second.c_str(), name.c_str()) == 0;
}

// a cutscene is loading or loaded but not started, and there's someone to wait for
bool IsGettingReady()
{
    return CNetwork::m_bAuthenticated && !CNetworkPlayerManager::m_pPlayers.empty() && !CCutsceneMgr::ms_running &&
           (CCutsceneMgr::ms_cutsceneLoadStatus == 1 || CCutsceneMgr::ms_cutsceneLoadStatus == LOADED) &&
           CCutsceneMgr::ms_cutsceneName[0];
}

// keeps g_current / g_waitStart / g_allReadyAt up to date
void UpdateReadiness()
{
    std::string name = CurrentName();
    if (name != g_current)
    {
        g_current = name;
        g_waitStart = GetTickCount();
        g_allReadyAt = 0;
    }

    bool allReady = IsLoadedHere();
    for (auto* player : CNetworkPlayerManager::m_pPlayers)
        allReady = allReady && IsReady(player, name);

    if (!allReady)
        g_allReadyAt = 0;
    else if (!g_allReadyAt)
        g_allReadyAt = GetTickCount();
}

// the host's HAS_CUTSCENE_LOADED result (0x4976BC): only yes once everyone has it loaded and the
// countdown is over, so the script starts it on every screen at the same moment
void __fastcall HasCutsceneLoaded_UpdateCompareFlag(CRunningScript* script, int, bool loaded)
{
    if (loaded && CLocalPlayer::m_bIsHost && IsGettingReady())
    {
        UpdateReadiness();
        bool countdownOver = g_allReadyAt && GetTickCount() - g_allReadyAt >= COUNTDOWN_MS;
        bool waitedTooLong = GetTickCount() - g_waitStart >= MAX_WAIT_MS;
        if (countdownOver)
            logger::info("cutscene %s: everyone ready, starting", g_current.c_str());
        else if (waitedTooLong)
            logger::info("cutscene %s: starting without everyone after %u s", g_current.c_str(), MAX_WAIT_MS / 1000);
        else
            loaded = false;
    }
    script->UpdateCompareFlag(loaded);
}

// Each game moves its cutscene on by its own frame time, so a game running slower (two games on
// one PC, or a slower PC) falls behind. Run ours a little faster or slower until it's level with
// the host's: animations, camera and timer all follow the time scale together.
void KeepPace()
{
    bool sameCutscene = CCutsceneMgr::ms_running && g_hostSecondsAt && GetTickCount() - g_hostSecondsAt < 2000 &&
                        _stricmp(g_hostCutscene.c_str(), CurrentName().c_str()) == 0;
    if (!sameCutscene)
    {
        if (g_bPacing)
        {
            CTimer::ms_fTimeScale = 1.0f;
            g_bPacing = false;
        }
        return;
    }

    float hostNow = g_hostSeconds + (GetTickCount() - g_hostSecondsAt) / 1000.0f;
    float behind = hostNow - CCutsceneMgr::ms_cutsceneTimer;  // seconds; negative when ahead
    float scale = behind > 0.0f ? 1.0f + behind * 1.5f : 1.0f + behind * 0.8f;
    if (fabsf(behind) < 0.05f)
        scale = 1.0f;
    CTimer::ms_fTimeScale = std::clamp(scale, 0.5f, 2.0f);
    g_bPacing = true;

    static DWORD lastLog = 0;
    if (GetTickCount() - lastLog > 2000)
    {
        lastLog = GetTickCount();
        logger::info("cutscene pace: %.2f s %s the host, speed %.2f", fabsf(behind), behind >= 0 ? "behind" : "ahead of",
            CTimer::ms_fTimeScale);
    }
}

void DrawCentered(const std::string& text, int y, D3DCOLOR color)
{
    std::wstring wide(text.begin(), text.end());
    CDXFont::Draw((RsGlobal.maximumWidth - CDXFont::GetTextWidth(wide)) / 2, y, wide, color);
}
}  // namespace

namespace
{
// CJ in cutscenes is the character the host picked: the cutscene's CJ object (MODEL_CSPLAY) is
// made with the host's model instead, with KURNULCOOP_CUTSCENE_SKIN=1 (try-out: it looks stretched).
int HostModel()
{
    if (CLocalPlayer::m_bIsHost || !CNetwork::m_bAuthenticated)
    {
        CPlayerPed* me = FindPlayerPed(0);
        return me ? me->m_nModelIndex : 0;
    }
    for (auto* player : CNetworkPlayerManager::m_pPlayers)
        if (player->m_bIsHost && player->m_pPed)
            return player->m_pPed->m_nModelIndex;
    return 0;
}

CCutsceneObject* __cdecl CreateCutsceneObject_Hook(int modelId)
{
    static bool enabled = [] {
        // off unless asked for: the cutscene animations are made for CJ's cutscene model, and
        // on the regular character models they come out badly stretched
        const char* v = getenv("KURNULCOOP_CUTSCENE_SKIN");
        return v && v[0] == '1';
    }();
    if (enabled && modelId == MODEL_CSPLAY)
    {
        int model = HostModel();
        CBaseModelInfo* info = model > 1 ? CModelInfo::GetModelInfo(model) : nullptr;
        if (info && info->m_pRwObject && CStreaming::ms_aInfoForModel[model].m_nLoadState == LOADSTATE_LOADED)
        {
            logger::info("cutscene CJ is the host's character (model %d)", model);
            modelId = model;
        }
    }
    return CCutsceneMgr::CreateCutsceneObject(modelId);
}
}  // namespace (cutscene character)

void CCutsceneSync::InstallHooks()
{
    patch::RedirectCall(0x5B1232, CreateCutsceneObject_Hook);
    patch::RedirectCall(0x4976BC, HasCutsceneLoaded_UpdateCompareFlag);
}

void CCutsceneSync::OnPlayerLoaded(playerid_t player, const char* name)
{
    g_loaded[player] = name;
}

void CCutsceneSync::Process()
{
    if (!CNetwork::m_bAuthenticated)
        return;

    // reports belong to one start of one cutscene: forget them once it's playing
    if (CCutsceneMgr::ms_running)
        g_loaded.clear();

    // tell the others once this game has the cutscene loaded (the host too: everyone shows who's ready)
    if (IsLoadedHere())
    {
        std::string name = CurrentName();
        if (!name.empty() && name != g_reported)
        {
            g_reported = name;
            Packets::Scripts::CutsceneLoaded packet{};
            strncpy(packet.name, name.c_str(), sizeof(packet.name) - 1);
            GetPacketFactory().Send(packet);
            logger::info("cutscene %s loaded here, told the others", name.c_str());

        }
    }
    else if (CCutsceneMgr::ms_cutsceneLoadStatus == 0)
    {
        g_reported.clear();
    }

    if (IsGettingReady())
        UpdateReadiness();

    static int s_nLastArea = -1;
    if (CGame::currArea != s_nLastArea)
    {
        logger::info("area %d -> %d (cutscene load status %d, running %d)", s_nLastArea, CGame::currArea,
            CCutsceneMgr::ms_cutsceneLoadStatus, CCutsceneMgr::ms_running);
        s_nLastArea = CGame::currArea;
    }

    // nobody's character wanders through a cutscene: the other players are hidden while it plays
    static std::vector<CPed*> s_hidden;
    if (CCutsceneMgr::ms_running && s_hidden.empty())
    {
        for (auto* player : CNetworkPlayerManager::m_pPlayers)
        {
            if (player->m_pPed && player->m_pPed->m_bIsVisible)
            {
                player->m_pPed->m_bIsVisible = false;
                s_hidden.push_back(player->m_pPed);
            }
        }
    }
    else if (!CCutsceneMgr::ms_running && !s_hidden.empty())
    {
        for (CPed* ped : s_hidden)
        {
            for (auto* player : CNetworkPlayerManager::m_pPlayers)
                if (player->m_pPed == ped)  // still around
                    ped->m_bIsVisible = true;
        }
        s_hidden.clear();
    }

    if (CLocalPlayer::m_bIsHost)
    {
        // the host's clock, a few times a second, for the others to keep pace with
        static DWORD lastSent = 0;
        if (CCutsceneMgr::ms_running && !CNetworkPlayerManager::m_pPlayers.empty() && GetTickCount() - lastSent >= 250)
        {
            lastSent = GetTickCount();
            Packets::Scripts::CutsceneTime packet{};
            strncpy(packet.name, CurrentName().c_str(), sizeof(packet.name) - 1);
            packet.seconds = CCutsceneMgr::ms_cutsceneTimer;
            GetPacketFactory().Send(packet);
        }
        return;
    }

    KeepPace();


    // backstop: once a cutscene is gone, the lighting is what it was before it
    static bool s_bWasInCutscene = false;
    bool inCutscene = CCutsceneMgr::ms_running || CCutsceneMgr::ms_cutsceneLoadStatus != 0;
    if (s_bWasInCutscene && !inCutscene && CTimeCycle::m_bExtraColourOn && !CCutsceneMgr::m_PrevExtraColourOn)
    {
        CTimeCycle::StopExtraColour(false);
        logger::info("cutscene over: switched its indoor lighting off");
    }
    s_bWasInCutscene = inCutscene;
}

// "getting ready" screen: who's in, who has the cutscene loaded, and the countdown
void CCutsceneSync::Draw()
{
    if (!IsGettingReady())
        return;

    int line = (int)CDXFont::m_fFontSize + 6;
    int y = (int)(RsGlobal.maximumHeight * 0.32f);
    const D3DCOLOR white = D3DCOLOR_ARGB(255, 235, 235, 235), green = D3DCOLOR_ARGB(255, 120, 220, 120),
                    grey = D3DCOLOR_ARGB(255, 170, 170, 170);

    DrawCentered("Getting ready for the cutscene", y, white);
    y += line * 2;

    DrawCentered(CLocalPlayer::m_Name + std::string(IsLoadedHere() ? "  -  ready" : "  -  loading..."), y,
        IsLoadedHere() ? green : grey);
    y += line;
    for (auto* player : CNetworkPlayerManager::m_pPlayers)
    {
        bool ready = IsReady(player, g_current);
        DrawCentered(player->GetName() + (ready ? "  -  ready" : "  -  loading..."), y, ready ? green : grey);
        y += line;
    }
    y += line;

    if (g_allReadyAt)
    {
        unsigned int elapsed = GetTickCount() - g_allReadyAt;
        int seconds = elapsed >= COUNTDOWN_MS ? 0 : (int)((COUNTDOWN_MS - elapsed + 999) / 1000);
        DrawCentered(seconds > 0 ? "Everyone's here, starting in " + std::to_string(seconds) : "Starting...", y, white);
    }
    else
    {
        DrawCentered("Waiting for everyone to load it", y, grey);
    }
}

PACKET_HANDLER(ePacketType::CUTSCENE_LOADED, Packets::Scripts::CutsceneLoaded* pCutsceneLoaded)
{
    CCutsceneSync::OnPlayerLoaded(pCutsceneLoaded->senderPlayerid.value, pCutsceneLoaded->name);
}

PACKET_HANDLER(ePacketType::CUTSCENE_TIME, Packets::Scripts::CutsceneTime* pCutsceneTime)
{
    if (CLocalPlayer::m_bIsHost)
        return;
    g_hostCutscene = pCutsceneTime->name;
    // the packet waited in the buffer for a bit: the host is that much further on by now
    server_time_t age = g_serverTime > pCutsceneTime->serverTime ? g_serverTime - pCutsceneTime->serverTime : 0;
    g_hostSeconds = pCutsceneTime->seconds + std::min<server_time_t>(age, 1000) / 1000.0f;
    g_hostSecondsAt = GetTickCount();
}
