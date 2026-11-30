#pragma once
#include "CWeather.h"
#include <CExplosion.h>

namespace Packets::World
{
// TODO: proper weather sync
class GameWeatherTime : public Packet
{
    DEFINE_PACKET_TYPE(GameWeatherTime, ePacketType::GAME_WEATHER_TIME, ePacketChannel::EVENT);

public:
    eWeatherType newWeather;
    eWeatherType oldWeather;
    // eWeatherType forcedWeather;
    uint8_t currentMonth;
    uint8_t currentDay;
    uint8_t currentHour;
    uint8_t currentMinute;

private:
    template <typename Stream>
    bool Serialize(Stream& stream)
    {
        if (Stream::IsWriting)
        {
            newWeather = VCLAMP(newWeather, WEATHER_EXTRASUNNY_LA, WEATHER_EXTRACOLOURS_2);
            oldWeather = VCLAMP(oldWeather, WEATHER_EXTRASUNNY_LA, WEATHER_EXTRACOLOURS_2);
            // forcedWeather = VCLAMP(forcedWeather, WEATHER_EXTRASUNNY_LA, WEATHER_EXTRACOLOURS_2);
            currentMonth = VCLAMP(currentMonth, 1, 12);
            currentDay = VCLAMP(currentDay, 1, 31);
            currentHour = VCLAMP(currentHour, 0, 23);
            currentMinute = VCLAMP(currentMinute, 0, 59);
        }
        serialize_int(stream, (int&)newWeather, WEATHER_EXTRASUNNY_LA, WEATHER_EXTRACOLOURS_2);
        serialize_int(stream, (int&)oldWeather, WEATHER_EXTRASUNNY_LA, WEATHER_EXTRACOLOURS_2);
        // serialize_int(stream, (int&)forcedWeather, WEATHER_EXTRASUNNY_LA, WEATHER_EXTRACOLOURS_2);

        serialize_int(stream, currentMonth, 1, 12);
        serialize_int(stream, currentDay, 1, 31);
        serialize_int(stream, currentHour, 0, 23);
        serialize_int(stream, currentMinute, 0, 59);

        return true;
    }
};

// unused for now
class AddExplosion : public Packet
{
    DEFINE_PACKET_TYPE(AddExplosion, ePacketType::ADD_EXPLOSION, ePacketChannel::EVENT);

public:
    eExplosionType type;
    WorldPositionCompressed pos;
    int time;
    bool usesSound;
    float cameraShake;
    bool isVisible;

private:
    template <typename Stream>
    bool Serialize(Stream& stream)
    {
        serialize_int(stream, (int&)type, EXPLOSION_GRENADE, EXPLOSION_RC_VEHICLE);
        serialize_object(stream, pos);
        serialize_int(stream, time, 0, 100);
        serialize_bool(stream, usesSound);
        serialize_compressed_float(stream, cameraShake, -1.0f, 1.0f, 0.01f);
        serialize_bool(stream, isVisible);

        return true;
    }
};

class TagUpdate : public Packet
{
    DEFINE_PACKET_TYPE(TagUpdate, ePacketType::TAG_UPDATE, ePacketChannel::EVENT);

public:
    struct Payload
    {
        int16_t pos_x = 0;
        int16_t pos_y = 0;
        int16_t pos_z = 0;
        bool bFullySprayed = false;
        uint8_t alpha = 0;
    } payload;

private:
    template <typename Stream>
    bool Serialize(Stream& stream)
    {
        serialize_int(stream, payload.pos_x, -3000, 3000);
        serialize_int(stream, payload.pos_y, -3000, 3000);
        serialize_int(stream, payload.pos_z, -3000, 3000);

        serialize_bool(stream, payload.bFullySprayed);
        if (payload.bFullySprayed)
        {
            payload.alpha = 255;
        }
        else
        {
            if (Stream::IsWriting)
            {
                uint8_t temp = payload.alpha / 8;
                serialize_int(stream, temp, 0, 31);
            }
            else if (Stream::IsReading)
            {
                uint8_t temp;
                serialize_int(stream, temp, 0, 31);
                payload.alpha = temp * 8;
            }
        }

        return true;
    }
};

class UpdateAllTags : public Packet
{
    DEFINE_PACKET_TYPE(UpdateAllTags, ePacketType::UPDATE_ALL_TAGS, ePacketChannel::EVENT);

public:
    TagUpdate::Payload tags[100];

private:
    template <typename Stream>
    bool Serialize(Stream& stream)
    {
        for (size_t i = 0; i < ARRAY_SIZE(tags); i++)
        {
            serialize_int(stream, tags[i].pos_x, -3000, 3000);
            serialize_int(stream, tags[i].pos_y, -3000, 3000);
            serialize_int(stream, tags[i].pos_z, -3000, 3000);
            bool bIsNull = false;
            bool bFullySprayed = false;
            if (Stream::IsWriting)
            {
                if (tags[i].alpha == 0)
                {
                    bIsNull = true;
                }
                serialize_bool(stream, bIsNull);
                if (bIsNull)
                {
                    continue;
                }

                if (tags[i].alpha == 255)
                {
                    bFullySprayed = true;
                }
                serialize_bool(stream, bFullySprayed);
                if (bFullySprayed)
                {
                    continue;
                }
                uint8_t temp = tags[i].alpha / 8;
                serialize_int(stream, temp, 0, 31);
            }
            else if (Stream::IsReading)
            {
                serialize_bool(stream, bIsNull);
                if (bIsNull)
                {
                    tags[i].alpha = 0;
                    continue;
                }

                serialize_bool(stream, bFullySprayed);
                if (bFullySprayed)
                {
                    tags[i].alpha = 255;
                    continue;
                }

                uint8_t temp;
                serialize_int(stream, temp, 0, 31);
                tags[i].alpha = temp * 8;
            }
        }
        return true;
    }
};

class UpdateMoonSize : public Packet
{
    DEFINE_PACKET_TYPE(UpdateMoonSize, ePacketType::UPDATE_MOON_SIZE, ePacketChannel::EVENT);

public:
    uint8_t moonSize;

private:
    template <typename Stream>
    bool Serialize(Stream& stream)
    {
        serialize_int(stream, moonSize, 0, 7);
        return true;
    }
};

// The crew shares one wanted level: when it changes for anyone, it changes for everyone.
class WantedLevel : public Packet
{
    DEFINE_PACKET_TYPE(WantedLevel, ePacketType::WANTED_LEVEL, ePacketChannel::EVENT);

public:
    uint8_t level = 0;  // stars, 0-6

private:
    template <typename Stream>
    bool Serialize(Stream& stream)
    {
        serialize_int(stream, level, 0, 6);
        return true;
    }
};
// Someone picked something up: the same pickup goes away (or starts its respawn timer) for everyone.
class PickupCollected : public Packet
{
    DEFINE_PACKET_TYPE(PickupCollected, ePacketType::PICKUP_COLLECTED, ePacketChannel::EVENT);

public:
    uint16_t index = 0;      // slot in CPickups::aPickUps, checked against model + position
    int16_t model = 0;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    bool removed = false;    // gone for good (one-time pickups, collectibles)
    uint32_t regenMs = 0;    // otherwise: comes back after this long

private:
    template <typename Stream>
    bool Serialize(Stream& stream)
    {
        serialize_int(stream, index, 0, 1023);
        serialize_int(stream, model, -1, 20000);
        serialize_float(stream, x);
        serialize_float(stream, y);
        serialize_float(stream, z);
        serialize_bool(stream, removed);
        if (!removed)
            serialize_uint32(stream, regenMs);
        return true;
    }
};
// A unique stunt jump was completed: it counts as done for the whole crew.
class StuntJumpDone : public Packet
{
    DEFINE_PACKET_TYPE(StuntJumpDone, ePacketType::STUNT_JUMP_DONE, ePacketChannel::EVENT);

public:
    SenderPlayerId senderPlayerid{};
    uint16_t index = 0;           // slot in the stunt jump pool
    float x = 0, y = 0, z = 0;    // corner of its start area, to make sure it's the same jump

private:
    template <typename Stream>
    bool Serialize(Stream& stream)
    {
        serialize_object(stream, senderPlayerid);
        serialize_int(stream, index, 0, 255);
        serialize_float(stream, x);
        serialize_float(stream, y);
        serialize_float(stream, z);
        return true;
    }
};
// Someone typed a cheat that changes the world (not just their own player).
class CheatUsed : public Packet
{
    DEFINE_PACKET_TYPE(CheatUsed, ePacketType::CHEAT_USED, ePacketChannel::EVENT);

public:
    SenderPlayerId senderPlayerid{};
    uint8_t index = 0;    // slot in CCheat::m_aCheatFunctions / m_aCheatsActive
    bool active = false;  // the cheat's on/off state after it was used

private:
    template <typename Stream>
    bool Serialize(Stream& stream)
    {
        serialize_object(stream, senderPlayerid);
        serialize_int(stream, index, 0, 91);
        serialize_bool(stream, active);
        return true;
    }
};
// A player set something on fire (flamethrower, molotov) or sprayed water on it.
class FireUpdate : public Packet
{
    DEFINE_PACKET_TYPE(FireUpdate, ePacketType::FIRE_UPDATE, ePacketChannel::EVENT);

public:
    SenderPlayerId senderPlayerid{};
    bool extinguish = false;
    float x = 0, y = 0, z = 0;
    float size = 1.0f;       // fire size, or the water's range when extinguishing
    float strength = 1.0f;   // extinguish only: how strong the water is
    uint32_t lifeMs = 0;     // start only
    int8_t generations = 0;  // start only: how far it may spread

private:
    template <typename Stream>
    bool Serialize(Stream& stream)
    {
        serialize_object(stream, senderPlayerid);
        serialize_bool(stream, extinguish);
        serialize_float(stream, x);
        serialize_float(stream, y);
        serialize_float(stream, z);
        serialize_float(stream, size);
        if (extinguish)
        {
            serialize_float(stream, strength);
        }
        else
        {
            serialize_uint32(stream, lifeMs);
            serialize_int(stream, generations, -1, 100);
        }
        return true;
    }
};
// The host's cutscene / scripted camera scene started, moved or ended. Only the host watches it;
// everyone else is put near it and keeps playing, with letterbox bars.
class SceneState : public Packet
{
    DEFINE_PACKET_TYPE(SceneState, ePacketType::SCENE_STATE, ePacketChannel::EVENT);

public:
    enum : uint8_t
    {
        NONE = 0,      // ended
        SCRIPTED = 1,  // scripted camera scene
        CUTSCENE = 2,  // real cutscene
        WATCHING = 3   // host is in a mod shop or Pay'n'Spray: the others watch through the host's camera
    };
    // x/y/z is always the host's own position (CJ), area the host's interior
    uint8_t kind = NONE;
    float x = 0, y = 0, z = 0;
    uint8_t area = 0;  // interior
    // WATCHING only: where the host's camera is and what it looks at
    float camX = 0, camY = 0, camZ = 0;
    float lookX = 0, lookY = 0, lookZ = 0;
    bool garage = false;  // WATCHING only: a mod shop / Pay'n'Spray (suggestions make sense), not a mission scene

private:
    template <typename Stream>
    bool Serialize(Stream& stream)
    {
        serialize_int(stream, kind, 0, 3);
        serialize_float(stream, x);
        serialize_float(stream, y);
        serialize_float(stream, z);
        serialize_int(stream, area, 0, 255);
        if (kind == WATCHING)
        {
            serialize_float(stream, camX);
            serialize_float(stream, camY);
            serialize_float(stream, camZ);
            serialize_float(stream, lookX);
            serialize_float(stream, lookY);
            serialize_float(stream, lookZ);
            serialize_bool(stream, garage);
        }
        return true;
    }
};
// A big line of text on everyone's screen, sent by the host's story script
// (e.g. "Buddy won the race!").
class Announcement : public Packet
{
    DEFINE_PACKET_TYPE(Announcement, ePacketType::ANNOUNCEMENT, ePacketChannel::EVENT);

public:
    enum : uint8_t
    {
        BIG = 0,   // middle of the screen, e.g. the race winner
        SMALL = 1  // one line at the top, e.g. a racer passing a checkpoint
    };
    uint8_t style = BIG;
    char text[64]{};

private:
    template <typename Stream>
    bool Serialize(Stream& stream)
    {
        serialize_int(stream, style, 0, 1);
        serialize_string(stream, text, sizeof(text));
        text[sizeof(text) - 1] = '\0';
        return true;
    }
};

// Which gangs hold a batch of territories, from the host's game (gang wars run there only).
class ZoneGangDensities : public Packet
{
    DEFINE_PACKET_TYPE(ZoneGangDensities, ePacketType::ZONE_GANG_DENSITIES, ePacketChannel::EVENT);

public:
    static constexpr int MAX_ZONES = 50;
    uint16_t first = 0;  // index of the first zone info
    uint8_t count = 0;
    uint8_t density[MAX_ZONES][10]{};
    uint8_t colour[MAX_ZONES][4]{};

private:
    template <typename Stream>
    bool Serialize(Stream& stream)
    {
        int f = first, c = count;
        serialize_int(stream, f, 0, 1023);
        serialize_int(stream, c, 0, MAX_ZONES);
        first = (uint16_t)f, count = (uint8_t)c;
        for (int i = 0; i < count; i++)
        {
            serialize_bytes(stream, density[i], 10);
            serialize_bytes(stream, colour[i], 4);
        }
        return true;
    }
};

}  // namespace Packets::World
