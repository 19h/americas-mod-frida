/*
 * actor_stats.h -- ped health / stamina / attribute-pool layouts for
 * game_scarlett_master.exe (image base 0x140000000, IDB db5572009a4f).
 *
 * Ledger references: A-001..A-004 (agent A), D-004/D-005/D-007/D-008,
 * F-022. Offsets are statically derived; field names marked "guess" are
 * interpretations, not recovered symbols. Unknown bytes are padded.
 *
 * Check: gcc -fsyntax-only -std=c11 actor_stats.h
 */
#ifndef ACTOR_STATS_H
#define ACTOR_STATS_H

#include <stddef.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Attribute pool segment (68 bytes). Every value is stored as an      */
/* obfuscated (lo, key) dword pair; see attr_seg_decode_* below (A-001)*/
/* ------------------------------------------------------------------ */
typedef struct AttrSegment {
    int32_t  key;          /* +0x00 segment id; tier via table 0x14929BB68 (A-001) */
    uint32_t cur_lo;       /* +0x04 A: current amount, encoded        */
    uint32_t cur_key;      /* +0x08                                   */
    uint32_t base_lo;      /* +0x0C B: base max, encoded              */
    uint32_t base_key;     /* +0x10                                   */
    uint32_t cap_lo;       /* +0x14 C: cap, encoded                   */
    uint32_t cap_key;      /* +0x18                                   */
    uint32_t mult_lo;      /* +0x1C D: max multiplier (max = D*B)     */
    uint32_t mult_key;     /* +0x20                                   */
    uint8_t  _unk24[0x10]; /* +0x24 not decoded yet                   */
    uint32_t weight_lo;    /* +0x34 W: HUD weight (sub_14038AA60)     */
    uint32_t weight_key;   /* +0x38                                   */
    uint8_t  _unk3C[2];    /* +0x3C                                   */
    uint8_t  flags_lo;     /* +0x3E F: encoded flags; 0x10 = uncapped */
    uint8_t  flags_key;    /* +0x3F                                   */
    uint8_t  _unk40[4];    /* +0x40                                   */
} AttrSegment;             /* sizeof == 0x44 (68)                     */

/* Callback types stored in the pool (A-002). Signatures partly guessed. */
typedef void (*AttrPoolCurChangedFn)(void *ctx, float delta, int one,
                                     int64_t arg, AttrSegment *active);
typedef void (*AttrPoolMaxChangedFn)(void);

/* ------------------------------------------------------------------ */
/* Attribute pool (health, stamina) -- A-002                           */
/* ------------------------------------------------------------------ */
typedef struct AttrPool {
    uint32_t             _unk00;      /* +0x00                         */
    uint32_t             seg_count;   /* +0x04                         */
    AttrSegment         *segs;        /* +0x08                         */
    void                *cb_ctx;      /* +0x10 passed to cb_cur        */
    AttrPoolCurChangedFn cb_cur;      /* +0x18 fired when +0x40 changes */
    uint8_t              _unk20[8];   /* +0x20                         */
    AttrPoolMaxChangedFn cb_max;      /* +0x28 fired when +0x38 changes */
    uint8_t              _unk30[4];   /* +0x30                         */
    float                base_max;    /* +0x34 sum B                   */
    float                max;         /* +0x38 effective max           */
    float                cap;         /* +0x3C sum cap                 */
    float                cur;         /* +0x40 current (cached sum A)  */
    uint8_t              top_seg;     /* +0x44 last segment with A > 0 */
} AttrPool;

/* ------------------------------------------------------------------ */
/* Ped health: CDamageComponent (shared id 21) -> X -> pool (A-001)    */
/* ------------------------------------------------------------------ */
/* X = *(damageComp + 0x20): ped health handler, 3,376 B, vtable
 * 0x1466E2430 (A-040); vehicles get a 32-B handler (vtable 0x146679E20)
 * with a different layout. Slot 20 = drain tick, slot 23 = regen tick. */
