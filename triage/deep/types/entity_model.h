/*
 * entity_model.h — GTA VI Scarlett (game_scarlett_master.exe, IDB db5572009a4f,
 * image base 0x140000000) entity data model, deep pass D.
 *
 * Every field is annotated:  offset | evidence address | confidence (H/M/L)
 * Ledger entries: findings.md E-003..E-013, D-001..D-008.
 * Unknown gaps are padding; do NOT assume semantics for unannotated bytes.
 */
#pragma once
#include <stdint.h>
#include <stddef.h>

typedef struct { float x, y, z, w; } vec4;

/* ---------------------------------------------------------------- pools */
/* fwBasePool (17-bit flavour) — E-003/E-008: sub_1416CBE00, sub_1424A5CF0, sub_140003730 */
typedef struct fwBasePool {
    uint8_t  *storage;     /* +0x00 | 0x1416CBE00 | H */
    uint32_t  elemSize;    /* +0x08 | 0x1416CBE00 | H */
    uint32_t  capacity;    /* +0x0C | 0x1416CBE00 | H */
    int32_t   usedCount;   /* +0x10 | 0x1424A5CF0 InterlockedIncrement | H */
    uint32_t  _pad14;
    void     *pagedBitmap; /* +0x18 | 0x1424A5CF0 (non-null => sub_14004C030) | M */
    uint64_t  freeHead;    /* +0x20 | CAS, low dword = free idx, 0x1FFFE empty | H */
    uint32_t *slotWords;   /* +0x28 | used: bits0-16 = 0x1FFFF, bits17-26 = generation | H */
    uint32_t  usedMask;    /* +0x30 | 0x1FFFF; slot used iff (usedMask & ~slot)==0 | H (0x143930B00) */
} fwBasePool;

/* Entity handle (fwEntity+0x9C) — E-009 sub_144F15270
 *   bits 0..16  pool index
 *   bits 17..21 entity type (index into g_EntityPoolsByType)
 *   bits 22..31 generation ((slotWord<<5)&0xFFC00000)      | H idx/type, M gen
 * NB: plain per-pool handles (E-008) carry gen in bits 17..26 with no type field. */
#define ENT_HANDLE_IDX(h)  ((h) & 0x1FFFF)
#define ENT_HANDLE_TYPE(h) (((h) >> 17) & 0x1F)
enum eEntityType {              /* E-009 */
    ENTITY_TYPE_BUILDING = 1, ENTITY_TYPE_VEHICLE = 2, ENTITY_TYPE_PED = 3,
    ENTITY_TYPE_OBJECT = 4, ENTITY_TYPE_PORTALINST = 5, ENTITY_TYPE_INTERIORINST = 6,
    ENTITY_TYPE_PTFXSORTED = 8, ENTITY_TYPE_LIGHT = 9, ENTITY_TYPE_ENTITYBATCH = 12,
    ENTITY_TYPE_GRASSBATCH = 13, ENTITY_TYPE_VEHGLASS = 14,
};
/* fwBasePool *g_EntityPoolsByType[15]  @ 0x14ABBE7C0  | H (E-009)          */
/* CPed     *g_LocalPlayerPed          @ 0x14AB56E38  | H (D-007; regref)  */

/* --------------------------------------------------------------- entity */
typedef struct fwArchetype fwArchetype;

