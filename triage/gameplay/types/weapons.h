/*
 * weapons.h - partial layouts for weapon/bullet/ammo structures in
 * game_scarlett_master.exe (image base 0x140000000).
 *
 * Source: static analysis by agent W, ledger entries W-001..W-010 in
 * /media/null/ares/gta6/mod/findings.md. Offsets are byte offsets.
 * Names in comments marked [refl] come from reflected parser member names,
 * [crack] from a joaat hash match, [beh] are inferred from behaviour.
 * Unknown gaps are padding arrays; do not rely on their contents.
 */
#ifndef MOD_GAMEPLAY_WEAPONS_H
#define MOD_GAMEPLAY_WEAPONS_H

#include <stdint.h>

#define W_STATIC_ASSERT(c, m) typedef char m[(c) ? 1 : -1]

typedef struct { float x, y, z, w; } w_vec4;

/* ---- CWeaponTypeData: parser stub 0x146B08A48, hash 0x454C2E3B, 1088 B (W-001, W-008, W-010) */
typedef struct CWeaponTypeData {
    void    *vtable;                     /* +0 */
    uint32_t Name;                       /* +8    [refl] joaat of weapon name */
    uint8_t  _pad0c[4];
    uint8_t  Elements[16];               /* +16   [refl] atArray */
    uint32_t Slot;                       /* +32   [refl] */
    uint32_t Audio;                      /* +36   [refl] */
    int32_t  FireType;                   /* +40   [refl] enum */
    uint32_t Group;                      /* +44   [refl] */
    int32_t  WeaponType;                 /* +48   [refl] enum */
    int32_t  SwapWeaponType;             /* +52   [crack] enum */
    uint8_t  _pad38[76 - 56];
    uint32_t MeleeDataHash;              /* +76   [crack] */
    uint8_t  _pad50[108 - 80];
    uint32_t AimingDataHash;             /* +108  [crack] */
    uint8_t  _pad70[144 - 112];
    uint32_t AccuracyInfo;               /* +144  [refl] */
    uint8_t  _pad94[152 - 148];
    uint32_t RecoilDataHash;             /* +152  [crack] */
    uint8_t  _pad9c[160 - 156];
    uint32_t DamageFallOffDataHash;      /* +160  [crack] */
    uint32_t DamageModifiersDataHash;    /* +164  [crack] */
    uint8_t  _pada8[276 - 168];
    float    FragImpulse;                /* +276  [refl] */
    float    VerticalLaunchAdjustment;   /* +280  [refl] */
    uint8_t  _pad11c[300 - 284];
    float    Speed;                      /* +300  [refl] default bullet speed (W-006) */
    float    BatchSpread;                /* +304  [refl] */
    uint8_t  _pad134[344 - 308];
    uint32_t IkRecoilDataHash;           /* +344  [crack] */
    uint8_t  _pad15c[372 - 348];
    float    cooldown_s_372;             /* +372  [beh] cooldown seconds (W-006) */
    uint8_t  _pad178[396 - 376];
    uint32_t DegradationInfo;            /* +396  [refl] */
    uint32_t FamiliarityInfo;            /* +400  [refl] */
    uint8_t  range_block_404[76];        /* +404  struct; range on foot +16, in vehicle +28 (W-002) */
    uint8_t  _pad1e0[512 - 480];
    float    BulletDirectionOffsetInDegrees; /* +512 [refl] */
    uint32_t UnlockWeaponHash;           /* +516  [crack] */
    uint32_t VehicleWeaponHash;          /* +520  [refl] */
    uint8_t  _pad20c[580 - 524];
    uint32_t CoverTypeHash;              /* +580  [crack] */
    uint8_t  _pad248[752 - 584];
    uint32_t PickupHash;                 /* +752  [refl] */
    uint8_t  _pad2f4[768 - 756];
    uint32_t DropEntityData;             /* +768  [crack] */
    uint8_t  _pad304[840 - 772];
    uint8_t  WeaponFlags[40];            /* +840  [refl] bitset; byte +868 bit1 checked by reload (W-007) */
    uint8_t  _pad370[940 - 880];
    float    ExpandPedCapsuleRadius;     /* +940  [refl] */
    uint8_t  _pad3b0[960 - 944];
    uint32_t AudioCollisionHash;         /* +960  [refl] */
    uint8_t  _pad3c4[1008 - 964];
    float    MeleeRightFistTargetHealthDamageScaler; /* +1008 [refl] */
    uint8_t  _pad3f4[1056 - 1012];
    uint32_t SwapData;                   /* +1056 [refl] */
    uint8_t  _pad424[1088 - 1060];
} CWeaponTypeData;
W_STATIC_ASSERT(sizeof(CWeaponTypeData) == 1088, wtd_size);
W_STATIC_ASSERT(__builtin_offsetof(CWeaponTypeData, Speed) == 300, wtd_speed);
W_STATIC_ASSERT(__builtin_offsetof(CWeaponTypeData, WeaponFlags) == 840, wtd_flags);

