#pragma once

// Debugging aid (KURNULCOOP_POOLWATCH=1): logs whatever writes over the vehicle pool's bookkeeping.
class CPoolWatch
{
public:
    static void Process();  // every frame, arms itself once the game is running
};
