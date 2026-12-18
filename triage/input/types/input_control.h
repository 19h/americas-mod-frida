/*
 * input_control.h - control/action mapping layer of game_scarlett_master.exe
 * (image base 0x140000000, IDB db5572009a4f). Agent I-mapping, 2026-12-09.
 *
 * Every offset is from a decompiled read/write; ledger tags in brackets
 * (findings.md I-100..I-107, I-200..I-209). Fields named unkNN are unknown.
 * Names ending in _maybe are by GTA V/RAGE analogy only (F-042).
 *
 * Mod use (I-106): after Mapper_UpdateFrame (0x1441CB8E0) returns, resolve
 * g_Control.handles[action] -> ActionRecord, roll its value set if stale
 * (ActionValueSet_Roll 0x140A04C00), then ActionValue_Set (0x1443A25F0).
 */
#ifndef SCARLETT_INPUT_CONTROL_H
#define SCARLETT_INPUT_CONTROL_H

#include <stddef.h>
#include <stdint.h>

/* ---- absolute addresses (VA, image base 0x140000000) ------------------- */
#define SC_G_CONTROL              0x14AB778D0ull /* g_Control_maybe, live instance [I-200] */
#define SC_G_CONTROL_INERT        0x14AB7B190ull /* inert twin = g_Control + 0x38C0 [I-200] */
#define SC_ACTION_HASH_TABLE      0x146191240ull /* u32[858] lower-case joaat names [I-101] */
#define SC_SOURCE_CATALOG         0x1465EFE60ull /* SourceCatalogEntry[204] [I-102] */
#define SC_FN_MAPPER_UPDATEFRAME  0x1441CB8E0ull /* void(void) [I-100] */
#define SC_FN_ACTIONSET_ROLL      0x140A04C00ull /* void(ActionValueSet*, u8 frame) [I-105] */
#define SC_FN_ACTIONVALUE_SET     0x1443A25F0ull /* void(ActionValueSet*, u32 comp, float v (xmm2), u32 src) [I-104] */
#define SC_FN_MARK_TOUCHED        0x145091E40ull /* char(void *g_Control_plus_0x2C0, const ActionHandle*) [I-105] */
#define SC_FN_GATED_READ          0x144DB86A0ull /* float(ActionValueSet*, float raw, u32 flags) [I-202] */
#define SC_FN_GET_VALUE_OBJ       0x14501BC50ull /* ActionValueSet*(ActionRecord*) [I-200] */

#define SC_ACTION_COUNT           857u           /* index 857 = INPUT_COUNT sentinel [I-101] */
#define SC_SOURCE_NONE            0xF000u        /* "no source" in prompt lookup [I-102] */

/* ---- source ids (catalogue enum 0x5705A365) [I-102], [I-006] ------------ */
enum ScSourceId {
    SC_SRC_KEY_FIRST          = 0x0008, /* KEY_* = Win32 VK code, 0x08..0xFE */
    SC_SRC_MOUSE_LEFT         = 0x1000,
    SC_SRC_MOUSE_RIGHT        = 0x1001,
    SC_SRC_MOUSE_MIDDLE       = 0x1002,
    SC_SRC_MOUSE_EXTRABTN1    = 0x1003, /* ..EXTRABTN5 = 0x1007 */
    SC_SRC_MOUSE_WHEEL_UP     = 0x1008,
    SC_SRC_MOUSE_WHEEL_DOWN   = 0x1009,
    SC_SRC_MOUSE_X            = 0x100A,
    SC_SRC_MOUSE_Y            = 0x100B,
    SC_SRC_MOUSE_AXIS_CLASS   = 0x2000, /* 0x2000..0x2003, names unknown */
    SC_SRC_PAD_LUP            = 0x3000,
    SC_SRC_PAD_LRIGHT         = 0x3001,
    SC_SRC_PAD_LDOWN          = 0x3002,
    SC_SRC_PAD_LLEFT          = 0x3003,
    SC_SRC_PAD_RUP            = 0x3004,
    SC_SRC_PAD_RRIGHT         = 0x3005,
    SC_SRC_PAD_RDOWN          = 0x3006,
    SC_SRC_PAD_RLEFT          = 0x3007,
    SC_SRC_PAD_L1             = 0x3008,
    SC_SRC_PAD_L2             = 0x3009,
    SC_SRC_PAD_L3             = 0x300A,
    SC_SRC_PAD_R1             = 0x300B,
    SC_SRC_PAD_R2             = 0x300C,
    SC_SRC_PAD_R3             = 0x300D,
    SC_SRC_PAD_SELECT         = 0x300E,
    SC_SRC_PAD_START          = 0x300F,
    SC_SRC_PAD_LX             = 0x3010,
    SC_SRC_PAD_LY             = 0x3011,
    SC_SRC_PAD_RX             = 0x3012,
    SC_SRC_PAD_RY             = 0x3013
};

