#pragma once

// Personal player code ("ABCD-EFGH").
//
// Made once per Windows user / Wine prefix, kept in HKCU\Software\KurnulCoop\playercode and
// sent to the server when connecting, so a host can recognise a returning player and
// kick or ban by code instead of by nickname. It is random, not tied to the hardware.

#include <cstdint>
#include <cstring>
#include <string>

#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#endif

namespace PlayerCode
{
// no 0/O, 1/I/L so it can be read out loud or typed from a screenshot
inline constexpr char kAlphabet[] = "ABCDEFGHJKMNPQRSTUVWXYZ23456789";
inline constexpr size_t kLength = 9;  // 8 symbols and a dash

inline bool IsValid(const char* code)
{
    if (!code || std::strlen(code) != kLength)
        return false;
    for (size_t i = 0; i < kLength; i++)
    {
        if (i == 4)
        {
            if (code[i] != '-')
                return false;
            continue;
        }
        if (!std::strchr(kAlphabet, code[i]) || code[i] == '\0')
            return false;
    }
    return true;
}

// upper-cases and tolerates a missing dash, returns "" when it cannot be fixed up
inline std::string Normalize(const std::string& in)
{
    std::string symbols;
    for (char c : in)
    {
        if (c >= 'a' && c <= 'z')
            c = (char)(c - 'a' + 'A');
        if (c == '-' || c == ' ')
            continue;
        symbols += c;
    }
    if (symbols.size() != 8)
        return "";
    std::string out = symbols.substr(0, 4) + "-" + symbols.substr(4);
    return IsValid(out.c_str()) ? out : "";
}

#ifdef _WIN32
inline std::string Generate()
{
    uint8_t random[8]{};
    if (BCryptGenRandom(nullptr, random, sizeof(random), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0)
    {
        // extremely unlikely, fall back to something that is at least different per run
        LARGE_INTEGER counter;
        QueryPerformanceCounter(&counter);
        uint64_t x = (uint64_t)counter.QuadPart ^ ((uint64_t)GetCurrentProcessId() << 32);
        std::memcpy(random, &x, sizeof(random));
    }

    std::string code;
    for (int i = 0; i < 8; i++)
    {
        if (i == 4)
            code += '-';
        code += kAlphabet[random[i] % (sizeof(kAlphabet) - 1)];
    }
    return code;
}

inline bool Load(std::string& out)
{
    // KurnulCoop key first, then the CoopAndreas one so a code made before the rename carries over
    HKEY key;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\KurnulCoop", 0, KEY_READ, &key) != ERROR_SUCCESS &&
        RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\CoopAndreas", 0, KEY_READ, &key) != ERROR_SUCCESS)
        return false;

    char buffer[32]{};
    DWORD size = sizeof(buffer) - 1;
    DWORD type = 0;
    LONG result = RegQueryValueExA(key, "playercode", nullptr, &type, reinterpret_cast<LPBYTE>(buffer), &size);
    RegCloseKey(key);

    if (result != ERROR_SUCCESS || type != REG_SZ)
        return false;

    out = Normalize(buffer);
    return !out.empty();
}

inline void Save(const std::string& code)
{
    HKEY key;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\KurnulCoop", 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_WRITE,
            nullptr, &key, nullptr) == ERROR_SUCCESS)
    {
        RegSetValueExA(key, "playercode", 0, REG_SZ, (const BYTE*)code.c_str(), (DWORD)code.size() + 1);
        RegCloseKey(key);
    }
}

inline void ShowFirstTimeMessage(HWND owner, const std::string& code)
{
    std::string text =
        "Your personal player code is:\n\n"
        "        " + code + "\n\n"
        "It is sent to servers you join so the host can tell it is you, even if you change your nickname. "
        "You don't need to type it anywhere; it is saved on this PC.\n\n"
        "If a host asks for your code (for a whitelist or to unban you), give them this one. "
        "You can see it again any time in the launcher.";
    MessageBoxA(owner, text.c_str(), "KurnulCoop - your player code", MB_OK | MB_ICONINFORMATION);
}

// returns the saved code, creating (and announcing) one the first time
inline std::string GetOrCreate(HWND owner, bool announceIfNew = true)
{
    std::string code;
    if (Load(code))
        return code;

    code = Generate();
    Save(code);
    if (announceIfNew)
        ShowFirstTimeMessage(owner, code);
    return code;
}
#endif
}  // namespace PlayerCode
