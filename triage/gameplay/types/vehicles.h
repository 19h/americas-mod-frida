/*
 * vehicles.h -- vehicle-side layouts for game_scarlett_master.exe (image base 0x140000000,
 * IDB db5572009a4f). Static analysis only; nothing here has been checked at runtime.
 * Every field carries its ledger ID (findings.md) and a confidence: H/M/L.
 * Unknown bytes are padding. Do not trust sizes that are marked "partial".
 */
#ifndef GTA6_MOD_VEHICLES_H
#define GTA6_MOD_VEHICLES_H

#include <stdint.h>

typedef struct { float x, y, z, w; } veh_vec4;

/* ---------------------------------------------------------------- entity shell */
/* CVehicle is a thin CDynamicEntity (E-009/D-001): state lives in components.  */
typedef struct CVehicleShell {
    void     *vtbl;              /* 0x000 CVehicle vtable 0x1461F7650 (D-001)            H */
    uint8_t   _pad008[0x30 - 0x08];
    uint8_t   entityType;        /* 0x030 == 2 for vehicles (E-009)                       H */
    uint8_t   _pad031[0x38 - 0x31];
    void     *physInst;          /* 0x038 physics instance; velocity source (D-011)       M */
    uint8_t   _pad040[0x9C - 0x40];
    uint32_t  handle;            /* 0x09C idx:17|type:5|gen:10 (E-009)                    H */
    uint8_t   _pad0A0[0xFA - 0xA0];
    uint8_t   vehicleKind;       /* 0x0FA vehicle-type byte, 8..11 special (D-010)        M */
    uint8_t   _pad0FB[0x100 - 0xFB];
} CVehicleShell;                 /* partial */

/* ------------------------------------------------ typed component map (C-001) */
typedef struct VehCompPool { uintptr_t base; uint64_t stride; } VehCompPool;

enum VehicleComponentSlot {      /* vehicle map 0x14ABBDFD0 (D-005, C-001) */
    VEHC_PHYSICS      = 0,
    VEHC_CONTROL      = 12,
    VEHC_CORE         = 13,
    VEHC_DOOR         = 15,
    VEHC_DRIVETRAIN   = 16,
    VEHC_DRIVING      = 17,
    VEHC_ENGINE       = 18,
    VEHC_FLIGHTMODEL  = 20,
    VEHC_HANDLINGDATA = 23,
    VEHC_OCCUPANT     = 34,
    VEHC_SUSPENSION   = 43,
    VEHC_TASK         = 44,
    VEHC_WHEEL        = 50
};

/* Accessors (RVA = VA - 0x140000000). All take the entity handle (entity+0x9C). */
#define VA_Vehicle_GetHandlingDataComponent 0x144FE37F0ull /* C-001/C-003 H */
#define VA_Vehicle_GetEngineComponent       0x1450572A0ull /* C-001 H */
#define VA_Vehicle_GetDrivetrainComponent   0x145056860ull /* C-001 H */
#define VA_Vehicle_GetDrivingComponent      0x144E24670ull /* C-001 H */
#define VA_Vehicle_GetControlComponent      0x144EC2D10ull /* C-001 H */
#define VA_Vehicle_GetWheelComponent        0x14515D910ull /* C-001 H */
#define VA_Vehicle_GetSuspensionComponent   0x144E2AFA0ull /* C-001 H */
#define VA_Vehicle_GetTaskComponent         0x144FE39F0ull /* C-001 H */
#define VA_Entity_GetDamageComponent        0x144DB7B80ull /* D-008   H */
#define VA_Entity_GetDamageFraction         0x14524FBF0ull /* C-002   H */
#define VA_Entity_GetHealth                 0x1402BA4E0ull /* D-008   H */
#define VA_Vehicle_GetHealth                0x1402BAC90ull /* C-002   H */
#define VA_Entity_GetVelocityByHandle       0x143195630ull /* D-011   H */
#define VA_Ped_GetTransportUserComponent    0x144DD7540ull /* D-010   H */
#define VA_g_LocalPlayerPed                 0x14AB56E38ull /* D-007   H */
#define VA_VehicleMap_IndexStride           0x14ABBDFE4ull /* u32 n slots per entity, C-001 H */
#define VA_VehicleMap_IndexArray            0x14ABBDFF0ull /* u16* index map, C-001 H */
#define VA_VehicleMap_Pools                 0x14ABBE000ull /* VehCompPool* , C-001 H */

typedef uintptr_t (*Vehicle_GetComponent_fn)(uint32_t handle);
typedef void      (*Entity_GetHealth_fn)(uintptr_t entity, float *cur, float *max);
typedef void      (*Entity_GetVelocityByHandle_fn)(uint32_t handle, veh_vec4 *out);