/* Event / source code = deviceSlot (0..31) | sourceId << 8 [I-006], [I-103] */
#define SC_SOURCE_CODE(slot, src) ((uint32_t)(slot) | ((uint32_t)(src) << 8))

/* ---- selected action indices (verified names, [I-101]) ------------------- */
enum ScAction {
    SC_INPUT_UNDEFINED        = 0,
    SC_INPUT_NEXT_CAMERA      = 1,
    SC_INPUT_LOOK_LR          = 6,
    SC_INPUT_LOOK_UD          = 7,
    SC_INPUT_SPRINT           = 48,
    SC_INPUT_JUMP             = 49,
    SC_INPUT_ENTER            = 50,
    SC_INPUT_ATTACK           = 51,
    SC_INPUT_AIM              = 52,
    SC_INPUT_MOVE_LR          = 65,
    SC_INPUT_MOVE_UD          = 66,
    SC_INPUT_DUCK             = 71,
    SC_INPUT_RELOAD           = 89,
    SC_INPUT_VEH_MOVE_LR      = 154,
    SC_INPUT_VEH_MOVE_UD      = 155,
    SC_INPUT_VEH_ACCELERATE   = 165,
    SC_INPUT_VEH_BRAKE        = 166,
    SC_INPUT_VEH_HANDBRAKE    = 170,
    SC_INPUT_FRONTEND_ACCEPT  = 396,
    SC_INPUT_FRONTEND_CANCEL  = 397,
    SC_INPUT_COUNT            = 857
};

#pragma pack(push, 1)

/* Catalogue entry: 12 bytes [I-102] */
typedef struct SourceCatalogEntry {
    uint32_t nameHash;   /* +0x0 case-sensitive joaat, e.g. "KEY_A" */
    uint32_t sourceId;   /* +0x4 ScSourceId */
    uint32_t zero;       /* +0x8 */
} SourceCatalogEntry;

/* Raw mapper event: 16 bytes in g_Control+0x2970 [I-103] */
typedef struct MapperEvent {
    uint32_t code;       /* +0x0 SC_SOURCE_CODE(slot, src) */
    uint32_t flags;      /* +0x4 kind (7 press, 11 release, 17/49 seed); bit 0x20 = list-only */
    float    x;          /* +0x8 */
    float    y;          /* +0xC value */
} MapperEvent;

/* Handle cached at g_Control+0x2A50+4*index [I-200], [I-201] */
typedef struct ActionHandle {
    uint16_t id;         /* +0x0 index into records (0 = none) */
    uint8_t  gen;        /* +0x2 must equal g_Control.curGen (+0x2A45) */
    uint8_t  pad;        /* +0x3 */
} ActionHandle;

/* 12-byte history sample, ring of 64 per record [I-104] */
typedef struct ActionHistorySample {
    uint32_t source;     /* +0x0 */
    float    value;      /* +0x4 */
    uint32_t timeMs;     /* +0x8 */
} ActionHistorySample;

/* 48-byte value record [I-105] */
typedef struct ActionValueRecord {
    uint32_t source;         /* +0x00 current source id/code (0xF000FF = none) */
    float    value;          /* +0x04 current value */
    uint32_t prevSource;     /* +0x08 */
    float    prevValue;      /* +0x0C */
    uint32_t pendingSource;  /* +0x10 becomes cur at next roll, reset to dword_149AB14C0 */
    float    pendingValue;   /* +0x14 reset to 0 */
    uint32_t unk18;          /* +0x18 */
    uint32_t historyCap;     /* +0x1C 64 */
    ActionHistorySample *history; /* +0x20 */
    int32_t  historyHead;    /* +0x28 atomic */
    uint32_t unk2C;          /* +0x2C */
} ActionValueRecord;

