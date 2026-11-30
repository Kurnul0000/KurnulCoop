#include "stdafx.h"
#include "CCutsceneRoam.h"
#include "UI/CDXFont.h"
#include <CCutsceneMgr.h>
#include <CCamera.h>
#include <CGame.h>
#include <CPedPlacement.h>
#include <CSprite2d.h>
#include <CStreaming.h>

namespace
{
using Scene = Packets::World::SceneState;

// host side
uint8_t g_sentKind = Scene::NONE;
uint8_t g_pendingKind = Scene::NONE;
unsigned int g_pendingSince = 0;
CVector g_sentPos;

// client side, while watching the host in a garage
bool g_bWatchControlTaken = false;
CVector g_watchCam, g_watchLook;
bool g_abSuggestKeyDown[4] = {};

const char* const SUGGESTIONS[4] = {"Looks good, get that one!", "Try another one", "Try a different colour",
    "Nah, not that one"};

bool HostCameraIsFixed()
{
    const CCam& cam = TheCamera.m_aCams[TheCamera.m_nActiveCam];
    return cam.m_nMode == MODE_FIXED;
}

uint8_t CurrentHostKind()
{
    if (CCutsceneMgr::ms_running)
        return Scene::CUTSCENE;
    if (TheCamera.m_bWideScreenOn)
        return Scene::SCRIPTED;

    // mod shops (scripted fixed camera) and the Pay'n'Spray (garage camera) while the host sits in the car
    CPlayerPed* host = FindPlayerPed(0);
    if (host && host->m_pVehicle && host->m_nPedFlags.bInVehicle && host->m_pVehicle->m_pDriver == host &&
        HostCameraIsFixed())
        return Scene::WATCHING;
    return Scene::NONE;
}

void FillCamera(Scene& packet)
{
    // mod shops and the Pay'n'Spray are never part of a mission; the lowrider bet and contest are
    bool onMission = CTheScripts::OnAMissionFlag && CTheScripts::ScriptSpace[CTheScripts::OnAMissionFlag];
    packet.garage = !onMission;
    const CMatrix& m = TheCamera.m_mCameraMatrix;
    CVector cam = m.GetPosition(), look = m.GetPosition() + m.GetForward() * 10.0f;
    packet.camX = cam.x, packet.camY = cam.y, packet.camZ = cam.z;
    packet.lookX = look.x, packet.lookY = look.y, packet.lookZ = look.z;
}

void SendState(uint8_t kind)
{
    Scene packet{};
    packet.kind = kind;
    // always the host (CJ) himself, never the cutscene's own origin: that can still be 0,0,0
    // when the cutscene starts, which is how players end up under the map in other versions
    CVector pos = FindPlayerCoors(0);
    packet.x = pos.x, packet.y = pos.y, packet.z = pos.z;
    // the host character's own interior: during a cutscene CGame::currArea is the cutscene's
    // interior while CJ himself is still standing outside, and sending that would drop the others
    // into an invisible "interior" version of the street
    CPlayerPed* host = FindPlayerPed(0);
    packet.area = (uint8_t)(host ? host->m_nAreaCode : CGame::currArea);
    if (kind == Scene::WATCHING)
        FillCamera(packet);
    GetPacketFactory().Send(packet);
    g_sentKind = kind;
    g_sentPos = pos;
}

// a free spot a few metres from `target` where a ped can stand
CVector FindSpotNear(const CVector& target)
{
    for (float dist = 2.0f; dist <= 8.0f; dist += 1.5f)
    {
        for (float angle = 0.0f; angle < 6.28f; angle += 0.6f)
        {
            CVector pos = target + CVector(cosf(angle) * dist, sinf(angle) * dist, 1.0f);
            // never on top of the host's car (or anything else): no higher than where they sit
            if (CPedPlacement::FindZCoorForPed(&pos) && fabsf(pos.z - target.z) < 4.0f && pos.z < target.z + 0.3f &&
                !CWorld::TestSphereAgainstWorld(pos, 0.35f, nullptr, true, true, true, true, true, false))
            {
                return pos;
            }
        }
    }
    return target + CVector(0.0f, 0.0f, 1.0f);
}

void MoveLocalPlayerNear(const CVector& target, uint8_t area, float onlyIfFurtherThan)
{
    CPlayerPed* player = FindPlayerPed(0);
    if (!player)
        return;

    // never send anyone to the middle of nowhere: a position at the map origin means the host's
    // own position wasn't valid yet
    if (fabsf(target.x) < 5.0f && fabsf(target.y) < 5.0f)
        return;

    CVector current = player->m_pVehicle ? player->m_pVehicle->GetPosition() : player->GetPosition();
    if (player->m_nAreaCode == area && (current - target).Magnitude() < onlyIfFurtherThan)
        return;  // already close, don't yank them around

    CGame::currArea = area;
    player->m_nAreaCode = area;
    CStreaming::LoadScene(&target);  // so they don't drop through unloaded ground

    CVector spot = FindSpotNear(target);
    if (player->m_pVehicle)
    {
        player->m_pVehicle->m_nAreaCode = area;
        player->m_pVehicle->Teleport(spot, false);
    }
    else
    {
        player->Teleport(spot, false);
    }

    // the camera stays where it was otherwise and looks down at you from the sky
    TheCamera.SetCameraDirectlyBehindForFollowPed_CamOnAString();
    TheCamera.RestoreWithJumpCut();
}

CNetworkPlayer* HostPlayer()
{
    for (auto* p : CNetworkPlayerManager::m_pPlayers)
        if (p->m_bIsHost)
            return p;
    return nullptr;
}

// ride along: a free passenger seat in the host's car, so you see the moves from up close
bool SeatInHostCar()
{
    CPlayerPed* me = FindPlayerPed(0);
    CNetworkPlayer* host = HostPlayer();
    if (!me || !host || !host->m_pPed || !host->m_pPed->m_nPedFlags.bInVehicle)
        return false;

    CVehicle* car = host->m_pPed->m_pVehicle;
    if (!car)
        return false;
    if (me->m_pVehicle == car && me->m_nPedFlags.bInVehicle)
        return true;
    if (me->m_pVehicle && me->m_nPedFlags.bInVehicle)
        return false;  // they're in a car of their own, leave them be

    for (int seat = 0; seat < car->m_nMaxPassengers && seat < 8; seat++)
    {
        if (!car->m_apPassengers[seat])
        {
            Command<Commands::WARP_CHAR_INTO_CAR_AS_PASSENGER>(CPools::GetPedRef(me), CPools::GetVehicleRef(car), seat);
            return true;
        }
    }
    return false;
}

void StopWatching()
{
    if (!g_bWatchControlTaken)
        return;
    g_bWatchControlTaken = false;
    Command<Commands::RESTORE_CAMERA_JUMPCUT>();
    Command<Commands::SET_PLAYER_CONTROL>(0, 1);
}

void WatchThrough(const Scene& packet)
{
    if (!g_bWatchControlTaken)
    {
        g_bWatchControlTaken = true;
        Command<Commands::SET_PLAYER_CONTROL>(0, 0);
    }
    g_watchCam = CVector(packet.camX, packet.camY, packet.camZ);
    g_watchLook = CVector(packet.lookX, packet.lookY, packet.lookZ);
    Command<Commands::SET_FIXED_CAMERA_POSITION>(g_watchCam.x, g_watchCam.y, g_watchCam.z, 0.0f, 0.0f, 0.0f);
    Command<Commands::POINT_CAMERA_AT_POINT>(g_watchLook.x, g_watchLook.y, g_watchLook.z, 2);
}

void SendSuggestion(int index)
{
    std::string text = SUGGESTIONS[index];
    std::wstring wide(text.begin(), text.end());
    Packets::System::ChatMessage packet{};
    wcsncpy(packet.message, wide.c_str(), Config::MAX_CHAT_MESSAGE_LENGTH);
    packet.message[Config::MAX_CHAT_MESSAGE_LENGTH] = L'\0';
    CChat::AddPlayerChatMessage(CLocalPlayer::m_Name, packet.message);
    GetPacketFactory().Send(packet);
}

std::string HostName()
{
    for (auto* p : CNetworkPlayerManager::m_pPlayers)
        if (p->m_bIsHost)
            return p->GetName();
    return "The host";
}
}  // namespace

