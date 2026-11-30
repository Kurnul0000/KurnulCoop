#pragma once

// Mission circles (start markers at the contacts, destinations during a mission) wait for the
// whole crew: when the host steps into a circle the story script draws, every other player who
// is nearby has to be in it too. Players further away aren't waited for, and after a few
// seconds the host alone is enough again, so nobody can hold up the story.
class CMarkerSync
{
public:
    static void InstallHooks();
    static void Draw();
};
