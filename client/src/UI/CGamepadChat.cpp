#include "stdafx.h"
#include "CGamepadChat.h"
#include "CDXFont.h"
#include <CPad.h>

namespace
{
const char* const PHRASES[] = {
    "Follow me!", "Wait for me", "I need help!", "On my way", "Get in the car", "Let's go!", "Watch out!",
    "Nice one!", "Yes", "No",
};
constexpr int NUM_PHRASES = sizeof(PHRASES) / sizeof(PHRASES[0]);
constexpr DWORD HOLD_TO_OPEN_MS = 500;

bool Pressed(signed short now, signed short before)
{
    return now && !before;
}

void Say(const char* text)
{
    std::string s = text;
    std::wstring wide(s.begin(), s.end());
    Packets::System::ChatMessage packet{};
    wcsncpy(packet.message, wide.c_str(), Config::MAX_CHAT_MESSAGE_LENGTH);
    packet.message[Config::MAX_CHAT_MESSAGE_LENGTH] = L'\0';
    CChat::AddPlayerChatMessage(CLocalPlayer::m_Name, packet.message);
    GetPacketFactory().Send(packet);
}
}  // namespace

void CGamepadChat::Process()
{
    CPad* pad = CPad::GetPad(0);
    if (!pad || !CNetwork::m_bAuthenticated || CChat::m_bInputActive)
    {
        ms_bOpen = false;
        return;
    }
    const CControllerState& now = pad->NewState;
    const CControllerState& before = pad->OldState;

    static DWORD s_selectSince = 0;
    if (now.Select && !before.Select)
        s_selectSince = GetTickCount();

    if (!ms_bOpen)
    {
        if (now.Select && s_selectSince && GetTickCount() - s_selectSince >= HOLD_TO_OPEN_MS)
        {
            ms_bOpen = true;
            s_selectSince = 0;  // the same hold doesn't close it again
        }
        return;
    }

    if (Pressed(now.DPadUp, before.DPadUp))
        ms_nSelected = (ms_nSelected + NUM_PHRASES - 1) % NUM_PHRASES;
    else if (Pressed(now.DPadDown, before.DPadDown))
        ms_nSelected = (ms_nSelected + 1) % NUM_PHRASES;
    else if (Pressed(now.DPadRight, before.DPadRight))
    {
        Say(PHRASES[ms_nSelected]);
        ms_bOpen = false;
    }
    else if (Pressed(now.DPadLeft, before.DPadLeft) || Pressed(now.Select, before.Select))
    {
        ms_bOpen = false;
    }
}

void CGamepadChat::Draw()
{
    if (!ms_bOpen)
        return;
    int line = (int)CDXFont::m_fFontSize + 6;
    int x = (int)(RsGlobal.maximumWidth * 0.04f);
    int y = (int)(RsGlobal.maximumHeight * 0.45f);
    CDXFont::Draw(x, y, std::wstring(L"Quick chat  (D-pad: up/down pick, right say, left close)"),
        D3DCOLOR_ARGB(255, 199, 166, 255));
    y += line + 4;
    for (int i = 0; i < NUM_PHRASES; i++)
    {
        std::string text = std::string(i == ms_nSelected ? "> " : "   ") + PHRASES[i];
        CDXFont::Draw(x, y, std::wstring(text.begin(), text.end()),
            i == ms_nSelected ? D3DCOLOR_ARGB(255, 255, 255, 255) : D3DCOLOR_ARGB(255, 170, 170, 170));
        y += line;
    }
}
