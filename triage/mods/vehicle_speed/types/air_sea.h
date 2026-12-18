/* air_sea.h - aircraft / watercraft layouts for the 100x vehicle-speed mod.
 * Ledger: B-100..B-110 (mod/findings.md). IDA DB 6185f0b08931.
 * Offsets marked "crack" come from jcrack member-name cracks (medium).
 * Unnamed padding is kept so offsets match refl_members.tsv. */
#ifndef AIR_SEA_H
#define AIR_SEA_H

#include <stdint.h>
#include <stddef.h>

typedef struct { float x, y, z, w; } as_vec4;

/* B-100: CHandlingFlying, parser stub 0x146C49270, hash 6d59c63d, 160 B */
typedef struct as_handling_flying {
    float fThrust;                 /* +0 */
    float fThrustFallOff;          /* +4  (B-104: thrust -= v_fwd * this) */
    float fReverseThrustCoeff;     /* +8  crack, medium */
    float fThrustVectoring;        /* +12 */
    float fYawMult;                /* +16 */
    float fYawStabilise;           /* +20 */
    float fSideSlipMult;           /* +24 */
    float fRollMult;               /* +28 */
    float fRollStabilise;          /* +32 */
    float fPitchMult;              /* +36 */
    float fPitchStabilise;         /* +40 */
    float fFormLiftMult;           /* +44 */
    float fAttackLiftMult;         /* +48 */
    float fAttackDiveMult;         /* +52 */
    float fGearDownDragV;          /* +56 */
    float fGearDownLiftMult;       /* +60 */
    float fWindMult;               /* +64 */
    float fTurbulenceMult;         /* +68 crack */
    float fMoveRes;                /* +72 */
    float _pad76;                  /* +76 */
    as_vec4 vecTurnRes;            /* +80 */
    as_vec4 vecSpeedRes;           /* +96 */
    float fBodyDamageControlEffectMult; /* +112 */
    float _unk116[5];              /* +116..+132 unnamed */
    uint8_t _arr136[16];           /* +136 array member */
    float fSubmergeLevelToPullHeliUnderwater; /* +152 */
    float _pad156;                 /* +156 */
} as_handling_flying;
_Static_assert(sizeof(as_handling_flying) == 160, "flying 160");
_Static_assert(offsetof(as_handling_flying, vecSpeedRes) == 96, "speedres");
_Static_assert(offsetof(as_handling_flying, fSubmergeLevelToPullHeliUnderwater) == 152, "submerge");

/* Containers: f162038f (352 B, flying at +192), 6bbb5d79 (192 B, flying at +32) */
#define AS_FLYING_IN_F162038F 192u
#define AS_FLYING_IN_6BBB5D79 32u

/* B-101/B-104: CVehicleFlightModelComponent (accessor 0x145057780, slot 20).
 * Values COPIED from handling at init (sub_1415AA770). Offsets from comp base. */
enum {
    AS_FM_THRUST         = 32,  /* fThrust */
    AS_FM_CONST_001      = 36,  /* 0.01 (plane) */
    AS_FM_GEARDRAG       = 40,  /* plane: fGearDownDragV */
    AS_FM_YAW            = 44,
    AS_FM_PITCH          = 48,
    AS_FM_ROLL           = 52,
    AS_FM_SIDESLIP       = 80,
    AS_FM_THRUST_FALLOFF = 84,  /* read as a1[13] in sub_1438E6380 */
    AS_FM_THRUST_VECTOR  = 92,  /* rotor kinds; a1[15] */
    AS_FM_GRAVITY        = 120, /* rotor kinds: 9.8f */
    AS_FM_DEFLECT_A      = 160, /* clamped +-0.5235988 rad by sub_1438E62E0 */
    AS_FM_DEFLECT_B      = 168,
    AS_FM_RES_C0         = 176, /* local-frame resistance vectors, sub_1402C9B90 */
    AS_FM_RES_C1         = 192,
    AS_FM_RES_C2         = 208, /* quadratic term */
    AS_FM_NET_FORCE      = 416,
    AS_FM_NET_TORQUE     = 432,
    AS_FM_SECOND_MODE    = 784  /* optional 752-B object (VTOL?) */
};

