#pragma once
#include <string>
#include <network/packets/players.h>

// Each joining player's progress (where they are, health, armour, money, weapons, skills),
// saved by the host's server in saves/<player code>.txt and handed back when they rejoin.
// The host's own progress is in their normal game save, so the host is never saved here.
class CPlayerSaves
{
public:
    static bool Load(const std::string& code, Packets::Players::PlayerProgress& out);
    static void Save(const std::string& code, const Packets::Players::PlayerProgress& progress);
};
