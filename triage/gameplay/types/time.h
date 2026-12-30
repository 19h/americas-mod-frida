/*
 * time.h -- frame timers, time scale and pause state for
 * game_scarlett_master.exe (image base 0x140000000, IDB db5572009a4f).
 *
 * Ledger references: Y-001..Y-008 (agent Y), L-004/L-011/L-012 (main loop),
 * Z-001..Z-003 (game clock, see weather_time.h). Offsets come from the
 * decompiled readers and writers of fwTimer_Update 0x1422264D0 and
 * fwTimer_Step 0x142226040. Names are interpretations unless a comment
 * says otherwise. Absolute addresses are for this build only.
 *
 * Check: gcc -fsyntax-only -std=c11 -Wall -Wextra time.h
 */
#ifndef GTA_TIME_H
#define GTA_TIME_H

#include <stddef.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/* fwTimer instance (Y-002, L-011). Stride between instances is 0x28,  */
/* but only the first 0x1C bytes are written by fwTimer_Step.          */
/* ------------------------------------------------------------------ */
typedef struct fwTimer {
    uint32_t time_ms;       /* +0x00 accumulated ms (wraps at 2^32)        */
    uint32_t frame_count;   /* +0x04 +1 per step                           */
    uint32_t prev_time_ms;  /* +0x08 time_ms before this step              */
    float    step_s;        /* +0x0C dt seconds (scaled/clipped per inst.) */
    uint32_t step_ms;       /* +0x10 (int)(step_s * 1000)                  */
    float    inv_step;      /* +0x14 1 / step_s                            */
    float    ms_carry;      /* +0x18 fractional ms carried to next step    */
} fwTimer;
_Static_assert(sizeof(fwTimer) == 0x1C, "fwTimer size");
_Static_assert(offsetof(fwTimer, step_s) == 0x0C, "step_s offset");
_Static_assert(offsetof(fwTimer, ms_carry) == 0x18, "ms_carry offset");

/* How fwTimer_Update steps each instance (Y-002).
 * scale: S = effective time scale, 1 = unscaled.
 * clip:  C = clamp to [g_fMinTimeStep, 1/15] (+ floor at g_fMinFrameTime when
 *        g_bUpdateTimersLate), U = raw QPC delta.
 * pause: P = frozen while paused, A = always advances. */
#define ADDR_FWTIMER_NONPAUSED_SCALED   0x14AB5D010ull /* S C A                 */
#define ADDR_FWTIMER_GAME               0x14ABBEF40ull /* S C P  g_fwTimer_Game */
#define ADDR_FWTIMER_SCALED_NONCLIPPED  0x1474FA558ull /* S U P                 */
#define ADDR_FWTIMER_NONSCALED_CLIPPED  0x14A943768ull /* 1 C P                 */
#define ADDR_FWTIMER_SCALED_CLIPPED2    0x14856C6B4ull /* S C P (role unknown)  */
#define ADDR_FWTIMER_SYSTEM             0x14A943788ull /* 1 U A                 */
#define ADDR_FWTIMER_NONSCALED_PAUSEDT  0x14A958358ull /* 1 C P; dt kept valid
                                                          while paused        */
#define ADDR_FWTIMER_NONPAUSED_NONSCALED  0x14A958380ull /* 1 C A               */
#define ADDR_FWTIMER_NONPAUSED_NONSCALED2 0x14AB73138ull /* 1 C A               */

/* Per-frame cache written at the end of fwTimer_Update (Y-002). */
typedef struct fwTimerCache {
    float game_step_s;      /* +0x00 g_fwTimer_Game.step_s                 */
    float game_inv_step;    /* +0x04 1 / step                              */
    float game_prev_time_s; /* +0x08 prev_time_ms * 0.001                  */
    float game_time_s;      /* +0x0C time_ms * 0.001                       */
} fwTimerCache;
_Static_assert(sizeof(fwTimerCache) == 16, "fwTimerCache size");

#define ADDR_FWTIMER_CACHE          0x14ABCE278ull /* fwTimerCache            */
#define ADDR_FRAME_ID               0x14ABCE29Cull /* u32 = system frame count */
#define ADDR_NONSCALED_STEP_COPY    0x14ABCE2D8ull /* f32 = 0x14A943768.step_s */
#define ADDR_APP_FRAME_COUNT        0x149AB3B28ull /* u64, ++ in CApp_FrameEnd */

