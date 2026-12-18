/*
 * foundations.h -- build identity, rebasing, frame hooks, vehicle enumeration and
 * class detection, and the engine limits a "100x vehicle speed" C mod depends on.
 *
 * Target: game_scarlett_master.exe (RAGE, Xbox Series GDK title) as run by the
 * workspace Wine.  Ledger: mod/findings.md B-200..B-299 (agent B-foundations,
 * 2026-12-11).  Static analysis only; nothing here was observed at runtime.
 *
 * ALL ADDRESSES BELOW ARE IDB VAs AT IMAGE BASE 0x140000000.  Under this Wine the
 * image is relocated at every launch (B-201): always rebase with FND_VA().
 *
 * Confidence tags in comments: [H] decompile/bytes, [M] inference, [L] lead.
 * Checked with: gcc -fsyntax-only -std=c11 -Wall -Wextra
 */
#ifndef VEHICLE_SPEED_FOUNDATIONS_H
#define VEHICLE_SPEED_FOUNDATIONS_H

#include <stdint.h>
#include <stddef.h>

/* ------------------------------------------------------------------------- */
/* 1. Build identity (B-208)                                                  */
/* ------------------------------------------------------------------------- */

#define FND_IDB_IMAGE_BASE        0x140000000ULL
#define FND_PE_TIMEDATESTAMP      0x6AF783D4u     /* FILE_HEADER [H] */
#define FND_PE_SIZEOFIMAGE        0x0B06D000u     /* OPTIONAL_HEADER [H] */
#define FND_PE_CHECKSUM           0x072AA97Fu     /* OPTIONAL_HEADER, same in both copies [H] */
#define FND_PE_ENTRY_RVA          0x056A1EC8u     /* AddressOfEntryPoint [H] */
#define FND_PE_SIZEOFCODE         0x05F3FA00u     /* [H] */
/* RSDS GUID 2a6912ba-eb4f-427f-4c4c-44205044422e age 1 (tail = "LLD PDB.") [H] */
static const uint8_t FND_PDB_GUID_LE[16] = {
    0xba, 0x12, 0x69, 0x2a, 0x4f, 0xeb, 0x7f, 0x42,
    0x4c, 0x4c, 0x44, 0x20, 0x50, 0x44, 0x42, 0x2e };
#define FND_PDB_GUID_VA           0x14678F5CCULL  /* GUID bytes (RSDS record at 0x14678F5C8) [H] */

/* On-disk SHA-256 (informational; the mod checks header fields + site bytes). */
#define FND_SHA256_CANONICAL  "e95020b2fa4a721db3df59fdecf75621730ac559d8835252f6c3b658d5a08993" /* game/ */
#define FND_SHA256_SKIPSTART  "88262e54598cbd0a6fac9fd5291a8b0312c16261f1f36ca2acfeb7f8b7e41090" /* runtime/title_skip_startup/ */

/* The skip-startup copy differs only in: .pdata dir size, .text/.data/.pdata
 * VirtualSize, code at 0x1406AEDAE (22 B) and 0x1427ED364 (44 B), a 126-B code
 * cave at 0x145F40970 (.text tail padding) and one .pdata entry at 0x14AF3BBAC.
 * TimeDateStamp/SizeOfImage/CheckSum are identical.  Detect the variant: */
#define FND_SKIPSTART_PROBE_VA    0x1406AEDAEULL
static const uint8_t FND_SKIPSTART_PROBE_ORIG[4]    = { 0x41, 0x80, 0xbc, 0x24 }; /* canonical */
static const uint8_t FND_SKIPSTART_PROBE_PATCHED[4] = { 0xe8, 0x11, 0x1c, 0x89 }; /* skip copy */
/* => the .text tail padding 0x145F40966..0x145F409FF is NOT free in the skip copy. */

/* ------------------------------------------------------------------------- */
/* 2. Rebasing (B-201)                                                        */
/* ------------------------------------------------------------------------- */

/* base = (uintptr_t)GetModuleHandleW(NULL); observed 0x00007FF6xxxx0000 in
 * runtime/live-try.fdpkr8z6/run_wineplayer26.log (+loaddll). */
#define FND_VA(base, idb_va) ((uintptr_t)(base) + ((uint64_t)(idb_va) - FND_IDB_IMAGE_BASE))

/* ------------------------------------------------------------------------- */
/* 3. Frame hook sites (B-202)                                                */
/* ------------------------------------------------------------------------- */

/* (A) whole-frame pointer swap: rage_AppFrame 0x144EACC80 does
 *     if (off == sub_1400661E0) jmp sub_1400661E0; else jmp off;
 *     The slot lives in .data (RW); no code patch.  Static init 0x145C8DE80
 *     writes the default at 0x145C8DECF, so install only once *slot == default. */
