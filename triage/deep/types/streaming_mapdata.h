/*
 * streaming_mapdata.h — reconstructed streaming / asset-store / map-data types
 * Title: game_scarlett_master.exe, IDB db5572009a4f. Ledger: findings.md T-001..T-010.
 * Every field: offset, evidence address, confidence (H/M/L). Unknown = padding.
 * Hand-derived from decompilation; no code copied. Game data was never modified.
 */
#pragma once
#include <stdint.h>

/* ---------------------------------------------------------------- handles */
/* Store-local handle: (local & 0x3FFFFF) | (moduleIdx & 0x3F) << 22.
 * Evidence: sub_144FEB2D0, sub_144EAA740, sub_1403031B0.  H */
typedef uint32_t strLocalIndex;
#define STR_LOCAL_INVALID 0x3FFFFFu
/* Global strIndex = module->firstIndex(+8) + (local & 0x3FFFFF); 28-bit, invalid 0xFFFFFFF.
 * Evidence: sub_144D9EDB0, sub_144D9EDE0.  H */
typedef uint32_t strIndex;
#define STR_INDEX_INVALID 0xFFFFFFFu

/* ---------------------------------------------------- strStreamingModule */
/* Base ctor strStreamingModule_ctor 0x1419CA0B0; base vtable off_14658FE50 (T-001, T-003). */
typedef struct strStreamingModule {
    void      **vtbl;          /* +0x00 H  ctor 0x1419CA0B0 */
    uint32_t    firstIndex;    /* +0x08 H  AddModule: prev base + prev count */
    uint32_t    moduleIdx;     /* +0x0C H  AddModule; used in handle <<22 */
    uint32_t    capacity;      /* +0x10 H  iterator bound sub_145350ED0 (ctor seeds with a4) */
    uint32_t    _pad14;
    uint8_t     name[16];      /* +0x18 M  atString via sub_1401BD1F0 */
    uint8_t     flag28;        /* +0x28 M  (a5==1); returned by slot 22 (0x1455AA710) */
    uint8_t     _pad29[3];
    uint32_t    field2C;       /* +0x2C L  a6 (Txd: 3) */
    uint32_t    resourceType;  /* +0x30 H  73 MapData, 74 MapTypes, 89 Script, 5 Txd */
    uint32_t    field34;       /* +0x34 L  0 */
} strStreamingModule;          /* size 0x38 */

/* Vtable byte offsets (T-003). Meaning confidence in comment. */
enum strStreamingModuleVt {
    VT_DTOR            = 0x00, /* H */
    VT_FIND_BY_HASH    = 0x10, /* H  (out*, key*) -> local handle; MapData 0x1455AADA0 */
    VT_POST_LOAD       = 0x18, /* M  ModelInfo 0x145565F90 */
    VT_REMOVE          = 0x40, /* H  *GetSlot(i)=0 (0x1403E35C0) */
    VT_DELETE_OBJECT   = 0x50, /* M  0x140107D00 */
    VT_GET_PTR         = 0x68, /* H  *GetSlot(i) (MapData 0x144DA2450) */
    VT_GET_RES_INFO    = 0x70, /* M  0x142221120 stub */
    VT_BASE_REFS       = 0x98, /* M  compared against ref count in sub_1423CAC30 */
    VT_GET_DEPENDENCIES= 0xA0, /* M  0x144E6FF70 */
    VT_ADD_SLOT        = 0xE0, /* H  MapData 0x1403031B0 */
    VT_REMOVE_SLOT     = 0xE8, /* H  MapData 0x1423CA230 */
    VT_IS_SLOT_VALID   = 0xF0, /* H  0x1423C73D0 (bitmap test) */
    VT_NUM_USED        = 0xF8, /* H  0x14001CF20 returns +0x48 */
};

/* ---------------------------------------------------------- fwAssetStore */
typedef struct fwAssetNameEntry64 { /* MapData name map entry, 16 B */
    uint64_t key;      /* +0 H  64-bit name hash (0x1455AADA0, sub_143E5CB50) */
    uint32_t slot;     /* +8 H  local index, 0xFFFFFFFF = none */
    uint32_t next;     /* +C H  chain, 0xFFFFFFFF end */
} fwAssetNameEntry64;

