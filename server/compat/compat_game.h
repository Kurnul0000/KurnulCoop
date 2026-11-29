// Portable stand-ins for the plugin-sdk game headers.
// Used only by the non-Windows (or 64-bit) server build: the server never touches game memory,
// it just needs the enums and the plain data types that travel inside packets.
#pragma once
#include <cstdint>
#include <cstring>
#include "serialize.h"
#include "CVector.h"
#include "../../third_party/plugin-sdk/plugin_sa/game_sa/eGlobalSpeechContexts.h"
#include "../../third_party/plugin-sdk/plugin_sa/game_sa/eModelID.h"
#include "../../third_party/plugin-sdk/plugin_sa/game_sa/ePedBones.h"
#include "../../third_party/plugin-sdk/plugin_sa/game_sa/ePedPieceTypes.h"
#include "../../third_party/plugin-sdk/plugin_sa/game_sa/eTaskType.h"
#include "../../third_party/plugin-sdk/plugin_sa/game_sa/eWeaponType.h"

// from ePedType.h
enum eCharCreatedBy
{
    UNUSED_CHAR = 0,
    RANDOM_CHAR,
    MISSION_CHAR,
    REPLAY_CHAR
};

enum ePedType : unsigned int
{
    PED_TYPE_PLAYER1,
    PED_TYPE_PLAYER2,
    PED_TYPE_PLAYER_NETWORK,
    PED_TYPE_PLAYER_UNUSED,
    PED_TYPE_CIVMALE,
    PED_TYPE_CIVFEMALE,
    PED_TYPE_COP,
    PED_TYPE_GANG1,
    PED_TYPE_GANG2,
    PED_TYPE_GANG3,
    PED_TYPE_GANG4,
    PED_TYPE_GANG5,
    PED_TYPE_GANG6,
    PED_TYPE_GANG7,
    PED_TYPE_GANG8,
    PED_TYPE_GANG9,
    PED_TYPE_GANG10,
    PED_TYPE_DEALER,
    PED_TYPE_MEDIC,
    PED_TYPE_FIREMAN,
    PED_TYPE_CRIMINAL,
    PED_TYPE_BUM,
    PED_TYPE_PROSTITUTE,
    PED_TYPE_SPECIAL,
    PED_TYPE_MISSION1,
    PED_TYPE_MISSION2,
    PED_TYPE_MISSION3,
    PED_TYPE_MISSION4,
    PED_TYPE_MISSION5,
    PED_TYPE_MISSION6,
    PED_TYPE_MISSION7,
    PED_TYPE_MISSION8
};

