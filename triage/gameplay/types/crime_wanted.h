/*
 * crime_wanted.h - partial layouts for the crime / wanted / incident
 * structures in game_scarlett_master.exe (image base 0x140000000).
 *
 * Source: static analysis by agent J, ledger entries J-001..J-011 in
 * /media/null/ares/gta6/mod/findings.md. Offsets are byte offsets.
 * Names in comments marked [refl] come from reflected parser member names,
 * [crack] from a joaat hash match, [str] from a string in the image,
 * [beh] are inferred from behaviour. Unknown gaps are padding arrays;
 * do not rely on their contents. Total sizes are lower bounds unless a
 * static assert states the size.
 */
#ifndef MOD_GAMEPLAY_CRIME_WANTED_H
#define MOD_GAMEPLAY_CRIME_WANTED_H

#include <stddef.h>
#include <stdint.h>

#define J_STATIC_ASSERT(c, m) typedef char m[(c) ? 1 : -1]

typedef struct { float x, y, z, w; } j_vec4;

/* Entity reference as stored in a crime: 16-byte ref followed by the
 * 32-bit pool handle (low 17 bits index, high bits generation). */
typedef struct j_entity_ref {
    uint8_t  ref[16];
    uint32_t handle;                     /* 0x1FFFF = none */
    uint8_t  _pad14[4];
} j_entity_ref;

/* ---- Per-jurisdiction slot inside CPedWantedComponent (J-005, J-008).
 * Address = comp + 0x56F0 + 480 * slot; slot = rec+116 of the jurisdiction
 * map xmmword_14A9E8AE0 (sub_140E6B1C0). Three slots. */
typedef struct WantedJurisdictionSlot {
    uint32_t incident_id;                /* +0    id resolved by sub_1452FB8A0 (J-006) */
    uint8_t  _pad004[406 - 4];
    uint8_t  flag406;                    /* +406  [beh] set by sub_1409AF9A0 */
    uint8_t  _pad197[436 - 407];
    uint32_t timer436;                   /* +436  [beh] ms timestamp, 15001 ms threshold */
    uint8_t  _pad1b8[448 - 440];
    uint32_t timer448;                   /* +448  [beh] sub_1409B0230 */
    uint8_t  _pad1c4[476 - 452];
    uint32_t flags476;                   /* +476  [beh] bit1 -> comp flags bit 8 */
} WantedJurisdictionSlot;
J_STATIC_ASSERT(sizeof(WantedJurisdictionSlot) == 480, j_slot_size);

/* ---- CPedWantedComponent: ped component slot 74, pool qword_1499AB248,
 * accessor Ped_GetWantedComponent 0x144F68B80 (J-001..J-008). */
typedef struct CPedWantedComponent {
    uint8_t  _pad0000[0x10];
    uint32_t flags;                      /* +0x10   bit0 near-other-wanted [beh], bit 0x80 slot0 incident,
                                                    bit 0x100 incident refresh, mask 0x1840 recompute */
    uint8_t  _pad0014[0x1450 - 0x14];
    uint8_t  crime_chain_id;             /* +0x1450 telemetry CrimeChainId - 1 [str] */
    uint8_t  _pad1451[0x5500 - 0x1451];
    uint8_t  sub5500[0x80];              /* +0x5500 sub-object updated by sub_1409B0950 */
    uint8_t  sub5580[0x56E0 - 0x5580];   /* +0x5580 sub-object updated by sub_1409AFB50 */
    uint32_t difficulty_time;            /* +0x56E0 last refresh time (sub_1409AF540) */
    uint8_t  _pad56e4[4];
    float    difficulty;                 /* +0x56E8 sub_1409B1350(level) [beh] */
    uint8_t  _pad56ec[4];
    WantedJurisdictionSlot slots[3];     /* +0x56F0 */
    uint8_t  _pad5c90[0x5CA4 - 0x5C90];
    uint32_t nearby_wanted_count;        /* +0x5CA4 [beh] sub_1454384F0 */
    uint8_t  nearby_wanted[0x5D28 - 0x5CA8]; /* +0x5CA8 list of other wanted peds [beh] */
    float    nearby_meter;               /* +0x5D28 +0.2/s up, -0.4/s down, 0..1 [beh] */
    uint32_t clear_time;                 /* +0x5D2C time of last clear (J-004) */
    uint8_t  _pad5d30[0x5E50 - 0x5D30];
    uint32_t player_timer;               /* +0x5E50 30001 ms timer, local player only [beh] */
    uint8_t  _pad5e54[0x5F28 - 0x5E54];
    uint32_t points;                     /* +0x5F28 wanted points, clamp 0..g_WantedMaxPoints */
    uint32_t level;                      /* +0x5F2C star level 0..6 ("WntdLvl") */
    uint32_t prev_level;                 /* +0x5F30 */
    uint32_t change_reason;              /* +0x5F34 reason of last level change (4 script, 8 incident close) */
    uint8_t  _pad5f38[0xCC00 - 0x5F38];
    uint32_t jurisdiction;               /* +0xCC00 default jurisdiction hash; fallback 0x11CA4541 "Law" [crack] */
    uint8_t  _padcc04[0xCC64 - 0xCC04];
    uint32_t flags_cc64;                 /* +0xCC64 bit 8: last seen state of flags & 0x1840 */
} CPedWantedComponent;
J_STATIC_ASSERT(offsetof(CPedWantedComponent, slots) == 0x56F0, j_wc_slots);
J_STATIC_ASSERT(offsetof(CPedWantedComponent, points) == 0x5F28, j_wc_points);
J_STATIC_ASSERT(offsetof(CPedWantedComponent, level) == 0x5F2C, j_wc_level);
J_STATIC_ASSERT(offsetof(CPedWantedComponent, jurisdiction) == 0xCC00, j_wc_jur);