/* Value set at ActionRecord+0xD0; accessors take this pointer [I-105], [I-200] */
typedef struct ActionValueSet {
    uint32_t cap;            /* +0x00 */
    uint32_t count;          /* +0x04 normally 1 */
    ActionValueRecord *recs; /* +0x08 */
    ActionValueRecord inlineRec; /* +0x10 */
    float    scale;          /* +0x40 read multiplier, 1.0 */
    uint8_t  frameStamp;     /* +0x44 frame byte of last roll */
    uint8_t  enabled;        /* +0x45 */
    uint8_t  disableRequest; /* +0x46 one-frame disable (medium) */
    uint8_t  prevEnabled;    /* +0x47 */
    uint32_t mask;           /* +0x48 read/write mask, 1 */
    uint32_t prevMask;       /* +0x4C */
    uint32_t pendingMask;    /* +0x50 */
} ActionValueSet;

/* 352-byte action record, g_Control.records[id] [I-200], [I-104] */
typedef struct ActionRecord {
    uint8_t  unk00[0x08];
    uint32_t bindingsCap;    /* +0x08 small vector of binding pointers (medium) */
    uint32_t bindingsCount;  /* +0x0C */
    uint8_t  unk10[0x24];
    uint32_t listenerCount;  /* +0x34 32-byte listeners, vfn +0x18 */
    void    *listeners;      /* +0x38 */
    uint8_t  unk40[0x90];
    ActionValueSet values;   /* +0xD0 */
    uint8_t  unk124[0x04];
    uint32_t nameHash;       /* +0x128 lower-case joaat */
    uint16_t index;          /* +0x12C */
    uint8_t  gen;            /* +0x12E */
    uint8_t  unk12F[0x29];
    uint8_t  flags;          /* +0x158 bit0 written this frame, bit1 active, bit3 in context */
    uint8_t  unk159[0x07];
} ActionRecord;

/* Partial g_Control layout (mapping-layer fields) [I-100], [I-200] */
typedef struct ControlMgr {
    uint8_t  unk000[0x2C0];
    uint8_t  actionMap[0x08];       /* +0x2C0 hash->handle map / touched-set owner */
    uint8_t  lock[0x28];            /* +0x2C8 */
    uint8_t  unk2F0[0x18];
    ActionRecord *records;          /* +0x308 */
    uint8_t  unk310[0x2660];
    MapperEvent *eventQueue;        /* +0x2970 */
    uint16_t eventCount;            /* +0x2978 */
    uint16_t eventCap;              /* +0x297A */
    uint8_t  unk297C[0xC8];
    uint8_t  frame;                 /* +0x2A44 */
    uint8_t  curGen;                /* +0x2A45 */
    uint8_t  rebuild;               /* +0x2A46 */
    uint8_t  unk2A47[0x09];
    ActionHandle handles[SC_ACTION_COUNT]; /* +0x2A50 */
} ControlMgr;

#pragma pack(pop)

_Static_assert(sizeof(SourceCatalogEntry) == 12, "catalogue entry");
_Static_assert(sizeof(MapperEvent) == 16, "event");
_Static_assert(sizeof(ActionHistorySample) == 12, "history sample");
_Static_assert(sizeof(ActionValueRecord) == 48, "value record");
_Static_assert(offsetof(ActionValueSet, scale) == 0x40, "scale");
_Static_assert(offsetof(ActionValueSet, mask) == 0x48, "mask");
_Static_assert(sizeof(ActionValueSet) == 0x54, "value set");
_Static_assert(offsetof(ActionRecord, values) == 0xD0, "values");
_Static_assert(offsetof(ActionRecord, nameHash) == 0x128, "hash");
_Static_assert(offsetof(ActionRecord, flags) == 0x158, "flags");
_Static_assert(sizeof(ActionRecord) == 352, "record");
_Static_assert(offsetof(ControlMgr, records) == 0x308, "records");
_Static_assert(offsetof(ControlMgr, eventQueue) == 0x2970, "queue");
_Static_assert(offsetof(ControlMgr, frame) == 0x2A44, "frame");
_Static_assert(offsetof(ControlMgr, handles) == 0x2A50, "handles");

#endif /* SCARLETT_INPUT_CONTROL_H */
