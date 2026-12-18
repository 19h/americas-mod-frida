/*
 * weather_time.h -- game clock, weather and time-cycle layouts for
 * game_scarlett_master.exe (image base 0x140000000, IDB db5572009a4f).
 *
 * Ledger references: Z-001..Z-008 (agent Z), L-011 (g_fwTimer_Game),
 * L-017 (task graphs). Offsets are derived statically from decompiled
 * readers and writers. Names are interpretations unless the comment says
 * "parser name" (recovered from a cracked reflection hash). Unknown
 * bytes are padded.
 *
 * Check: gcc -fsyntax-only -std=c11 weather_time.h
 */
#ifndef WEATHER_TIME_H
#define WEATHER_TIME_H

#include <stddef.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Clock (Z-001, Z-002, Z-003)                                         */
/* ------------------------------------------------------------------ */

/* 32-byte date/time block at 0x14AB5CDC0 (Z-001). */
typedef struct ClockDateTime {
    int32_t weekday;     /* +0x00 0..6                                  */
    int32_t day;         /* +0x04 1-based day of month                  */
    int32_t month;       /* +0x08 0..11                                 */
    int32_t year;        /* +0x0C clamped 1970..2499                    */
    int32_t hour;        /* +0x10 0..23                                 */
    int32_t minute;      /* +0x14 0..59                                 */
    int32_t second;      /* +0x18 0..59                                 */
    int32_t subsecond;   /* +0x1C sub-second part (units unverified)    */
} ClockDateTime;
_Static_assert(sizeof(ClockDateTime) == 32, "ClockDateTime size");
_Static_assert(offsetof(ClockDateTime, hour) == 0x10, "hour offset");

#define ADDR_CLOCK_DATETIME          0x14AB5CDC0ull /* ClockDateTime       */
#define ADDR_CLOCK_MODE              0x147F028DCull /* i32, 1 = fixed      */
#define ADDR_CLOCK_MULTIPLIER        0x147F028E0ull /* f32, default 1.0    */
#define ADDR_CLOCK_MS_PER_MINUTE     0x147F028E4ull /* i32, default 5000   */
#define ADDR_CLOCK_TIME_SET_FLAG     0x147F028E9ull /* u8                  */
#define ADDR_CLOCK_MINUTE_START_MS   0x147F028ECull /* u32                 */
#define ADDR_CLOCK_MS_INTO_MINUTE    0x147F028F0ull /* u32                 */
#define ADDR_CLOCK_PREV_SECS_1970    0x147F028F4ull /* u32                 */
#define ADDR_CLOCK_DELTA_SECS        0x148D7A990ull /* i32 game s / frame  */
#define ADDR_CLOCK_HOLD_FLAG         0x1492E0031ull /* u8, 1 = freeze      */
#define ADDR_FWTIMER_GAME            0x14ABBEF40ull /* L-011               */

/* Clock API (Z-003). Win64 calling convention. */
typedef void (*Clock_SetTime_fn)(int32_t h, int32_t m, int32_t s);    /* 0x143013920 */
typedef void (*Clock_SetDate_fn)(int32_t d, int32_t mon, int32_t y);  /* 0x143013AE0 */
typedef void (*Clock_AddTime_fn)(int32_t h, int32_t m, int32_t s);    /* 0x143013930 (arg order medium) */
typedef void (*Clock_SetMsPerGameMinute_fn)(int32_t ms);              /* 0x1430138D0 */
typedef int32_t (*Clock_GetMsPerGameMinute_fn)(void);                 /* 0x1410344A0 */

/* Time-config sample (record type 42, Z-003); array at 0x149AAE3EC,
 * count at 0x149AAE3E8, max 24. */
typedef struct TimeCycleSample {
    int32_t  hour;        /* +0x0 "hour"                                */
    int32_t  duration;    /* +0x4 "duration"                            */
    uint32_t mod_hash;    /* +0x8 joaat("uw_tc_mod" value)              */
    uint32_t interp_id;   /* +0xC "interpolation_type" id               */
} TimeCycleSample;
_Static_assert(sizeof(TimeCycleSample) == 16, "TimeCycleSample size");

/* ------------------------------------------------------------------ */
/* Weather tables (Z-004)                                              */
/* ------------------------------------------------------------------ */