// from eCamMode.h
enum eCamMode : unsigned short
{
    MODE_NONE = 0x0,
    MODE_TOPDOWN = 0x1,
    MODE_GTACLASSIC = 0x2,
    MODE_BEHINDCAR = 0x3,
    MODE_FOLLOWPED = 0x4,
    MODE_AIMING = 0x5,
    MODE_DEBUG = 0x6,
    MODE_SNIPER = 0x7,
    MODE_ROCKETLAUNCHER = 0x8,
    MODE_MODELVIEW = 0x9,
    MODE_BILL = 0xA,
    MODE_SYPHON = 0xB,
    MODE_CIRCLE = 0xC,
    MODE_CHEESYZOOM = 0xD,
    MODE_WHEELCAM = 0xE,
    MODE_FIXED = 0xF,
    MODE_1STPERSON = 0x10,
    MODE_FLYBY = 0x11,
    MODE_CAM_ON_A_STRING = 0x12,
    MODE_REACTION = 0x13,
    MODE_FOLLOW_PED_WITH_BIND = 0x14,
    MODE_CHRIS = 0x15,
    MODE_BEHINDBOAT = 0x16,
    MODE_PLAYER_FALLEN_WATER = 0x17,
    MODE_CAM_ON_TRAIN_ROOF = 0x18,
    MODE_CAM_RUNNING_SIDE_TRAIN = 0x19,
    MODE_BLOOD_ON_THE_TRACKS = 0x1A,
    MODE_IM_THE_PASSENGER_WOOWOO = 0x1B,
    MODE_SYPHON_CRIM_IN_FRONT = 0x1C,
    MODE_PED_DEAD_BABY = 0x1D,
    MODE_PILLOWS_PAPS = 0x1E,
    MODE_LOOK_AT_CARS = 0x1F,
    MODE_ARRESTCAM_ONE = 0x20,
    MODE_ARRESTCAM_TWO = 0x21,
    MODE_M16_1STPERSON = 0x22,
    MODE_SPECIAL_FIXED_FOR_SYPHON = 0x23,
    MODE_FIGHT_CAM = 0x24,
    MODE_TOP_DOWN_PED = 0x25,
    MODE_LIGHTHOUSE = 0x26,
    MODE_SNIPER_RUNABOUT = 0x27,
    MODE_ROCKETLAUNCHER_RUNABOUT = 0x28,
    MODE_1STPERSON_RUNABOUT = 0x29,
    MODE_M16_1STPERSON_RUNABOUT = 0x2A,
    MODE_FIGHT_CAM_RUNABOUT = 0x2B,
    MODE_EDITOR = 0x2C,
    MODE_HELICANNON_1STPERSON = 0x2D,
    MODE_CAMERA = 0x2E,
    MODE_ATTACHCAM = 0x2F,
    MODE_TWOPLAYER = 0x30,
    MODE_TWOPLAYER_IN_CAR_AND_SHOOTING = 0x31,
    MODE_TWOPLAYER_SEPARATE_CARS = 0x32,
    MODE_ROCKETLAUNCHER_HS = 0x33,
    MODE_ROCKETLAUNCHER_RUNABOUT_HS = 0x34,
    MODE_AIMWEAPON = 0x35,
    MODE_TWOPLAYER_SEPARATE_CARS_TOPDOWN = 0x36,
    MODE_AIMWEAPON_FROMCAR = 0x37,
    MODE_DW_HELI_CHASE = 0x38,
    MODE_DW_CAM_MAN = 0x39,
    MODE_DW_BIRDY = 0x3A,
    MODE_DW_PLANE_SPOTTER = 0x3B,
    MODE_DW_DOG_FIGHT = 0x3C,
    MODE_DW_FISH = 0x3D,
    MODE_DW_PLANECAM1 = 0x3E,
    MODE_DW_PLANECAM2 = 0x3F,
    MODE_DW_PLANECAM3 = 0x40,
    MODE_AIMWEAPON_ATTACHED = 0x41
};

// from CGame.h
enum eVisibleArea
{
    AREA_MAIN_MAP = 0,
    AREA_HOTEL,
    AREA_MANSION,
    AREA_BANK,
    AREA_MALL,
    AREA_STRIP_CLUB,
    AREA_LAWYERS,
    AREA_COFFEE_SHOP,
    AREA_CONCERT_HALL,
    AREA_STUDIO,
    AREA_RIFLE_RANGE,
    AREA_BIKER_BAR,
    AREA_POLICE_STATION,
    AREA_EVERYWHERE,
    AREA_DIRT,
    AREA_BLOOD,
    AREA_OVALRING,
    AREA_MALIBU_CLUB,
    AREA_PRINT_WORKS,
    MAX_VISIBLE_AREAS
};

// from CVehicle.h
enum eCarWeapon {
    CAR_WEAPON_NOT_USED,
    CAR_WEAPON_HEAVY_GUN,
    CAR_WEAPON_FREEFALL_BOMB,
    CAR_WEAPON_LOCK_ON_ROCKET,
    CAR_WEAPON_DOUBLE_ROCKET
};

enum eDoorLock : unsigned int {
    DOORLOCK_NOT_USED,
    DOORLOCK_UNLOCKED,
    DOORLOCK_LOCKED,
    DOORLOCK_LOCKOUT_PLAYER_ONLY,
    DOORLOCK_LOCKED_PLAYER_INSIDE,
    DOORLOCK_COP_CAR,
    DOORLOCK_FORCE_SHUT_DOORS,
    DOORLOCK_SKIP_SHUT_DOORS
};

