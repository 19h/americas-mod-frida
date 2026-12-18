/*
 * input_camera.h - camera look-input layouts for game_scarlett_master.exe
 * (image base 0x140000000). Derived statically; ledger tags I-210..I-216.
 * Offsets are byte offsets. Fields marked _maybe are interpretations.
 */
#ifndef INPUT_CAMERA_H
#define INPUT_CAMERA_H

#include <stdint.h>

/* Action handle slot in a control block: ctl + 0x2A50 + 4*index (I-212). */
#define CTL_ACTION_SLOT_BASE 0x2A50u
#define CTL_ACTION_SLOT(idx) (CTL_ACTION_SLOT_BASE + 4u * (uint32_t)(idx))

typedef struct ctl_action_slot {
    uint16_t id;   /* +0 */
    uint8_t type;  /* +2 */
    uint8_t pad;   /* +3 */
} ctl_action_slot;

/* Action indices used by camera code (I-101 table, I-216). */
enum cam_action_index {
    ACT_LOOK_LR = 6,
    ACT_LOOK_UD = 7,
    ACT_AIM = 52,
    ACT_LOOK_BEHIND = 55,
    ACT_MOVE_LR = 65,
    ACT_MOVE_UD = 66,
    ACT_SNIPER_ZOOM = 79,
    ACT_CINEMATIC_CAM_UD = 142,
    ACT_CINEMATIC_CAM_LR = 145,
    ACT_PC_FREE_LOOK = 675,
    ACT_SCRIPTED_FLY_UD = 716,
    ACT_SCRIPTED_FLY_LR = 717,
    ACT_SCRIPTED_FLY_ZUP = 718,
    ACT_SCRIPTED_FLY_ZDOWN = 719
};

/* Metadata read by the look-input node, at *(node + 72) (I-212). */
typedef struct cam_look_input_meta_maybe {
    uint8_t unk_00[48];
    int32_t action_x;        /* +48: action index for heading input */
    int32_t action_y;        /* +52: action index for pitch input */
    int32_t action_zoom;     /* +56: optional third action, 0 = none */
    int32_t shape_mode;      /* +60: 1 = direction shaping sub_144234510 */
    uint8_t unk_40[8];
    float mag_power;         /* +72: node+296 = |v|^mag_power */
    float rise_time;         /* +76: smoother constant while |v| rises */
    float fall_time;         /* +80: smoother constant while |v| falls */
} cam_look_input_meta_maybe;

/* Look-input block inside the orientation component, at comp+2672 (I-213). */
typedef struct cam_look_block_maybe {
    float delta[4];          /* +0: x = heading, y = pitch (rad/frame) */
    float raw[4];            /* +16: (ch55, ch56) */
    float scale59[4];        /* +32: channel 59 scale, default 1 */
    float scale_chain[4];    /* +48: product of multiplier nodes, default 1 */
    float alt[4];            /* +64 */
    float ch55;              /* +80 */
    float ch56;              /* +84 */
    float ch54;              /* +88 */
    uint8_t unk_5c[140 - 92];
    float mag_sq;            /* +140 */
    uint32_t unk_90;         /* +144 */
    uint8_t look_active;     /* +148 */
} cam_look_block_maybe;

/* Offsets inside the orientation component (cam + 4688) (I-214). */
#define CAM_ORIENT_COMP_OFFSET     4688u
#define ORIENT_HEADING_PITCH       16u    /* float[2], radians */
#define ORIENT_LOOK_BLOCK          2672u  /* cam_look_block_maybe */
#define ORIENT_ATTACH_MTX_PTR      7168u
#define ORIENT_REL_HEADING_LIMITS  7184u  /* float[2] min,max */
#define ORIENT_PITCH_LIMITS        7200u  /* float[2] min,max, |x|<=1.5620697 */
#define ORIENT_RESULT_A            7216u
#define ORIENT_RESULT_B            7232u
#define ORIENT_SECOND_ORIENT       7280u

/* Functions and hook sites (absolute VAs). */
#define VA_CAMERA_GET_CONTROL      0x140512AE0ull
#define VA_LOOK_NODE_READ          0x144232F00ull
#define VA_LOOK_NODE_UPDATE        0x144232CA0ull
#define VA_ORIENT_COMP_UPDATE      0x14420A0E0ull
#define VA_LOOK_BLOCK_PROCESS      0x140E4E3D0ull
#define VA_LOOK_BLOCK_RET          0x14420A147ull  /* recommended hook */
#define VA_ORIENT_INTEGRATE        0x1408F3960ull
#define VA_ORIENT_ADD_INSN         0x1408F39E5ull
#define VA_HEADING_WRAP            0x1408F3A90ull
#define VA_PITCH_CLAMP             0x1408F3A30ull

#endif /* INPUT_CAMERA_H */