/* ------------------------------------------------------------------ */
/* Raw clock and step limits (Y-001, Y-006)                            */
/* ------------------------------------------------------------------ */
#define ADDR_QPC_PREV               0x147446270ull /* i64 previous QPC stamp   */
#define ADDR_QPC_TICKS_TO_S         0x149E4F5C0ull /* f32 1/freq               */
#define ADDR_QPC_TICKS_TO_MS        0x14ABC3CA4ull /* f32 1000/freq            */
#define ADDR_QPC_TICKS_TO_US        0x149E4F5C4ull /* f32 1e6/freq             */
#define ADDR_QPC_TICKS_TO_NS        0x1471B6368ull /* f64 1e9/freq             */
#define ADDR_MIN_FRAME_TIME         0x146849844ull /* f32 1/target fps         */
#define ADDR_MIN_TIME_STEP          0x146847660ull /* f32 ~3.33e-4 at runtime  */
#define FWTIMER_MAX_STEP_S          (1.0f / 15.0f) /* literal 0.06666667       */
#define ADDR_UPDATE_TIMERS_LATE     0x147453CC0ull /* u8, 1 = after render sync
                                                      (default); 0 when the
                                                      updateTimersInOldLocation
                                                      param is present      */

/* ------------------------------------------------------------------ */
/* Time scale (Y-004, Y-005, Y-009)                                    */
/* ------------------------------------------------------------------ */
enum TimeScaleSlot {
    TIMESCALE_SLOT_CAMERA_FRAME = 0, /* camManager_PublishRenderedFrame      */
    TIMESCALE_SLOT_SCRIPT       = 1, /* TimeScale_SetScriptSlot 0x143E957B0   */
    TIMESCALE_SLOT_HUD_EXPAND   = 2, /* 0.1 while expand UI open (medium)    */
    TIMESCALE_SLOT_SPECIAL_ABILITY = 3, /* sub_140C4A7F0, focus/deadeye Y-009 (high) */
    TIMESCALE_SLOT_MELEE_DODGE  = 4, /* Melee_UpdateDodgeTimeScale (high)    */
    TIMESCALE_SLOT_VEHICLE_SLOWMO = 5, /* sub_140F88DE0, INPUT_VEH_SLOWMO_UD Y-009 */
    TIMESCALE_SLOT_EVENT_CLIP   = 6, /* sub_144C3F050/160, [0.2,1] (low)     */
    TIMESCALE_SLOT_COUNT        = 7
};

/* 0x146DD88F0: seven contiguous floats (xmmword + qword + dword). */
typedef struct TimeScaleSlots {
    float slot[TIMESCALE_SLOT_COUNT];
} TimeScaleSlots;
_Static_assert(sizeof(TimeScaleSlots) == 28, "TimeScaleSlots size");

#define ADDR_TIMESCALE_SLOTS        0x146DD88F0ull /* TimeScaleSlots          */
#define ADDR_TIMESCALE_EFFECTIVE    0x146DF5B80ull /* f32 min (or max) of slots */
#define ADDR_TIMESCALE_USE_MAX      0x14AB778B0ull /* i32, !=0 -> max mode     */
#define ADDR_TIMESCALE_SCRIPT_LOCK  0x1498F8278ull /* u8, slot 1 frozen        */
#define ADDR_TIMESCALE_SCRIPT_SAVED 0x14692CF1Cull /* f32 slot 1 saved by lock */

/* ------------------------------------------------------------------ */
/* Pause (Y-003)                                                       */
/* ------------------------------------------------------------------ */
#define ADDR_GAME_PAUSED            0x14ABBE2E0ull /* u8                       */
#define ADDR_SYSTEM_PAUSED          0x14ABBE2E1ull /* u8                       */
#define ADDR_SYSTEM_PAUSE_REQ       0x147446279ull /* u8 copied into ..2E1     */
#define ADDR_GAME_PAUSE_REQ_ON      0x14744627Aull /* u8 request pause         */
#define ADDR_GAME_PAUSE_REQ_OFF     0x14744627Bull /* u8 request unpause       */
#define ADDR_PAUSE_TOKEN_BITS       0x147446278ull /* u8 bit0: level-1 tokens,
                                                      bit1: level-2 tokens   */