#define FND_VA_APPFRAME_FNPTR      0x146845E20ULL  /* off_146845E20, u64 fn ptr [H] */
#define FND_VA_APPFRAME_DEFAULT    0x1400661E0ULL  /* bool(void): fsmMachine_Update(&g_CApp) != 2 [H] */
#define FND_VA_APPFRAME_FILEINIT   0x14221EF70ULL  /* value present in the file image before static init [H] */
#define FND_VA_RAGE_APPFRAME       0x144EACC80ULL
static const uint8_t FND_APPFRAME_BYTES[27] = {   /* verify before trusting the slot */
    0x48,0x8b,0x05,0x99,0x91,0x99,0x01, 0x48,0x8d,0x0d,0x52,0x95,0x1b,0xfb,
    0x48,0x39,0xc8, 0x75,0x05, 0xe9,0x48,0x95,0x1b,0xfb, 0x48,0xff,0xe0 };
typedef char (*fnd_app_frame_fn)(void);  /* return 0 ends the main loop (rage_Run) */

/* (B) pre/post physics call-site retarget inside CScene_PhysicsStep_maybe 0x142671D70
 *     (CScene skeleton element 0xC5D4866B, update type 2 element 6). */
#define FND_VA_CSCENE_UPDATE       0x1421C1D50ULL
#define FND_VA_CSCENE_PHYSSTEP     0x142671D70ULL
#define FND_VA_CALL_CPHYS_UPDATE   0x142671D8AULL  /* e8 rel32, the ONLY caller [H] */
#define FND_VA_CPHYSICS_UPDATE     0x14390DF70ULL  /* void(void); reads dt = *(float*)0x14ABBEF4C */
static const uint8_t FND_CALL_CPHYS_BYTES[5] = { 0xe8, 0xe1, 0xc1, 0x29, 0x01 };
/* Mod stub must be within +-2 GB of the call site: VirtualAlloc a page near the
 * image (do NOT use the .text tail padding: the skip copy occupies it). */

/* g_CApp state machine (G-002, L-001): current/next state i16 at +16/+18. */
#define FND_VA_G_CAPP              0x1471273A0ULL
#define FND_CAPP_OFF_STATE_CUR     16
#define FND_CAPP_OFF_STATE_NEXT    18
#define FND_CAPP_STATE_RUNGAME     3

/* Game timer (Y-002): dt float at +0xC. */
#define FND_VA_FWTIMER_GAME        0x14ABBEF40ULL
#define FND_FWTIMER_OFF_DT         0x0C

/* ------------------------------------------------------------------------- */
/* 4. Vehicles: pool, handle, class (B-203, B-204)                            */
/* ------------------------------------------------------------------------- */

#define FND_VA_ENTITY_POOLS_BY_TYPE 0x14ABBE7C0ULL /* fwBasePool*[15] (E-009) */
#define FND_VA_VEHICLE_POOL_PTR     0x14ABBE8C8ULL /* == pools[2] (E-009) */
#define FND_ENTITY_TYPE_VEHICLE     2

typedef struct fnd_fwBasePool {          /* E-008 [H] */
    uint8_t  *storage;      /* +0x00 */
    uint32_t  elemSize;     /* +0x08 */
    uint32_t  capacity;     /* +0x0C */
    uint32_t  usedCount;    /* +0x10 */
    uint32_t  _pad14;
    void     *pagedBitmap;  /* +0x18 non-null: paged storage (M) */
    uint64_t  freeHead;     /* +0x20 CAS-guarded */
    uint32_t *slotWords;    /* +0x28 bits0-16 = 0x1FFFF when used, bits17-26 gen */
    uint32_t  usedMask;     /* +0x30 = 0x1FFFF */
} fnd_fwBasePool;
_Static_assert(offsetof(fnd_fwBasePool, slotWords) == 0x28, "pool slotWords");
_Static_assert(offsetof(fnd_fwBasePool, usedMask) == 0x30, "pool usedMask");

/* Entity handle (E-009): idx:17 | type:5 | gen:10 (gen in bits 22..31). */
#define FND_HANDLE_IDX(h)   ((uint32_t)(h) & 0x1FFFFu)
#define FND_HANDLE_TYPE(h)  (((uint32_t)(h) >> 17) & 0x1Fu)
#define FND_HANDLE_GEN(h)   ((uint32_t)(h) >> 22)
#define FND_SLOT_GEN(s)     (((uint32_t)(s) >> 17) & 0x3FFu)

