/* Ground-vehicle speed surface, game_scarlett_master.exe (IDA hash 6185f0b08931).
 * Static analysis only; see mod/findings.md B-001..B-013 and ../ground.md.
 * Offsets are byte offsets; "_maybe" marks medium/low confidence. */
#ifndef VEHICLE_SPEED_GROUND_H
#define VEHICLE_SPEED_GROUND_H

#include <stddef.h>
#include <stdint.h>

#define GROUND_IMAGE_BASE 0x140000000ULL

/* Functions (VA) */
#define VA_VehSim_ctor                 0x141666700ULL /* B-001, size 17248 */
#define VA_VehSim_vtbl                 0x1461FA1C0ULL /* B-001 */
#define VA_VehSim_vtbl_slot3_Update    0x1461FA1D8ULL /* -> sub_1451332F0 */
#define VA_VehSim_Update_maybe         0x1451332F0ULL /* B-001 */
#define VA_VehSim_SubstepCount         0x1451351E0ULL /* B-002 */
#define VA_VehSim_Substep_maybe        0x145EB4010ULL /* B-003 */
#define VA_VehSim_Step_maybe           0x14026F7A0ULL /* B-003 */
#define VA_VehSim_FrameSetup_maybe     0x1406AD5E0ULL /* B-012 */
#define VA_VehSim_EnsureAndStep_maybe  0x143CF4550ULL /* B-012 */
#define VA_VehPhys_Update_maybe        0x14518C6F0ULL /* B-012 */
#define VA_EngineSim_InitFromHandling_maybe 0x1453B9CE0ULL /* B-004 */
#define VA_EngineSim_IntegrateOmega_maybe   0x1451994F0ULL /* B-005 */
#define VA_EngineComp_Update_maybe     0x140049600ULL /* B-006 */
#define VA_Gearbox_Init_maybe          0x140F61350ULL /* B-007 */
#define VA_Gearbox_ComputeFinalDrive_maybe 0x140F61D30ULL /* B-008 */
#define VA_Gearbox_DeriveFinalDrive_maybe  0x140F61F40ULL /* B-008 */
#define VA_Gearbox_GetTotalRatio_maybe 0x144EC73E0ULL /* B-008 */
#define VA_Gearbox_Step_maybe          0x14519B420ULL /* B-003 */
#define VA_SpeedRemapCurve_maybe       0x1453816E0ULL /* B-008 */
#define VA_SetTopSpeedPercent_maybe    0x143D52950ULL /* B-009 */
#define VA_Brakes_Step_maybe           0x145192470ULL /* B-010 */
#define VA_TyreContact_maybe           0x145380D60ULL /* B-013 */

/* Data (VA) */
#define VA_g_HandlingEngineDefault     0x1492E3158ULL /* B-004 */
#define VA_g_TransmissionDefault_maybe 0x1492E3330ULL /* B-007 */
#define VA_g_parStub_Transmission_maybe 0x146C3E460ULL /* B-007, type 6fdd2f18 */
#define VA_SpeedRemap_X                0x1461F7AE0ULL /* float[5] m/s */
#define VA_SpeedRemap_Y                0x1461F7B00ULL /* float[5] m/s */

/* HandlingEngine (parser type 0x88d3a1a3, 352 bytes) - partial */
enum HandlingEngineOff {
    HENG_fTorqueCurve             = 0x08, /* curve object, B-004 */
    HENG_fEngineInertia           = 0x18, /* float, B-004 */
    HENG_fPeakEngineBraking_maybe = 0x1C, /* float, B-004 */
    HENG_fEngineTorqueMultiplier  = 0x20, /* float, B-004 */
    HENG_fOilVolume               = 0x48  /* float */
};

/* Transmission sub-handling (parser type 0x6fdd2f18, 248 bytes) - partial */
enum TransmissionOff {
    TRN_fClutchDelay_maybe         = 0x2C,
    TRN_fShiftDelay_maybe          = 0x80,
    TRN_fUpShiftDelay_maybe        = 0x84,
    TRN_fDownShiftDelay_maybe      = 0x88,
    TRN_fGearboxMaxSpeed           = 0x9C, /* m/s, B-008 */
    TRN_fReverseThrottleMult       = 0xA0, /* B-007 */
    TRN_fSpeedLimiter_maybe        = 0xA4, /* consumer not found, B-013 */
    TRN_fReverseSpeedLimiter_maybe = 0xA8,
    TRN_fDriveBiasFront            = 0xAC,
    TRN_nGears_u16_maybe           = 0xC0,
    TRN_fFinalDriveRatio           = 0xD8, /* <=0: derived, B-008 */
    TRN_Flags                      = 0xF0
};