enum eVehicleType {
    VEHICLE_AUTOMOBILE,
    VEHICLE_MTRUCK,
    VEHICLE_QUAD,
    VEHICLE_HELI,
    VEHICLE_PLANE,
    VEHICLE_BOAT,
    VEHICLE_TRAIN,
    VEHICLE_FHELI,
    VEHICLE_FPLANE,
    VEHICLE_BIKE,
    VEHICLE_BMX,
    VEHICLE_TRAILER
};

enum eVehicleCreatedBy {
    RANDOM_VEHICLE = 1,
    MISSION_VEHICLE = 2,
    PARKED_VEHICLE = 3,
    PERMANENT_VEHICLE = 4
};

// from CRadar.h
enum eBlipAppearance {
    BLIP_FLAG_FRIEND, // It selects BLIP_COLOUR_BLUE. If unset toghether with BLIP_FLAG_THREAT, any color.
    BLIP_FLAG_THREAT  // It selects BLIP_COLOUR_RED. If unset toghether with BLIP_FLAG_FRIEND, any color.
};

enum eBlipType {
    BLIP_NONE,          // 0
    BLIP_CAR,           // 1
    BLIP_CHAR,          // 2
    BLIP_OBJECT,        // 3
    BLIP_COORD,         // 4 - Checkpoint.
    BLIP_CONTACTPOINT,  // 5 - Sphere.
    BLIP_SPOTLIGHT,     // 6
    BLIP_PICKUP,        // 7
    BLIP_AIRSTRIP       // 8
};

enum eBlipDisplay {
    BLIP_DISPLAY_NEITHER,    // 0
    BLIP_DISPLAY_MARKER_ONLY, // 1
    BLIP_DISPLAY_BLIP_ONLY,   // 2
    BLIP_DISPLAY_BOTH        // 3
};

enum eBlipColour {
    BLIP_COLOUR_RED,        // 0
    BLIP_COLOUR_GREEN,      // 1
    BLIP_COLOUR_BLUE,       // 2
    BLIP_COLOUR_WHITE,      // 3
    BLIP_COLOUR_YELLOW,     // 4
    BLIP_COLOUR_REDCOPY,    // 5 - What? It was BLIP_COLOUR_PURPLE.
    BLIP_COLOUR_BLUECOPY,   // 6 - Why? It was BLIP_COLOUR_CYAN.
    BLIP_COLOUR_THREAT,     // 7 - If BLIP_FLAG_FRIENDLY is not set (by default) it is BLIP_COLOUR_RED, else BLIP_COLOUR_BLUE.
    BLIP_COLOUR_DESTINATION // 8 - Default color.
};