/* ---- CProjectileTypeData: stub 0x146AFA940, hash 0x755DE7DA, 528 B (W-008) */
typedef struct CProjectileTypeData {
    void    *vtable;                     /* +0 */
    uint32_t Name;                       /* +8    [refl] */
    uint8_t  _pad0c[4];
    uint8_t  arr16[16];                  /* +16   atArray */
    uint32_t WeaponType;                 /* +32   [refl] */
    float    ImpulseMultiplier;          /* +36   [crack] */
    float    Penetration;                /* +40   [refl] */
    uint8_t  _pad2c[76 - 44];
    uint32_t BulletsInBatch;             /* +76   [refl] kind 6 (int) */
    uint8_t  _pad50[88 - 80];
    float    LifeTime;                   /* +88   [refl] */
    uint8_t  _pad5c[4];
    float    FromVehicleLifeTime;        /* +96   [refl] */
    uint8_t  _pad64[120 - 100];
    float    LaunchSpeed;                /* +120  [refl] */
    uint8_t  _pad7c[4];
    float    SeparationTime;             /* +128  [refl] */
    float    Damping;                    /* +132  [refl] */
    float    GravityFactor;              /* +136  [refl] */
    float    RicochetTolerance;          /* +140  [refl] */
    float    PedRicochetTolerance;       /* +144  [refl] */
    float    VehicleRicochetTolerance;   /* +148  [refl] */
    float    FrictionMultiplier;         /* +152  [refl] */
    uint8_t  _pad9c[168 - 156];
    uint32_t PickupHash;                 /* +168  [refl] */
    uint8_t  Explosion[24];              /* +172  [refl] struct */
    uint8_t  _padc4[360 - 196];
    uint8_t  ProjectileFlags[12];        /* +360  [refl] bitset */
    uint8_t  _pad174[528 - 372];
} CProjectileTypeData;
W_STATIC_ASSERT(sizeof(CProjectileTypeData) == 528, ptd_size);
W_STATIC_ASSERT(__builtin_offsetof(CProjectileTypeData, GravityFactor) == 136, ptd_grav);

/* ---- CAmmoTypeData: stub 0x146AF9240, hash 0x3DB24E84, 48 B (W-008) */
typedef struct CAmmoTypeData {
    void    *vtable;
    uint32_t Name;                       /* +8  [refl] */
    uint8_t  _pad0c[4];
    uint8_t  arr16[16];                  /* +16 atArray */
    uint32_t AmmoFlags;                  /* +32 [refl] bitset */
    uint32_t WeaponType;                 /* +36 [refl] */
    uint32_t hash40, hash44;             /* +40,+44 unnamed hash refs */
} CAmmoTypeData;
W_STATIC_ASSERT(sizeof(CAmmoTypeData) == 48, atd_size);

/* ---- Ammo slot record, array at CWeapon+808 (W-007) */
typedef struct WAmmoSlot {
    uint32_t unk0;
    int32_t  clip_size_override;         /* +4  [beh] */
    int32_t  component_index;            /* +8  [beh] */
    int32_t  clip_ammo;                  /* +12 [beh] rounds in clip */
    int32_t  cap;                        /* +16 [beh] reserve cap */
} WAmmoSlot;
W_STATIC_ASSERT(sizeof(WAmmoSlot) == 20, wslot_size);