/* ------------------------------------------------ CDamageComponent (C-002) */
/* shared component id 21, pool qword_1499AB138, ctor 0x14151A930, vtbl 0x14650F810 */
typedef struct CDamageComponentVeh {
    void     *vtbl;              /* 0x000 0x14650F810                                     H */
    uintptr_t owner;             /* 0x008 owner entity | low tag bits                     M */
    uint8_t   _pad010[0x20 - 0x10];
    void     *pedHealth;         /* 0x020 ped path: +0x68 -> {+0x38 max,+0x40 cur} (D-008) H */
    uint8_t   _pad028[0x70 - 0x28];
    float     damageFraction;    /* 0x070 0..1; vehicle health = (1-f)*1000; >=1 wrecked  H */
    uint8_t   _pad074[0x90 - 0x74];
    uint32_t  handleA;           /* 0x090 init 0x1FFFF (entity handle slot; meaning ?)     L */
    uint8_t   _pad094[0x894 - 0x94];
    int32_t   initValue1000;     /* 0x894 ctor writes 1000 (meaning ?)                    L */
} CDamageComponentVeh;           /* partial; element >= 0x8B0 bytes */

#define VEHICLE_MAX_HEALTH 1000.0f /* Entity_GetDefaultMaxHealth, data 0x146159C28 (C-002) H */

/* ------------------------------------- CVehicleHandlingDataComponent (C-003) */
/* veh slot 23, element 192 bytes; swiss-table keyed by parser type hash        */
typedef struct HandlingMapEntry { uint32_t typeHash; uint32_t index; } HandlingMapEntry;
typedef struct HandlingMapGroup {   /* 144 bytes */
    int8_t           ctrl[16];      /* 0x00 7-bit tags; high bit set = empty/stop   H */
    HandlingMapEntry slot[16];      /* 0x10                                          H */
} HandlingMapGroup;

typedef struct CVehicleHandlingDataComponent {
    void             *vtbl;          /* 0x00                                          M */
    uint8_t           _pad08[0x28 - 0x08];
    void            **objects;       /* 0x28 sub-handling object pointers [index]     H */
    uint32_t          groupCount;    /* 0x30 power of two; probe mask = n-1           H */
    uint32_t          _pad34;
    HandlingMapGroup *groups;        /* 0x38                                          H */
    uint8_t           _pad40[0xC0 - 0x40];
} CVehicleHandlingDataComponent;     /* 192 bytes (pool element size) */

/* Probe: h = fmix32(typeHash); tag = low 7 bits of (h2 computed as in 0x14004A9E0);
 * group = (h >> 7) & (groupCount-1), linear group probing until a ctrl byte < 0 is seen.
 * Exact tag formula: see 0x14004A9E0; simplest mod route is to scan every group/slot
 * for typeHash, which is exact.                                                   */

/* Sub-handling parser type hashes (= *(u32*)(stub+16) = desc+104). C-003/C-004.   */
#define HANDLING_T_BODY       0xB4E0F8B0u /* fMass, fInitialDragCoeff        stub 0x146DC9DC8 */
#define HANDLING_T_DRIVE      0xEDF48412u /* steering/brakes/drive bias       stub 0x146DC9BC0 */
#define HANDLING_T_SUSPENSION 0xBDAF2DC0u /*                                  stub 0x146C3C4F8 */
#define HANDLING_T_DAMAGE     0x7475B8EAu /* damage multipliers               stub 0x146C40ED8 */
#define HANDLING_T_PETROL     0x70317F27u /* fPetrolTankVolume                stub 0x146C3E830 */
#define HANDLING_T_ENGINE     0x88D3A1A3u /* fOilVolume (engine? M)           stub 0x146D7A268 */
#define HANDLING_T_BIKE       0x53C1E998u /*                                  stub 0x146CD95C0 */
#define HANDLING_T_FLYING     0x6D59C63Du /*                                  stub 0x146C49270 */
#define HANDLING_T_BOAT       0x7998E78Du /* vecMoveResistance, fProwRaiseMult stub 0x146DC9E48 */

/* All sub-handling objects begin with a vtable (CHandlingObject, 8 bytes). */
typedef struct HandlingBody {          /* 0xB4E0F8B0, 208 bytes */
    void    *vtbl;                     /* 0x00 */
    float    fMass;                    /* 0x08 H (parser name) */
    float    fInitialDragCoeff;        /* 0x0C H */
    float    unk10[4];                 /* 0x10 */
    veh_vec4 vec20;                    /* 0x20 */
    veh_vec4 vec30;                    /* 0x30 InertiaMultiplier? (crack 0x95D1533A, M) */
    veh_vec4 vec40;                    /* 0x40 */
    veh_vec4 LinearC;                  /* 0x50 crack, M */
    veh_vec4 LinearV;                  /* 0x60 crack, M */
    veh_vec4 AngularC;                 /* 0x70 crack, M */
    veh_vec4 AngularV;                 /* 0x80 crack, M */
    veh_vec4 vec90;                    /* 0x90 */
    uint32_t Flags;                    /* 0xA0 H */
    uint32_t unkA4;                    /* 0xA4 kind 11 */
    float    unkA8[8];                 /* 0xA8 */
    uint8_t  _padC8[0xD0 - 0xC8];
} HandlingBody;