typedef struct fwEntity {                 /* base vtable 0x146208200, 53 slots (D-001) */
    void       **vtbl;        /* +0x00 | H */
    uint32_t     classId;     /* +0x08 | joaat class name (E-013 pattern) | M */
    uint8_t      _p0C[0x14];
    fwArchetype *archetype;   /* +0x20 | 0x1451258D0 SetModelId | H (D-002) */
    void        *drawHandler; /* +0x28 | 0x140151BB0 (vfn +0x28 delete) | M */
    uint8_t      type;        /* +0x30 | 0x144F15270, eEntityType | H */
    uint8_t      _p31[3];
    uint32_t     flags34;     /* +0x34 | ctor =3; bit 0x40 used 0x140151BB0 | M */
    void        *physInst;    /* +0x38 | vfn +0xF8 0x1400C3F00 returns it; used when +0xB0&0x10 | M */
    vec4         right;       /* +0x40 | 0x14011D0A0 SetMatrix | H */
    vec4         forward;     /* +0x50 | H */
    vec4         up;          /* +0x60 | H */
    vec4         posPacked;   /* +0x70 | xyz local to 32 m cell, w = int16 sectorX | int16 sectorY<<16
                                         decode 0x144DC3790 | H (D-003) */
    uint8_t      _p80[8];
    uint16_t     lodDist;     /* +0x88 | 0x14526FD50 / 0x1451256E0 | M */
    uint16_t     lodDist2;    /* +0x8A | 0x14526FD50 | M */
    uint32_t     _p8C;        /* +0x8C | written from def | L */
    uint16_t     _p90;        /* +0x90 */
    uint16_t     _p92[2];     /* +0x92 | ctor writes u32 0x4000FFFF here (unaligned) | L */
    uint16_t     bits96;      /* +0x96 | L */
    uint16_t     _p98, _p9A;
    uint32_t     handle;      /* +0x9C | self-handle | H (E-009) */
    uint32_t     _pA0;
    uint32_t     sceneNode;   /* +0xA4 | bit0 selects pool 0x1498E6400/08, bits1..14 index, 0x8000 flag | M (0x142742190) */
    uint64_t     defData;     /* +0xA8 | copied from entity def +8 | M (0x14526FD50) */
} fwEntity;                   /* fwEntity size >= 0xB0 */

typedef struct CEntity {                  /* vtable 0x1462E68F0, 95 slots; sizeof 0xE0 (dtor 0x142742700) */
    fwEntity     base;
    uint32_t     flagsB0;     /* +0xB0 | 0x10 => physInst valid; 0x800 set by vfn +0x2D8 | M */
    uint32_t     subtypeB4;   /* +0xB4 | (v>>1)&0x1F subtype; vfn +0x50 tests (&0x3E)==30 | M */
    uint8_t      refCntB8;    /* +0xB8 | vfn +0x1C8/+0x1D0 inc/dec/test | M */
    uint8_t      _pB9[0x17];
    uint16_t     uD0;         /* +0xD0 | vfn +0x58 | L */
    uint8_t      _pD2[2];
    uint32_t     uD4;         /* +0xD4 | vfn +0x60/+0x68 | L */
    void        *refD8;       /* +0xD8 | refcounted ptr | L */
} CEntity;
/* CDynamicEntity vtable 0x1462E6510 (124); CPed 0x1462F7170 (125, pool elem 0x100);
 * CVehicle 0x1461F7650 (145); CObject 0x14633E180 (127, elem 0x110); CBuilding 0x1462E3FE0 (95, 0xE0). */

/* Selected vtable slots (byte offsets), D-001 */
enum eEntityVfn {
    VFN_DTOR = 0x00, VFN_ISCLASSID = 0x08, VFN_GETCLASSID = 0x10, VFN_GETBASECLASSID = 0x18,
    VFN_TYPEDESC = 0x28, VFN_INITFROMDEF = 0x30, VFN_CREATEEXTS = 0x38, VFN_CREATEEXT = 0x40,
    VFN_SETMODELID = 0x48, VFN_GETPHYSINST_RAW = 0xF8, VFN_GETFRAGINST = 0x100,
    VFN_GETPOSITION = 0x138, VFN_SETMATRIX = 0x170, VFN_SETPOSITION = 0x178,
    VFN_SETHEADING = 0x180, VFN_GETPOSITION2 = 0x190, VFN_TRANSFORMCHANGED = 0x1A0,
    VFN_REMOVEDRAW = 0x200, VFN_GETBOUNDRADIUS = 0x210,
};

/* ------------------------------------------------------------ archetype */
struct fwArchetype {                      /* D-002/D-006 */
    void   **vtbl;            /* +0x00 */
    uint8_t  _p08[0x18];
    vec4     bsCentre;        /* +0x20 | 0x144E7D4E0 | M */
    /* +0x2C float bsRadius overlaps bsCentre.w | 0x144F2B490 | M */
    vec4     bbMin;           /* +0x30 | 0x144F2B260 | M ; +0x3C float lodDist (0x1451256E0) */
    vec4     bbMax;           /* +0x40 | 0x144F2B260 | M */
    uint64_t flags50;         /* +0x50 | 0x1451256E0 | M */
    uint32_t u58;             /* +0x58 | 0x145082F60 | L */
    uint32_t modelIndex;      /* +0x5C | 0x1403D5CF0 writes; refcount key 0x144E89BE0 | H */
    uint32_t nameHash;        /* +0x60 | joaat(model name), store key 0x14258E410 | M */
    uint8_t  _p64[0x20];
    uint8_t  modelType;       /* +0x84 | &7 = 1..4 registrable; &8 player-capable ped (0x142363A00) | M */
    uint8_t  _p85[0x14];
    uint8_t  flags99;         /* +0x99 | bit 0x10 -> entity flag 0x100 | M */
};
/* fwArchetype *GetArchetype(u32 modelId) = 0x144E929D0:
 *   table qword_1476D5C98, stride dword_1476D5CA0, valid bitmap qword_1476D5CC0 | H */