enum eRadarSprite {
    RADAR_SPRITE_NONE,          // 0
    RADAR_SPRITE_WHITE,         // 1
    RADAR_SPRITE_CENTRE,        // 2
    RADAR_SPRITE_MAP_HERE,      // 3
    RADAR_SPRITE_NORTH,         // 4
    RADAR_SPRITE_AIRYARD,       // 5
    RADAR_SPRITE_AMMUGUN,       // 6
    RADAR_SPRITE_BARBERS,       // 7
    RADAR_SPRITE_BIGSMOKE,      // 8
    RADAR_SPRITE_BOATYARD,      // 9
    RADAR_SPRITE_BURGERSHOT,    // 10
    RADAR_SPRITE_BULLDOZER,     // 11
    RADAR_SPRITE_CATALINAPINK,  // 12
    RADAR_SPRITE_CESARVIAPANDO, // 13 - What? R* mistype?
    RADAR_SPRITE_CHICKEN,       // 14
    RADAR_SPRITE_CJ,            // 15
    RADAR_SPRITE_CRASH1,        // 16
    RADAR_SPRITE_DINER,         // 17 - Yet another one?
    RADAR_SPRITE_EMMETGUN,      // 18
    RADAR_SPRITE_ENEMYATTACK,   // 19
    RADAR_SPRITE_FIRE,          // 20
    RADAR_SPRITE_GIRLFRIEND,    // 21
    RADAR_SPRITE_HOSTPITAL,     // 22 - Again?
    RADAR_SPRITE_LOGOSYNDICATE, // 23
    RADAR_SPRITE_MADDOG,        // 24
    RADAR_SPRITE_MAFIACASINO,   // 25
    RADAR_SPRITE_MCSTRAP,       // 26
    RADAR_SPRITE_MODGARAGE,     // 27
    RADAR_SPRITE_OGLOC,         // 28
    RADAR_SPRITE_PIZZA,         // 29
    RADAR_SPRITE_POLICE,        // 30
    RADAR_SPRITE_PROPERTYG,     // 31
    RADAR_SPRITE_PROPERTYR,     // 32
    RADAR_SPRITE_RACE,          // 33
    RADAR_SPRITE_RYDER,         // 34
    RADAR_SPRITE_SAVEGAME,      // 35
    RADAR_SPRITE_SCHOOL,        // 36
    RADAR_SPRITE_QMARK,         // 37
    RADAR_SPRITE_SWEET,         // 38
    RADAR_SPRITE_TATTOO,        // 39
    RADAR_SPRITE_THETRUTH,      // 40
    RADAR_SPRITE_WAYPOINT,      // 41
    RADAR_SPRITE_TORENORANCH,   // 42
    RADAR_SPRITE_TRIADS,        // 43
    RADAR_SPRITE_TRIADSCASINO,  // 44
    RADAR_SPRITE_TSHIRT,        // 45
    RADAR_SPRITE_WOOZIE,        // 46
    RADAR_SPRITE_ZERO,          // 47
    RADAR_SPRITE_DATEDISCO,     // 48
    RADAR_SPRITE_DATEDRINK,     // 49
    RADAR_SPRITE_DATEFOOD,      // 50
    RADAR_SPRITE_TRUCK,         // 51
    RADAR_SPRITE_CASH,          // 52
    RADAR_SPRITE_FLAG,          // 53
    RADAR_SPRITE_GYM,           // 54
    RADAR_SPRITE_IMPOUND,       // 55
    RADAR_SPRITE_LIGHT,         // 56
    RADAR_SPRITE_RUNWAY,        // 57
    RADAR_SPRITE_GANGB,         // 58
    RADAR_SPRITE_GANGP,         // 59
    RADAR_SPRITE_GANGY,         // 60
    RADAR_SPRITE_GANGN,         // 61
    RADAR_SPRITE_GANGG,         // 62
    RADAR_SPRITE_SPRAY,/*,       // 63
    RADAR_SPRITE_TORENO*/       // 64
    RADAR_SPRITE_COUNT,
};

enum eRadarTraceHeight {
    RADAR_TRACE_LOW,
    RADAR_TRACE_HIGH,
    RADAR_TRACE_NORMAL
};

// from CWeapon.h
enum eWeaponState : unsigned int
{
    WEAPONSTATE_READY,
    WEAPONSTATE_FIRING,
    WEAPONSTATE_RELOADING,
    WEAPONSTATE_OUT_OF_AMMO,
    WEAPONSTATE_MELEE_MADECONTACT
};

// from CExplosion.h
enum eExplosionType {
    EXPLOSION_GRENADE,
    EXPLOSION_MOLOTOV,
    EXPLOSION_ROCKET,
    EXPLOSION_WEAK_ROCKET,
    EXPLOSION_CAR,
    EXPLOSION_QUICK_CAR,
    EXPLOSION_BOAT,
    EXPLOSION_AIRCRAFT,
    EXPLOSION_MINE,
    EXPLOSION_OBJECT,
    EXPLOSION_TANK_FIRE,
    EXPLOSION_SMALL,
    EXPLOSION_RC_VEHICLE
};