/* ---- CWeapon: pool qword_14ABBE940, 4560 B (W-002, W-006, W-007) */
typedef struct CWeapon {
    uint8_t  _pad0[40];
    void    *item;                       /* +40  item; item+40 -> item2 (+16 CWeaponTypeData*, +32 hash) */
    uint8_t  _pad30[780 - 48];
    uint32_t time_ms;                    /* +780 [beh] */
    uint32_t next_time_ms;               /* +784 [beh] */
    uint32_t time_788;                   /* +788 */
    uint8_t  _pad318[794 - 792];
    int16_t  cap_no_slots;               /* +794 [beh] */
    uint8_t  _pad31c[808 - 796];
    WAmmoSlot *ammo_slots;               /* +808 */
    uint16_t ammo_slot_count;            /* +816 */
    uint8_t  _pad332[824 - 818];
    int32_t  ammo_slot_index;            /* +824 */
    uint8_t  _pad33c[840 - 828];
    void    *owner_ammo_iface;           /* +840 vtbl+16 consume, vtbl+80 GetAmmo */
    uint8_t  _pad350[4184 - 848];
    uint8_t  state;                      /* +4184 0..7; 5 = out of ammo, 7 = cooldown */
    uint8_t  _pad1059[4512 - 4185];
    int32_t  clip_size;                  /* +4512 [beh] */
    uint8_t  _pad11a4[4552 - 4516];
    uint8_t  flags[6];                   /* +4552..+4557; +4555 bit1 has ammo slots */
    uint8_t  _pad11ce[4560 - 4558];
} CWeapon;
W_STATIC_ASSERT(sizeof(CWeapon) == 4560, cweapon_size);
W_STATIC_ASSERT(__builtin_offsetof(CWeapon, state) == 4184, cweapon_state);

/* ---- Bullet segment, 192 B (W-004) */
typedef struct CBulletSegment {
    w_vec4   pos;                        /* +0   */
    w_vec4   prev_pos;                   /* +16  */
    w_vec4   velocity;                   /* +32  */
    uint8_t  _pad30[144 - 48];
    float    time_left;                  /* +144 */
    float    penetration_budget;         /* +148 */
    uint8_t  _pad98[160 - 152];
    float    decay160;                   /* +160 */
    uint8_t  _pada4[168 - 164];
    float    decay168;                   /* +168 */
    uint8_t  _padac[181 - 172];
    uint8_t  flags181;                   /* +181 bit0 = stopped */
    uint8_t  flags182;                   /* +182 */
    uint8_t  _padb7[192 - 183];
} CBulletSegment;
W_STATIC_ASSERT(sizeof(CBulletSegment) == 192, seg_size);

/* ---- CBullet: pool qword_1495871D0, 1200 B, max 100 (W-003, W-004) */
typedef struct CBullet {
    uint8_t  _pad0[72];
    uint32_t shooter;                    /* +72  entity handle, excluded from probe */
    uint8_t  _pad4c[96 - 76];
    void    *weapon_item;                /* +96  = *(CWeapon+40) */
    uint8_t  _pad68[264 - 104];
    float    damage264;                  /* +264 [beh] from fireCtx+304 (unverified) */
    uint8_t  _pad10c[272 - 268];
    float    time272;                    /* +272 */
    uint8_t  _pad114[368 - 276];
    CBulletSegment *segments;            /* +368 */
    uint8_t  _pad178[496 - 376];
    uint32_t segment_count;              /* +496 */
    uint8_t  _pad1f4[504 - 500];
    float    accuracy_spread;            /* +504 */
    float    hs_thresh512;               /* +512 */
    float    hs_thresh516;               /* +516 */
    uint8_t  _pad208[616 - 520];
    void    *results;                    /* +616 */
    uint64_t flags;                      /* +624 */
    uint32_t weapon_handle;              /* +632 */
    uint8_t  _pad27c[640 - 636];
    uint32_t ammo_info_id0;              /* +640 */
    uint32_t ammo_info_id1;              /* +644 */
    uint8_t  _pad288[1200 - 648];
} CBullet;
W_STATIC_ASSERT(sizeof(CBullet) == 1200, cbullet_size);
W_STATIC_ASSERT(__builtin_offsetof(CBullet, segments) == 368, cbullet_seg);

