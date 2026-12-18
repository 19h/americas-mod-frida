/*
 * ownership_garages.h - garages, stored-vehicle snapshots and their save blocks
 * game_scarlett_master.exe, IDB db5572009a4f, image base 0x140000000.
 * Ledger: mod/findings.md O-001..O-010. Static analysis only; offsets are
 * observations from the cited functions, field names marked "unk"/"maybe" are guesses.
 */
#ifndef OWNERSHIP_GARAGES_H
#define OWNERSHIP_GARAGES_H

#include <stdint.h>

/* ---- parser (garages.meta) ------------------------------------------ [O-001] */

/* Enum table 0x146302120, names are hash-exact (case-sensitive joaat). */
typedef enum GarageType {
    GARAGE_NONE                         = 0, /* 0x5012E2A4 */
    GARAGE_MISSION                      = 1, /* 0x3E31967C */
    GARAGE_RESPRAY                      = 2, /* 0x705A988F */
    GARAGE_FOR_SCRIPT_TO_OPEN_AND_CLOSE = 3, /* 0x62A71F1C; gets a script slot (+91) */
    GARAGE_AMBIENT_PARKING              = 4, /* 0x71FEAB0F */
    GARAGE_SAFEHOUSE_PARKING_ZONE       = 5  /* 0x8FECD825 */
} GarageType;

typedef struct atArrayU16 {          /* rage::atArray with u16 count/capacity */
    void    *data;
    uint16_t count;
    uint16_t capacity;
    uint32_t pad;
} atArrayU16;                         /* 16 B */

typedef struct atArrayU32Hdr {        /* {u32 capacity, u32 count, T* data} variant */
    uint32_t capacity;
    uint32_t count;
    void    *data;
} atArrayU32Hdr;                      /* 16 B */

/* box type 0x0E0EC24C, 64 B (stub 0x14694A160) */
typedef struct CGarageInitBox {
    float   base[4];                 /* +0  "base" (vec3, padded) */
    float   delta1[4];               /* +16 "delta1" (vec2, padded) */
    float   delta2[4];               /* +32 "delta2" */
    float   ceiling;                 /* +48 "ceiling" */
    uint8_t useLineIntersection;     /* +52 */
    uint8_t pad[11];
} CGarageInitBox;

/* CGarageInitData, 48 B (stub 0x14694A3D0) */
typedef struct CGarageInitData {
    atArrayU16 boxes;                /* +0  CGarageInitBox[] */
    uint8_t    type;                 /* +16 GarageType (enum, stored as one byte at use) */
    uint8_t    pad11[3];
    uint32_t   nameHash;             /* +20 "name" */
    uint64_t   owner;                /* +24 "owner" (kind 11 sub 14; meaning open) */
    uint32_t   permittedVehicleType; /* +32 */
    uint8_t    startedWithVehicleSavingEnabled; /* +36 */
    uint8_t    isEnclosed;           /* +37 */
    uint8_t    isMPGarage;           /* +38 */
    uint8_t    InteriorBoxIDX;       /* +39 */
    uint8_t    ExteriorBoxIDX;       /* +40 */
    uint8_t    pad29[7];
} CGarageInitData;

typedef struct CGarageInitDataList { /* 16 B, stub 0x14694A4B8 */
    atArrayU16 garages;              /* CGarageInitData[] */
} CGarageInitDataList;

/* ---- runtime garage ------------------------------------------------- [O-002..O-004] */

enum CGarageFlags92 {
    GARAGE_F_LEAVE_CAMERA_ALONE = 0x02, /* saved as CSaveGarage.bLeaveCameraAlone */
    GARAGE_F_DOOR_STUCK_PREV    = 0x04, /* previous-frame copy of 0x08 */
    GARAGE_F_DOOR_STUCK         = 0x08, /* door not settled; 5000 ms timeout */
    GARAGE_F_VEHICLES_STORED    = 0x10, /* set after Garages_StoreAllScriptGarages */
    GARAGE_F_SAVING_ENABLED     = 0x20, /* saved as CSaveGarage.bSavingVehiclesEnabled */
    GARAGE_F_STARTED_SAVING     = 0x40  /* startedWithVehicleSavingEnabled */
};

