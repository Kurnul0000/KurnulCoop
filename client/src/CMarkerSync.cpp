#include "stdafx.h"
#include "CMarkerSync.h"
#include "UI/CDXFont.h"

// CRunningScript::LocateCharCommand (0x486D80) runs every LOCATE_[STOPPED_]CHAR_{ANY_MEANS,ON_FOOT,IN_CAR}_{2D,3D}.
// It collects (char, x, y, [z], rx, ry, [rz], drawCircle) into ScriptParams and reports the
// answer with CRunningScript::UpdateCompareFlag (0x4859D0) at 0x486FC2.
static constexpr uintptr_t CALL_LOCATE_CHAR = 0x469754;
static constexpr uintptr_t CALL_UPDATE_COMPARE_FLAG = 0x486FC2;

static constexpr float WAIT_FOR_RADIUS = 40.0f;  // players closer than this to the circle are waited for
static constexpr DWORD MAX_WAIT_MS = 6000;       // then the host alone is enough
static constexpr DWORD FORGET_AFTER_MS = 1000;   // host left the circle this long ago: start over

static int s_nCommand = 0;
static bool s_bChecking = false;

static CVector s_vecCircle{};
static DWORD s_nHostInSince = 0;
static DWORD s_nLastHostIn = 0;
static std::string s_sWaitingFor;
static DWORD s_nWaitingShownAt = 0;

static bool Is3D(int command) { return command >= 0xFE && command <= 0x103; }

static bool IsInside(const CVector& pos, const CVector& center, const CVector& radius, bool is3D)
{
    return fabsf(pos.x - center.x) <= radius.x && fabsf(pos.y - center.y) <= radius.y &&
           (!is3D || fabsf(pos.z - center.z) <= radius.z);
}

// the host is in a circle: are the nearby players in it too, or have we waited long enough?
static bool CrewIsIn(const CVector& center, const CVector& radius, bool is3D)
{
    CPlayerPed* host = FindPlayerPed(0);
    DWORD now = GetTickCount();

    bool sameCircle = (center - s_vecCircle).Magnitude() < 1.0f;
    if (!sameCircle || now - s_nLastHostIn > FORGET_AFTER_MS)
    {
        s_vecCircle = center;
        s_nHostInSince = now;
    }
    s_nLastHostIn = now;

    std::string missing;
    for (CNetworkPlayer* player : CNetworkPlayerManager::m_pPlayers)
    {
        CPlayerPed* ped = player->m_pPed;
        if (!ped || ped->m_fHealth <= 0.0f || ped->m_nAreaCode != host->m_nAreaCode)
            continue;

        CVector pos = ped->GetPosition();
        if (CVector2D(pos.x - center.x, pos.y - center.y).Magnitude() > WAIT_FOR_RADIUS)
            continue;  // not around, don't hold up the story for them

        if (!IsInside(pos, center, radius, is3D))
            missing += (missing.empty() ? "" : ", ") + player->GetName();
    }

    if (missing.empty())
    {
        if (!s_sWaitingFor.empty())
            logger::info("marker at %.1f %.1f: everyone is in", center.x, center.y);
        s_sWaitingFor.clear();
        return true;
    }

    if (now - s_nHostInSince >= MAX_WAIT_MS)
    {
        if (!s_sWaitingFor.empty())
            logger::info("marker at %.1f %.1f: waited long enough for %s, going on", center.x, center.y, missing.c_str());
        s_sWaitingFor.clear();
        return true;
    }

    if (s_sWaitingFor.empty())
        logger::info("marker at %.1f %.1f: waiting for %s", center.x, center.y, missing.c_str());
    s_sWaitingFor = missing;
    s_nWaitingShownAt = now;
    return false;
}

static void __fastcall UpdateCompareFlag_Hook(CRunningScript* script, SKIP_EDX, bool result)
{
    if (result && s_nCommand && !s_bChecking && CLocalPlayer::m_bIsHost && CNetwork::m_bAuthenticated)
    {
        bool is3D = Is3D(s_nCommand);
        int* params = reinterpret_cast<int*>(ScriptParams);
        bool drawsCircle = params[is3D ? 7 : 5] != 0;
        CPlayerPed* host = FindPlayerPed(0);

        if (drawsCircle && host && params[0] == CPools::GetPedRef(host))
        {
            float* f = reinterpret_cast<float*>(ScriptParams);
            CVector center = is3D ? CVector(f[1], f[2], f[3]) : CVector(f[1], f[2], host->GetPosition().z);
            CVector radius = is3D ? CVector(f[4], f[5], f[6]) : CVector(f[3], f[4], 0.0f);

            s_bChecking = true;
            result = CrewIsIn(center, radius, is3D);
            s_bChecking = false;
        }
    }

    plugin::CallMethod<0x4859D0, CRunningScript*, bool>(script, result);
}

static void __fastcall LocateCharCommand_Hook(CRunningScript* script, SKIP_EDX, int command)
{
    s_nCommand = command;
    plugin::CallMethod<0x486D80, CRunningScript*, int>(script, command);
    s_nCommand = 0;
}

void CMarkerSync::InstallHooks()
{
    patch::RedirectCall(CALL_LOCATE_CHAR, LocateCharCommand_Hook);
    patch::RedirectCall(CALL_UPDATE_COMPARE_FLAG, UpdateCompareFlag_Hook);
}

void CMarkerSync::Draw()
{
    DWORD now = GetTickCount();
    if (s_sWaitingFor.empty() || now - s_nWaitingShownAt > 300)
        return;  // (cleared or stale: the host left the circle)

    DWORD waited = now - s_nHostInSince;
    int left = waited >= MAX_WAIT_MS ? 0 : (int)((MAX_WAIT_MS - waited + 999) / 1000);
    std::string text = "Waiting for " + s_sWaitingFor + " to step in the marker (" + std::to_string(left) + ")";

    std::wstring wide(text.begin(), text.end());
    int x = (RsGlobal.maximumWidth - CDXFont::GetTextWidth(wide)) / 2;
    int y = RsGlobal.maximumHeight * 3 / 4;
    CDXFont::Draw(x, y, wide, D3DCOLOR_ARGB(255, 230, 230, 230));
}
