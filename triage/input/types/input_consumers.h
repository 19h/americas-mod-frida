/* input_consumers.h - consumer-side input layout for game_scarlett_master.exe
 * (image base 0x140000000, IDB db5572009a4f). Ledger: I-200..I-209.
 * Offsets marked "verified" come from decompiled reads; others are labelled.
 * This header describes the title's memory; it is not title code.
 */
#ifndef INPUT_CONSUMERS_H
#define INPUT_CONSUMERS_H

#include <stdint.h>

/* ---- Addresses (VA, image base 0x140000000) ---------------------------- */
#define VA_G_CONTROL              0x14AB778D0ull /* I-200 live control object */
#define VA_G_CONTROL_INERT        0x14AB7B190ull /* I-200 returned when control withheld */
#define VA_INPUT_ACTION_HASHES    0x146191240ull /* I-201 u32[858] joaat names */
#define VA_READ_FLAGS_DEFAULT     0x14A9B3F50ull /* I-202 u32 default read mask */
#define VA_CAM_HEADING            0x14A951450ull /* I-203 f32 published camera heading */
#define VA_TARGETING_TUNABLES     0x149E33DA8ull /* I-205 CPlayerPedTargeting::Tunables */

/* Functions (I-200, I-202) */
#define VA_CONTROL_GET_RECORD     0x14501BDA0ull /* (records, curType, &rec, id, type) */
#define VA_ACTION_GET_VALUE_OBJ   0x14501BC50ull /* rec -> rec+208 or null value */
#define VA_VALUE_AXIS             0x14501BC80ull /* f32 [-1,1] */
#define VA_VALUE_UNIT             0x140133970ull /* f32 [0,1] */
#define VA_VALUE_RAW              0x144DB8640ull /* f32 raw, gated by flags */
#define VA_VALUE_IS_DOWN          0x1452D2970ull
#define VA_VALUE_JUST_PRESSED     0x1452D2920ull
#define VA_VALUE_JUST_RELEASED    0x140763780ull
#define VA_VALUE_PRESSED_WITHIN   0x140BE9B10ull /* (vo, 0, window_ms, ?, flags, 1) */
#define VA_HASH_RESOLVE           0x140B1B050ull /* (g_Control+0x2C0, &handle, hash) */
#define VA_ACTION_INDEX_FROM_HASH 0x142232AA0ull
#define VA_PED_GET_CONTROL        0x1450718C0ull /* (ped, requireCtrl) -> g_Control or 0 */
#define VA_MOVE_CAMERA_RELATIVE   0x140DA7B70ull /* I-203 */
#define VA_SOFTLOCK_FINE_AIM      0x143529AD0ull /* I-205 */
#define VA_GET_TARGETING_INFO     0x1452E3B10ull /* I-205 -> CTargettingDifficultyInfo* */

/* ---- Read-flags mask (I-202, bit meanings medium confidence) ------------ */
enum input_read_flags {
    INPUT_READ_IGNORE_DISABLE = 0x08,
    INPUT_READ_MATCH_VO72     = 0x10,
    INPUT_READ_ABSOLUTE       = 0x20
};

/* ---- Action handle (I-200/I-201) -------------------------------------- */
typedef struct input_action_handle {
    uint16_t id;      /* record index; 0 = none */
    uint8_t  type;    /* must equal control+0x2A45 */
    uint8_t  pad;
} input_action_handle;

/* Selected action indices (I-201 crack; sibling I-1xx is authoritative). */
enum input_action_index {
    INPUT_IDX_NEXT_CAMERA        = 1,
    INPUT_IDX_LOOK_LR            = 6,
    INPUT_IDX_LOOK_UD            = 7,
    INPUT_IDX_SPRINT             = 48,
    INPUT_IDX_JUMP               = 49,
    INPUT_IDX_ENTER              = 50,
    INPUT_IDX_ATTACK             = 51,
    INPUT_IDX_AIM                = 52,
    INPUT_IDX_PHONE              = 56,
    INPUT_IDX_MOVE_LR            = 65,
    INPUT_IDX_MOVE_UD            = 66,
    INPUT_IDX_DUCK               = 71,
    INPUT_IDX_PICKUP             = 77,
    INPUT_IDX_COVER              = 86,
    INPUT_IDX_CONTEXT            = 101,
    INPUT_IDX_DIVE               = 105,
    INPUT_IDX_VEH_MOVE_LR        = 154,
    INPUT_IDX_VEH_MOVE_UD        = 155,
    INPUT_IDX_VEH_ACCELERATE     = 165,
    INPUT_IDX_VEH_BRAKE          = 166,
    INPUT_IDX_VEH_EXIT           = 169,
    INPUT_IDX_VEH_HANDBRAKE      = 170,
    INPUT_IDX_VEH_MOUSE_OVERRIDE = 199,
    INPUT_IDX_MELEE_ATTACK       = 309,
    INPUT_IDX_MAP                = 362,
    INPUT_IDX_FRONTEND_AXIS_X    = 388,
    INPUT_IDX_FRONTEND_AXIS_Y    = 389,
    INPUT_IDX_FRONTEND_PAUSE     = 394,
    INPUT_IDX_FRONTEND_ACCEPT    = 396,
    INPUT_IDX_FRONTEND_CANCEL    = 397,
    INPUT_IDX_CURSOR_ACCEPT      = 565, /* no consumer found (I-208) */
    INPUT_IDX_CURSOR_X           = 569, /* no consumer found (I-208) */
    INPUT_IDX_CURSOR_Y           = 570,
    INPUT_IDX_COUNT              = 857
};