/* ---- Bullet construction params (W-003) */
typedef struct CBulletParams {
    w_vec4   v0, v16;                    /* +0, +16 */
    w_vec4   muzzle;                     /* +32 */
    w_vec4   dir;                        /* +48 */
    float    speed;                      /* +64 */
    float    lifetime;                   /* +68 = range*mod/speed */
    uint8_t  _pad48[88 - 72];
    float    falloff_range_mod;          /* +88 */
    float    falloff_damage_mod;         /* +92 */
    uint8_t  flags[120 - 96];            /* +96..+116 */
    uint32_t shooter;                    /* +120 */
    uint32_t second_entity;              /* +124 */
    uint32_t weapon_handle;              /* +128 */
    uint8_t  _pad84[4];
    void    *fire_ctx;                   /* +136 */
} CBulletParams;
W_STATIC_ASSERT(__builtin_offsetof(CBulletParams, fire_ctx) == 136, params_ctx);

/* ---- Function addresses (VA) */
#define W_FN_CWEAPON_FIRE_BULLETS     0x142526430ULL /* W-006 */
#define W_FN_CWEAPON_STATE_STEP       0x1452F46D0ULL /* W-006 */
#define W_FN_CBULLET_CREATE           0x1412C9A60ULL /* W-003 */
#define W_FN_CBULLET_CTOR             0x1412CA540ULL /* W-003 */
#define W_FN_CBULLET_PROCESS          0x14115C8F0ULL /* W-004 */
#define W_FN_CBULLET_INTEGRATE        0x14115CE40ULL /* W-004 */
#define W_FN_CBULLET_PROBE            0x14115D470ULL /* W-004 */
#define W_FN_CBULLET_PROCESS_IMPACTS  0x142516C90ULL /* W-005 */
#define W_FN_WDAMAGE_ENQUEUE          0x1414036E0ULL /* W-005 */
#define W_FN_WDAMAGE_DRAIN            0x141150450ULL /* W-005 */
#define W_FN_WDAMAGE_APPLY            0x141150770ULL /* W-005, hand-off to A */
#define W_FN_CWEAPON_GET_RANGE        0x1405FDA70ULL /* W-002 */
#define W_FN_WEAPON_MODIFIER_GET      0x145334830ULL /* W-003/W-008, value at out+32 */
#define W_FN_CWEAPON_CALC_CLIP_SIZE   0x1412E1260ULL /* W-007 */
#define W_FN_CWEAPON_RELOAD           0x1412E1F80ULL /* W-007 */
#define W_FN_CWEAPON_SET_CLIP_AMMO    0x140DFA360ULL /* W-007 */
#define W_FN_CWEAPON_IS_INFINITE_AMMO 0x1450AAFB0ULL /* W-007 */
#define W_FN_PED_IS_INFINITE_CLIP     0x1412E22F0ULL /* W-007 */
#define W_FN_ITEMINFO_FIND            0x141A1FCE0ULL /* W-009 */

/* ---- Globals (VA of the pointer variable) */
#define W_G_CWEAPON_POOL      0x14ABBE940ULL
#define W_G_CBULLET_POOL      0x1495871D0ULL
#define W_G_CBULLET_LIVE      0x1495871D8ULL
#define W_G_CBULLET_COUNT     0x1495874F8ULL
#define W_G_SEGMENT_POOL      0x148759AE0ULL
#define W_G_WDAMAGE_FREELIST  0x14A95E6B0ULL
#define W_G_ITEMINFO_REGISTRY 0x14A922F80ULL
#define W_G_ITEMINFO_BASE     0x14AB83EC0ULL

/* ---- Hashes */
#define W_H_WEAPON_UNARMED          0xA2719263u
#define W_H_MOD_CLIPSIZE            0xDE83B1EDu
#define W_H_MOD_RANGE               0xD3FA20DCu
#define W_H_MOD_FALLOFF_RANGE       0xFB69F0FCu
#define W_H_MOD_FALLOFF_DAMAGE      0x4F5A46B8u

/* Ped inventory object = *(CPedInventoryComponent + 24) (ped map slot 38) */
#define W_INV_OFF_INFINITE_AMMO_MAP 400   /* hash map, sub_140D15860 */
#define W_INV_OFF_INFINITE_CLIP     1102  /* u8 */

#endif /* MOD_GAMEPLAY_WEAPONS_H */
