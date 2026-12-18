/*
 * world_markers.h — GTA VI Scarlett (game_scarlett_master.exe, IDB db5572009a4f,
 * image base 0x140000000): world position, blips, waypoint, 3D markers,
 * streaming focus. Gameplay pass M.
 *
 * Each field: offset | evidence address | confidence (H/M/L).
 * Ledger: findings.md M-001..M-010 (plus D-001/D-003, F-013, F-015, R-008, T-014).
 * Unannotated bytes are padding. Nothing here was checked at runtime.
 * Self-contained (does not include entity_model.h) so it can be used alone.
 */
#pragma once
#include <stdint.h>
#include <stddef.h>

typedef struct { float x, y, z, w; } wm_vec4;

/* ------------------------------------------------------------ positions */
/* Entity transform (D-003): right +0x40, forward +0x50, up +0x60, pos +0x70.
 * +0x70 xyz is local to a 32 m cell; w lane = int16 sectorX (lo), int16 sectorY (hi).
 * World = (x + 32*sx, y + 32*sy, z). Decoder 0x144DC3790 (also camGetRenderedPosition
 * 0x144F2B0E0, F-015). Blip sources, waypoint and focus mode-2 store plain world floats. */
#define WM_ENT_RIGHT    0x40
#define WM_ENT_FORWARD  0x50
#define WM_ENT_UP       0x60
#define WM_ENT_POS      0x70
#define WM_SECTOR_SIZE  32.0f

static inline wm_vec4 wm_decode_entity_pos(const void *entity)
{
    const float   *f = (const float *)((const uint8_t *)entity + WM_ENT_POS);
    const int16_t *s = (const int16_t *)((const uint8_t *)entity + WM_ENT_POS + 12);
    wm_vec4 r = { f[0] + WM_SECTOR_SIZE * s[0], f[1] + WM_SECTOR_SIZE * s[1], f[2], 1.0f };
    return r;
}
/* Heading (M-001, H formula): atan2f(-fwd.x, fwd.y), radians, 0 = +Y, CCW positive.
 * Entity vfns (D-001): +0x138 GetPosition(out), +0x170 SetMatrix(mat, bUpdate),
 * +0x178 SetPosition(vec, bUpdate) (re-encodes sector). */
#define WM_VFN_GETPOSITION 0x138
#define WM_VFN_SETMATRIX   0x170
#define WM_VFN_SETPOSITION 0x178

/* ------------------------------------------------------ streaming focus */
/* g_FocusEntityMgr 0x14AB56F20 — M-002 (H layout) */
typedef struct wmFocusEntityMgr {
    uint32_t mode;        /* +0x00 | 0x144F8C620 | H  0=default player ped, 1=entity, 2=explicit pos */
    uint32_t entityHandle;/* +0x04 | 0x14275FF10 | H  idx:17|type:5|gen:10 (F-013) */
    uint8_t  _pad08[8];
    wm_vec4  position;    /* +0x10 (0x14AB56F30) | 0x14275FF60 | H  world floats, mode 2 */
    wm_vec4  velocity;    /* +0x20 (0x14AB56F40) | 0x14275FF60 | H */
} wmFocusEntityMgr;
/* Default focus ped handle: dword 0x14691D518 (ped pool 0x14ABB6918) | M local player */

/* ------------------------------------------------------------- blips */
/* Blip source (M-004). Polymorphic; vtable slots used by the blip system. */
#define WM_BLIPSRC_VFN_DTOR        0x20  /* (this, bFree)                         H */
#define WM_BLIPSRC_VFN_GETPOSITION 0x28  /* bool (this, wm_vec4 *out)             H */
#define WM_BLIPSRC_VFN_GETENTITY   0xB8  /* entity* (this) or 0                   M */
#define WM_BLIPSRC_VFN_ATTACH      0xD8  /* (this, blip*)                          M */
#define WM_VT_BLIPSRC_COORD  0x1466E0090ULL /* coordinate source          H */
#define WM_VT_BLIPSRC_OBJREF 0x146624F30ULL /* object-reference source    M */