typedef struct HealthObject {
    void     *vtbl;                   /* +0x00                         */
    uint8_t   _unk08[0x68 - 0x08];
    AttrPool *pool;                   /* +0x68 health pool (A-001)     */
    uint8_t   _unk70[0x04];
    float     threshold74;            /* +0x74 compared with cur (A-040) */
    float     cap;                    /* +0x78 health cap (A-040)      */
    uint8_t   _unk7C[0x08];
    float     max_fraction;           /* +0x84 guess; used when >= 0   */
    uint8_t   _unk88[0x0C];
    float     dot_mult;               /* +0x94 damage-over-time mult   */
    uint8_t   _unk98[0x04];
    uint32_t  dot_time;               /* +0x9C timestamp               */
    uint8_t   _unkA0[0x08];
    int32_t   state;                  /* +0xA8 4 is treated as dead    */
    uint8_t   _unkAC[0x04];
    int32_t   tier_min;               /* +0xB0 default 0 (A-041)       */
    int32_t   tier_max;               /* +0xB4 default 6               */
} HealthObject;

/* Damage-type multiplier table: *(pedGameplayExt+272) + 228 + 12*type,
 * 19 types; |mult| < 1e-6 == proof against that type (A-045).        */
#define AS_DAMAGE_TYPE_COUNT        19
#define AS_DAMAGE_TABLE_OFF         228
#define AS_DAMAGE_TABLE_STRIDE      12
/* Damage component invulnerability byte (A-046): (dc[0x2B0] & 7) == 7 */
#define AS_DAMAGECOMP_INVULN_OFF    0x2B0

typedef struct CDamageComponentHead { /* partial                        */
    uint8_t       _unk00[0x20];
    HealthObject *health;             /* +0x20                         */
    uint8_t       _unk28[0x2B0 - 0x28];
    uint8_t       invuln_flags;       /* +0x2B0 bits0..2 = invincible (A-046) */
    uint8_t       _unk2B1[3];
    uint8_t       flags2B4;           /* +0x2B4 set by archetype init  */
    uint8_t       _unk2B5[0x2BE - 0x2B5];
    uint16_t      read_lock;          /* +0x2BE reader lock word       */
} CDamageComponentHead;

/* ------------------------------------------------------------------ */
/* CPedStaminaComponent (ped slot 68) -- A-003                         */
/* ------------------------------------------------------------------ */
typedef struct CPedStaminaComponent {
    void    *vtbl;                    /* +0x00                         */
    uint64_t owner;                   /* +0x08 CPed* | low 4 tag bits   */
    uint32_t block_flags0;            /* +0x10 bit0 blocks regen       */
    uint32_t block_flags1;            /* +0x14 bit0 blocks regen       */
    AttrPool pool;                    /* +0x18 inline (0x48 incl. pad); cur at +0x58 */
    uint8_t  _unk60[0x68 - 0x60];
    uint32_t last_update_ms;          /* +0x68 g_fwTimer_Game time     */
    uint8_t  _unk6C[4];
    float    exhaust_threshold;       /* +0x70                         */
    float    recover_threshold;       /* +0x74                         */
    uint8_t  exhausted;               /* +0x78 latch (guess)           */
    uint8_t  _unk79[0x8C - 0x79];
    float    max_scale;               /* +0x8C eff max = min(max, scale*cap) */
    uint8_t  _unk90[8];
    float    spent_total;             /* +0x98 accumulates -delta      */
    uint8_t  _unk9C[4];
    float    regen_mult_npc;          /* +0xA0 used if byte +0xBA == 1 */
    uint8_t  _unkA4[0xA8 - 0xA4];
    float    timed_rate;              /* +0xA8                         */
    uint32_t timed_until_ms;          /* +0xAC                         */
    uint8_t  _unkB0[0xB8 - 0xB0];
    uint8_t  double_regen;            /* +0xB8                         */
    uint8_t  half_max_recover;        /* +0xB9                         */
    uint8_t  use_npc_mult;            /* +0xBA                         */
} CPedStaminaComponent;

/* ------------------------------------------------------------------ */
/* Special abilities: focus vision (id 9), deadeye (id 2) -- A-052..59 */
/* ------------------------------------------------------------------ */
typedef struct CSpecialAbilityData {  /* partial; 240 bytes, one per id */
    uint8_t  _unk00[0x98];
    float    duration;                /* +0x98 seconds; <= 0 = untimed */
    float    duration_vehicle;        /* +0x9C blended in by speed     */
    uint8_t  _unkA0[0xCC - 0xA0];
    float    drain_grace;             /* +0xCC seconds before drain    */
    uint8_t  _unkD0[0xD8 - 0xD0];
    uint32_t flags;                   /* +0xD8 0x20000 = infinite (A-054) */
    uint8_t  _unkDC[0xF0 - 0xDC];
} CSpecialAbilityData;

