#pragma once

// Quick chat with a gamepad: hold Back/Select to open a list of short phrases, D-pad up/down to
// pick one, D-pad right to say it, D-pad left (or Back/Select again) to close.
class CGamepadChat
{
public:
    static void Process();  // every frame
    static void Draw();
    static bool IsOpen() { return ms_bOpen; }

private:
    inline static bool ms_bOpen = false;
    inline static int ms_nSelected = 0;
};