typedef struct fwAssetNameEntry32 { /* MapTypes name map entry, 12 B (sub_140B984A0) */
    uint32_t key, slot, next;           /* H */
} fwAssetNameEntry32;

typedef struct fwAssetStore {
    strStreamingModule base;   /* +0x00 */
    uint8_t   *slots;          /* +0x38 H  sub_1403031B0, fwAssetStore_GetSlot 0x144DA24A0 */
    uint32_t   elemSize;       /* +0x40 H */
    uint32_t   field44;        /* +0x44 L  MapData slot 32 returns it (0x145A08B70) */
    int32_t    numUsed;        /* +0x48 H  atomic inc/dec */
    uint32_t   _pad4C;
    void      *tracker;        /* +0x50 M  optional, sub_14004C030 / sub_140189080 */
    volatile uint64_t freeHead;/* +0x58 H  low32 idx (-2 = empty), high32 ABA tag */
    uint8_t   *usedBitmap;     /* +0x60 H */
    uint8_t    _pad68[8];
    uint8_t    extension[16];  /* +0x70 H  atString from sub_144EBBC30(type,0) */
    void      *mapEntries;     /* +0x80 H  fwAssetNameEntry64* (or 32 variant) */
    uint32_t   mapCount;       /* +0x88 M */
    uint32_t   _pad8C;
    uint32_t  *mapBuckets;     /* +0x90 H */
    uint32_t   mapBucketCount; /* +0x98 H */
    uint32_t   _pad9C;
} fwAssetStore;                /* derived stores continue at +0xA0 */

/* ------------------------------------------------------- MapDataStore */
/* Instance: qword_14A024230, vtable off_1461D07F0, ctor sub_145BECA30 (T-007). */
typedef struct fwMapDataDef {  /* per-slot, 48 B (AddSlot zeroes 0x30) */
    void      *contents;       /* +0x00 H  loaded object; non-null = loaded */
    uint32_t   linkCap;        /* +0x08 H  fwMapDataStore_SetupSlot 0x140B984A0 */
    uint32_t   linkCount;      /* +0x0C H */
    uint32_t  *links;          /* +0x10 H  [parent?][l1][l2][l3][imapDeps...][ytypDeps...] */
    uint64_t   key;            /* +0x18 L  bsearched in sub_1423D8990; probably 64-bit name hash */
    uint32_t   linkDesc;       /* +0x20 H  packed, see MAPDEF_* ; AddSlot seeds 0x1FFE */
    uint32_t   state;          /* +0x24 H  see MAPSTATE_* */
    uint32_t   contentFlags;   /* +0x28 H  manifest a11 */
    uint32_t   field2C;        /* +0x2C M  manifest a13 */
} fwMapDataDef;

/* linkDesc bitfields (sub_140B984A0, sub_144FEB2B0, sub_14555CA10, sub_1452A0090) */
#define MAPDEF_HAS_PARENT(d)    ((d) & 1)                 /* H  parent at links[0] */
#define MAPDEF_LINK1_OFF(d)     (((d) >> 1) & 3)          /* M */
#define MAPDEF_LINK2_OFF(d)     (((d) >> 3) & 7)          /* M */
#define MAPDEF_LINK3_OFF(d)     (((d) >> 6) & 7)          /* M */
#define MAPDEF_DEPS_OFF(d)      (((d) >> 9) & 0xF)        /* H */
#define MAPDEF_DEPS_COUNT(d)    (((d) >> 13) & 0x1F)      /* H */
#define MAPDEF_YTYP_OFF(d)      (((d) >> 18) & 0x7F)      /* H */
#define MAPDEF_YTYP_COUNT(d)    (((d) >> 25) & 0x1F)      /* H */

/* state bits (sub_140B984A0, sub_143E5CB50, sub_1423D83B0, sub_14555CC60, sub_1453BB640) */
#define MAPSTATE_NO_EXTENTS     0x00000100u  /* M  = !a10 */
#define MAPSTATE_PHASE_MASK     0x00000C00u  /* M  0x400 = set up from manifest */
#define MAPSTATE_CONTENT_10     0x00001000u  /* L */
#define MAPSTATE_PERMANENT      0x00002000u  /* M  loaded at startup by sub_1423D83B0 */
#define MAPSTATE_MANIFEST_14    0x00004000u  /* L */
#define MAPSTATE_LOD_DEPTH(s)   (((s) >> 17) & 3) /* M  parent hops */
#define MAPSTATE_DLC            0x08000000u  /* L */