typedef struct CGarageMPData {       /* 32 B, Garage_GetOrCreateMPData 0x142943750 */
    uint8_t       unk0[28];          /* +0  not decoded */
    uint8_t       unk28;             /* +28 */
    uint8_t       interiorBoxIdx;    /* +29 default 0xFF */
    uint8_t       exteriorBoxIdx;    /* +30 default 0xFF */
    uint8_t       pad31;
} CGarageMPData;

typedef struct CGarage {             /* 96 B, array g_Garages_data 0x14A9E90E8 */
    float          aabbMin[4];       /* +0  init FLT_MAX */
    float          aabbMax[4];       /* +16 init -FLT_MAX */
    atArrayU16     boxes;            /* +32 64-B runtime boxes (layout open) */
    uint32_t       doorHandle;       /* +48 g_ObjectPool handle, 0x1FFFF = none */
    uint32_t       pad52;
    CGarageMPData *mpData;           /* +56 only isMPGarage */
    uint32_t       vehTypeMask;      /* +64 bit (veh+250) must be set */
    uint32_t       nameHash;         /* +68 */
    uint64_t       owner;            /* +72 compared with seat-0 occupant key (O-004) */
    uint32_t       index;            /* +80 */
    uint32_t       doorTimerMs;      /* +84 g_fwTimer_Game at door start */
    uint8_t        type;             /* +88 GarageType */
    uint8_t        state;            /* +89 per-type state machine */
    uint8_t        originalType;     /* +90 */
    int8_t         scriptSlot;       /* +91 type 3: index into slots, else -1 */
    uint8_t        flags;            /* +92 CGarageFlags92 */
    uint8_t        isEnclosed;       /* +93 */
    uint8_t        pad94[2];
} CGarage;

/* ---- stored vehicle snapshot --------------------------------------- [O-006] */

enum StoredVehicleMaskBits {         /* rec->mask low 32 bits select sections */
    SV_EXTRAS      = 0x01,           /* +32 list from model info +776 */
    SV_SECTION_02  = 0x02,           /* +96 */
    SV_MODS        = 0x04,           /* +104 block, +160 mod hash list (<=185 slots) */
    SV_SECTION_08  = 0x08,
    SV_SECTION_10  = 0x10,           /* +176 */
    SV_SECTION_20  = 0x20,           /* +208..+216 */
    SV_SECTION_40  = 0x40,           /* +80 rows (144 B) */
    SV_PARTS       = 0x80            /* +64 rows (48 B), 13 part slots */
};
#define SV_MASK_TEMPORARY  (1ULL << 32) /* VehSnapshot_IsTemporary: not written to save */
#define SV_FLAG8_FULL      0x4u         /* rec->flags8 bit: full record, counts toward cap */
#define SV_MAX_FULL_SAVED  50

typedef struct CStoredVehiclePartRow { /* 48 B */
    float    v[4];                   /* +0 */
    uint16_t part;                   /* +16 */
    uint8_t  pad18[6];
    uint64_t unk24;                  /* +24 */
    uint32_t state;                  /* +32 0..3 */
    uint32_t unk36;                  /* +36 */
    uint8_t  pad40[8];
} CStoredVehiclePartRow;