/* ---- Crime object: Crime_Construct 0x145834D60 (vtable 0x1463B7340),
 * Crime_Init 0x145750F80 (J-005). */
typedef struct CCrime {
    void    *vtable;                     /* +0 */
    uint8_t  _pad008[104 - 8];
    uint32_t u104;                       /* +104 */
    uint8_t  b108, b109, b110;           /* +108 +109 +110 [beh] veto/report flags */
    uint8_t  _pad06f[176 - 111];
    uint64_t flags176;                   /* +176 bit0 [beh] reportable without incident */
    uint32_t jurisdiction;               /* +184 0 = use perpetrator's */
    uint8_t  _pad0bc[192 - 188];
    uint32_t type;                       /* +192 crime type (CrimeInfo_TypeFromEnum) */
    uint8_t  _pad0c4[224 - 196];
    uint8_t  flags224;                   /* +224 bit 0x40 [beh] */
    uint8_t  flags225, flags226, flags227; /* +225..+227; +227 bit 8 victim-is-witness pos */
    uint8_t  _pad0e4[240 - 228];
    j_entity_ref perpetrator;            /* +240 handle at +256 */
    j_entity_ref victim;                 /* +264 handle at +280 */
    j_entity_ref third;                  /* +288 handle at +304 */
    uint8_t  _pad134[320 - 312];
    j_vec4   position;                   /* +320 */
    void    *crime_info;                 /* +336 CrimeInfo record */
    int16_t  points;                     /* +344 */
    uint8_t  _pad15a[2];
    uint8_t  b348;                       /* +348 */
    uint8_t  _pad15d[352 - 349];
    uint32_t id;                         /* +352 */
    uint8_t  _pad164[372 - 356];
    uint32_t time;                       /* +372 */
    uint8_t  flags376;                   /* +376 bit 2 [beh] */
} CCrime;
J_STATIC_ASSERT(offsetof(CCrime, type) == 192, j_crime_type);
J_STATIC_ASSERT(offsetof(CCrime, perpetrator) == 240, j_crime_perp);
J_STATIC_ASSERT(offsetof(CCrime, victim) == 264, j_crime_victim);
J_STATIC_ASSERT(offsetof(CCrime, position) == 320, j_crime_pos);
J_STATIC_ASSERT(offsetof(CCrime, points) == 344, j_crime_points);
J_STATIC_ASSERT(offsetof(CCrime, time) == 372, j_crime_time);

/* ---- Incident: pool qword_14A02CEB8 "Incidents" [crack], 42 x 45760 B (J-006). */
typedef struct CWantedIncident {
    uint8_t  _pad00000[10872];
    uint32_t owner;                      /* +10872 */
    uint8_t  _pad02a7c[11088 - 10876];
    uint32_t jurisdiction;               /* +11088 */
    uint8_t  _pad02b54[11096 - 11092];
    uint32_t state;                      /* +11096 */
    uint8_t  _pad02b5c[44196 - 11100];
    int32_t  aggression;                 /* +44196 */
    uint32_t flags;                      /* +44200 bit0: active/reportable [beh] */
    uint8_t  _pad0acac[44224 - 44204];
    float    search_timer;               /* +44224 [beh] >0 switches HUD branch */
    uint8_t  _pad0acc4[45552 - 44228];
    uint32_t points;                     /* +45552 Incident_SetPoints 0x14595D3A0 */
    uint8_t  _pad0b1f4[45604 - 45556];
    uint32_t level;                      /* +45604 */
    uint8_t  _pad0b228[45632 - 45608];
    uint32_t flags2;                     /* +45632 */
    uint32_t closed;                     /* +45636 closed bit [beh] */
    uint8_t  _pad0b248[45760 - 45640];
} CWantedIncident;
J_STATIC_ASSERT(sizeof(CWantedIncident) == 45760, j_incident_size);