typedef struct fwMapDataExtents { /* at MapDataStore+0xC8 (sub_144DED1E0) */
    uint8_t    _pad00[0x18];
    uint16_t  *slotClass;      /* +0x18 M  top 7 bits written by sub_1423D8990 */
    uint8_t    _pad20[4];
    uint8_t    packedMode;     /* +0x24 M  1 = 11/11/10 packed half-extents */
    uint8_t    _pad25[0x0B];
    uint32_t  *halfExtPacked;  /* +0x30 M */
    uint8_t    _pad38[8];
    int16_t   *offsets;        /* +0x40 M  3 x int16 per slot */
    uint8_t    _pad48[4];
    uint32_t   count;          /* +0x4C M */
    float     *cx;             /* +0x50 M */
    uint8_t    _pad58[8];
    float     *cy;             /* +0x60 M */
    uint8_t    _pad68[8];
    float     *cz;             /* +0x70 M */
    uint8_t    _pad78[8];
    float     *valid;          /* +0x80 M  -1.0 = no extents */
} fwMapDataExtents;            /* reader: sub_1452557A0 -> AABB {min,max} */

/* ------------------------------------------------------ streaming engine */
/* Singleton E = &qword_14764B240 (strStreamingEngine_Get 0x144D9EDA0). T-005. */
typedef struct strRequestList { uint32_t cap, count; struct strInfoEntry *items; } strRequestList;

typedef struct strInfoEntry {  /* 28 B */
    uint32_t index;            /* +0  H  strIndex (28 bits) */
    uint8_t  _pad04[8];
    uint16_t field0C;          /* +12 L */
    uint8_t  _pad0E[2];
    uint16_t mainSize;         /* +16 M  sub_144D9E070 */
    uint16_t vramSize;         /* +18 M  sub_144D9E090 */
    uint16_t refs;             /* +20 M  sub_14503F5A0 */
    uint8_t  moduleIdx;        /* +22 H  -> g_strStreamingModules[] */
    uint8_t  category;         /* +23 M */
    uint8_t  flags;            /* +24 H  bit2 requested, 0x40 has dependents */
    uint8_t  requiredFlags;    /* +25 H  mask 0xF1; atomic OR/ANDN */
    uint16_t prioState;        /* +26 H  bits0-4 prio, bits5-8 state (5 = loaded) */
} strInfoEntry;

typedef struct strShard {      /* 160 B; shard = idx % 503, row = idx / 503 */
    uint8_t        _pad00[32];
    strRequestList lists[2];   /* +32 H  double buffer, selected by E->curBuffer */
    uint8_t        _pad40[40];
    uint32_t      *hasEntryBits;/* +104 H  bit row; sub_144E51F40 */
    uint8_t        _pad70[8];
    uint32_t      *bits120;    /* +120 M */
    uint8_t        _pad80[12];
    uint32_t       depCount;   /* +140 M */
    struct { uint32_t idx, val; } *deps; /* +144 M */
    uint8_t        _pad98[8];
} strShard;

/* Engine fields relative to E (base also contains shard 0 at +0; header fields alias it):
 *   E+16  u8  deferred mode (sub_140137310)               M
 *   E+20  u32 current buffer index                         H
 *   E+80512 stats/memory accountant (sub_144D9DF60)        M
 *   E+92240 bitmap; E+92400 count + E+92404 array          L
 *   E+92448..92480 lock-free deferred request ring          M
 */
#define STR_NUM_SHARDS 503

