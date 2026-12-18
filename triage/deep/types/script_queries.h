/* script_queries.h — Q deep pass (script runtime, world queries, physics)
 * Binary: game_scarlett_master.exe, IDA DB db5572009a4f, image base 0x140000000.
 * Every field: offset | evidence address | confidence (H/M/L). Ledger refs in [].
 * Unknown gaps are explicit `_unk` padding; sizes are only asserted where proven.
 * IDB names per V-005/F-018: scrClass_FindMethodSlot 0x1412879E0, scrMethodEntry_Init 0x14129D500,
 * scrNative_RegisterThunk 0x14165D4B0 (older Q names in comments below refer to the same functions).
 */
#pragma once
#include <stdint.h>

/* ---------------------------------------------------------------- VM context
 * Lives at TLS[0]+0x1478, installed by sub_140066080 (37 callers incl. scrThread_UpdateAllThreads).
 * Read/written by scrVM_Interpret 0x143DE2550 / scrVM_CallMethod 0x143DE1F10. [Q-001, Q-002] */
typedef struct scrVmContext {
    uint8_t  _unk00[0x10];
    uint32_t runState;      /* +0x10  1=run 2=returned          | 0x143DE2550 | H */
    uint8_t  _unk14[0x48 - 0x14];
    uint8_t *codePtr;       /* +0x48  current bytecode pointer   | 0x143DE2550 | H */
    void    *frame;         /* +0x50  current frame              | 0x143DE2550 | H */
    void    *stackLimit;    /* +0x58  eval-stack limit           | 0x143DE1F10 | M */
    uint32_t depth;         /* +0x60  call depth                 | 0x143DE1F10 | M */
    uint8_t  _unk64[0x90 - 0x64];
    uint64_t *evalTop;      /* +0x90  eval-stack top             | 0x143DE2550 | H */
} scrVmContext;

/* Opcode / operand decode used by the interpreter (Q-001):
 *   op   = (uint16_t)(raw16 * 0x3315)
 *   d[i] = ((b[i] ^ K[i]) * 0x6D) & 0xFF,  K = {0x85,0x94,0xA7,0xB6,0xC1,0xD0,0xE3,0xF2}       | H */

/* ---------------------------------------------------------------- GC heap / write barrier
 * Every native impl inlines this card-mark (e.g. 0x14318D790, 0x143190040). [Q-005] */
#define SCR_HEAP_BASE_SYM    0x14ABCE178ull  /* ymmword_14ABCE178: heap region, 2 MiB span       | H */
#define SCR_STACK_BASE_SYM   0x14ABCE1E8ull  /* qword: thread stack region base, 16 MiB span      | H */
#define SCR_CARDTABLE_SYM    0x14ABCE1F8ull  /* *(u8**)(xmmword_14ABCE1F0+8): 1 card / 512 bytes  | H */

/* ---------------------------------------------------------------- type system [Q-002, Q-003, V-005] */
typedef struct scrMemberRecord {            /* 32 bytes, array at type+40, count at type+48     */
    uint32_t nameHash;      /* +0x00 case-preserved joaat          | scrMember_Init 0x14129D500 | H */
    uint32_t a7_lo;         /* +0x04                               | 0x14129D500 | M */
    uint64_t sigKey;        /* +0x08 signature key                 | scrType_FindMember 0x1412879E0 | H */
    uint16_t flags;         /* +0x10 |0x408; extern match needs (flags&0x410)==0x410 | 0x1412879E0 | H */
    uint16_t slot;          /* +0x12 method slot (init -1), returned by FindMember | 0x1412879E0 | H */
    uint8_t  a6;            /* +0x14                               | 0x14129D500 | M */
    uint8_t  a5;            /* +0x15                               | 0x14129D500 | M */
    uint8_t  _pad16[2];
    uint32_t a4;            /* +0x18                               | 0x14129D500 | M */
    uint32_t a7_hi;         /* +0x1C                               | 0x14129D500 | M */
} scrMemberRecord;
_Static_assert(sizeof(scrMemberRecord) == 32, "member record");

