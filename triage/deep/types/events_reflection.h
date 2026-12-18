/*
 * events_reflection.h — recovered layouts for the reflection/parser registry,
 * the script class/native binding tables and the event system.
 *
 * Source: game_scarlett_master.exe (sha256 e95020b2…8993), IDB db5572009a4f.
 * Every field carries: offset, evidence address, confidence (H/M/L).
 * Ledger references: V-001..V-008 in /media/null/ares/gta6/mod/findings.md.
 * Names are ours (RAGE-style), not recovered symbols.
 */
#include <stdint.h>
#pragma pack(push, 1)

/* ---------------------------------------------------------------------------
 * 1. Reflection / parser metadata (parStructure / parMember analogue)
 * ------------------------------------------------------------------------- */

/* Static stub in .data; passed as rcx to parTypeRegistry_CreateDescriptor (0x140C884B0).
 * Followed by u32 memberOffset[n] at +26 (unaligned). V-002. */
typedef struct parTypeStub {
    struct parTypeDescriptor *cached; /* +0x00 runtime desc, 0 in file; set at 0x140C884B0      (H) */
    const uint8_t *sig;               /* +0x08 -> parSigBlob                                       (H) */
    uint32_t nameHash;                /* +0x10 joaat(case-preserved type name), "::" -> "__"      (H) V-002 */
    uint32_t size;                    /* +0x14 sizeof(type); copied to desc+0x70                   (H) */
    uint16_t flags;                   /* +0x18 bits 7..9 = log2(align); &0x7F -> desc+0x74;
                                                bits 10,11,14,15 -> desc+0x78 flag word (0x140C88700) (H/M) */
    /* uint32_t memberOffset[n];         +0x1A one per member, patched into record+0x10 at init (H) */
} parTypeStub;

/* Packed byte blob (unaligned). Decoders 0x14405D400/D420/D450. V-002/V-004. */
typedef struct parSigBlob {
    uint8_t  flags;      /* +0 bit1: vtable ptr present; bit2: dependent-type list present      (H/M) */
    uint16_t nMembers;   /* +1                                                                    (H) */
    /* uint16_t recOff[nMembers];      +3, offsets of parMemberRecord relative to blob start   (H) */
    /* if (flags & 2) void *vtable;    at +3+2n; -> desc+0x10                                     (M-H) */
    /* if (flags & 4) void *baseStub; void *memberTypeStub[n];  -> sub_141A40F30 each          (M) */
} parSigBlob;

/* Member record. Common part = 0x28 bytes, then a type-specific tail. V-002. */
typedef struct parMemberRecord {
    uint8_t  runtime[16];  /* +0x00 zero in file                                                 (M) */
    uint64_t offset;       /* +0x10 field offset in owner (runtime-patched from stub)           (H) 0x140C88700 */
    uint32_t nameHash;     /* +0x18 joaat(case-preserved member name), e.g. 0x46D34109 "PoolName" (H) */
    uint8_t  type;         /* +0x1C parMemberType, GTA V numbering (0 bool,5 int,6 uint,7 float,
                                     11 string,12 struct,13 array,14 enum,15 bitset,16 map ...)   (H for listed) */
    uint8_t  subType;      /* +0x1D e.g. string 7 = atHashString, enum 1, array 0 = atArray      (M) */
    uint16_t flags1;       /* +0x1E 1 for scalars, 9 for array/map/struct                         (L) */
    uint16_t flags2;       /* +0x20 0xFFFF observed everywhere                                    (L) */
    uint16_t pad22;        /* +0x22                                                               (L) */
    uint32_t extra24;      /* +0x24 array: packed elem count/size (e.g. 0x0C08, 0x10); map: lo ptr (L) */
    /* tail: array +0x30 -> element prototype record, +0x38 -> 0x147127600-style helper (M)
             enum  +0x2C -> enum value table ptr (.data)                                     (M)
             map   +0x24.. -> key/value prototype record ptrs                                 (M)
       observed record sizes: scalar 0x2C, string 0x28, enum/bitset 0x37, struct 0x5C,
       array 0x40, map 0xC8, Vec*V 0x34 (+ optional attribute blocks)                       (H, measured) */
} parMemberRecord;

