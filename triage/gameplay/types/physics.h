/*
 * physics.h - RAGE physics (rage::ph* / frag*) layouts as observed in
 * game_scarlett_master.exe (image base 0x140000000).
 *
 * Every field cites a ledger ID in mod/findings.md. Names are behavioural
 * unless marked [string] (from a binary string) or [hash] (from a parser or
 * pool hash). Padding fields are unknown bytes. Offsets are verified by
 * the _Static_asserts at the bottom of this file. Read-mostly: see
 * physics.md for threading rules.
 */
#ifndef GTA6_PHYSICS_H
#define GTA6_PHYSICS_H

#include <stdint.h>
#include <stddef.h>

typedef struct { float x, y, z, w; } phVec4;   /* 16-B SIMD lane vector */

/* ---- Globals (X-002, X-003, X-004, X-006) ---- */
#define PH_ADDR_G_LEVEL          0x14ABBF348ull /* phLevel*                 [X-004] g_phLevel */
#define PH_ADDR_G_SIMULATOR      0x1490905C0ull /* phSimulator*, 0x22F20 B  [X-003] g_phSimulator */
#define PH_ADDR_G_GRAVITY        0x146DD5290ull /* phVec4 = (0,0,-9.8,0)    [X-002] g_phGravity */
#define PH_ADDR_G_GRAVITY_MAG    0x146DD5D7Cull /* float 9.8                [X-002] */
#define PH_ADDR_G_GRAVITY_DIR    0x146D82770ull /* phVec4 unit              [X-002] */
#define PH_ADDR_G_LEVEL_LOCK     0x14AAD4568ull /* level lock               [X-004] g_phLevelLock */
#define PH_ADDR_G_MATERIAL_MGR   0x14A9B33C0ull /* material manager (medium)[X-006] */
#define PH_ADDR_G_WORKER_JOBS    0x149FD6AA8ull /* u32 = 8                  [X-003] */

/* ---- Functions (X-002..X-005) ---- */
#define PH_FN_SET_GRAVITY        0x1459B2640ull /* phSimulator_SetGravity        */
#define PH_FN_CPHYSICS_UPDATE    0x14390DF70ull /* CPhysics_Update               */
#define PH_FN_SIM_UPDATE         0x140AC6A20ull /* phSimulator_Update            */
#define PH_FN_SIM_UPDATE_INT     0x1406CB9D0ull /* phSimulator_UpdateInternal    */
#define PH_FN_LEVEL_ADD_OBJECT   0x140A858E0ull /* phLevel_AddObject             */
#define PH_FN_DYN_SET_POSITION   0x1452AE150ull /* CDynamicEntity_SetPosition    */
#define PH_FN_DYN_UPDATE_PHYS    0x1401E0FD0ull /* CDynamicEntity_UpdatePhysicsFromEntity */

/* Entity vtable slots (X-005). */
#define ENT_VFN_SET_MATRIX              0x170
#define ENT_VFN_SET_POSITION            0x178
#define ENT_VFN_UPDATE_WORLD            0x1A0
#define ENT_VFN_UPDATE_PHYS_FROM_ENTITY 0x1C0
#define ENT_OFF_PHINST                  0x38   /* CEntity -> phInst*  (Q-012, X-004) */

typedef struct phBound {                /* 112-B base [X-001]; type enum not decoded */
    void   *vtable;
    uint8_t _unk08[0x50 - 0x08];
    float   cgOffset[3];                /* +0x50..+0x58, read by velocity getter [X-004] */
    uint8_t _unk5C[0x70 - 0x5C];
} phBound;

typedef struct phArchetype {            /* [X-004] */
    void     *vtable;
    uint8_t   _unk08[0x20 - 0x08];
    phBound  *bound;                    /* +0x20; AddObject requires non-null */
    uint64_t  typeFlags;                /* +0x28 copied to inst+0xF8 */
    uint64_t  includeFlags;             /* +0x30 copied to inst+0x100 */
} phArchetype;

typedef struct phInst {                 /* [X-004] partial */
    void        *vtable;
    phArchetype *archetype;             /* +0x08 */
    uint32_t     levelHandle;           /* +0x10 (gen<<16)|slot, 0 = not in level */
    uint8_t      _unk14[0x19 - 0x14];
    uint8_t      flags19;               /* +0x19 bit0 -> sub_1401E3F70; bit4 keep include flags */
    uint8_t      flags1A;               /* +0x1A &0x60 update mode, &0x20 tested */
    uint8_t      _unk1B;
    uint8_t      flags1C;               /* +0x1C */
    uint8_t      _unk1D[0x38 - 0x1D];
    void        *collider;              /* +0x38 owner/collider object */
    uint8_t      _unk40[0x48 - 0x40];
    void        *userEntity;            /* +0x48 CEntity* (Q-012) */
    phVec4       matrix[4];             /* +0x50 rows; +0x80 position (w = sector) */
    uint8_t      _unk90[0xF8 - 0x90];
    uint64_t     typeFlags;             /* +0xF8  [X-004, W-005] */
    uint64_t     includeFlags;          /* +0x100 [X-004, W-004] */
    uint8_t      _unk108[0x154 - 0x108];
    uint8_t      userDataFlags;         /* +0x154 bit0 has user data */
    uint8_t      instType;              /* +0x155 */
    uint8_t      instKind;              /* +0x156 values 1, 2 tested */
} phInst;

typedef struct phLevelSlot {            /* 16 B [X-004] */
    phInst  *inst;
    uint16_t generation;
    uint16_t nextFree;
    uint32_t _pad;
} phLevelSlot;