typedef struct CSpecialAbility {      /* partial base; subclasses are larger */
    void    *vtbl;                    /* +0x00 +0x20 = IsInfinite      */
    AttrPool pool;                    /* +0x08 own meter, see state_flags 0x10 */
    uint8_t  _unk50[0x60 - 0x50];
    CSpecialAbilityData *data;        /* +0x60                         */
    int32_t  id;                      /* +0x68 0..9                    */
    uint8_t  _unk6C[0xA8 - 0x6C];
    uint8_t  slot;                    /* +0xA8 index in the component  */
    uint8_t  active_flags;            /* +0xA9 0x02 = active           */
    uint8_t  infinite_enc;            /* +0xAA encoded bool (A-054)    */
    uint8_t  infinite_salt;           /* +0xAB                         */
    uint8_t  state_flags;             /* +0xAC 0x10 = use slot 0's meter, 0x20 = no drain */
    uint8_t  _unkAD[0xC0 - 0xAD];
    uint32_t end_reason;              /* +0xC0 last deactivation reason */
    float    seconds_left;            /* +0xC4 duration timer          */
    uint8_t  _unkC8[0x108 - 0xC8];
    void    *owner;                   /* +0x108 CPed*                  */
} CSpecialAbility;

typedef struct CPedSpecialAbilityComponent { /* partial, ped slot 65    */
    void            *vtbl;            /* +0x00                         */
    uint64_t         owner;           /* +0x08 CPed* | low 4 tag bits   */
    uint8_t          _unk10[0x70 - 0x10];
    CSpecialAbility *abilities[2];    /* +0x70 replaced when the id changes */
} CPedSpecialAbilityComponent;

/* ------------------------------------------------------------------ */
/* Stats (CStatsMgr) -- A-020..A-026                                   */
/* ------------------------------------------------------------------ */
typedef struct StatKey {              /* 12 bytes, A-021               */
    uint32_t stat;                    /* joaat(stat name), e.g. Kills  */
    uint32_t qualifier;               /* sub-stat, 0 = total           */
    uint32_t context;                 /* 0, or placeholder resolved at lookup */
} StatKey;

typedef struct CStat {                /* 0x20 bytes, A-023             */
    void    *vtbl;                    /* +0x00 vfn+0x68 int, +0x78 float ... */
    uint8_t  _unk08[0x0C];
    uint32_t flags;                   /* +0x14                         */
    uint64_t value_enc;               /* +0x18 XOR'd with its own address */
} CStat;

typedef struct StatMapSlot {          /* 24 bytes in a 400-byte group */
    StatKey  key;
    uint32_t _pad;
    CStat   *stat;                    /* +0x10                         */
} StatMapSlot;

typedef struct StatMapGroup {         /* 400 bytes, A-022              */
    uint8_t     ctrl[16];             /* h & 0x7F, SwissTable style    */
    StatMapSlot slot[16];
} StatMapGroup;

typedef struct StatMap {              /* at g_StatsMgr + 8             */
    uint8_t       _unk00[0x10];
    uint32_t      group_count;        /* +0x10                         */
    uint32_t      elem_count;         /* +0x14                         */
    StatMapGroup *groups;             /* +0x18                         */
    uint8_t       _unk20[0x64 - 0x20];
    uint32_t      ctx_d609028b;       /* +0x64 placeholder targets     */
    uint32_t      ctx_current_char;   /* +0x68                         */
    uint32_t      ctx_ae234cbf;       /* +0x6C                         */
    uint32_t      ctx_current_mission;/* +0x70                         */
    uint32_t      ctx_disabled;       /* +0x74                         */
    uint8_t       _unk78[0x7D - 0x78];
    uint8_t       locked;             /* +0x7D                         */
} StatMap;

static inline int32_t cstat_decode_int(const CStat *s)
{ uint64_t a = (uint64_t)(uintptr_t)&s->value_enc;
  return (int32_t)(*(const uint32_t *)&s->value_enc ^ (uint32_t)a); }
