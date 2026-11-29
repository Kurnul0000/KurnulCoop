#pragma once

#include <cstdint>

#define COOPANDREAS_VERSION "0.3.0-alpha"
struct Config
{
    static constexpr uint16_t DEFAULT_PORT = 6767;
    static constexpr uint16_t MAX_SERVER_PLAYERS = 8;
    static constexpr uint16_t MAX_SERVER_VEHICLES = 255;
    static constexpr uint16_t MAX_SERVER_PEDS = 255;
    static constexpr uint16_t MAX_NICKNAME_LENGTH = 24;
    static constexpr uint16_t MAX_CHAT_MESSAGE_LENGTH = 128;
    static constexpr uint16_t MAX_SKIN_NAME_LENGTH = 23;   // "cj", a peds.ide model or a story character
    static constexpr uint16_t PLAYER_CODE_LENGTH = 9;     // "ABCD-EFGH"
    static constexpr uint16_t MAX_ROOM_PASSWORD_LENGTH = 32;
    static constexpr uint32_t INTERP_BUFFER_DELAY_MS = 50;

#ifdef COOP_CLIENT
    static constexpr bool IsClient = true;
    static constexpr bool IsServer = false;
#endif
#ifdef COOP_SERVER
    static constexpr bool IsClient = false;
    static constexpr bool IsServer = true;
#endif
};