typedef struct scrTypeDesc {                /* 136 bytes; built-ins at 0x14ABC3CB0, ids|0x40000000 via sub_1414A2270 */
    uint8_t  _unk00[40];
    scrMemberRecord *members;  /* +0x28                            | 0x1412879E0 | H */
    uint32_t memberCount;      /* +0x30                            | 0x1412879E0 | H */
    uint8_t  _unk34[88 - 0x34];
    void    *methodTable;      /* +0x58                            | 0x143DE1F10 | M */
    uint8_t  _unk60[136 - 0x60];
} scrTypeDesc;
_Static_assert(sizeof(scrTypeDesc) == 136, "type desc");

typedef struct scrNativeRecord {            /* 48 bytes; array xmmword_1498C4840 {u32 ?, u32 count, rec* @+8} */
    uint8_t  _unk00[32];       /* hash/sig/argc/flags copies       | scrNative_RegisterRecord 0x14165D4B0 | M */
    void   (*impl)(uint64_t **ctx); /* +0x20                       | 0x14165D4B0 | H */
    uint64_t id;               /* +0x28                            | 0x14165D4B0 | H */
} scrNativeRecord;
_Static_assert(sizeof(scrNativeRecord) == 48, "native record");

/* Module dispatch slot value written by sub_140A10490(module+0x58 table, base+slot, v):
 *   v = (idx | 0xC0000000) | 0xFF00080000       (tagged native id)            | 0x141EAA556.. | H
 * Native ABI: void impl(uint64_t **ctx); ctx[0] = args (args[0] = this obj in GC heap); ctx[1] = return slot. | H */
typedef struct scrNativeCtx {
    uint64_t *args;            /* +0x00                            | 0x142131500 | H */
    void     *ret;             /* +0x08                            | 0x142131500 | H */
} scrNativeCtx;

/* ---------------------------------------------------------------- script thread [S-005, Q-002] */
typedef struct scrThread {                   /* sizeof 0x578 (GtaThread; alloc 1400 in sub_1417CACA0) */
    uint8_t  _unk000[0x2C0];
    uint8_t *statics;          /* +0x2C0 zeroed buffer of prog+0x118 bytes | sub_14167C140 | M-H */
    uint8_t *staticsPtrMap;    /* +0x2C8 GC pointer bitmap                 | sub_142099620 | M */
    uint8_t  _unk2D0[0x578 - 0x2D0];
} scrThread_partial;
_Static_assert(sizeof(scrThread_partial) == 0x578, "GtaThread size (alloc 1400)");
/* Additional known thread fields (not laid out above to avoid overlap guesses):
 *   +0x248/+0x250 (584/592): u64-keyed map, key 0x4672013ED3CDCAC8 used by sub_141D7B380    | M
 *   +0x2B0/+0x2B4 (688/692): task handles run via executor sub_140B7B6B0 (sub_143DE1000)    | M */

/* ---------------------------------------------------------------- script object → engine ref [Q-005] */
typedef struct scrPedRef {                   /* GC-heap object of type 0x48363E46BAB4388F */
    uint8_t  _unk00[8];
    uint8_t  guidStore[8];     /* +0x08 SetGuid target (sub_143190870(obj+8,..)) | 0x14318FF10 | M */
    uint32_t poolHandle;       /* +0x10 ped pool handle idx:17|type:5|gen:10    | 0x14318D790 | H */
    uint32_t guidKind;         /* +0x14 0..7 GUID kind for GetGuid               | 0x143190040 | M */
} scrPedRef;

typedef struct rageGuid16 { uint64_t lo, hi; } rageGuid16; /* filled by sub_143190600, tag (kind<<32)|arg | M */

