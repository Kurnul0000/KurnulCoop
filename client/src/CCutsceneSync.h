#pragma once

// Everyone starts the host's cutscene at the same moment. Each game reports when it has the
// cutscene loaded, and while it's being got ready everyone sees who's in and who's ready. Once all
// are, a 5 second countdown runs; on the host, the script's "has the cutscene loaded?" check only
// says yes when it's over (or after 30 s, so a stuck player can't hold everyone up). The script
// then starts it, the synced start reaches the others, and since they're loaded already it plays
// right away on every screen. Playing alone there's no waiting at all.
class CCutsceneSync
{
public:
    static void InstallHooks();
    static void Process();  // every frame
    static void Draw();     // the "getting ready" screen, drawn over fades
    static void OnPlayerLoaded(playerid_t player, const char* name);
};
