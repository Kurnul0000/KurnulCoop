#pragma once

// Cutscenes the KurnulCoop way: the host watches the real cutscene (or scripted camera scene),
// everyone else is moved next to where it happens and keeps playing, with letterbox bars and a
// label, then gets put back near the host when it's over.
class CCutsceneRoam
{
public:
    static void Process();  // every frame
    static void Draw();     // after the HUD
    static void HandlePacket(Packets::World::SceneState* packet);

    // scene commands the host's script sends that a roaming player must not run
    static bool ShouldSkipOpcode(uint16_t opcode);

    static bool IsWatchingFromOutside() { return ms_nKind != Packets::World::SceneState::NONE; }

private:
    inline static uint8_t ms_nKind = Packets::World::SceneState::NONE;
};