// from CWeather.h
enum eWeatherType {
    WEATHER_EXTRASUNNY_LA = 0,
    WEATHER_SUNNY_LA = 1,
    WEATHER_EXTRASUNNY_SMOG_LA = 2,
    WEATHER_SUNNY_SMOG_LA = 3,
    WEATHER_CLOUDY_LA = 4,
    WEATHER_SUNNY_SF = 5,
    WEATHER_EXTRASUNNY_SF = 6,
    WEATHER_CLOUDY_SF = 7,
    WEATHER_RAINY_SF = 8,
    WEATHER_FOGGY_SF = 9,
    WEATHER_SUNNY_VEGAS = 10,
    WEATHER_EXTRASUNNY_VEGAS = 11,
    WEATHER_CLOUDY_VEGAS = 12,
    WEATHER_EXTRASUNNY_COUNTRYSIDE = 13,
    WEATHER_SUNNY_COUNTRYSIDE = 14,
    WEATHER_CLOUDY_COUNTRYSIDE = 15,
    WEATHER_RAINY_COUNTRYSIDE = 16,
    WEATHER_EXTRASUNNY_DESERT = 17,
    WEATHER_SUNNY_DESERT = 18,
    WEATHER_SANDSTORM_DESERT = 19,
    WEATHER_UNDERWATER = 20,
    WEATHER_EXTRACOLOURS_1 = 21,
    WEATHER_EXTRACOLOURS_2 = 22
};

enum eWeatherRegion {
    WEATHER_REGION_DEFAULT = 0,
    WEATHER_REGION_LA = 1,
    WEATHER_REGION_SF = 2,
    WEATHER_REGION_LV = 3,
    WEATHER_REGION_DESERT = 4
};

// from CPed.h
enum eMoveState {
    PEDMOVE_NONE = 0,
    PEDMOVE_STILL,
    PEDMOVE_TURN_L,
    PEDMOVE_TURN_R,
    PEDMOVE_WALK,
    PEDMOVE_JOG,
    PEDMOVE_RUN,
    PEDMOVE_SPRINT
};

enum eFightingStyle
{
    STYLE_STANDARD = 4,
    STYLE_BOXING,
    STYLE_KUNG_FU,
    STYLE_KNEE_HEAD,
    STYLE_MELEE,
    STYLE_KNIFE,
    STYLE_BAT,
    STYLE_KATANA_CANE,
    STYLE_CHAINSAW,
    STYLE_DILDO,
    STYLE_FLOWER,
    STYLE_GRAB_KICK,
    STYLE_ELBOWS
};

// from CPad.h
class CControllerState {
public:
    signed short LeftStickX; // move/steer left (-128?)/right (+128)
    signed short LeftStickY; // move back(+128)/forwards(-128?)
    signed short RightStickX; // numpad 6(+128)/numpad 4(-128?)
    signed short RightStickY;
    
    signed short LeftShoulder1;
    signed short LeftShoulder2;
    signed short RightShoulder1; // target / hand brake
    signed short RightShoulder2; 
    
    signed short DPadUp; // radio change up           Next radio station / Call gang forward/Recruit gang member
    signed short DPadDown; // radio change down       Previous radio station / Gang stay back/Release gang (hold)
    signed short DPadLeft; //                         Skip trip/Action / Negative talk reply
    signed short DPadRight; //                        Next user MP3 track / Positive talk reply
    
    signed short Start;                             //Pause
    signed short Select;                            //Camera modes
    
    signed short ButtonSquare; // jump / reverse      Break/Reverse / Jump/Climb
    signed short ButtonTriangle; // get in/out        Exit vehicle / Enter veihcle
    signed short ButtonCross; // sprint / accelerate  Accelerate / Sprint/Swim
    signed short ButtonCircle; // fire                Fire weapon
    
    signed short ShockButtonL;
    signed short ShockButtonR; // look behind
    
    signed short m_bChatIndicated;
    signed short m_bPedWalk;
    signed short m_bVehicleMouseLook;
    signed short m_bRadioTrackSkip;
};
static_assert(sizeof(CControllerState) == 0x30);

// CDamageManager: only the fields that are sent over the wire, same order and limits as the client.
enum eWheelDamageState { DT_WHEEL_INTACT = 0, DT_WHEEL_BURST, DT_WHEEL_MISSING };
enum eDoorDamageState { DT_DOOR_INTACT = 0, DT_DOOR_SWINGING_FREE, DT_DOOR_BASHED, DT_DOOR_BASHED_AND_SWINGING_FREE, DT_DOOR_MISSING };
enum eLightDamageState { DT_LIGHT_OK = 0, DT_LIGHT_SMASHED };
enum ePanelDamageState { DT_PANEL_INTACT = 0, DT_PANEL_BASHED, DT_PANEL_BASHED2, DT_PANEL_MISSING };