bool CCutsceneRoam::ShouldSkipOpcode(uint16_t)
{
    // Everyone watches the host's cutscenes and scripted camera scenes together: the synced
    // cutscene, fade, widescreen and camera commands all run here too. (Letting the others roam
    // meanwhile left them in a dark, half-loaded street while the cutscene's interior was set.)
    return false;
}

void CCutsceneRoam::Process()
{
    if (!CNetwork::m_bAuthenticated)
        return;

    if (CLocalPlayer::m_bIsHost)
    {
        ms_nKind = Scene::NONE;

        // only report a change once it has held for a moment: scripts flick widescreen on and off,
        // and the end position should be where the script put the host afterwards
        uint8_t kind = CurrentHostKind();
        if (kind != g_pendingKind)
        {
            g_pendingKind = kind;
            g_pendingSince = GetTickCount();
        }
        unsigned int holdMs = g_pendingKind == Scene::NONE ? 1200 : 300;
        if (g_pendingKind != g_sentKind && GetTickCount() - g_pendingSince >= holdMs)
            SendState(g_pendingKind);
        else if (g_sentKind != Scene::NONE && (FindPlayerCoors(0) - g_sentPos).Magnitude() > 20.0f)
            SendState(g_sentKind);  // the script moved the host mid-scene, bring the others along
        else if (g_sentKind == Scene::WATCHING)
        {
            // the shop camera moves between parts, keep the watchers' view in step
            static unsigned int lastCameraSend = 0;
            static CVector lastCam, lastAt;
            const CMatrix& m = TheCamera.m_mCameraMatrix;
            if (GetTickCount() - lastCameraSend > 150 &&
                ((m.GetPosition() - lastCam).Magnitude() > 0.2f || (m.GetForward() - lastAt).Magnitude() > 0.02f))
            {
                lastCameraSend = GetTickCount();
                lastCam = m.GetPosition();
                lastAt = m.GetForward();
                SendState(Scene::WATCHING);
            }
        }
        return;
    }

    // watching the host in a garage: number keys send a quick suggestion to the chat
    if (ms_nKind == Scene::WATCHING && ms_bGarage && !CChat::m_bInputActive && GetForegroundWindow() == RsGlobal.ps->window)
    {
        for (int i = 0; i < 4; i++)
        {
            bool down = (GetAsyncKeyState('1' + i) & 0x8000) != 0;
            if (down && !g_abSuggestKeyDown[i])
                SendSuggestion(i);
            g_abSuggestKeyDown[i] = down;
        }
    }
}