/* ---------------------------------------------------- component system */
/* Shared per-type record: g_EntityTypeComponents[32] @ 0x14ABBF3B0, stride 0x238 (D-004) */
typedef struct { uint8_t *base; uint64_t stride; } CompPoolRef;
typedef struct EntityTypeComponents {
    uint8_t      _p00[8];
    void       **managers;    /* +0x08 | per-slot manager, vfn +0x10 callback, +0x18 register | H */
    uint8_t      _p10[4];
    uint32_t     numSlots;    /* +0x14 | 0 => type has no components | H */
    uint8_t      _p18[8];
    uint16_t    *indexMap;    /* +0x20 | [entityIdx*numSlots + slot], 0xFFFF = none | H */
    uint8_t      _p28[8];
    CompPoolRef *pools;       /* +0x30 | [slot] | H */
    uint8_t      slotOf[68];  /* +0x38 | [componentId] -> slot, 255 = absent | H */
    uint8_t      _rest[0x238 - 0x38 - 68];
} EntityTypeComponents;

/* Type-specific maps: object with vtable at -8, same body; slot == componentId (D-005)
 *   ped     map 0x14ABBEEB8 (n=77,  indexMap 0x14ABBEED8, pools 0x14ABBEEE8), handle check (h&0x3E0000)==0x60000
 *   vehicle map 0x14ABBDFD0 (n=51,  indexMap 0x14ABBDFF0),                    check 0x40000
 *   object  map 0x14ABBE010 (n=31,  indexMap 0x14ABBE030, pools 0x14ABBE040), check 0x80000 */

enum eSharedComponentId {        /* D-004; names plausible (H-003/H-004), order-corroborated */
    COMP_FW_ATTACHMENT = 1, COMP_FW_SCENEUPDATE = 4, COMP_ATTACHBOUND = 13, COMP_BLIP = 17,
    COMP_DAMAGE = 21, COMP_ENTITYTRACKER = 27, COMP_HEALTH = 31, COMP_INVENTORY = 35,
    COMP_MODEL = 41, COMP_PERSISTENCE = 45, COMP_RELATIONSHIP = 53, COMP_TARGET = 59,
    COMP_VISIBILITY = 66, COMP_WATERSTATUS = 67,
};
enum ePedComponentSlot {         /* D-005, triage/deep/comp_registry_typed.tsv */
    PEDC_COMBAT = 15, PEDC_CORE = 18, PEDC_DRIVING = 23, PEDC_EQUIPMENT = 25, PEDC_EVENT = 26,
    PEDC_INVENTORY = 38, PEDC_MOTION = 44, PEDC_NAVIGATION = 46, PEDC_PHYSICS = 50,
    PEDC_PLAYER = 51, PEDC_RAGDOLL = 56, PEDC_STAMINA = 68, PEDC_TASK = 70,
    PEDC_TRANSPORTUSER = 71, PEDC_WANTED = 74, PEDC_WEAPON = 75, PEDC_WITNESS = 76,
};
enum eVehicleComponentSlot {
    VEHC_PHYSICS = 0, VEHC_CORE = 13, VEHC_DOOR = 15, VEHC_ENGINE = 18,
    VEHC_HANDLINGDATA = 23, VEHC_SUSPENSION = 43, VEHC_WEAPON = 49, VEHC_WHEEL = 50,
};