/* ---------------------------------------------------------- RPF9 header */
typedef struct rpf9Header {    /* T-008; checked against data.rpf / script.rpf */
    uint32_t magic;            /* +0x00 H  0x52504639 "9FPR" (rpf9_ReadHeader) */
    uint32_t tocSizeTotal;     /* +0x04 H  bytes read in mode 0 */
    uint32_t tocSizeResident;  /* +0x08 H  mode-1 split point / data-view offset */
    uint32_t field0C;          /* +0x0C L */
    uint64_t archiveId;        /* +0x10 L  per-archive hash/guid */
    uint16_t field18;          /* +0x18 L  0x7A00 in every file checked */
    uint16_t n8;               /* +0x1A H  count of 8-byte entries at p1 */
    uint32_t stringBytes;      /* +0x1C M  S */
    uint16_t recCount;         /* +0x20 H  R, 24-byte records */
    uint16_t k;                /* +0x22 H */
    uint32_t entryCount;       /* +0x24 M  N */
    uint32_t hash28;           /* +0x28 L */
    uint8_t  width;            /* +0x2C H  w (alignment/elem width) */
    uint8_t  flags2D;          /* +0x2D H  bit0 = 16-byte alignment */
    uint8_t  _pad2E[0x12];     /* +0x2E..0x3F */
} rpf9Header;                  /* 0x40; tables start at +0x40 */

/* --------------------------------------------------------------- archetype */
typedef struct fwArchetypeView { /* partial; T-010 */
    uint8_t  _pad00[88];
    uint32_t drawableLocal;    /* +88  H  index into Frag/Drawable/Dwd store */
    uint8_t  _pad5C[12];
    uint32_t nameHash;         /* +104 M  bsearched in DWD hash list */
    uint8_t  _pad6C[22];
    uint8_t  dwdIndex;         /* +130 M */
    uint8_t  _pad83;
    uint8_t  kindFlags;        /* +132 H  &7: 1 frag, 2 drawable, 3 dwd; 0x40 missing */
} fwArchetypeView;

/* ======================================================== gap pass 3 (T-011..T-016) */

/* Map entity definition as consumed by fwMapData_ConstructEntity 0x145453AB0.
 * Reflected base rage__fwEntityDef is 128 B (typeDesc 0x146c698c8); map entity
 * defs are a derived CEntityDef of >=144 B (stride 144 in sub_1413FFF60). */
typedef struct CEntityDefView {
    void    *vtable;           /* +0   */
    uint64_t id;               /* +8   M  reflect "id" */
    float    rotation[4];      /* +16  H  reflect "rotation" (quat) */
    uint64_t archetypeKey;     /* +32  H  u64 name key -> GetArchetypeFromHashKey 0x1400BF810 */
    uint8_t  extensions[16];   /* +40  M  atArray (reflect "extensions") */
    float    position[3];      /* +56  H  reflect "position" */
    uint32_t archetypeName;    /* +68  M  reflect "archetypeName" (u32) */
    uint32_t flags;            /* +72  H  read by CEntity_InitEntityFromDefinition */
    uint32_t field4C;          /* +76  M  -> sub_1440D7BB0 */
    uint16_t field50, field52; /* +80/+82 M -> sub_145291290 with flags */
    float    scaleXY;          /* +84  H */
    float    scaleZ;           /* +88  H */
    int16_t  parentIndex;      /* +92  H */
    int16_t  field5E;          /* +94  */
    float    lodDist;          /* +96  H */
    float    childLodDist;     /* +100 H */
    uint32_t numChildren;      /* +104 H */
    uint32_t field6C;          /* +108 */
    uint32_t tintValue;        /* +112 H  -> sub_145290D30 */
    uint32_t field74, field78; /* +116/+120 M -> sub_14509DE70 */
    uint8_t  priorityLevel;    /* +124 H */
    uint8_t  entityTypeOverride; /* +125 H  passed to CreateEntity; 0 = archetype default */
    uint8_t  lodLevel;         /* +126 H  CBuilding: !=0 && !=5 -> e+154 = 5 */
    uint8_t  field7F;          /* +127 */
    /* derived CEntityDef */
    uint8_t  field80, field81; /* +128/+129 M -> sub_1451620D0 */
    uint16_t field82;          /* +130 M -> sub_1455B1E70 */
    uint8_t  _pad84[12];
} CEntityDefView;              /* >= 0x90 */

