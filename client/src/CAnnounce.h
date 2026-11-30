#pragma once

// Big text in the middle of everyone's screen for a few seconds, e.g. "Buddy won the race!".
class CAnnounce
{
public:
    // shows it here and, when we're the host, on everyone else's game
    // small = a short line at the top instead of big text in the middle
    static void Broadcast(const std::string& text, bool small = false, bool showHere = true);
    static void Show(const std::string& text, bool small = false);
    static void HandlePacket(Packets::World::Announcement* packet);
    static void Draw();
};