void CCutsceneRoam::HandlePacket(Packets::World::SceneState* packet)
{
    if (CLocalPlayer::m_bIsHost)
        return;

    CVector pos(packet->x, packet->y, packet->z);
    uint8_t previous = ms_nKind;
    ms_nKind = packet->kind;

    // A cutscene loading, waiting for everyone or playing here sets its own area and lighting;
    // moving the player or switching the area now would leave it playing in the dark.
    if (CCutsceneMgr::ms_running || CCutsceneMgr::ms_cutsceneLoadStatus != 0)
        return;

    // Once the scene is over (or for the passenger view), see the area the host's character is
    // in: the cutscene switched the visible area to its own interior.
    if (packet->kind == Scene::NONE || packet->kind == Scene::WATCHING)
    {
        if (CGame::currArea != packet->area)
            Command<Commands::SET_AREA_VISIBLE>((int)packet->area);
        if (CPlayerPed* local = FindPlayerPed(0); local && local->m_nAreaCode != packet->area)
            Command<Commands::SET_CHAR_AREA_VISIBLE>(CPools::GetPedRef(local), (int)packet->area);
    }

    if (previous == Scene::WATCHING && packet->kind != Scene::WATCHING)
        StopWatching();

    if (packet->kind == Scene::WATCHING)
    {
        ms_bGarage = packet->garage;
        if (previous != Scene::WATCHING)
        {
            MoveLocalPlayerNear(pos, packet->area, 15.0f);
            // a ride along only at the garage; mission scenes like the lowrider contest or the
            // dancing are watched through the host's camera, with the same scores and arrows
            bool seated = packet->garage && SeatInHostCar();
            if (packet->garage)
                CChat::AddMessage("{c7a6ff}[Garage] {d6dce8}You're watching %s at the garage%s. Press 1-4 to suggest something, or T to chat.",
                    HostName().c_str(), seated ? " from the passenger seat" : "");
            else
                CChat::AddMessage("{c7a6ff}[Watching] {d6dce8}You're watching through %s's camera%s.",
                    HostName().c_str(), seated ? " from the passenger seat" : "");
        }
        WatchThrough(*packet);
        return;
    }

    if (packet->kind == Scene::NONE)
    {
        // over: back next to the host, unless they're already around
        if (previous != Scene::NONE)
            MoveLocalPlayerNear(pos, packet->area, 25.0f);
        return;
    }

    // a cutscene or scripted scene: the synced commands play it here as well
}

