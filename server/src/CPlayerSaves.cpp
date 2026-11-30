#include "stdafx.h"
#include "CPlayerSaves.h"
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>

static const char* SAVE_DIR = "saves";

// codes look like ABCD-EFGH; anything else never becomes a file name
static bool IsSafeCode(const std::string& code)
{
    if (code.empty() || code.size() > 16)
        return false;
    for (char c : code)
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-'))
            return false;
    return true;
}

static std::string PathFor(const std::string& code)
{
    return std::string(SAVE_DIR) + "/" + code + ".txt";
}

bool CPlayerSaves::Load(const std::string& code, Packets::Players::PlayerProgress& out)
{
    if (!IsSafeCode(code))
        return false;

    std::ifstream file(PathFor(code));
    if (!file)
        return false;

    out = Packets::Players::PlayerProgress{};
    bool havePosition = false;
    std::string line;
    while (std::getline(file, line))
    {
        size_t eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        std::string key = line.substr(0, eq);
        const char* value = line.c_str() + eq + 1;

        if (key == "position")
            havePosition = sscanf(value, "%f %f %f %f", &out.x, &out.y, &out.z, &out.heading) == 4;
        else if (key == "area")
            out.area = (uint8_t)atoi(value);
        else if (key == "health")
            out.health = (float)atof(value);
        else if (key == "armour")
            out.armour = (float)atof(value);
        else if (key == "money")
            out.money = atoi(value);
        else if (key == "weapon" && out.weaponCount < Packets::Players::PlayerProgress::MAX_WEAPONS)
        {
            unsigned type = 0, ammo = 0;
            if (sscanf(value, "%u %u", &type, &ammo) == 2 && type < 256)
            {
                out.weapons[out.weaponCount].type = (uint8_t)type;
                out.weapons[out.weaponCount].ammo = ammo;
                out.weaponCount++;
            }
        }
        else if (key == "stat" && out.statCount < Packets::Players::PlayerProgress::MAX_STATS)
        {
            unsigned id = 0;
            float v = 0;
            if (sscanf(value, "%u %f", &id, &v) == 2 && id < 65536)
            {
                out.stats[out.statCount].id = (uint16_t)id;
                out.stats[out.statCount].value = v;
                out.statCount++;
            }
        }
    }
    return havePosition;
}

void CPlayerSaves::Save(const std::string& code, const Packets::Players::PlayerProgress& progress)
{
    if (!IsSafeCode(code))
        return;

    std::error_code ec;
    std::filesystem::create_directories(SAVE_DIR, ec);

    std::ostringstream text;
    char buffer[128];
    snprintf(buffer, sizeof(buffer), "position=%.3f %.3f %.3f %.3f\n", progress.x, progress.y, progress.z, progress.heading);
    text << buffer;
    text << "area=" << (int)progress.area << "\n";
    snprintf(buffer, sizeof(buffer), "health=%.1f\narmour=%.1f\n", progress.health, progress.armour);
    text << buffer;
    text << "money=" << progress.money << "\n";
    for (int i = 0; i < progress.weaponCount && i < Packets::Players::PlayerProgress::MAX_WEAPONS; i++)
        text << "weapon=" << (int)progress.weapons[i].type << " " << progress.weapons[i].ammo << "\n";
    for (int i = 0; i < progress.statCount && i < Packets::Players::PlayerProgress::MAX_STATS; i++)
    {
        snprintf(buffer, sizeof(buffer), "stat=%u %.3f\n", (unsigned)progress.stats[i].id, progress.stats[i].value);
        text << buffer;
    }

    // write next to it first so a crash mid-write never leaves a half file behind
    std::string path = PathFor(code), temp = path + ".tmp";
    {
        std::ofstream file(temp, std::ios::trunc);
        if (!file)
            return;
        file << text.str();
    }
    std::filesystem::rename(temp, path, ec);
    if (ec)
    {
        std::filesystem::remove(path, ec);
        std::filesystem::rename(temp, path, ec);
    }
}