/* EngineSim record (288 bytes; engine component +0xF0 array, +0xEC count) */
typedef struct EngineSimRec {
    uint8_t  _pad00[0x10];
    void    *handlingEngine;     /* 0x10 pointer, not copy (B-011) */
    uint8_t  _pad18[0x08];
    void    *torqueCurve;        /* 0x20 */
    uint8_t  _pad28[0x0C];
    float    omega;              /* 0x34 rad/s (RPM = x * 9.549296) */
    uint8_t  _pad38[0x38];
    float    maxOmega;           /* 0x70 redline rad/s */
    float    idleOmega;          /* 0x74 */
    float    maxTorque;          /* 0x78 curve max * fEngineTorqueMultiplier */
    float    maxTorque2;         /* 0x7C */
    float    peakTorqueOmega;    /* 0x80 */
    uint8_t  _pad84[0x38];
    float    throttle;           /* 0xBC written per frame (B-006) */
    float    unkC0;              /* 0xC0 */
    uint8_t  _padC4[0x0C];
    float    torqueMultFrame;    /* 0xD0 1.0 / 1.1 per frame (B-006) */
    uint8_t  _padD4[0x120 - 0xD4];
} EngineSimRec;

_Static_assert(sizeof(EngineSimRec) == 288, "EngineSimRec size");
_Static_assert(offsetof(EngineSimRec, omega) == 0x34, "omega");
_Static_assert(offsetof(EngineSimRec, maxOmega) == 0x70, "maxOmega");
_Static_assert(offsetof(EngineSimRec, throttle) == 0xBC, "throttle");
_Static_assert(offsetof(EngineSimRec, torqueMultFrame) == 0xD0, "torqueMultFrame");

/* Gearbox runtime (drivetrain component, SimState +680) - partial offsets */
enum GearboxOff {
    GB_Transmission        = 0x08,  /* ptr to 6fdd2f18 or NULL -> default */
    GB_RatioCap            = 0x20,  /* u32 */
    GB_RatioCount          = 0x24,  /* u32 */
    GB_Ratios              = 0x28,  /* float* */
    GB_InitScale_maybe     = 0x74,  /* init arg a3, B-008 */
    GB_FinalDrive          = 0x78,
    GB_TotalRatio          = 0x84,  /* finalDrive * ratio[cur] */
    GB_CurrentGear         = 0xC4,
    GB_TargetGear_maybe    = 0xCC,
    GB_GearCount           = 0xD4,
    GB_MinGear_maybe       = 0xE4,
    GB_MaxGear_maybe       = 0xE8
};

/* VehSim (17248 bytes) - partial offsets */
enum VehSimOff {
    VS_SimCore            = 0x10,
    VS_Body_maybe         = 0x40,
    VS_HandlingDrive      = 0x48,
    VS_SubstepDt          = 0x58,
    VS_MinRateHz          = 0x64,
    VS_MaxRateHz          = 0x68,
    VS_SubstepTotal       = 0x6C,
    VS_SimState           = 0x2E30,
    VS_SubstepForce       = 0x2E40,
    VS_SubstepTorque      = 0x2E50,
    VS_SumForce_maybe     = 0x4270,
    VS_SumTorque_maybe    = 0x4280,
    VS_RemainingTime      = 0x4350,
    VS_SubstepIndex       = 0x4354
};
#define VEHSIM_SIZE 17248u
#define VEHSIM_MAX_SUBSTEPS 100u

/* Component +1120 top-speed percentage, clamp [-99, 100] (B-009) */
#define TOPSPEED_PCT_OFF 1120u

typedef void (*VehSim_Update_fn)(void *vehSim, float dt); /* signature _maybe */
typedef float (*SpeedRemap_fn)(float metresPerSecond);

#endif /* VEHICLE_SPEED_GROUND_H */