/* Runtime descriptor (128 bytes), created by 0x140C884B0. V-001. */
typedef struct parTypeDescriptor {
    void    *vtbl;          /* +0x00 = 0x14659E650                                       (H) 0x140C88520 */
    uint64_t _08;           /* +0x08                                                     */
    void    *classVtable;   /* +0x10 C++ vtable of reflected class (sig flag bit1), else 0 (M-H) V-004 */
    uint8_t  _18[8];
    void   **members;       /* +0x20 accessor objects {vtbl, parMemberRecord*}            (H) 0x14405D470 */
    uint16_t nMembers;      /* +0x28                                                     (H) */
    uint16_t capMembers;    /* +0x2A                                                     (H) 0x1420AC0B0 */
    uint8_t  _2C[4];
    void    *cbCreate;      /* +0x30 default 0x140004810; set by 0x1403AA8F0             (M) */
    void    *cbB;           /* +0x38 set by 0x1403AA8F0                                  (M) */
    void    *cbGetType;     /* +0x40 2nd arg of CreateDescriptor (e.g. obj->vtbl[2](obj)) (M) */
    void    *cbC;           /* +0x48 set by 0x1403AA8F0                                  (M) */
    uint8_t  _50;           /* +0x50 = 1                                                 */
    uint8_t  _51[7];
    uint64_t _58;
    uint32_t _60;
    uint32_t _64;
    uint32_t nameHash;      /* +0x68 key in registry                                      (H) */
    uint32_t _6C;           /* +0x6C zeroed by 0x140428500-style init?                    (L) */
    uint32_t size;          /* +0x70                                                     (H) */
    uint32_t kindBits;      /* +0x74 stub.flags & 0x7F                                    (H) */
    uint16_t flagWord;      /* +0x78 |0x10 when callbacks set                             (H) */
    uint16_t _7A;           /* +0x7A (~flags>>11)|0xFFFD                                  (M) */
    uint8_t  align;         /* +0x7C 1<<((stub.flags>>7)&7)                               (H) */
    uint8_t  _7D;
    uint8_t  refCount;      /* +0x7E ++ on registry insert                                (H) */
    uint8_t  _7F;
} parTypeDescriptor;

/* g_parTypeRegistry (0x14ABCD240) -> object with an open-addressing map at +0x48. V-001. */
typedef struct parRegistryBucket { uint32_t key; uint32_t pad; parTypeDescriptor *desc; } parRegistryBucket;
typedef struct parTypeRegistry {
    uint8_t  _00[0x48];
    uint32_t capacity;          /* +0x48 power of two                                     (H) 0x140C885D0 */
    uint32_t count;             /* +0x4C grows x2 at 75%                                   (H) */
    parRegistryBucket *buckets; /* +0x50 hash = murmur3 fmix32(key), linear probe          (H) */
} parTypeRegistry;

/* ---------------------------------------------------------------------------
 * 2. Script class / native binding (V-005)
 * ------------------------------------------------------------------------- */
typedef struct scrMethodEntry {      /* 32 bytes, scrMethodEntry_Init 0x14129D500 */
    uint32_t nameHash;   /* +0x00 joaat(case-preserved method name)                (H) */
    uint32_t aux0;       /* +0x04                                                  (L) */
    uint64_t sigId;      /* +0x08 signature/type-list id (625, 48, 49 observed)    (M) */
    uint16_t flags;      /* +0x10 |0x408; lookup requires (flags&0x410)==0x410      (H) */
    uint16_t slot;       /* +0x12 dispatch slot, 0xFFFF until bound                 (H) */
    uint8_t  a6, a5;     /* +0x14,+0x15                                            (L) */
    uint8_t  _16[2];
    uint32_t a4;         /* +0x18 passed on to RegisterThunk as e[6]               (M) */
    uint32_t aux1;       /* +0x1C                                                  (L) */
} scrMethodEntry;

typedef struct scrClass {            /* returned by scrThread_FindClassByHash64 0x141C03370 */
    uint8_t  _00[0x28];
    scrMethodEntry *methods; /* +0x28                                              (H) 0x1412879E0 */
    uint32_t nMethods;       /* +0x30                                              (H) */
} scrClass;