/* Runtime per-weather visual settings, 368 bytes, built by
 * sub_141F6CCA0 from parser type 0xC6A7215F (312 B). Offsets past +32
 * other than those listed are not mapped. */
typedef struct WeatherVisualSettings {
    uint32_t name_hash;      /* +0x000 parser name "Name"                */
    float    sun;            /* +0x004 parser name "Sun"                 */
    float    wind_min;       /* +0x008 parser name "WindMin"             */
    float    wind_max;       /* +0x00C parser name "WindMax"             */
    float    wind_dir_deg;   /* +0x010 degrees (sub_141D906E0 * pi/180)  */
    float    unk14;          /* +0x014                                   */
    float    rain;           /* +0x018 "Rain" (medium, shuffle decode)   */
    float    snow;           /* +0x01C "Snow" (medium)                   */
    float    fog;            /* +0x020 "Fog" (medium)                    */
    uint8_t  unk24[332 - 36];
    uint32_t timecycle_hash; /* +0x14C name of the keyframe slot (Z-007) */
    uint8_t  unk150[348 - 336];
    uint32_t hash15c;        /* +0x15C default 0xE5B2E135                */
    uint8_t  unk160[360 - 352];
    uint32_t hash168;        /* +0x168 default 0x09654FCA                */
    uint32_t unk16c;
} WeatherVisualSettings;
_Static_assert(sizeof(WeatherVisualSettings) == 368, "WeatherVisualSettings size");
_Static_assert(offsetof(WeatherVisualSettings, timecycle_hash) == 332, "tc hash");

/* Runtime weather type, 56 bytes (sub_14236F3F0). Table pointer at
 * 0x14AB45EB8, count = (uint32_t)*(uint64_t *)0x14AB45E80. */
typedef struct WeatherType {
    uint32_t name_hash;                      /* +0x00 joaat(name)            */
    float    tc_override[8];                 /* +0x04..+0x20 -> tc vars 250..257 */
    uint32_t pad24;
    WeatherVisualSettings *settings;         /* +0x28                         */
    void    *extra40;                        /* +0x30 40-B entry (unmapped)   */
} WeatherType;
_Static_assert(sizeof(WeatherType) == 56, "WeatherType size");
_Static_assert(offsetof(WeatherType, settings) == 40, "settings offset");

#define ADDR_WEATHER_COUNTS          0x14AB45E80ull /* lo = nTypes, hi = nSettings */
#define ADDR_WEATHER_SETTINGS_PTR    0x14AB45E98ull /* WeatherVisualSettings*  */
#define ADDR_WEATHER_TYPES_PTR       0x14AB45EB8ull /* WeatherType*            */
#define ADDR_WEATHER_TC_NAMES        0x14AB45ED0ull /* +0x14 count, +0x18 char[16][] */

/* ------------------------------------------------------------------ */
/* Weather state (Z-005, Z-006)                                        */
/* ------------------------------------------------------------------ */

typedef struct WeatherBlend {          /* 0x14AB46190 */
    uint32_t prev_type;                /* index into WeatherType table   */
    uint32_t next_type;
    float    blend;                    /* 0..1, prev -> next             */
    uint32_t unk0c;
} WeatherBlend;
_Static_assert(sizeof(WeatherBlend) == 16, "WeatherBlend size");

typedef struct WeatherTransition {     /* 0x14AB461B0 */
    int32_t  target_type;              /* +0x00 -1 = none                */
    float    total_ms;                 /* +0x04                          */
    float    remaining_ms;             /* +0x08                          */
    float    progress;                 /* +0x0C 0..1                     */
    float    follow_up_duration;       /* +0x10 (0x14AB461C0)            */
    uint8_t  flag_c4;                  /* +0x14                          */
    uint8_t  force_at_end;             /* +0x15 (0x14AB461C5)            */
    uint8_t  flag_c6;                  /* +0x16                          */
    uint8_t  pad;
    uint32_t hold_until_secs_1970;     /* +0x18 (0x14AB461C8)            */
    int32_t  override_type;            /* +0x1C (0x14AB461CC) -1 = none  */
    uint8_t  frozen;                   /* +0x20 (0x14AB461D0)            */
} WeatherTransition;
_Static_assert(offsetof(WeatherTransition, override_type) == 0x1C, "override");
_Static_assert(offsetof(WeatherTransition, frozen) == 0x20, "frozen");