/* ---- Wanted-level value in the WantedLevels map (J-002, J-007).
 * Reflected type 0x14686C8F8, hash 0x9B7E21C4, 720 B; map slot = u32 key
 * + pad + this value (728 B), found with WantedLevelDefs_Find 0x140F4BCE0. */
typedef struct WantedLevelDef {
    uint8_t  _pad000[4];
    uint8_t  Difficulty[84];             /* +4   [refl] read by sub_1409B1350 */
    uint8_t  Helis[272 - 88];            /* +88  [refl] */
    uint8_t  Vehicles[688 - 272];        /* +272 [refl] */
    int32_t  points_threshold;           /* +688 [beh] member hash 0x54237D48 */
    int32_t  i692;                       /* +692 */
    float    f696, f700;                 /* +696 +700 */
    float    InHeliRadiusMultiplier;     /* +704 [refl] */
    float    f708;                       /* +708 */
    uint8_t  b712;                       /* +712 */
    uint8_t  _pad2c9[720 - 713];
} WantedLevelDef;
J_STATIC_ASSERT(sizeof(WantedLevelDef) == 720, j_leveldef_size);
J_STATIC_ASSERT(offsetof(WantedLevelDef, points_threshold) == 688, j_leveldef_thr);

/* ---- Event posted on a level change: vtable off_14624EA20, type 454 (J-004). */
typedef struct CEventWantedLevelChanged {
    void    *vtable;                     /* +0 */
    uint8_t  _pad08[16 - 8];
    uint32_t type;                       /* +16 = 454 */
    uint8_t  _pad14[176 - 20];
    uint32_t old_level;                  /* +176 */
    uint32_t new_level;                  /* +180 */
    uint32_t ped_handle;                 /* +184 */
} CEventWantedLevelChanged;
J_STATIC_ASSERT(offsetof(CEventWantedLevelChanged, new_level) == 180, j_evt_new);

/* ---- Globals and functions (addresses for image base 0x140000000). */
#define J_G_WANTED_TUNING      0x14A020540ULL /* root object, reflected type 0xD7D55D9C, 392 B */
#define J_G_WANTED_MAX_POINTS  0x14A0206C8ULL /* u32 */
#define J_G_WANTED_MAX_LEVEL   0x14A0206CCULL /* u32 */
#define J_G_CRIME_INFO_MGR     0x1498F7FB8ULL /* CCrimeInfoManager*, 424 B */
#define J_G_INCIDENT_POOL      0x14A02CEB8ULL
#define J_G_WANTED_COMP_POOL   0x1499AB248ULL
#define J_G_WITNESS_COMP_POOL  0x1499AB270ULL
#define J_G_LOCAL_PLAYER_PED   0x14AB56E38ULL

#define J_WANTED_MAX_STARS     6
#define J_EVENT_WANTED_CHANGED 454

typedef void *(*Ped_GetWantedComponent_t)(uint32_t ped_handle);          /* 0x144F68B80 */
typedef void  (*Wanted_SetPoints_t)(CPedWantedComponent *c, uint32_t points, uint32_t reason); /* 0x145828EB0 */
typedef void  (*Wanted_RecomputeLevel_t)(CPedWantedComponent *c, uint32_t reason); /* 0x1409B1440 */
typedef void  (*Wanted_SetLevel_t)(void *ped, uint32_t level, char a3, char a4, char a5); /* 0x142367480 */
typedef void  (*Wanted_ClearForPed_t)(void *ped);                         /* 0x1423679F0 [beh] */
typedef void  (*Wanted_SetMaxLevel_t)(uint32_t level);                    /* 0x14582F080 */
typedef void  (*Wanted_SetMaxPoints_t)(uint32_t points);                  /* 0x14599C200 */
typedef void  (*PedWanted_Update_t)(CPedWantedComponent *c);              /* 0x1409AF380 */

#endif /* MOD_GAMEPLAY_CRIME_WANTED_H */