struct CDamageManager
{
    uint8_t engine = 0;  // already compressed 0..5
    uint8_t wheels[4]{};
    uint8_t doors[6]{};
    uint8_t lights[4]{};
    uint8_t panels[7]{};

    template <typename Stream>
    bool Serialize(Stream& stream)
    {
        serialize_int(stream, engine, 0, 5);
        for (auto& w : wheels) serialize_int(stream, w, DT_WHEEL_INTACT, DT_WHEEL_MISSING);
        for (auto& dr : doors) serialize_int(stream, dr, DT_DOOR_INTACT, DT_DOOR_MISSING);
        for (auto& l : lights) serialize_int(stream, l, DT_LIGHT_OK, DT_LIGHT_SMASHED);
        for (auto& p : panels) serialize_int(stream, p, DT_PANEL_INTACT, DT_PANEL_MISSING);
        return true;
    }
};

class CPedClothesDesc
{
public:
    unsigned int m_anModelKeys[10]{};
    unsigned int m_anTextureKeys[18]{};
    float m_fFatStat = 0.0f;
    float m_fMuscleStat = 0.0f;

    template <typename Stream>
    bool Serialize(Stream& stream)
    {
        for (auto& k : m_anModelKeys) serialize_uint32(stream, k);
        for (auto& k : m_anTextureKeys) serialize_uint32(stream, k);
        serialize_float(stream, m_fFatStat);
        serialize_float(stream, m_fMuscleStat);
        return true;
    }
};

// from CEntryExit.h
struct SEntryExitFlags
{
    SEntryExitFlags()
    {
        bUnknownInterior = false;
        bUnknownPairing = false;
        bCreateLinkedPair = false;
        bRewardInterior = false;
        bUsedRewardEntrance = false;
        bCarsAndAircraft = false;
        bBikesAndMotorcycles = false;
        bDisableOnFoot = false;
        bAcceptNpcGroup = false;
        bFoodDateFlag = false;
        bUnknownBurglary = false;
        bDisableExit = false;
        bBurglaryAccess = false;
        bEnteredWithoutExit = false;
        bEnableAccess = false;
        bDeleteEnex = false;
    }
    unsigned short bUnknownInterior : 1;
    unsigned short bUnknownPairing : 1;
    unsigned short bCreateLinkedPair : 1;
    unsigned short bRewardInterior : 1;
    unsigned short bUsedRewardEntrance : 1;
    unsigned short bCarsAndAircraft : 1;
    unsigned short bBikesAndMotorcycles : 1;
    unsigned short bDisableOnFoot : 1;

    unsigned short bAcceptNpcGroup : 1;
    unsigned short bFoodDateFlag : 1;
    unsigned short bUnknownBurglary : 1;
    unsigned short bDisableExit : 1;
    unsigned short bBurglaryAccess : 1;
    unsigned short bEnteredWithoutExit : 1;
    unsigned short bEnableAccess : 1;
    unsigned short bDeleteEnex : 1;


    template <typename Stream>
    bool Serialize(Stream& stream)
    {
        serialize_bool(stream, bUnknownInterior);
        serialize_bool(stream, bUnknownPairing);
        serialize_bool(stream, bCreateLinkedPair);
        serialize_bool(stream, bRewardInterior);
        serialize_bool(stream, bUsedRewardEntrance);
        serialize_bool(stream, bCarsAndAircraft);
        serialize_bool(stream, bBikesAndMotorcycles);
        serialize_bool(stream, bDisableOnFoot);
        serialize_bool(stream, bAcceptNpcGroup);
        serialize_bool(stream, bFoodDateFlag);
        serialize_bool(stream, bUnknownBurglary);
        serialize_bool(stream, bDisableExit);
        serialize_bool(stream, bBurglaryAccess);
        serialize_bool(stream, bEnteredWithoutExit);
        serialize_bool(stream, bEnableAccess);
        serialize_bool(stream, bDeleteEnex);
        return true;
    }
};
static_assert(sizeof(SEntryExitFlags) == 0x2);

// from CRadar.h
#define MAX_RADAR_TRACES (175)