static inline float cstat_decode_float(const CStat *s)
{ uint64_t a = (uint64_t)(uintptr_t)&s->value_enc;
  union { uint32_t u; float f; } x;
  x.u = *(const uint32_t *)&s->value_enc ^ ((uint32_t)a & 0xFFFFFFF8u);
  return x.f; }
static inline uint64_t cstat_decode_u64(const CStat *s)
{ uint64_t a = (uint64_t)(uintptr_t)&s->value_enc; return s->value_enc ^ a; }

#define AS_VA_g_StatsMgr                  0x14A922F98ull /* A-020 */
#define AS_VA_StatMap_Find                0x145059FE0ull /* (map, key*) -> CStat* */
#define AS_VA_StatMap_GetInt              0x140CA3740ull /* (map, key*) */
#define AS_VA_StatMap_GetFloat            0x140AFFA10ull
#define AS_VA_StatMgr_SetData             0x145389480ull /* (mgr, key*, src*, size, flags) */
#define AS_VA_Stat_SetFloat               0x1406FE3D0ull
#define AS_VA_Stat_Increment              0x141795010ull /* (key*, amount) */

/* ------------------------------------------------------------------ */
/* Static checks                                                       */
/* ------------------------------------------------------------------ */
_Static_assert(sizeof(AttrSegment) == 0x44, "segment size");
_Static_assert(offsetof(AttrPool, segs) == 0x08, "pool segs");
_Static_assert(offsetof(AttrPool, cb_cur) == 0x18, "pool cb_cur");
_Static_assert(offsetof(AttrPool, cb_max) == 0x28, "pool cb_max");
_Static_assert(offsetof(AttrPool, max) == 0x38, "pool max");
_Static_assert(offsetof(AttrPool, cur) == 0x40, "pool cur");
_Static_assert(offsetof(AttrPool, top_seg) == 0x44, "pool top");
_Static_assert(offsetof(HealthObject, pool) == 0x68, "X pool");
_Static_assert(offsetof(HealthObject, max_fraction) == 0x84, "X frac");
_Static_assert(offsetof(HealthObject, state) == 0xA8, "X state");
_Static_assert(offsetof(HealthObject, cap) == 0x78, "X cap");
_Static_assert(offsetof(HealthObject, dot_mult) == 0x94, "X dot");
_Static_assert(offsetof(HealthObject, dot_time) == 0x9C, "X dot t");
_Static_assert(offsetof(HealthObject, tier_min) == 0xB0, "X tier min");
_Static_assert(offsetof(HealthObject, tier_max) == 0xB4, "X tier max");
_Static_assert(offsetof(CDamageComponentHead, invuln_flags) == 0x2B0, "inv");
_Static_assert(offsetof(CDamageComponentHead, flags2B4) == 0x2B4, "f2b4");
_Static_assert(offsetof(CDamageComponentHead, read_lock) == 0x2BE, "lock");
_Static_assert(offsetof(CPedStaminaComponent, pool) == 0x18, "stam pool");
_Static_assert(offsetof(CPedStaminaComponent, pool) + offsetof(AttrPool, cur)
               == 0x58, "stamina current at +0x58");
_Static_assert(offsetof(CPedStaminaComponent, last_update_ms) == 0x68, "t");
_Static_assert(offsetof(CPedStaminaComponent, exhausted) == 0x78, "ex");
_Static_assert(offsetof(CPedStaminaComponent, max_scale) == 0x8C, "ms");
_Static_assert(offsetof(CPedStaminaComponent, spent_total) == 0x98, "sp");
_Static_assert(offsetof(CPedStaminaComponent, timed_until_ms) == 0xAC, "tu");
_Static_assert(offsetof(CPedStaminaComponent, half_max_recover) == 0xB9, "hm");
_Static_assert(sizeof(CSpecialAbilityData) == 240, "ability data stride");
_Static_assert(offsetof(CSpecialAbilityData, drain_grace) == 0xCC, "grace");
_Static_assert(offsetof(CSpecialAbilityData, flags) == 0xD8, "data flags");
_Static_assert(offsetof(CSpecialAbility, pool) + offsetof(AttrPool, cur)
               == 0x48, "ability meter");