/* B-105: phArchetypePhys (ctor 0x14095F7B0) */
enum {
    AS_ARCH_MASS          = 0x4C,
    AS_ARCH_GRAVITYFACTOR = 0x60,
    AS_ARCH_MAXSPEED      = 0x64, /* default 150.0f m/s */
    AS_ARCH_MAXANGSPEED   = 0x68, /* default 6.2831855f rad/s */
    AS_ARCH_BUOYANCY      = 0x6C
};

/* B-106: boat handling 8e179807 (stub 0x146C481C0, 928 B): absolute offsets */
enum {
    AS_BOAT_MAX_STEER_ANGLE  = 188, /* crack */
    AS_BOAT_RUDDER_FORCE     = 264, /* crack */
    AS_BOAT_PROP_RADIUS      = 284, /* crack */
    AS_BOAT_KEEL_ENABLE      = 288, /* u8 */
    AS_BOAT_KEEL_HOFF        = 292,
    AS_BOAT_KEEL_VOFF        = 296,
    AS_BOAT_KEEL_COUNT       = 308, /* i32, buoyancy samples */
    AS_BOAT_KEEL_FORCE_MULT  = 312,
    AS_BOAT_APPLY_KEEL_TORQ  = 316, /* u8 crack */
    AS_BOAT_IMPELLER_ENABLE  = 340, /* u8 */
    AS_BOAT_IMPELLER_OFFSET  = 344,
    AS_BOAT_IMPELLER_FORCE   = 348, /* crack */
    AS_BOAT_ROLL_TORQUE_MAX  = 388, /* crack, low-medium */
    AS_BOAT_SIZE             = 928
};

/* 7998e78d (stub 0x146DC9E48, 80 B) */
enum { AS_BOATX_MOVE_RES = 16, AS_BOATX_PROW_RAISE = 36, AS_BOATX_FLAG = 52 };

/* B-106: submarine 75149623 (stub 0x146C4E598, 80 B) */
typedef struct as_handling_sub {
    uint8_t _hdr[16];      /* +0 */
    as_vec4 vTurnRes;      /* +16 */
    float fMoveResXY;      /* +32 */
    float fMoveResZ;       /* +36 */
    float fPitchMult;      /* +40 */
    float fPitchAngle;     /* +44 */
    float fYawMult;        /* +48 */
    float fDiveSpeed;      /* +52 */
    float _unk56;          /* +56 */
    float fRollMult;       /* +60 */
    float fRollStab;       /* +64 */
    float fMaxRudderAngle; /* +68 crack */
    float _pad72[2];       /* +72 */
} as_handling_sub;
_Static_assert(sizeof(as_handling_sub) == 80, "sub 80");
_Static_assert(offsetof(as_handling_sub, fDiveSpeed) == 52, "dive");

/* B-108: veh+0xFA kind byte (medium) */
#define AS_VEH_KIND_OFF 0xFA
static inline int as_kind_is_aircraft(uint8_t k) { return k <= 6 && ((0x62u >> k) & 1u); }
static inline int as_kind_is_boat(uint8_t k)     { return k >= 9 && k <= 11; }
static inline int as_kind_is_sub_maybe(uint8_t k){ return k >= 12 && k <= 14; }

/* B-103: force clamp constants in sub_1402C9260 */
#define AS_FORCE_CLAMP_ACCEL     150.0f  /* 0x14615B35C */
#define AS_FORCE_CLAMP_RESCALE   149.9f  /* 0x1461747C0 */

/* Function addresses (image base 0x140000000) */
#define AS_FN_FM_UPDATE_ROTOR     0x1402C8430ull /* vtbl 0x1465118D0 slot 145 */
#define AS_FN_FM_FULL             0x1402C8C70ull
#define AS_FN_FM_SIMPLE           0x1438E5D50ull
#define AS_FN_APPLY_FORCE_CLAMP   0x1402C9260ull
#define AS_FN_APPLY_TORQUE        0x1402C94B0ull
#define AS_FN_COLLIDER_FORCE      0x14084F010ull
#define AS_FN_COLLIDER_TORQUE     0x14084F1F0ull
#define AS_FN_FM_INIT             0x1415AA770ull
#define AS_FN_BOAT_UPDATE         0x143CFED30ull
#define AS_FN_BOAT_FORCES         0x1402CF8B0ull
#define AS_FN_BUOY_BUILD          0x1416C0320ull
#define AS_FN_PLANE_PATH          0x1402C4000ull

typedef void (*as_apply_force_fn)(const as_vec4 *force, void *veh);

#endif /* AIR_SEA_H */