typedef struct scrNativeRecord {     /* 48 bytes, in xmmword_1498C4840 vector */
    scrMethodEntry entry;    /* +0x00                                              (H) 0x14165D4B0 */
    void    *nativeFn;       /* +0x20 C++ implementation                            (H) */
    uint32_t handle;         /* +0x28 index | 0xC0000000                            (H) */
} scrNativeRecord;
/* xmmword_1498C4840 = { u32 cap; u32 count; scrNativeRecord **items; }            (H)
 * qword_1474F8708   = u64 dispatch[]; dispatch[classBase+slot] = handle|0xFF00080000 (H) 0x1418344A0
 * scrThread+0x248 u32 classMapCap, +0x250 buckets {u64 key64; scrClass *cls}, +0x270 program (H) */

/* ---------------------------------------------------------------------------
 * 3. Events (V-006, V-007)
 * ------------------------------------------------------------------------- */
typedef struct CEvent {
    void   **vtbl;       /* +0x00 slots: 0 dtor(del), 1 Clone, 2 IsSame(other), 3 GetPriority,
                                 7 GetScriptData(out,size) (+0x38), 8 CanEvict (+0x40),
                                 9 RemovesSameType (+0x48), 10/11 replace predicates (+0x50/+0x58) (M-H) */
    uint8_t  _08[8];
    uint32_t typeHash;   /* +0x10 joaat(lower("EVENT_..."))  e.g. 0xE1BAF876 EVENT_NETWORK_SCRIPT_EVENT (H) */
    float    _14[2];     /* +0x14 initialised to a -0.0078125 double bit pattern in 0x1422080D0     (L) */
    uint8_t  flags1C;    /* +0x1C low 5 bits cleared on ctor                                         (L) */
    uint8_t  _1D[3];
    uint8_t  flags20;    /* +0x20 bit1: not evictable; bit3: skip duplicate scan                     (M) */
    /* CEventNetworkScriptEvent: +0x28 payload[0x1B0]; +0x1D8 u32 sender/size                (M) 0x141436A20 */
} CEvent;

typedef struct CEventGroupSlot { uint64_t _0; CEvent *ev; } CEventGroupSlot;

typedef struct CEventGroup32 {       /* ctor 0x145BD95A0 (group type 6 instance), add 0x1426AB300 */
    void   **vtbl;                   /* +0x000 0x1462B0540 / inner 0x1462B0590                     (H) */
    CEventGroupSlot slots[32];       /* +0x008                                                      (H) */
    uint16_t freeHead;               /* +0x208                                                      (H) */
    uint16_t freeNext[32];           /* +0x20A ; +0x248 = 32 sentinel                               (H) */
    uint16_t _24A;
    uint16_t activeIdx[32];          /* +0x24C                                                      (H) */
    int32_t  activeCount;            /* +0x28C                                                      (H) */
    void   **listenerBuckets;        /* +0x290 node {u32 type; void **listeners; u16 n; node *next}  (H) 0x1426AB1F0 */
    uint32_t listenerBucketCount;    /* +0x298                                                      (H) */
    /* +0x2A8: embedded deferred group (same layout up to +0x290), vtbl 0x1462B0610               (H)
       +0x538: spin lock (0xFFFFFFFF00000000, spin 127 at +0x540); +0x554 = 1000                  (M) */
} CEventGroup32;

/* Global groups (GetEventAtIndex 0x1429CE0D0 groupType -> global, activeIdx offset):
 *  0 qword_14AB7F658 (+2316)  1 qword_149DF7870 (+16212)  2 qword_149DF7878 (+2316)
 *  3 qword_149DF7880 (+84)    4 qword_149DF7890 (+1164)   5 qword_149DF7898 (+2316)
 *  6 qword_149DF78A0 (+588)   7 qword_149DF7888 (+84)     8 qword_14AB6C898 (+84)
 *  extra: qword_14A951458 (0x36D0, vtbl 0x1462095A0) created by the same CEventGroups_CreateAll. (H)
 * Pools: g_CEventPool 0x14AB5D008 (elem 0x1F0), g_CEventNetworkPool 0x14856E300 (0x1E0 x 900),
 *        CEventEngine pool owner qword_1477B1688 (0x30 x 32).                                       (H)
 * Locks/flags: g_EventGroupLock 0x14AB7F9A0, g_bEventGroupDeferAdds 0x14AB7F998.                    (H) */

#pragma pack(pop)