/* Byte offset of an action's handle inside the control object. */
#define INPUT_SLOT_OFFSET(idx) (0x2A50u + 4u * (unsigned)(idx))

/* ---- Control object (partial, offsets verified in I-200/I-203) -------- */
typedef struct input_control {
    uint8_t  unk_0000[0x2C0];
    uint8_t  hash_map[0x48];        /* +0x2C0 Swiss table, lock at +0x2C8 */
    void    *records;               /* +0x308 352-byte action records */
    uint8_t  unk_0310[0x2A45 - 0x310];
    uint8_t  cur_type;              /* +0x2A45 */
    uint8_t  unk_2A46[0x2A50 - 0x2A46];
    input_action_handle slots[INPUT_IDX_COUNT]; /* +0x2A50 */
} input_control;

/* Layout assumes the title's LP64-style x64 ABI (8-byte pointers). */
_Static_assert(sizeof(void *) == 8, "x64 only");
_Static_assert(__builtin_offsetof(input_control, records) == 0x308, "records offset");
_Static_assert(__builtin_offsetof(input_control, cur_type) == 0x2A45, "cur_type offset");
_Static_assert(__builtin_offsetof(input_control, slots) == 0x2A50, "slots offset");

/* ---- Action record (352 bytes; partial) -------------------------------- */
#define INPUT_RECORD_SIZE        352u
#define INPUT_RECORD_VALUE_OFF   208u /* value object */
#define INPUT_RECORD_FLAGS_OFF   344u /* bit 1 = valid */

/* Value object (partial; I-200). */
typedef struct input_value_obj {
    uint32_t unk_00;
    uint32_t source_count;          /* +4 */
    uint8_t  sources[56];           /* +8 48-byte sources with history ring */
    float    scale;                 /* +64 */
    uint8_t  unk_44;
    uint8_t  enable_a;              /* +69 */
    uint8_t  enable_b;              /* +70 bit0 */
    uint8_t  unk_47;
    uint8_t  flag_72;               /* +72 compared under INPUT_READ_MATCH_VO72 */
} input_value_obj;

_Static_assert(__builtin_offsetof(input_value_obj, scale) == 64, "scale offset");
_Static_assert(__builtin_offsetof(input_value_obj, flag_72) == 72, "flag_72 offset");

/* ---- Fine-aim tunables slice of CTargettingDifficultyInfo (I-205) ------ */
/* Six 1064-byte blocks at VA_TARGETING_TUNABLES + these offsets. */
enum targeting_block_offset {
    TARGETING_NORMAL     = 2520,
    TARGETING_HARD       = 3584,
    TARGETING_EXPERT     = 4648,
    TARGETING_FP_NORMAL  = 5712,
    TARGETING_FP_HARD    = 6776,
    TARGETING_FP_EXPERT  = 7840
};

typedef struct targeting_difficulty_info {
    uint32_t lock_type;                     /* +0 */
    uint8_t  use_lock_on_target_switching;  /* +4 */
    uint8_t  unk_5[2];
    uint8_t  enable_bullet_bending;         /* +7 */
    uint8_t  allow_soft_lock_fine_aim;      /* +8 */
    uint8_t  unk_9[11];
    float    lock_on_range_modifier;        /* +20 */
    uint8_t  unk_24[824 - 24];
    float    min_fine_aim_time;             /* +824 */
    uint8_t  unk_828[884 - 828];
    float    soft_lock_fine_aim_break_xy;   /* +884 */
    float    soft_lock_fine_aim_break_z;    /* +888 */
    uint8_t  unk_892[916 - 892];
    float    soft_lock_break_value;         /* +916 */
    float    soft_lock_time;                /* +920 */
    uint8_t  unk_924[952 - 924];
    float    fine_aim_hor_speed_min;        /* +952 */
    float    fine_aim_hor_speed_max;        /* +956 */
    float    fine_aim_ver_speed;            /* +960 */
    float    fine_aim_speed_multiplier;     /* +964 */
    float    fine_aim_hor_weight_speed_mult;/* +968 */
    float    fine_aim_hor_speed_power;      /* +972 */
    float    fine_aim_speed_mult_close;     /* +976 */
    float    fine_aim_close_dist_min;       /* +980 */
    float    fine_aim_close_dist_max;       /* +984 */
    uint8_t  unk_988[1064 - 988];
} targeting_difficulty_info;

_Static_assert(sizeof(targeting_difficulty_info) == 1064, "CTargettingDifficultyInfo size");
_Static_assert(__builtin_offsetof(targeting_difficulty_info, fine_aim_hor_speed_min) == 952, "+952");

/* ---- Sprint tunables (I-204; consumer not located) --------------------- */
typedef struct sprint_control_data {
    float tap_add;      /* +0 */
    float hold_sub;     /* +4 */
    float release_sub;  /* +8 */
    float threshold;    /* +12 */
    float max_limit;    /* +16 */
    float result_mult;  /* +20 */
} sprint_control_data;

_Static_assert(sizeof(sprint_control_data) == 24, "sSprintControlData size");

#endif /* INPUT_CONSUMERS_H */
