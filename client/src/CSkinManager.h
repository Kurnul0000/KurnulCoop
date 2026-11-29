#pragma once
#include <string>

class CPlayerPed;

// The character each player picked in the launcher ("cj", a regular ped like "fam1", or a story
// character like "sweet"). Applied to the local player and to the other players' peds, and put
// back whenever the game resets the model (respawn, mission scripts, after cutscenes).
class CSkinManager
{
public:
    static void InstallHooks();
    static void SetLocalSkin(const std::string& skin);
    static const std::string& GetLocalSkin() { return LocalSkin(); }

    // call once connected (and again after reconnecting) so the others see our pick
    static void SendLocalSkin();

    // every frame
    static void Process();

    // returns false while the model is still streaming in
    static bool Apply(CPlayerPed* ped, int playerIndex, const std::string& skin);

private:
    static int ResolveModel(const std::string& skin);

    // set from a global constructor (launch args), so not a global std::string itself
    static std::string& LocalSkin()
    {
        static std::string s = "cj";
        return s;
    }
};