typedef struct wmBlipCoordSource {       /* 32 bytes (vfn +0x18 returns 32) */
    void    *vtable;      /* +0x00 | 0x1466E0090 | H */
    int16_t  headingDeg;  /* +0x08 | 0x140B25D50 | H  360 = no heading */
    uint8_t  _pad0A[6];
    wm_vec4  position;    /* +0x10 | 0x140427C50 | H  world floats */
} wmBlipCoordSource;

/* fwuiBlip, 336 bytes, pool g_fwuiBlipPool 0x147BC6828 (hash 0xB6C60388) — M-003/M-005 */
typedef struct wmFwuiBlip {
    uint8_t   _pad00[0x40];
    uint32_t  styleCap;       /* +0x040 | 0x142A56E30 | H */
    uint32_t  styleCount;     /* +0x044 | 0x142A56E30 | H */
    uint32_t *styleStack;     /* +0x048 | 0x142A56E30 | H  u32 style hashes */
    void     *self;           /* +0x050 | 0x142A584E0 | H  = this */
    uint8_t   _pad58[0x88 - 0x58];
    uint32_t  baseStyle;      /* +0x088 | 0x142A584E0 | H */
    float     nanInit[4];     /* +0x08C | 0x142A584E0 | L  NaN-initialised */
    uint8_t   _pad9C[0xB0 - 0x9C];
    void     *source;         /* +0x0B0 | 0x14134FA30 | H  blip source object */
    uint8_t   _padB8[0x10C - 0xB8];
    float     displayRange;   /* +0x10C | 0x140C1BEF0 | M  max over style components */
    uint8_t   _pad110[0x11B - 0x110];
    uint8_t   priority;       /* +0x11B | 0x142A56F50 | M */
    uint8_t   _pad11C[0x140 - 0x11C];
    uint32_t  id;             /* +0x140 | 0x142A58430 | H  (poolIndex<<8)|gen7 */
    uint32_t  poolIndex;      /* +0x144 | 0x142A58430 | H */
    uint8_t   _pad148[2];
    uint8_t   pendingDelete;  /* +0x14A | 0x1401F1400 | H  skip blip if nonzero */
    uint8_t   styleReady;     /* +0x14B | 0x142A57580 | M  1 => style applied directly */
    uint8_t   _pad14C[4];
} wmFwuiBlip;

/* Style table g_BlipStyleTable 0x14999AA00 (count u16 at 0x14999AA08), sorted by hash — M-005 */
typedef struct wmBlipStyleRec {          /* 40 bytes */
    uint32_t hash;            /* +0x00 | 0x1413CAC80 | H */
    uint32_t _pad04;
    uint32_t parentStyle;     /* +0x08 | 0x1413CAB70 | M */
    uint32_t group;           /* +0x0C | 0x142A56E30 | M  same group replaces */
    void   **components;      /* +0x10 | 0x1413CAB70 | M */
    uint32_t _pad18;
    uint32_t componentCount;  /* +0x1C | 0x1413CAB70 | M */
    uint8_t  _pad20[8];
} wmBlipStyleRec;

/* CBlipComponent, shared comp 17, 144 bytes, pool g_BlipComponentPool 0x1499AAE70 — M-007 */
typedef struct wmBlipComponent {
    uint64_t  field00;        /* +0x00 | unknown (off_146561360 is the manager's vtable, not this) */
    uintptr_t ownerTagged;    /* +0x08 | 0x140C1CAA0 | H  entity* | tag (low 4 bits) */
    uint8_t   _pad10[8];
    uint8_t   lock[0x20];     /* +0x18 | 0x140C37410 | M */
    void    **buckets;        /* +0x38 | 0x140C37410 | H  chained map, next at node+0xE0 */
    uint32_t  bucketCount;    /* +0x40 | 0x140C37410 | H */
    uint8_t   _pad44[0x85 - 0x44];
    uint8_t   dirty;          /* +0x85 | 0x140C1CAA0 | M */
    uint8_t   _pad86[0x90 - 0x86];
} wmBlipComponent;