typedef struct CStoredVehicle {      /* 224 B (operator delete size 0xE0) */
    uint64_t      mask;              /* +0   capture mask; bit 32 = temporary */
    uint64_t      flags8;            /* +8   copy of mask; bit 2 = full/persistent */
    uint32_t      id;                /* +16  unique random id (store records) */
    uint16_t      vehField248;       /* +20  from veh+248 */
    uint16_t      pad22;
    uint32_t      modelKey;          /* +24  from modelinfo+736 (model hash, maybe) */
    uint32_t      modelKey2;         /* +28  from modelinfo+848 */
    atArrayU32Hdr extras;            /* +32  u32[] */
    atArrayU32Hdr list48;            /* +48  u32[] (serialised with mask 0x10) */
    atArrayU32Hdr parts;             /* +64  CStoredVehiclePartRow[] */
    atArrayU32Hdr rows80;            /* +80  144-B rows (data +88), reset fills 0x80 */
    uint64_t      unk96;             /* +96  */
    uint8_t       block104[56];      /* +104 (u16 = 16 written first; counts at +116/+132/+148) */
    atArrayU32Hdr mods;              /* +160 u32 mod hash per installed kit slot */
    uint64_t      unk176;            /* +176 init by sub_141A36CE0 */
    atArrayU32Hdr rows184;           /* +184 count +188, data +192; reset writes 0x1FFFF in 48-B rows */
    uint64_t      pad200;            /* +200 */
    uint32_t      unk208;            /* +208 init 0xFFFFFFFF */
    uint32_t      unk212;            /* +212 */
    float         unk216;            /* +216 */
    uint32_t      pad220;
} CStoredVehicle;

/* ---- save blocks --------------------------------------------------- [O-008] */

typedef struct CSaveGarages_CSaveGarage { /* 8 B */
    uint32_t NameHash;
    uint8_t  Type;
    uint8_t  bLeaveCameraAlone;
    uint8_t  bSavingVehiclesEnabled;
    uint8_t  pad;
} CSaveGarages_CSaveGarage;

/* offsets/kinds from refl_members.tsv stub 0x14692F820 (all 23 members) */
typedef struct CSaveGarages_CSavedVehicle { /* 56 B, vestigial in this build */
    float    CoorX, CoorY, CoorZ;    /* +0 */
    uint32_t FlagsLocal;             /* +12 */
    uint32_t ModelHashKey;           /* +16 */
    uint32_t nDisableExtras;         /* +20 */
    int32_t  LiveryId;               /* +24 */
    uint16_t HornSoundIndex;         /* +28 */
    uint16_t AudioEngineHealth;      /* +30 */
    uint16_t AudioBodyHealth;        /* +32 */
    int8_t   iFrontX, iFrontY, iFrontZ; /* +34 */
    uint8_t  bUsed;                  /* +37 */
    uint8_t  bInInterior;            /* +38 */
    uint8_t  bNotDamagedByBullets;   /* +39 */
    uint8_t  bNotDamagedByFlames;    /* +40 */
    uint8_t  bIgnoresExplosions;     /* +41 */
    uint8_t  bNotDamagedByCollisions;/* +42 */
    uint8_t  bNotDamagedByMelee;     /* +43 */
    uint8_t  bTyresDontBurst;        /* +44 */
    uint8_t  LicensePlateTexIndex[2];/* +45 (array member, size from layout) */
    uint8_t  LicencePlateText[9];    /* +47 (array member, size from layout) */
} CSaveGarages_CSavedVehicle;

typedef struct CSaveGarages_CSavedVehiclesInSafeHouse { /* 24 B */
    uint32_t   NameHashOfGarage;
    uint32_t   pad;
    atArrayU16 VehiclesSavedInThisSafeHouse; /* CSaveGarages_CSavedVehicle[] */
} CSaveGarages_CSavedVehiclesInSafeHouse;

typedef struct CSaveGarages {        /* 40 B, parser 0x14692FBB8 */
    void      *vtbl;                 /* +0 */
    atArrayU16 SafeHouses;           /* +8 */
    atArrayU16 SavedGarages;         /* +24 CSaveGarages_CSaveGarage[] */
} CSaveGarages;

typedef struct CSavedVehicleBlob {   /* 32 B, type 0xC5B47FE9 */
    uint32_t      id;                /* +0 == CStoredVehicle.id */
    uint32_t      version;           /* +4 == 1 */
    uint32_t      crc;               /* +8 sub_1407E0400(0, bytes, len) */
    uint32_t      pad;
    atArrayU32Hdr bytes;             /* +16 serialised sections, -1 terminated */
} CSavedVehicleBlob;