// The bars are cleared straight on the D3D device: CSprite2d::DrawRect is drawn late in the frame
// and covered any text drawn before it, which is why the titles never showed.
static void FillBlack(float x0, float y0, float x1, float y1)
{
    IDirect3DDevice9* device = nullptr;
    if (CDXFont::m_pD3DXFont && SUCCEEDED(CDXFont::m_pD3DXFont->GetDevice(&device)) && device)
    {
        D3DRECT rect{(LONG)x0, (LONG)y0, (LONG)x1, (LONG)y1};
        device->Clear(1, &rect, D3DCLEAR_TARGET, D3DCOLOR_ARGB(255, 0, 0, 0), 1.0f, 0);
        device->Release();
        return;
    }
    CSprite2d::DrawRect(CRect(x0, y0, x1, y1), CRGBA(0, 0, 0, 255));
}

static void DrawLine(const std::string& text, float y, D3DCOLOR color)
{
    std::wstring wide(text.begin(), text.end());
    int x = (RsGlobal.maximumWidth - CDXFont::GetTextWidth(wide)) / 2;
    CDXFont::Draw(x, (int)y, wide, color);
}

void CCutsceneRoam::Draw()
{
    // cutscenes play here as well and draw their own borders; only the passenger view has a bar
    if (CLocalPlayer::m_bIsHost || ms_nKind != Scene::WATCHING)
        return;

    float w = (float)RsGlobal.maximumWidth, h = (float)RsGlobal.maximumHeight;
    float line = (float)CDXFont::m_fFontSize + 4.0f;

    float bar = std::max(h * 0.09f, line * 2.0f + 8.0f);
    if (!ms_bGarage)
    {
        // a mission scene (like the lowrider contest): just say whose camera this is
        float small = line + 8.0f;
        FillBlack(0.0f, h - small, w, h);
        DrawLine("Watching " + HostName(), h - small + 4.0f, D3DCOLOR_ARGB(255, 230, 230, 230));
        return;
    }
    FillBlack(0.0f, h - bar, w, h);
    DrawLine(HostName() + " is at the garage", h - bar + 4.0f, D3DCOLOR_ARGB(255, 230, 230, 230));
    DrawLine("1 Looks good   2 Try another   3 Different colour   4 Not that one   T Chat", h - bar + 4.0f + line,
        D3DCOLOR_ARGB(255, 170, 170, 170));
}