/* CVehicle (thin CDynamicEntity shell, vtable 0x1461F7650). */
enum {
    FND_ENT_OFF_ARCHETYPE = 0x20,  /* fwArchetype* (D-002) [H] */
    FND_ENT_OFF_TYPEBYTE  = 0x30,  /* 2 for vehicles (E-009) [H] */
    FND_ENT_OFF_PHINST    = 0x38,  /* phInst* (X-004) [H] */
    FND_ENT_OFF_POSPACKED = 0x70,  /* sector-packed vec4 (D-003) [H] */
    FND_ENT_OFF_HANDLE    = 0x9C,  /* self handle (E-009) [H] */
    FND_VEH_OFF_VEHTYPE   = 0xFA   /* int8 VehicleType; -1 from ctor 0x140A8A8E0,
                                      set by vfn+0x48 0x140F3F590 from archetype+0x1DC [H] */
};
#define FND_ARCH_OFF_VEHTYPE  0x1DC   /* i32, = CVehicleTypeData.type (+560 / init block +320) [H] */

/* VehicleType parser enum (g_parEnum_VehicleType 0x146D70CF8, name hash 0x4858D8D5 =
 * joaat("VehicleType"), values table 0x146503180).  Names: case-preserved joaat match. */
typedef enum fnd_VehicleType {
    FND_VT_NONE       = -1, /* 0x02F2B9BC VEHICLE_TYPE_NONE      [H] */
    FND_VT_CAR        = 0,  /* 0xE4EFAA3D VEHICLE_TYPE_CAR       [H] */
    FND_VT_PLANE      = 1,  /* 0x2ECBF689 VEHICLE_TYPE_PLANE     [H] */
    FND_VT_QUADBIKE   = 2,  /* 0xE4A1698D VEHICLE_TYPE_QUADBIKE  [H] */
    FND_VT_DRAFT      = 3,  /* 0x56CC31C5 VEHICLE_TYPE_DRAFT     [M: 1 hit in a 185k-word sweep] */
    FND_VT_UNK4       = 4,  /* 0x338F4A42 uncracked */
    FND_VT_HELI       = 5,  /* 0x3DEA4DC1 VEHICLE_TYPE_HELI      [H] */
    FND_VT_BLIMP      = 6,  /* 0x60171A7D VEHICLE_TYPE_BLIMP     [H] */
    FND_VT_BIKE       = 7,  /* 0x7870AD72 VEHICLE_TYPE_BIKE      [H] */
    FND_VT_BICYCLE    = 8,  /* 0x8358C789 VEHICLE_TYPE_BICYCLE   [H] */
    FND_VT_BOAT       = 9,  /* 0xB2BA952B VEHICLE_TYPE_BOAT      [H] */
    FND_VT_CANOE      = 10, /* 0xE5DFCBCA VEHICLE_TYPE_CANOE     [H] */
    FND_VT_UNK11      = 11, /* 0x5D4092D1 uncracked; water path with 9/10 (D-015 slot 138) [M] */
    FND_VT_TRAIN      = 12, /* 0x557C4D67 VEHICLE_TYPE_TRAIN     [H] */
    FND_VT_UNK13      = 13, /* 0xB1ECF129 uncracked */
    FND_VT_UNK14      = 14  /* 0xD5B10876 uncracked */
} fnd_VehicleType;

typedef enum fnd_SpeedClass { FND_CLASS_SKIP = 0, FND_CLASS_GROUND, FND_CLASS_AIR, FND_CLASS_WATER } fnd_SpeedClass;

static inline fnd_SpeedClass fnd_classify(int8_t vt)
{
    switch (vt) {
    case FND_VT_CAR: case FND_VT_QUADBIKE: case FND_VT_BIKE: case FND_VT_BICYCLE:
        return FND_CLASS_GROUND;
    case FND_VT_PLANE: case FND_VT_HELI: case FND_VT_BLIMP:
        return FND_CLASS_AIR;
    case FND_VT_BOAT: case FND_VT_CANOE: case FND_VT_UNK11:
        return FND_CLASS_WATER;
    default: /* NONE, DRAFT, TRAIN, unknowns: leave alone until identified */
        return FND_CLASS_SKIP;
    }
}

/* Iterate occupied vehicle slots.  Call only from the main thread in the safe
 * window (section 5).  base = runtime image base. */
