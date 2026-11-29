#pragma once
#include <string>
#include <vector>

// Room password and the code ban list (bans.txt next to the server).
class CAccessControl
{
public:
    // `passwordSetting` comes from server-config.ini:
    //   auto       -> a new easy-to-type password every start (default)
    //   none / ""  -> no password
    //   anything   -> that exact password
    static void Init(const std::string& passwordSetting);

    static bool HasPassword() { return !ms_sPassword.empty(); }
    static const std::string& GetPassword() { return ms_sPassword; }
    static void SetPassword(const std::string& password) { ms_sPassword = password; }
    static bool CheckPassword(const char* attempt);
    static std::string GeneratePassword();

    static bool IsBanned(const std::string& code);
    static void Ban(const std::string& code, const std::string& note);
    static bool Unban(const std::string& code);
    static std::vector<std::pair<std::string, std::string>> GetBans() { return ms_vBans; }

private:
    static void LoadBans();
    static void SaveBans();

    inline static std::string ms_sPassword;
    inline static std::vector<std::pair<std::string, std::string>> ms_vBans;  // code, note
    inline static const char* ms_szBansPath = "bans.txt";
};
