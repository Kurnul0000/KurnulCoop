#pragma once

// The lowrider contests and the dancing run on the host only, so on the other players' games
// nothing draws the beat arrows. Once the host's synced PLAY_BEAT_TRACK has the same track playing
// here, the game's own beat display script (BDISPLY) is started locally: it reads that track, so
// the arrows match the host's, and it ends by itself when the track stops.
class CBeatDisplaySync
{
public:
    static void OnSyncedPlay();
    static void Process();  // every frame
};