typedef void (*fnd_vehicle_cb)(uint8_t *veh, int8_t vehType, void *ctx);
static inline void fnd_for_each_vehicle(uintptr_t base, fnd_vehicle_cb cb, void *ctx)
{
    fnd_fwBasePool *p = *(fnd_fwBasePool **)FND_VA(base, FND_VA_VEHICLE_POOL_PTR);
    uint32_t i;
    if (!p || !p->storage || !p->slotWords) return;
    for (i = 0; i < p->capacity; i++) {
        uint32_t s = p->slotWords[i];
        uint8_t *e;
        if ((p->usedMask & ~s) != 0) continue;              /* free slot */
        e = p->storage + (size_t)p->elemSize * i;
        if (e[FND_ENT_OFF_TYPEBYTE] != FND_ENTITY_TYPE_VEHICLE) continue;
        if (FND_HANDLE_IDX(*(uint32_t *)(e + FND_ENT_OFF_HANDLE)) != i) continue;
        cb(e, (int8_t)e[FND_VEH_OFF_VEHTYPE], ctx);
    }
}

/* ------------------------------------------------------------------------- */
/* 5. Threading and physics (B-205, B-206)                                    */
/* ------------------------------------------------------------------------- */

#define FND_VA_PH_LEVEL_PTR        0x14ABBF348ULL  /* g_phLevel (X-004) */
#define FND_VA_PH_SIM_PTR          0x1490905C0ULL  /* g_phSimulator (X-003) */
#define FND_VA_PH_LEVEL_LOCK       0x14AAD4568ULL  /* level lock (X-004) */
#define FND_VA_PH_RWLOCK_STATE     0x14A95DEB8ULL  /* u32: readers low bits, writer 0x1FF0000 [M] */
#define FND_VA_PH_RWLOCK_WAIT      0x14A95DEC0ULL  /* u64 wait/semaphore word [M] */
#define FND_VA_PH_RWLOCK_OWNER     0x14A95DED0ULL  /* u64 owner thread token [M] */
#define FND_VA_PH_ENABLED          0x146C6FA54ULL  /* u8, CPhysics_Update steps only if 1 (X-003) */
#define FND_VA_PH_GRAVITY_SET      0x1459B2640ULL  /* phSimulator_SetGravity (X-002) */
#define FND_PH_PUSHOUT_MAX_ITERS   10              /* X-003 [H] */
#define FND_FWTIMER_DT_MAX         (1.0f / 15.0f)  /* L-011 [H] */

/* Speed/force caps found by B-airsea (B-103, B-105; reconciled in B-210). */
#define FND_PHARCH_OFF_MAXSPEED     0x64      /* float, default 150.0 m/s, not loaded from text */
#define FND_PHARCH_OFF_MAXANGSPEED  0x68      /* float, default 2*pi rad/s */
#define FND_VA_PHARCH_CTOR          0x14095F7B0ULL
#define FND_VA_VEH_APPLYFORCE       0x1402C9260ULL /* |F| <= 150 * max(1,mass) */
#define FND_VEH_FORCE_CAP_PER_KG    150.0f

/* phInst fields the mod touches (X-004). */
enum {
    FND_PHINST_OFF_ARCHETYPE = 0x08,
    FND_PHINST_OFF_LEVELIDX  = 0x10,  /* u32 slot|gen<<16, 0 = not in level */
    FND_PHINST_OFF_COLLIDER  = 0x38,  /* velocity state lives behind this (D-011) */
    FND_PHINST_OFF_USERENT   = 0x48,
    FND_PHINST_OFF_MATRIX    = 0x50
};

/* ------------------------------------------------------------------------- */
/* 6. Streaming at speed (B-207)                                              */
/* ------------------------------------------------------------------------- */

#define FND_VA_STREAM_FOCUS_LAST   0x147455B40ULL  /* vec4, last focus (T-014) */
#define FND_VA_STREAM_JUMP_UNTIL   0x147455B30ULL  /* i32 frame+3 when armed; 0x80000000 = idle [H] */
#define FND_VA_STREAM_JUMP_CMP     0x140CA346BULL  /* vucomiss xmm0,[0x146159E20]; jbe +5 */
#define FND_VA_CONST_300F          0x146159E20ULL  /* 300.0f, shared by >=12 readers: never write */
#define FND_VA_FRAME_COUNTER       0x14764AA00ULL  /* u32 read by sub_144DB65A0 [H] */
#define FND_STREAM_JUMP_METRES     300.0f
#define FND_STREAM_JUMP_FRAMES     3
static const uint8_t FND_STREAM_JUMP_CMP_BYTES[10] = {
    0xc5, 0xf8, 0x2e, 0x05, 0xad, 0x69, 0x4b, 0x05, 0x76, 0x05 };

/* Per-frame displacement above which the imap box request is suppressed. */
static inline int fnd_would_arm_jump(float speed_mps, float dt)
{
    return speed_mps * dt > FND_STREAM_JUMP_METRES;
}

#endif /* VEHICLE_SPEED_FOUNDATIONS_H */