#define ADDR_WEATHER_BLEND           0x14AB46190ull /* WeatherBlend          */
#define ADDR_WEATHER_BLEND_PREVFRAME 0x14AB461A0ull
#define ADDR_WEATHER_TRANSITION      0x14AB461B0ull /* WeatherTransition     */
#define ADDR_WEATHER_CYCLE_POS       0x14AB46140ull /* {u32 idx, f32 dayfrac}, saved */
#define ADDR_WEATHER_XFADE_TYPES     0x14AB461E8ull /* {from, to}            */
#define ADDR_WEATHER_XFADE           0x14AB461F0ull /* {f32 blend, f32 dur s}*/
#define ADDR_WEATHER_WIND            0x14AB46200ull /* snapped from settings */
#define ADDR_WEATHER_DEBUG_FORCE     0x14AB46418ull /* i32 >= 0 forces       */

/* Weather API (Z-005). */
typedef void (*Weather_ForceNow_fn)(uint32_t type, uint32_t flags);              /* 0x142371E60 */
typedef void (*Weather_StartTransition_fn)(uint32_t type, float secs, uint8_t keep); /* 0x142370EB0 (arg types medium) */
typedef void (*Weather_SetOverride_fn)(int32_t type);                             /* 0x142371FA0 */
typedef void (*Weather_ClearOverride_fn)(void);                                   /* 0x142370E70 */
typedef void (*Weather_SetFrozen_fn)(uint8_t frozen);                             /* 0x1423721A0 */

/* ------------------------------------------------------------------ */
/* Time cycle (Z-007, Z-008)                                           */
/* ------------------------------------------------------------------ */

#define TC_NUM_VARS            1407
#define TC_KEYFRAME_F16_BYTES  2816   /* packed half floats             */
#define TC_KEYFRAME_F32_BYTES  5680   /* unpacked float[1420]           */
#define TC_FRAME_BYTES         0x1600 /* bytes copied to the frame each step */
#define TC_SLOT_BYTES          73280
#define TC_MAX_SLOTS           64
#define TC_SAMPLES             13
#define TC_REGIONS             2

typedef struct TimeCycleKeyframePacked {
    uint16_t half[TC_KEYFRAME_F16_BYTES / 2];
} TimeCycleKeyframePacked;

typedef struct TimeCycleSlot {          /* one weather timecycle file  */
    float   *high_level_vars;           /* +0x00                       */
    uint16_t high_level_count;          /* +0x08                       */
    uint8_t  pad0a[32 - 10];
    TimeCycleKeyframePacked kf[TC_REGIONS][TC_SAMPLES]; /* +0x20       */
    uint8_t  pad_tail[73248 - 32 - TC_REGIONS * TC_SAMPLES * TC_KEYFRAME_F16_BYTES];
    uint32_t name_hash;                 /* +73248                      */
    uint8_t  pad_end[TC_SLOT_BYTES - 73252];
} TimeCycleSlot;
_Static_assert(sizeof(TimeCycleSlot) == TC_SLOT_BYTES, "slot size");
_Static_assert(offsetof(TimeCycleSlot, name_hash) == 73248, "slot hash");

#define ADDR_TC_SLOTS          0x14AB46988ull /* TimeCycleSlot*         */
#define ADDR_TC_VARTABLE       0x14AB7ED20ull /* 24-B entries, hash +4  */
#define ADDR_TC_FRAME          0x14AB48D40ull /* current blended frame (float[]) */
#define ADDR_TC_DAYNUMBER      0x14AB4A3B8ull /* double days since 1970 */
#define ADDR_TC_FORCED_REGION  0x14AB4BAD4ull /* i32, -1 = auto         */
#define ADDR_TC_SAMPLE_HOURS   0x14764B2A8ull /* {f32 hour, f32 ...}[]  */
#define ADDR_SUN_DIRECTION     0x148617FD0ull /* float4, Z-008          */
#define ADDR_MOON_DIRECTION    0x148617FF0ull /* float4, medium, Z-008  */

#endif /* WEATHER_TIME_H */