/* ------------------------------------------------------------ waypoint */
/* g_WaypointMgr 0x1474FC268 (= uiRoot+565168). Record i at +8+48*i; record 0 = map waypoint — M-006 */
typedef struct wmRouteSlot {             /* 48 bytes */
    wmFwuiBlip *blip;         /* +0x00 | 0x1422E0350 | H */
    uint32_t    entityHandle; /* +0x08 | 0x1422E0350 | H  0x1FFFF = none */
    float       x, y;         /* +0x0C | 0x1422E0350 | H  world floats */
    uint32_t    targetExtra;  /* +0x14 | 0x1422E0350 | M */
    uint32_t    field18;      /* +0x18 | 0x1422ADAF0 | L  0 when set, 3 when cleared */
    uint16_t    field1C;      /* +0x1C | 0x1422E0350 | L */
    uint8_t     _pad1E[2];
    uint32_t    state;        /* +0x20 | 0x1422E0350 | M  2 = set */
    uint8_t     hasEntity;    /* +0x24 | 0x1422E0350 | H */
    uint8_t     flag25;       /* +0x25 | 0x1422E0350 | L */
    uint8_t     pendingSet;   /* +0x26 | 0x140D8A770 | M  counted as "set" */
    uint8_t     _pad27;
    uint32_t    field28;      /* +0x28 | 0x1422E0350 | L */
    uint8_t     _pad2C[4];
} wmRouteSlot;
typedef struct wmWaypointMgr {
    uint8_t     _pad00[8];
    wmRouteSlot slots[3];     /* +0x08 | 0x1422ADAF0 | M count; slot 2 special-cased */
} wmWaypointMgr;

/* ------------------------------------------------------- 3D markers */
/* g_GameplayMarkerMgr 0x149AA53B0 (72 B), marker pool g_GameplayMarkerPool 0x147C30A20
 * (hash 0x454320A6, 80 B elements) — M-008 */
typedef struct wmGameplayMarkerDesc {    /* vtable 0x1463541E0, ctor 0x142D13E40 */
    void    *vtable;          /* +0x00 | H */
    uint8_t  kind;            /* +0x08 | H  = 6 */
    uint8_t  _pad09[7];
    wm_vec4  position;        /* +0x10 | 0x142D13F00 | H  world floats */
    uint8_t  _pad20[0x10];
    uint32_t typeHash;        /* +0x30 | 0x142D13F00 | H  default 0x33402F32 */
    float    scale;           /* +0x34 | 0x142D13F00 | H */
    float    alpha;           /* +0x38 | 0x142955830 | M */
    uint8_t  _pad3C[4];
} wmGameplayMarkerDesc;

typedef struct wmMarkerElement {         /* 112 bytes, three per content object */
    wm_vec4  position;        /* +0x00 | 0x142D13F00 | H */
    uint8_t  _pad10[0x20];
    wm_vec4  scale;           /* +0x30 | 0x142D13F00 | H  desc.scale * {0.472,1.286,2.0} */
    uint8_t  _pad40[0x10];
    uint32_t technique;       /* +0x50 | 0x142D13F00 | M  0xEC0349DD */
    uint32_t colourHandle;    /* +0x54 | 0x142D13F00 | M */
    uint8_t  _pad58[0x18];
} wmMarkerElement;

typedef struct wmGameplayMarkerContent { /* 352 bytes, vtable 0x146354200 */
    void           *vtable;   /* +0x00 | H */
    uint32_t        typeHash; /* +0x08 | H */
    float           alpha;    /* +0x0C | M */
    wmMarkerElement elem[3];  /* +0x10 | H */
} wmGameplayMarkerContent;

