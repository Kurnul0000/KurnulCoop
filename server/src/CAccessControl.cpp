#include "stdafx.h"
#include "CAccessControl.h"
#include <random>

static std::string ToLower(std::string s)
{
    for (char& c : s)
        c = (char)tolower((unsigned char)c);
    return s;
}

void CAccessControl::Init(const std::string& passwordSetting)
{
    std::string setting = passwordSetting;
    while (!setting.empty() && isspace((unsigned char)setting.back()))
        setting.pop_back();

    std::string lower = ToLower(setting);
    if (lower == "auto")
        ms_sPassword = GeneratePassword();
    else if (lower == "none" || lower.empty())
        ms_sPassword.clear();
    else
        ms_sPassword = setting.substr(0, Config::MAX_ROOM_PASSWORD_LENGTH);

    LoadBans();
}

bool CAccessControl::CheckPassword(const char* attempt)
{
    if (ms_sPassword.empty())
        return true;
    if (!attempt)
        return false;
    // case-insensitive, people read these off a screen
    return ToLower(attempt) == ToLower(ms_sPassword);
}

std::string CAccessControl::GeneratePassword()
{
    static const char* words[] = {"grove", "ballas", "vagos", "aztecas", "cesar", "sweet", "smoke", "ryder", "tenpenny",
        "cluckin", "pizza", "lowrider", "hydra", "jetpack", "vinewood", "verona", "idlewood", "ganton", "willowfield",
        "palomino", "dillimore", "montgomery", "angelpine", "bayside", "tierra", "laspayasadas", "fortcarson",
        "elquebrados", "valle", "doherty", "garcia", "chinatown", "downtown", "calton", "juniper", "esplanade",
        "rockshore", "redsands", "whitewood", "pilgrim", "caligula", "fourdragons", "starfish", "sherman", "flint",
        "whetstone", "leafy", "chiliad"};

    std::random_device rd;
    std::mt19937 rng(rd());
    std::uniform_int_distribution<size_t> pickWord(0, ARRAY_SIZE(words) - 1);
    std::uniform_int_distribution<int> pickNumber(10, 99);

    return std::string(words[pickWord(rng)]) + "-" + std::to_string(pickNumber(rng));
}

bool CAccessControl::IsBanned(const std::string& code)
{
    if (code.empty())
        return false;
    for (auto& [bannedCode, note] : ms_vBans)
    {
        if (bannedCode == code)
            return true;
    }
    return false;
}

void CAccessControl::Ban(const std::string& code, const std::string& note)
{
    if (code.empty() || IsBanned(code))
        return;
    ms_vBans.emplace_back(code, note);
    SaveBans();
}

bool CAccessControl::Unban(const std::string& code)
{
    auto it = std::remove_if(ms_vBans.begin(), ms_vBans.end(), [&](auto& b) { return b.first == code; });
    if (it == ms_vBans.end())
        return false;
    ms_vBans.erase(it, ms_vBans.end());
    SaveBans();
    return true;
}

void CAccessControl::LoadBans()
{
    ms_vBans.clear();
    std::ifstream file(ms_szBansPath);
    std::string line;
    while (std::getline(file, line))
    {
        if (line.empty() || line[0] == '#')
            continue;
        // "CODE  optional note"
        size_t space = line.find_first_of(" \t");
        std::string code = line.substr(0, space);
        std::string note = space == std::string::npos ? "" : line.substr(line.find_first_not_of(" \t", space));
        if (!code.empty())
            ms_vBans.emplace_back(code, note);
    }
}

void CAccessControl::SaveBans()
{
    std::ofstream file(ms_szBansPath, std::ios::trunc);
    file << "# Banned player codes, one per line. Anything after the code is just a note.\n";
    for (auto& [code, note] : ms_vBans)
        file << code << (note.empty() ? "" : "  ") << note << "\n";
}