_Static_assert(offsetof(CSpecialAbility, data) == 0x60, "ability data");
_Static_assert(offsetof(CSpecialAbility, id) == 0x68, "ability id");
_Static_assert(offsetof(CSpecialAbility, slot) == 0xA8, "ability slot");
_Static_assert(offsetof(CSpecialAbility, infinite_enc) == 0xAA, "inf enc");
_Static_assert(offsetof(CSpecialAbility, infinite_salt) == 0xAB, "inf salt");
_Static_assert(offsetof(CSpecialAbility, end_reason) == 0xC0, "end reason");
_Static_assert(offsetof(CSpecialAbility, seconds_left) == 0xC4, "timer");
_Static_assert(offsetof(CSpecialAbility, owner) == 0x108, "ability owner");
_Static_assert(offsetof(CPedSpecialAbilityComponent, abilities) == 0x70, "abs");
_Static_assert(sizeof(StatKey) == 12, "stat key");
_Static_assert(sizeof(CStat) == 0x20, "cstat");
_Static_assert(offsetof(CStat, value_enc) == 0x18, "cstat value");
_Static_assert(sizeof(StatMapSlot) == 24, "slot");
_Static_assert(sizeof(StatMapGroup) == 400, "group");
_Static_assert(offsetof(StatMap, groups) == 0x18, "groups");
_Static_assert(offsetof(StatMap, ctx_d609028b) == 100, "ctx +100");
_Static_assert(offsetof(StatMap, locked) == 125, "locked +125");

/* ------------------------------------------------------------------ */
/* Segment decode/encode helpers (A-001, A-002)                        */
/* ------------------------------------------------------------------ */
static inline uint32_t as_rol32(uint32_t v, unsigned s)
{ s &= 31; return s ? (v << s) | (v >> (32 - s)) : v; }
static inline uint32_t as_ror32(uint32_t v, unsigned s)
{ s &= 31; return s ? (v >> s) | (v << (32 - s)) : v; }
static inline uint8_t as_rol8(uint8_t v, unsigned s)
{ s &= 7; return (uint8_t)(s ? (v << s) | (v >> (8 - s)) : v); }
static inline float as_bits_f(uint32_t u)
{ union { uint32_t u; float f; } x; x.u = u; return x.f; }
static inline uint32_t as_f_bits(float f)
{ union { uint32_t u; float f; } x; x.f = f; return x.u; }

/* A (current): t = ror(key,18); A = ~rol(ror(t^lo,16), (t&15)+2) */
static inline float attr_seg_decode_cur(const AttrSegment *s)
{
    uint32_t t = as_ror32(s->cur_key, 18);
    return as_bits_f(~as_rol32(as_ror32(t ^ s->cur_lo, 16), (t & 15) + 2));
}
/* Inverse used by AttrSeg_Drain 0x1408DC880 */
static inline void attr_seg_encode_cur(AttrSegment *s, float v)
{
    uint32_t t = as_ror32(s->cur_key, 18);
    s->cur_lo = t ^ as_ror32(as_ror32(~as_f_bits(v), 16), (t & 15) + 2);
}
static inline float attr_seg_decode_base(const AttrSegment *s)
{
    uint32_t t = as_ror32(s->base_key, 18);
    return as_bits_f(~as_ror32(as_rol32(t ^ s->base_lo, (t & 15) + 3), 16));
}
static inline float attr_seg_decode_cap(const AttrSegment *s)
{
    uint32_t t = as_ror32(s->cap_key, 17);
    return as_bits_f(~as_rol32(as_ror32(t ^ s->cap_lo, 16), (t & 15) + 4));
}
static inline float attr_seg_decode_mult(const AttrSegment *s)
{
    uint32_t t = as_ror32(s->mult_key, 17);
    return as_bits_f(~as_ror32(as_rol32(t ^ s->mult_lo, (t & 15) + 5), 16));
}
static inline uint8_t attr_seg_decode_flags(const AttrSegment *s)
{
    uint8_t t = as_rol8(s->flags_key, 1);
    return as_rol8((uint8_t)(t ^ s->flags_lo), (t & 3) + 1);
}