/* ------------------------------------------------------- function map */
/* Blips (M-003..M-007) */
#define WM_FN_fwuiBlipMgr_Get            0x140C1A840ULL /* () -> g_fwuiBlipMgr (0x14999ABD0) */
#define WM_FN_fwuiBlipMgr_CreateBlip     0x140C1C150ULL /* (mgr, styleHash, &src) -> blip* */
#define WM_FN_fwuiBlipMgr_RemoveBlip     0x1401F1400ULL /* (mgr, blip) */
#define WM_FN_fwuiBlipMgr_GetBlipById    0x140C1A850ULL /* (mgr, id) -> blip* */
#define WM_FN_fwuiBlip_PushStyle         0x142A56E30ULL /* (blip, hash, styleRec) */
#define WM_FN_BlipStyleTable_Find        0x1413CAC80ULL /* (table, count, hash) -> rec+8 */
#define WM_FN_BlipComponent_GetBlip      0x140C83120ULL /* (comp) -> blip* */
/* Waypoint (M-006) */
#define WM_FN_Waypoint_Set               0x1422E06E0ULL /* (mgr, &xy(double), z, opts) */
#define WM_FN_Waypoint_Clear             0x1422ADAA0ULL /* (mgr, reason) */
#define WM_FN_Waypoint_IsSet             0x140D8A770ULL /* (mgr) -> bool */
#define WM_FN_Waypoint_GetBlip           0x1422E0310ULL /* (mgr) -> blip* */
/* Focus / teleport (M-002) */
#define WM_FN_FocusEntityMgr_SetEntity   0x14275FF10ULL
#define WM_FN_FocusEntityMgr_SetPosAndVel 0x14275FF60ULL
#define WM_FN_FocusEntityMgr_Clear       0x145885500ULL
#define WM_FN_FocusEntityMgr_GetPosition 0x144F8C5C0ULL
/* 3D markers (M-008) */
#define WM_FN_GameplayMarkerDesc_ctor    0x142D13E40ULL
#define WM_FN_GameplayMarkerMgr_Create   0x142D0E880ULL /* (mgr, desc) -> u32 id */
#define WM_FN_GameplayMarkerMgr_Update   0x142D0F010ULL /* (mgr, id, desc) */
#define WM_FN_GameplayMarkerMgr_Remove   0x142D0EBB0ULL /* (mgr, id) */

/* Layout checks (sizes asserted where the binary fixes them). */
_Static_assert(sizeof(wmBlipCoordSource) == 32, "coord source 32 B");
_Static_assert(offsetof(wmFwuiBlip, source) == 0xB0, "blip source");
_Static_assert(offsetof(wmFwuiBlip, id) == 0x140, "blip id");
_Static_assert(offsetof(wmFwuiBlip, pendingDelete) == 0x14A, "blip delete flag");
_Static_assert(sizeof(wmFwuiBlip) == 336, "fwuiBlip 336 B");
_Static_assert(sizeof(wmBlipStyleRec) == 40, "style rec 40 B");
_Static_assert(offsetof(wmBlipComponent, buckets) == 0x38, "blip comp map");
_Static_assert(sizeof(wmBlipComponent) == 144, "CBlipComponent 144 B");
_Static_assert(sizeof(wmRouteSlot) == 48, "route slot 48 B");
_Static_assert(offsetof(wmWaypointMgr, slots[0].x) == 20, "waypoint x at mgr+20");
_Static_assert(offsetof(wmWaypointMgr, slots[0].state) == 40, "state at mgr+40");
_Static_assert(offsetof(wmWaypointMgr, slots[0].pendingSet) == 46, "mgr+46");
_Static_assert(offsetof(wmGameplayMarkerDesc, typeHash) == 0x30, "desc type");
_Static_assert(sizeof(wmMarkerElement) == 112, "marker element 112 B");
_Static_assert(sizeof(wmGameplayMarkerContent) == 352, "marker content 352 B");
_Static_assert(offsetof(wmFocusEntityMgr, position) == 0x10, "focus pos");