#define ADDR_PAUSE_TOKEN_COUNTS     0x1474462F0ull /* u32[2] live tokens/level */
#define ADDR_PAUSE_TOKEN_LOCK       0x147446280ull /* lock object              */
#define ADDR_PAUSE_TOKEN_ITEMS      0x1474462B0ull /* item array base (ptr)    */
#define ADDR_PAUSE_TOKEN_LIVEBITS   0x1474462E0ull /* u32* live bitset         */

/* 16-byte pause token item returned by PauseToken_Acquire. */
typedef struct PauseToken {
    uint8_t level_mask;     /* +0x00 1 or 2                                */
    uint8_t pad[7];
    int64_t qpc_acquired;   /* +0x08 QueryPerformanceCounter at acquire    */
} PauseToken;
_Static_assert(sizeof(PauseToken) == 16, "PauseToken size");

/* ------------------------------------------------------------------ */
/* Functions (this build). Calling conventions are Win64.              */
/* ------------------------------------------------------------------ */
typedef void        (*fn_void)(void);
typedef PauseToken *(*fn_PauseToken_Acquire)(uint8_t level_mask);
typedef void        (*fn_PauseToken_Release)(PauseToken **handle);
typedef void        (*fn_TimeScale_SetScriptSlot)(float scale);
typedef void        (*fn_TimeScale_SetUseMax)(int32_t use_max);
typedef uint32_t    (*fn_GetGameTimeMs)(void);
typedef float       (*fn_GameSecondsSince)(uint32_t t_ms);
typedef uint8_t     (*fn_IsPaused)(void);

#define FN_FWTIMER_INIT             0x142226130ull /* (float 1/fps)            */
#define FN_FWTIMER_UPDATE           0x1422264D0ull /* fn_void                  */
#define FN_FWTIMER_STEP             0x142226040ull /* (fwTimer*, f32 raw, f32 scale, u8 clip) */
#define FN_FWTIMER_SESSION_RESET    0x145A55240ull /* fn_void                  */
#define FN_REQUEST_GAME_PAUSE       0x142226A50ull /* fn_void                  */
#define FN_REQUEST_GAME_UNPAUSE     0x142226A60ull /* fn_void                  */
#define FN_REQUEST_SYSTEM_PAUSE     0x142226A70ull /* fn_void                  */
#define FN_CLEAR_SYSTEM_PAUSE       0x142226A80ull /* fn_void                  */
#define FN_IS_GAME_PAUSED           0x14523C900ull /* fn_IsPaused              */
#define FN_IS_SYSTEM_PAUSED         0x14523C910ull /* fn_IsPaused              */
#define FN_IS_PAUSED_BY_TOKEN       0x144F7B6A0ull /* fn_IsPaused              */
#define FN_PAUSE_TOKEN_ACQUIRE      0x1422269B0ull /* fn_PauseToken_Acquire    */
#define FN_PAUSE_TOKEN_RELEASE      0x1459A31D0ull /* fn_PauseToken_Release    */
#define FN_TIMESCALE_SET_SCRIPT     0x143E957B0ull /* fn_TimeScale_SetScriptSlot */
#define FN_TIMESCALE_SET_USE_MAX    0x142226A90ull /* fn_TimeScale_SetUseMax   */
#define FN_GET_GAME_TIME_MS         0x1405F2EF0ull /* fn_GetGameTimeMs         */
#define FN_GAME_SECONDS_SINCE       0x1406D1EE0ull /* fn_GameSecondsSince      */
#define FN_GET_TARGET_FRAME_RATE    0x142241FD0ull /* float(void)              */

/* Convenience accessors for code running inside the process. */
#define TIME_PTR(addr, type)  ((type *)(uintptr_t)(addr))
#define GAME_TIMER()          TIME_PTR(ADDR_FWTIMER_GAME, fwTimer)
#define SYSTEM_TIMER()        TIME_PTR(ADDR_FWTIMER_SYSTEM, fwTimer)
#define TIME_SCALE()          (*TIME_PTR(ADDR_TIMESCALE_EFFECTIVE, float))

/* Recompute the effective time scale exactly as every slot writer does. */
static inline float time_scale_aggregate(const TimeScaleSlots *s, int32_t use_max)
{
    float r = s->slot[0];
    int i;
    for (i = 1; i < TIMESCALE_SLOT_COUNT; ++i) {
        float v = s->slot[i];
        if (use_max ? (v > r) : (v < r))
            r = v;
    }
    return r;
}

#endif /* GTA_TIME_H */