/* ------------------------------------------------------------------ */
/* Engine function addresses (unrebased VAs)                           */
/* ------------------------------------------------------------------ */
#define AS_VA_g_LocalPlayerPed            0x14AB56E38ull /* D-007 */
#define AS_VA_Entity_GetHealth            0x1402BA4E0ull /* (e,&cur,&max) D-008 */
#define AS_VA_Entity_GetDamageComponent   0x144DB7B80ull /* (handle) */
#define AS_VA_Ped_GetHealthPool           0x14062DBA0ull /* (handle) A-001 */
#define AS_VA_Ped_GetHealthRatio          0x1450DBEA0ull /* (handle) cur/max */
#define AS_VA_AttrPool_ApplyDelta         0x1408DC3E0ull /* (pool, float, key) A-002 */
#define AS_VA_AttrPool_SetValue           0x14186A850ull /* (pool, float, key) */
#define AS_VA_AttrPool_RefillAll          0x14186A7B0ull /* (pool) */
#define AS_VA_AttrPool_Recompute          0x1408DC4A0ull
#define AS_VA_Ped_GetStaminaComponent     0x1450DBE50ull /* (handle) A-003 */
#define AS_VA_Stamina_Change              0x141971180ull /* (comp, float, u8) */
#define AS_VA_StaminaComponent_Update     0x142DB10B0ull
#define AS_VA_Ped_GetScriptDataComponent  0x144EF6280ull /* slot 64 */
#define AS_VA_Ped_GetAttributeComponent   0x14525F330ull /* slot 8 */
#define AS_VA_Ped_GetSpecialAbilityComp   0x14504FD60ull /* slot 65 */
#define AS_VA_Ped_SetAbilityInfinite      0x144515150ull /* (ped, slot, bool) A-054 */
#define AS_VA_Ped_RefillAbilities         0x1428302C0ull /* (ped) A-056 */
#define AS_VA_Ability_IsInfinite          0x14129D310ull /* (ability) vtable +0x20 */
#define AS_VA_Ability_ShouldDrain         0x14129D230ull /* (ability) A-055 */

/* Damage pipeline (A-040..A-050) */
#define AS_VA_Ped_SetHealth               0x14191D9B0ull /* (ped, float, flags) A-041 */
#define AS_VA_Ped_ChangeHealth            0x142B83BC0ull /* (ped, float delta) */
#define AS_VA_Ped_ClampHealthToTier       0x1418F7170ull
#define AS_VA_Ped_ComputeHealthLoss       0x1418F70E0ull
#define AS_VA_DamageResp_Process          0x1426D22A0ull /* A-042 */
#define AS_VA_DamageResp_ApplyHealth      0x14191D850ull
#define AS_VA_DamageStage_Compute         0x14172B160ull /* A-043 */
#define AS_VA_DamageStage_ApplyHealth     0x14161DA80ull
#define AS_VA_Damage_Finalize             0x14172B5C0ull
#define AS_VA_Damage_ApplyModifierChain   0x143BA4E60ull /* A-044 */
#define AS_VA_Ped_IsProofAgainstDamageType 0x140FAFFE0ull /* A-045 */
#define AS_VA_DamageMultTable_Get         0x140FB0030ull
#define AS_VA_Ped_CanAcceptDamageEvent    0x140541530ull /* A-046 */
#define AS_VA_Ped_ApplyScriptedDamage     0x144696C20ull /* A-047 */
#define AS_VA_DamageEvent_Dispatch        0x141AC9120ull
#define AS_VA_PedHealthHandler_UpdateDrain 0x144BB7F60ull /* A-049 slot 20 */
#define AS_VA_PedHealthHandler_UpdateRegen 0x14597FE90ull /* A-049 slot 23 */

typedef void  (*Ped_SetHealth_t)(void *ped, float value, uint32_t flags);
typedef void  (*Ped_ChangeHealth_t)(void *ped, float delta);
typedef void  (*Entity_GetHealth_t)(void *entity, float *cur, float *max);
typedef void *(*Entity_GetComponentByHandle_t)(uint32_t handle);
typedef void  (*AttrPool_ApplyDelta_t)(AttrPool *pool, float delta, uint32_t key);
typedef void  (*AttrPool_SetValue_t)(AttrPool *pool, float value, uint32_t key);
typedef void  (*AttrPool_RefillAll_t)(AttrPool *pool);
typedef void  (*Stamina_Change_t)(CPedStaminaComponent *c, float d, uint8_t f);

#endif /* ACTOR_STATS_H */