/* HandlingDrive (0xEDF48412) is 528 bytes with 97 members; most are unnamed, so it is
 * described by byte offsets (all floats unless noted). H = parser name, M/L = crack.  */
enum HandlingDriveOff {
    HDRV_fSteeringLock            = 8,   /* H */
    HDRV_fDriveBias               = 96,  /* M */
    HDRV_fDriveBiasFront          = 100, /* H */
    HDRV_fDriveBiasRear           = 104, /* M */
    HDRV_FrontDifferential        = 108, /* M, 24-byte struct */
    HDRV_RearDifferential         = 132, /* M */
    HDRV_CentreDifferential       = 156, /* M */
    HDRV_fBrakeForce              = 180, /* H */
    HDRV_fBrakeBias               = 184, /* M */
    HDRV_fHandBrakeForce          = 204, /* H */
    HDRV_fABSBias                 = 220, /* L */
    HDRV_fTractionBias            = 256, /* M */
    HDRV_fLowSpeedTractionLossMult= 264, /* H */
    HDRV_fWheelMass               = 392, /* L */
    HDRV_fWheelOffset             = 396, /* L */
    HDRV_fFrontToe                = 412, /* M */
    HDRV_fRearToe                 = 416, /* M */
    HDRV_Flags                    = 520  /* H */
};

enum HandlingSuspensionOff {           /* 0xBDAF2DC0, 240 bytes */
    HSUS_fSuspensionCompDamp      = 8,   /* H */
    HSUS_fSuspensionReboundDamp   = 12,  /* H */
    HSUS_fSuspensionUpperLimit    = 140, /* H */
    HSUS_fSuspensionLowerLimit    = 144, /* H */
    HSUS_fSuspensionRaise         = 156, /* H */
    HSUS_fAntiRollBarForce        = 172, /* H */
    HSUS_fRollCentreHeight        = 176, /* M */
    HSUS_fBumpStopStiffness       = 188, /* L */
    HSUS_fBumpStopSize            = 192, /* L */
    HSUS_Wheels                   = 224  /* H */
};

typedef struct HandlingDamage {        /* 0x7475B8EA, 40 bytes (C-004/C-005) */
    void    *vtbl;                               /* 0x00 */
    float    fCollisionDamageMult;               /* 0x08 H */
    float    fWeaponDamageMult;                  /* 0x0C H */
    float    fDeformationDamageMult;             /* 0x10 H */
    float    fEngineDamageMult;                  /* 0x14 H */
    float    fExplosionForceMult;                /* 0x18 M (crack + use in 0x142545A40) */
    float    fWeaponDamageScaledToVehHealthMult; /* 0x1C H */
    uint32_t Flags;                              /* 0x20 H */
    uint32_t _pad24;
} HandlingDamage;

typedef struct HandlingPetrol {        /* 0x70317F27, 48 bytes */
    void    *vtbl;                     /* 0x00 */
    float    fPetrolTankVolume;        /* 0x08 H */
    float    unk0C;                    /* 0x0C read by 0x14004AAF0 as fallback  L */
    float    unk10;                    /* 0x10 returned by 0x14004A9E0           L */
    float    unk14[5];                 /* 0x14..0x27 */
    uint32_t Flags;                    /* 0x28 H */
    uint32_t _pad2C;
} HandlingPetrol;

/* ------------------------------------------------ CVehicleEngineComponent (C-008) */
typedef struct CVehicleEngineComponent {
    void    *vtbl;                     /* 0x00 */
    uintptr_t owner;                   /* 0x08 M */
    uint32_t flags;                    /* 0x10 bit 0x4 tested most (engine running? L) */
    uint8_t  _pad14[0x94 - 0x14];
    float    unk94;                    /* 0x94 L */
    uint8_t  _pad98[0xA4 - 0x98];
    float    valueA4;                  /* 0xA4 current (RPM or health?) L */
    float    valueA8;                  /* 0xA8 max L */
    uint8_t  _padAC[0xC4 - 0xAC];
    uint32_t countC4;                  /* 0xC4 L */
    void    *arrayC8;                  /* 0xC8 L */
    uint8_t  _padD0[0xEC - 0xD0];
    uint32_t countEC;                  /* 0xEC L */
    void    *arrayF0;                  /* 0xF0 L */
} CVehicleEngineComponent;             /* partial */

/* ---------------------------------------------------- player's vehicle (D-010) */
typedef struct CPedTransportUserComponentView {
    uint8_t   _pad00[0x10];
    uint32_t  flags;                   /* 0x010 bit 0x20 = in vehicle  H */
    uint8_t   _pad14[0x898 - 0x14];
    CVehicleShell *vehicle;            /* 0x898                        H */
} CPedTransportUserComponentView;      /* partial */

#endif /* GTA6_MOD_VEHICLES_H */