/* ---- Gap pass 5 (D-010..D-015) ---- */
enum eSharedComponentIdGap5 {     /* D-014 (joaat pool-size hash + alphabetical order), D-010, D-011 */
    COMP_ALPHAFADEOVERRIDE = 5, COMP_ALPHARESPOT = 6, COMP_ANIMATEDMOVER = 7,
    COMP_ANIMATIONSTREAMER = 10, COMP_ANIMSCENEENTITY = 11, COMP_BOUNDINGVOLUME = 18,
    COMP_DEPENDENCYQUEUE = 24, COMP_HULLBOUNDS = 32, COMP_VELOCITY_SRC_46 = 46 /* CP?... (D-011) */,
    COMP_PROJDECAL = 49, COMP_ROPEDEFINITION = 54, COMP_SECURITYTRACKER = 57,
    COMP_SYNCEDGUID = 58, COMP_TOWABLE = 62, COMP_TRANSPORT = 63,
};
enum { PEDC_ACTIONCOORDINATOR = 0, VEHC_OCCUPANT = 34, VEHC_COVERPROVIDER = 14 };

typedef struct CPedTransportUserComponent {   /* ped slot 71, vt 0x146377ED0 (D-010) */
    void    *vtable;
    uint64_t owner;           /* +0x08 | owner entity | 0x1450B04F0 (& ~0xF) | H */
    uint32_t flags;           /* +0x10 | 0x20 in-vehicle, 0x800 secondary transport | 0x1403E7DE0 | H */
    uint8_t  _p14[0x890 - 0x14];
    uint64_t vehRefHdr;       /* +0x890 | registered-ref node | 0x1414AB410 | M */
    void    *vehicle;         /* +0x898 | CVehicle* | 0x14024D1F0 | H */
    uint8_t  _p8A0[0x8E8 - 0x8A0];
    void    *secondaryTransport; /* +0x8E8 | with flag 0x800 | 0x14000A6E0 | M */
} CPedTransportUserComponent;

typedef struct TransportSeats {               /* CTransportComponent(shared 63) + 0x40 (D-010) */
    uint8_t  driverSeat;      /* +0x00 | 0x144EB37F0 | M */
    uint8_t  flag01;          /* +0x01 | 0x140836240 | L */
    uint8_t  maxSeat;         /* +0x02 | 0x140836240 | M */
    uint8_t  _p03[5];
    void    *layout;          /* +0x08 | seat count via 0x144DB6280 | M */
    uint8_t  _p10[0x44 - 0x10];
    uint32_t pedHandle[16];   /* +0x44 | 0x1FFFF = empty | 0x144DB6390 | H */
} TransportSeats;

typedef struct ArchetypeBucket {              /* 0x1476D5CD8 + 88*(key % nb) (D-013) */
    uint32_t _p00;
    uint32_t n;               /* +0x04 | H */
    uint64_t *keys;           /* +0x08 | H */
    uint8_t  _p10[8];
    uint32_t *ids;            /* +0x18 | parallel to keys | H */
    uint8_t  _p20[4];
    uint32_t nRemoved;        /* +0x24 | H */
    uint32_t *removed;        /* +0x28 | H */
    uint8_t  _p30[8];
    uint32_t nPending;        /* +0x38 | M */
    uint8_t  lock;            /* +0x3C | M */
    uint8_t  _p3D[0x48 - 0x3D];
    void    *pendingSorted;   /* +0x48 | {u64 key; u32 id; ...} x16B | H */
    uint16_t nPendingSorted;  /* +0x50 | H */
    uint8_t  _p52[6];
} ArchetypeBucket;
_Static_assert(sizeof(ArchetypeBucket) == 88, "D-013");
_Static_assert(offsetof(CPedTransportUserComponent, vehicle) == 0x898, "D-010");
_Static_assert(offsetof(CPedTransportUserComponent, secondaryTransport) == 0x8E8, "D-010");
_Static_assert(offsetof(TransportSeats, pedHandle) == 0x44, "D-010");

/* Health block (D-008): reached via CHealthComponent(+0x10) for objects,
 * via CDamage(+0x20)->(+0x68) for peds. */
typedef struct HealthBlock {
    uint8_t _p00[0x38];
    float   maxHealth;        /* +0x38 | 0x1450DBEF0 / 0x1402BA4E0 | H */
    uint8_t _p3C[4];
    float   health;           /* +0x40 | 0x144E3FA80 / 0x1402BA4E0; <0.001 => dead (0x1404376B0) | H */
} HealthBlock;