typedef struct CSavedVehicles {      /* 24 B, parser 0x14692FDA8 */
    void         *vtbl;              /* +0 */
    atArrayU32Hdr vehicles;          /* +8 CSavedVehicleBlob[] */
} CSavedVehicles;

/* ---- globals ------------------------------------------------------- */
#define ADDR_GARAGES_DATA          0x14A9E90E8ULL /* CGarage* */
#define ADDR_GARAGES_COUNT         0x14A9E90F0ULL /* u16 count, u16 cap at +2 */
#define ADDR_GARAGE_PLAYER_INSIDE  0x14A9E90F8ULL /* CGarage*, per frame */
#define ADDR_NUM_SCRIPT_GARAGES    0x14A9E9104ULL /* u32 */
#define ADDR_SCRIPT_GARAGE_SLOTS   0x14A9E9110ULL /* CStoredVehicle[30][2] */
#define SCRIPT_GARAGE_SLOT_STRIDE  448u
#define ADDR_VEH_SNAPSHOT_STORE    0x14A4B9C28ULL /* atArrayU32Hdr of CStoredVehicle* */

/* ---- functions (x64 MS ABI) ---------------------------------------- */
typedef CGarage *(*Garages_AddGarage_t)(void *boxes, uint8_t type, uint32_t nameHash,
                                        uint64_t owner, uint8_t startedSaving,
                                        uint8_t isEnclosed);              /* 0x1429437C0 */
typedef int32_t (*Garages_FindByNameHash_t)(uint32_t nameHash);           /* 0x1429440B0 */
typedef int32_t (*Garages_FindByScriptSlot_t)(int32_t slot);              /* 0x1429440F0 */
typedef uint8_t (*Garage_IsVehicleInsideAndPermitted_t)(CGarage *g, void *veh); /* 0x1429410A0 */
typedef uint8_t (*Garage_StoreVehiclesInSlots_t)(CGarage *g, CStoredVehicle *slots2,
                                                 uint8_t deleteAfter);    /* 0x142940D90 */
typedef void (*StoredVehicle_StoreFromVehicle_t)(CStoredVehicle *rec, void *veh,
                                                 uint64_t mask);          /* 0x141C729D0 */
typedef uint32_t (*VehSnapshotStore_Create_t)(void *veh, uint64_t mask);  /* 0x14594B040 */
typedef uint8_t (*VehSnapshotStore_ApplyToVehicle_t)(void *veh, uint32_t id,
                                                     uint8_t requireTemp,
                                                     uint32_t arg);       /* 0x1424EF550 */
typedef void (*VehSnapshotStore_Remove_t)(uint32_t id, uint8_t onlyIfTemp); /* 0x1424EF5C0 */

/* ---- layout checks ------------------------------------------------- */
_Static_assert(sizeof(CGarageInitBox) == 64, "box");
_Static_assert(sizeof(CGarageInitData) == 48, "init data");
_Static_assert(sizeof(CGarageMPData) == 32, "mp data");
_Static_assert(sizeof(CGarage) == 96, "garage");
_Static_assert(sizeof(CStoredVehiclePartRow) == 48, "part row");
_Static_assert(sizeof(CStoredVehicle) == 224, "stored vehicle");
_Static_assert(sizeof(CSaveGarages_CSaveGarage) == 8, "save garage");
_Static_assert(sizeof(CSaveGarages_CSavedVehicle) == 56, "saved vehicle");
_Static_assert(sizeof(CSaveGarages_CSavedVehiclesInSafeHouse) == 24, "safehouse");
_Static_assert(sizeof(CSaveGarages) == 40, "CSaveGarages");
_Static_assert(sizeof(CSavedVehicleBlob) == 32, "blob");
_Static_assert(sizeof(CSavedVehicles) == 24, "CSavedVehicles");

#endif /* OWNERSHIP_GARAGES_H */