/* ---------------------------------------------------------------- pools [E-008, E-009] */
typedef struct fwBasePool {
    uint8_t  *storage;         /* +0x00 | sub_1424A5CF0 | H */
    uint32_t  elemSize;        /* +0x08 | sub_1424A5CF0 | H */
    uint32_t  capacity;        /* +0x0C | E-008         | H */
    uint32_t  usedCount;       /* +0x10 | sub_1424A5CF0 | H */
    uint32_t  _pad14;
    void     *pagedBitmap;     /* +0x18 | sub_1424A5CF0 | M */
    uint64_t  freeHead;        /* +0x20 | sub_1424A5CF0 | H */
    uint32_t *slots;           /* +0x28 | 0x1431939B0   | H */
    uint32_t  usedMask;        /* +0x30 | 0x1431939B0   | H */
} fwBasePool;
#define ENTITY_POOL_TABLE_SYM 0x14ABBE7C0ull /* fwBasePool *[15], index = entity type (3 ped, 2 veh, 4 obj) | H */

/* ---------------------------------------------------------------- entity spatial fields [E-010, Q-006] */
typedef struct fwEntityHead {
    uint8_t  _unk00[0x30];
    uint8_t  entityType;       /* +0x30 | sub_144F15270 | H */
    uint8_t  _unk31[0x40 - 0x31];
    float    right[4];         /* +0x40 | sub_144F15270 | M */
    float    forward[4];       /* +0x50 | sub_144F15270 | M */
    float    up[4];            /* +0x60 | sub_144F15270 | M */
    float    posLocal[3];      /* +0x70 packed: xyz local to 32 m sector  | 0x1431618A0 + F-015 | M-H */
    uint32_t sectorXY;         /* +0x7C lo16 = sectorX (i16), hi16 = sectorY (i16) | dump fmadd sites | M-H */
    uint8_t  _unk80[0x9C - 0x80];
    uint32_t selfHandle;       /* +0x9C | sub_144F15270 | H */
} fwEntityHead;

/* ---------------------------------------------------------------- camera [F-015] */
#define CAM_RENDERED_FRAME_SYM 0x14A02CF40ull /* +0x30 packed pos (same encoding), +0x50 f32 FOV | H */

/* ---------------------------------------------------------------- physics [Q-007, gap pass Q-011..Q-016] */
/* SUPERSEDED: 0x14AB6C900 is a deferred object-impulse queue (count +116, 64-B entries +128), not the world. Q-011 H */
#define OBJ_IMPULSE_QUEUE_SYM    0x14AB6C900ull  /* drained by sub_142E7D550 post-update               | Q-011 H/M */
#define PHYS_LEVEL_SYM           0x14ABBF348ull  /* phLevel-like; new(0x141B8) + sub_145C0C480 at 0x14390B69B | Q-012 H */
#define PHYS_INIT_OBJ_SIZE       82360           /* = 0x141B8, vtbl 0x1466228F0                        | H */
#define PHYS_INST_CAP_SYM        0x149090744ull  /* u32 max instances, clamped to 0x7FFE               | H */

typedef struct phLevelSlot {   /* *(phLevel+40)[h & 0xFFFF], 16 B | sub_14031BC70, sub_14540D1F0 | H */
    void     *inst;            /* +0  phInst*                                                        */
    uint16_t  gen;             /* +8  must equal (h >> 16)                                           */
    uint8_t   _pad[6];
} phLevelSlot;
/* phInst: +72 user-data entity (fwEntity*) valid iff (*(u8*)(inst+340) & 1); else vfn[+24] -> parent inst. sub_1450BB7F0 | M-H */
typedef void *(*phInstHandleToEntity_t)(uint32_t h);       /* sub_14540D1F0 0x14540D1F0: returns fwEntity* or 0 | H */

/* ---------------------------------------------------------------- shape tests (WorldProbe-like) [Q-013] */
typedef struct ShapeTestResult {   /* 64 B; init sub_144E510E0 / callers | H layout, M semantics */
    float    pos[4];           /* +0  hit position, plain world floats (NOT sector-packed)  | M-H */
    float    normal[4];        /* +16 hit normal (callers test .z <= 0.3)                   | M   */
    uint32_t instHandle;       /* +32 phys-instance handle (levelIdx | gen<<16); 0 = none   | H   */
    uint32_t component;        /* +36 bound component, 0xFFFFFFFF = none                    | M   */
    uint16_t u40;              /* +40 init 0xFFFF (part/material?)                          | L   */
    uint8_t  u42;              /* +42                                                        | L   */
    uint8_t  _pad[64 - 43];
} ShapeTestResult;