/* rage__fwMapData (368 B, typeDesc 0x146c69810) + CMapData (1120 B, 0x146c5b000) */
typedef struct atArrayView { void *data; uint16_t count; uint16_t capacity; uint32_t _pad; } atArrayView;
typedef struct CMapDataView {
    void       *vtable;               /* +0    0x14655BE00 (4 slots; [1] CreateContents) */
    uint32_t    name;                 /* +8    reflect "name" */
    uint8_t     _pad0C[92];
    uint32_t    parent;               /* +104  */
    uint8_t     _pad6C[20];
    uint32_t    flags;                /* +128  */
    uint32_t    contentFlags;         /* +132  */
    uint8_t     _pad88[8];
    float       streamingExtentsMin[4]; /* +144 */
    float       streamingExtentsMax[4]; /* +160 */
    float       entitiesExtentsMin[4];  /* +176 */
    float       entitiesExtentsMax[4];  /* +192 */
    atArrayView entities;             /* +208  CEntityDef* [] ; count u16 @+216 */
    atArrayView entitySets;           /* +224  24-B records {u32 hash, defs* @+8, u16 count @+16} (T-016) */
    atArrayView defaultEntitySets;    /* +240 */
    atArrayView containerLods;        /* +256 */
    atArrayView boxOccluders;         /* +272 */
    atArrayView occludeModels;        /* +288 */
    atArrayView physicsDictionaries;  /* +304 */
    uint32_t    instancedImapLink;    /* +320  M  instancedData */
    uint32_t    _pad144;
    atArrayView propInstanceLists;    /* +328  368-B records, instance count u16 @+152 */
    atArrayView grassInstanceLists;   /* +344  416-B records, instance count u16 @+384 */
    uint8_t     _pad168[8];
    /* CMapData */
    atArrayView timeCycleModifiers;   /* +368 */
    uint8_t     _pad180[48];
    atArrayView carGenerators;        /* +432 */
    uint8_t     _pad1C0[48];
    uint8_t     LODLightsSOA[160];    /* +496 */
    uint8_t     DistantLODLightsSOA[312]; /* +656 */
    uint8_t     block[152];           /* +968 */
} CMapDataView;                       /* 1120 */

/* Contents object (304 B), vtable 0x14655CE30; created by CMapData vt[1] */
typedef struct CMapDataContentsView {
    void     *vtable;          /* +0   slot5 (+0x28) ConstructEntities 0x1409DA1D0 */
    void     *entities;        /* +8   M  constructed CEntity* [] (job output) */
    uint8_t   _pad10[12];
    uint32_t  slot;            /* +20  M  used as slot by ActivateEntitySet */
    uint8_t   _pad18[8];
    CMapDataView *mapData;     /* +32  H */
    uint8_t   _pad28[136];
    uint32_t  entitySetCap;    /* +176 H  40-B active-entity-set records */
    uint32_t  entitySetCount;  /* +180 H */
    void     *entitySetRecs;   /* +184 H  {u32 hash, u8 flag, atArray handles, atArray strIdx} */
    uint8_t   _padC0[64];
    float     aabbMin[4];      /* +256 */
    float     aabbMax[4];      /* +272 */
    uint8_t   _pad120[16];
} CMapDataContentsView;        /* 304 */

/* MapDataStore pending-contents list (store 0x14A024230 + 0x284/+0x288) */
typedef struct fwMapDataPendingRec { uint32_t slot; uint32_t _pad; CMapDataView *mapData; } fwMapDataPendingRec;

/* Archetype CreateEntity factory table (0x148FDCE48, filled by sub_145C70890) */
/* [0] null  [1] building pool  [2],[3] object pool  [5] pool 0x149E58198 / vt 0x146205EC0
   [6] 0x14376C750 (type 13 vt 0x1462E74D0) [7] 0x14376C7F0 (pool 0x14A9EC948, type 12 vt 0x1462E6BF0)
   types 4,6,7 rejected by CBaseModelInfo_CreateEntity (mask 0xD0) */

/* Interior proxy (pool qword_149E576C8), partial (T-016) */
typedef struct CInteriorProxyView {
    uint8_t  _pad00[160];
    uint32_t mapDataSlot;      /* +160 M */
    uint32_t staticBoundsSlot; /* +164 M */
    uint8_t  _padA8[8];
    uint16_t flagsB0;          /* +176 M  0x2000 = active */
    uint8_t  _padB2[18];
    uint8_t  flagsC4;          /* +196 M  0x10 = wants active */
} CInteriorProxyView;

/* Scene/streaming task graph object qword_147455E68 (3600 B), partial (T-014) */
/* +1128 ptr (sub_1405DF5F0 args at +24/+40)  +1152 u8 running  +1228 u32 work count
   +2488 job ctx for map entity construction  +2500/+2504 104-B callback records */
