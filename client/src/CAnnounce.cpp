#include "stdafx.h"
#include "CAnnounce.h"

static std::string s_sText, s_sSmall;
static DWORD s_nShownAt = 0, s_nSmallShownAt = 0;
static constexpr DWORD SHOW_MS = 6000, SMALL_SHOW_MS = 3000;

void CAnnounce::Show(const std::string& text, bool small)
{
    if (small)
    {
        s_sSmall = text;
        s_nSmallShownAt = GetTickCount();
        return;
    }
    s_sText = text;
    s_nShownAt = GetTickCount();
    CChat::AddMessage("{c7a6ff}[Race] {d6dce8}%s", text.c_str());
}

void CAnnounce::Broadcast(const std::string& text, bool small, bool showHere)
{
    if (showHere)
        Show(text, small);
    if (!CLocalPlayer::m_bIsHost || !CNetwork::m_bAuthenticated)
        return;

    Packets::World::Announcement packet{};
    packet.style = small ? Packets::World::Announcement::SMALL : Packets::World::Announcement::BIG;
    strncpy(packet.text, text.c_str(), sizeof(packet.text) - 1);
    GetPacketFactory().Send(packet);
}

void CAnnounce::HandlePacket(Packets::World::Announcement* packet)
{
    Show(packet->text, packet->style == Packets::World::Announcement::SMALL);
}

static void DrawSmall()
{
    if (s_sSmall.empty() || GetTickCount() - s_nSmallShownAt > SMALL_SHOW_MS)
        return;
    float w = (float)RsGlobal.maximumWidth, h = (float)RsGlobal.maximumHeight;
    CFont::SetOrientation(ALIGN_CENTER);
    CFont::SetProportional(true);
    CFont::SetBackground(false, false);
    CFont::SetJustify(false);
    CFont::SetCentreSize(w);
    CFont::SetFontStyle(FONT_SUBTITLES);
    CFont::SetEdge(1);
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));
    CFont::SetScale(CUtil::HUD_X(0.4f), CUtil::HUD_Y(0.8f));
    CFont::SetColor(CRGBA(140, 190, 255, 255));
    CFont::PrintString(w / 2.0f, h * 0.12f, s_sSmall.c_str());
}

void CAnnounce::Draw()
{
    DrawSmall();
    if (s_sText.empty() || GetTickCount() - s_nShownAt > SHOW_MS)
        return;

    float w = (float)RsGlobal.maximumWidth, h = (float)RsGlobal.maximumHeight;
    CFont::SetOrientation(ALIGN_CENTER);
    CFont::SetProportional(true);
    CFont::SetBackground(false, false);
    CFont::SetJustify(false);
    CFont::SetCentreSize(w);
    CFont::SetFontStyle(FONT_PRICEDOWN);
    CFont::SetEdge(2);
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));
    CFont::SetScale(CUtil::HUD_X(1.0f), CUtil::HUD_Y(2.0f));
    CFont::SetColor(CRGBA(255, 220, 120, 255));
    CFont::PrintString(w / 2.0f, h * 0.30f, s_sText.c_str());
}