typedef struct ShapeTestHolder {   /* >= 40 B | sub_144E510E0, sub_1446D14A0 | H */
    ShapeTestResult *results;  /* +0  */
    uint8_t  _unk08[16];
    uint32_t asyncId;          /* +24 0xFFFFFFFF for sync */
    uint16_t capacity;         /* +28 */
    uint16_t numHits;          /* +30 */
    uint32_t status;           /* +32 4 = done */
    uint8_t  ownsArray;        /* +36 */
} ShapeTestHolder;

/* Descriptor: ~0x5D0 B, 32-B aligned, built on stack by kind ctor; offsets relative to desc | sub_144F63F40 | H */
#define STD_SHAPE_PTR      0     /* void* -> desc+1184 (shape block)            */
#define STD_INCLUDE_MASK   1136  /* 16 B, default all ones; line wrapper uses (32*f)|4, also 0x2084, 0x20000C0 */
#define STD_EXCLUDE_MASK   1152  /* u64                                          */
#define STD_OWNER_FLAGS    1160  /* u32, sub_144FAC560(sub_1450F2210(ent),0,-1)  */
#define STD_EXCL_CAP       1568  /* u32 */
#define STD_EXCL_COUNT     1572  /* u32 */
#define STD_EXCL_PTR       1576  /* u64* entries (poolHandle | flags<<32), inline[6] at +1584 */
#define STD_SHAPE_BLOCK    1184
/* Shape block (desc+1184): +0 results*, +16 holder*, +24 u16 cap, +26 u16 flags (sub_144F65500),
   +30 u8 kind, +31 flags6, +48.. shape data.
   kind 0 line   start+48 end+64           ctor sub_1451AE520  setter sub_1451AE4B0
   kind 2 sphere centre+48 radius f32 +64  ctor sub_140F0A580  setter sub_140F0A560
   kind 4/6      3 vec4 +48/+64/+80        ctors sub_1405CA410 / sub_144F63EE0, setter sub_1453159B0
   kind 5 batch  +192 arr, +200 stride, +232 count  ctor sub_14115F7C0
   kind 8 capsule start,end,r0+80,r1+84    ctor sub_140DA2E30  setter sub_140DA2D70
   kind 11 box sweep +48..+96              ctor sub_14086BA80  setter sub_14086BB70
   kinds 1,3,7,9,10,12: ctors 0x140682E10, 0x14544EFC0, 0x14445BFE0, 0x14115F740/760, 0x1420F2D90, 0x14010A590 (uncharacterised) */
typedef uint32_t (*ShapeTest_Submit_t)(void *desc, int async);   /* sub_1400D0610: sync -> hit count; async -> request id/-1 | H */
typedef void     (*ShapeTest_AddExclude_t)(void *desc, void *ent, uint32_t flags); /* sub_1400D0320 | H */

/* Ready-made sync wrappers [Q-014, Q-016] */
typedef uint8_t (*LineProbe_t)(void *unused, const float start[4], const float end[4],
                               ShapeTestResult *out, uint8_t flags);           /* sub_1446D14A0 | H */
typedef uint8_t (*LineProbeIgnore_t)(void *ownerEnt, const float start[4], const float end[4],
                                     ShapeTestResult *out);                    /* sub_1440E1080 | H */
typedef void    (*SphereOverlap_t)(const float centre[4], const float radius[4] /* .x */,
                                   ShapeTestResult *out, void *a4, int n);      /* sub_14445ABC0 | M */
#define SHAPETEST_ASYNC_MGR_SYM  0x147ED0450ull  /* ring of 300 requests | H */
#define SHAPETEST_REQ_POOL_SYM   0x147ED0458ull  /* request pool          | H */