typedef struct phLevel {                /* 0x141B8 B, vtable 0x1466228F0 [X-004] */
    void        *vtable;
    void        *maintList;             /* +0x08 80-B list object (task nodes 111/113) [X-003] */
    uint16_t     objectCount;           /* +0x10 */
    uint8_t      _unk12[0x14 - 0x12];
    uint16_t     nextIndex;             /* +0x14 */
    uint16_t     countState3;           /* +0x16 */
    uint16_t     countOther;            /* +0x18 */
    uint8_t      _unk1A[0x20 - 0x1A];
    uint32_t     capacity;              /* +0x20 */
    uint32_t     maxObjects;            /* +0x24 */
    phLevelSlot *slots;                 /* +0x28 */
    uint8_t      _unk30[0x14178 - 0x30];
    uint8_t      steppedFlag;           /* +0x14178 (82296) */
    uint8_t      _unk14179[0x141A8 - 0x14179];
    void        *broadphase;            /* +0x141A8 (82344), 136-B object */
    void        *pool64;                /* +0x141B0 (82352) */
} phLevel;

typedef struct phBroadphase {           /* 136 B [X-004]; algorithm unconfirmed */
    void     *vtable;
    uint8_t   _unk08[0x68 - 0x08];
    void     *pairs;                    /* +0x68 MaxBroadphasePairs x 80-B records */
    uint32_t *pairIndex;                /* +0x70 */
    uint32_t  pairCount;                /* +0x78 */
    uint8_t   _unk7C[0x88 - 0x7C];
} phBroadphase;

typedef struct phMaterial {             /* 144 B [X-006]; keys are [string] */
    void   *vtable;                     /* 0x14668A2F0 base / 0x14651C7C0 derived */
    uint8_t _unk08[0x24 - 0x08];        /* +0x08 name/id (sub_1403E1AC0) */
    float   friction;                   /* +0x24 "friction:" */
    float   elasticity;                 /* +0x28 "elasticity:" */
    float   _unk2C;
    float   springConstant;             /* +0x30 "springconstant:" */
    float   springDamping;              /* +0x34 "springdamping:" */
    float   rollingFriction;            /* +0x38 "rollingfriction:" */
    uint8_t _unk3C[0x90 - 0x3C];
} phMaterial;

typedef struct phMaterialMgr {          /* [X-006] medium */
    uint8_t  _unk00[0x10];
    uint32_t idMask;                    /* +0x10 */
    uint8_t  _unk14[0x18 - 0x14];
    uint32_t count;                     /* +0x18 */
    uint32_t stride;                    /* +0x1C */
    uint8_t *records;                   /* +0x20 record = records + idx*stride + 8 */
} phMaterialMgr;

/* Function signatures (behavioural). */
typedef void     (*phSimulator_SetGravity_t)(const phVec4 *g);                  /* X-002 */
typedef void     (*phSimulator_Update_t)(void *sim, float dt);                 /* X-003 */
typedef int64_t  (*phLevel_AddObject_t)(phLevel *lvl, uint32_t *outHandle,
                                         phInst *inst, int state);             /* X-004 */
typedef void     (*Entity_SetPosition_t)(void *ent, const phVec4 *pos,
                                          uint8_t bUpdateWorld, uint8_t bUpdatePhysics,
                                          uint8_t bWarp);                       /* X-005 */
typedef void     (*Entity_UpdatePhysicsFromEntity_t)(void *ent, uint8_t bWarp,
                                                      uint8_t arg2);           /* X-005 */

/* Resolve a level handle (X-004). Returns NULL when stale. */
static inline phInst *phLevel_Resolve(const phLevel *lvl, uint32_t h)
{
    const phLevelSlot *s;
    if (h < 0x10000u) return NULL;
    s = &lvl->slots[h & 0xFFFFu];
    return s->generation == (uint16_t)(h >> 16) ? s->inst : NULL;
}

_Static_assert(sizeof(phBound) == 0x70, "phBound");
_Static_assert(offsetof(phArchetype, bound) == 0x20, "arch bound");
_Static_assert(offsetof(phArchetype, includeFlags) == 0x30, "arch include");
_Static_assert(offsetof(phInst, levelHandle) == 0x10, "inst handle");
_Static_assert(offsetof(phInst, collider) == 0x38, "inst collider");
_Static_assert(offsetof(phInst, userEntity) == 0x48, "inst user");
_Static_assert(offsetof(phInst, matrix) == 0x50, "inst matrix");
_Static_assert(offsetof(phInst, typeFlags) == 0xF8, "inst type flags");
_Static_assert(offsetof(phInst, includeFlags) == 0x100, "inst include flags");
_Static_assert(offsetof(phInst, instKind) == 0x156, "inst kind");
_Static_assert(offsetof(phLevel, slots) == 0x28, "level slots");
_Static_assert(offsetof(phLevel, steppedFlag) == 82296, "level stepped");
_Static_assert(offsetof(phLevel, broadphase) == 82344, "level broadphase");
_Static_assert(sizeof(phLevel) == 0x141B8, "level size");
_Static_assert(offsetof(phBroadphase, pairs) == 0x68, "bp pairs");
_Static_assert(sizeof(phBroadphase) == 0x88, "bp size");
_Static_assert(offsetof(phMaterial, friction) == 36, "mat friction");
_Static_assert(offsetof(phMaterial, rollingFriction) == 56, "mat rolling");
_Static_assert(sizeof(phMaterial) == 144, "mat size");
_Static_assert(offsetof(phMaterialMgr, records) == 0x20, "matmgr records");

#endif /* GTA6_PHYSICS_H */
