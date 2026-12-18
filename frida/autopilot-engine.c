/*
 * Native C autopilot engine compiled at runtime via Frida CModule.
 * Executes directly in Interceptor.attach(frameTarget, { onLeave: ap_on_frame })
 * with ZERO JavaScript execution, ZERO heap allocations, and ZERO GC pauses on
 * the game's title thread.
 *
 * All game addresses, offsets, and ABI trampolines are passed through ApEnv /
 * ApState so this file stays completely self-contained (no libm / libc calls).
 */
#include <stdint.h>
#include <stddef.h>
#ifdef __FRIDA_BUILD_CHECK__
typedef struct _GumInvocationContext GumInvocationContext;
#else
#include <gum/guminterceptor.h>
#endif

/* ---- Constants & enums shared with frida/autopilot.js ---- */
#define AP_STATE_IDLE       0
#define AP_STATE_DRIVING    1
#define AP_STATE_REVERSING  2
#define AP_STATE_YIELDING   3
#define AP_STATE_ARRIVED    4
#define AP_STATE_STUCK      5
#define AP_STATE_NATIVE     6

#define AP_ENGINE_CTRL      0
#define AP_ENGINE_NATIVE    1

#define AP_MODE_AUTO        0
#define AP_MODE_WAYPOINT    1
#define AP_MODE_COORDS      2
#define AP_MODE_ENTITY      3
#define AP_MODE_CRUISE      4

#define AP_TAKEOVER_STOP    0
#define AP_TAKEOVER_YIELD   1
#define AP_TAKEOVER_LOCK    2

#define AP_ROUTE_NONE       0
#define AP_ROUTE_GPS        1
#define AP_ROUTE_ASTAR      2
#define AP_ROUTE_DIRECT     3
#define AP_ROUTE_ENTITY     4
#define AP_ROUTE_CRUISE     5
#define AP_ROUTE_NATIVE_GPS 6

#define AP_CMD_NONE         0
#define AP_CMD_START        1
#define AP_CMD_STOP         2
#define AP_CMD_SENSE        3
#define AP_CMD_SET_WP       4
#define AP_CMD_CLEAR_WP     5
#define AP_CMD_CONFIG       6

#define AP_CTRL_FLAG_HIGH   1u
#define AP_CTRL_FLAG_LOCK   0x20000u

#define AP_MAX_ROUTE_PTS    256
#define AP_ASTAR_CAP        512
#define AP_ASTAR_HASH       1024  /* power of 2 >= 2 * AP_ASTAR_CAP */
#define AP_MAX_GPS_POINTS   2558

#define AP_PI               3.14159265358979f
#define AP_HALF_PI          1.57079632679490f
#define AP_TWO_PI           6.28318530717959f

/* ---- Function pointer types (Linux Wine SysV wrappers vs Windows direct MS x64) ---- */
typedef void     (*FnWineCtrlWrite)(void *fn, void *ctrl, uint32_t key_hi, const void *val8, uint32_t flags, uint32_t dur_ms);
typedef float    (*FnWineMaxSteer)(void *fn, uint32_t veh_handle, uint8_t veh_kind);
typedef uint32_t (*FnWineWords)(void *fn, void *a, void *b, void *c, void *d);
typedef void     (*FnWineReadVel)(void *fn, void *phys, float *out);

typedef void     (*FnWinCtrlWrite)(void *ctrl, uint64_t key64, const void *val8, uint32_t flags, uint32_t dur_ms);
typedef float    (*FnWinMaxSteer)(uint32_t veh_handle, uint8_t veh_kind);
typedef uint32_t (*FnWinWords)(void *a, void *b, void *c, void *d);
typedef void     (*FnWinReadVel)(void *phys, float *out);

/* ---- Shared structs (100% fixed offsets, read by JS only on status()/sense()) ---- */
typedef struct ApRay {
    float    angle_deg;
    float    range;
    float    distance;
    float    normal_z;
    uint32_t hit;
    uint32_t raw_hit;
    uint32_t is_slope;
} ApRay; /* 28 bytes, all 4-byte aligned */

typedef struct ApEnv {
    /* Game global addresses (rebased at runtime) */
    uint8_t *g_capp;
    uint8_t *game_paused;
    uint8_t *sys_paused;
    uint8_t *fw_timer_game;
    uint8_t *g_local_player_ped;
    uint8_t *g_entity_pools;
    uint8_t *g_entity_type_comps;
    uint8_t *g_ped_comp_map;
    uint8_t *g_veh_comp_map;
    uint8_t *g_gps_mgr_ptr;
    uint8_t *g_road_net_ptr;
    uint8_t *g_waypoint_mgr;
    uint8_t *wm_vt_blipsrc_coord;
    uint8_t *g_control;

    /* Native target addresses (or fixture stand-ins) */
    void    *fn_ctrl_write;
    void    *fn_max_steer;
    void    *fn_world_probe;
    void    *fn_waypoint_set;
    void    *fn_waypoint_clear;
    void    *fn_get_velocity;

    /* Linux Wine SysV->MS x64 adapter pointers (NULL on Windows) */
    void    *tr_ctrl_write;
    void    *tr_max_steer;
    void    *tr_words;
    void    *tr_read_vel;

    /* Verified channel hashes */
    uint32_t h_throttle;
    uint32_t h_brake;
    uint32_t h_steer;
    uint32_t h_desired_steer;
    uint32_t h_handbrake;

    /* Verified component / struct offsets from PROFILE */
    uint32_t is_windows;
    uint32_t ctrl_slot;
    uint32_t ctrl_act_cnt, ctrl_act_arr, ctrl_act_stride;
    uint32_t ctrl_pend_cnt, ctrl_pend_arr, ctrl_pend_stride;
    uint32_t gps_slots_off;
    uint32_t gps_stride, gps_cnt_off, gps_pts_off, gps_nodes_off, gps_cum_off;
    uint32_t gps_active_off, gps_enabled_off, gps_dest_off, gps_state_off, gps_valid_off, gps_total_off;
    uint32_t road_speed_off, road_kind_off;
    uint32_t probe_size, probe_pos_off, probe_norm_off, probe_handle_off, probe_part_off;
    uint32_t nd_player_slot, nd_info_off, nd_ctrl_off, nd_gate_off;
    uint32_t nd_task_slot, nd_tree_off, nd_state_off;
    uint32_t off_collider, off_kinematic, off_velocity;
    uint32_t off_seats, comp_damage, comp_transport, comp_physics, ped_slot_transport;
    uint32_t act_steer_car, act_steer_car2, act_steer_boat;
    uint32_t act_accel_car, act_accel_bike, act_accel_boat;
    uint32_t act_brake_car, act_brake_bike, act_brake_boat, act_handbrake;
    uint32_t act_hash_steer_car, act_hash_steer_car2, act_hash_steer_boat;
    uint32_t act_hash_accel_car, act_hash_accel_bike, act_hash_accel_boat;
    uint32_t act_hash_brake_car, act_hash_brake_bike, act_hash_brake_boat, act_hash_handbrake;
} ApEnv;

typedef struct ApState {
    /* 16-byte aligned scratch buffers at offset 0 (guaranteed 16-byte aligned!) */
    float    buf_probe_start[4];       /* +0 */
    float    buf_probe_end[4];         /* +16 */
    uint32_t buf_probe_res[16];        /* +32 (64 B) */
    float    buf_wp_vec[4];            /* +96 */
    float    buf_vel_out[4];           /* +112 */
    uint32_t buf_val8[4];              /* +128 */

    /* Control flags & handshake (JS writes config + cmd, C processes on title thread) */
    volatile uint32_t cmd;
    volatile uint32_t cmd_seq;
    volatile uint32_t cmd_ack;
    volatile int32_t  cmd_err;         /* 0 ok, nonzero error code */
    volatile uint32_t active;
    volatile uint32_t state;
    uint32_t engine;
    uint32_t mode;
    uint32_t auto_mode;
    uint32_t style_id;                 /* 0 cautious, 1 normal, 2 fast, 3 sport */
    uint32_t takeover;
    uint32_t stop_at_target;
    uint32_t set_waypoint;
    uint32_t avoid_vehicles;
    uint32_t avoid_peds;
    uint32_t avoid_obstacles;
    uint32_t use_probes;
    uint32_t allow_unsupported;
    uint32_t has_speed_override;
    uint32_t has_max_speed;
    uint32_t has_target;
    uint32_t rays_per_frame;           /* 1..5 (default 1 for native-like speed!) */

    /* Style & tuning parameters */
    float    speed_override;
    float    max_speed;
    float    arrival_radius;
    float    follow_distance;
    float    lane_offset;
    float    style_speed_scale;
    float    style_max_speed;
    float    style_a_lat_max;
    float    style_a_comfort;
    float    style_headway;
    float    style_min_gap;
    float    style_pass_thresh;

    /* Target & entity handles */
    float    target_x, target_y, target_z;
    float    wp_cmd_x, wp_cmd_y, wp_cmd_z;
    uint32_t vehicle_handle;
    uint32_t player_handle;
    uint32_t entity_handle;
    uint32_t pending_release_handle;

    /* Runtime counters & timers */
    volatile uint32_t ticks;
    uint32_t frame_counter;
    uint32_t probe_rr_idx;
    uint32_t last_timer_ms;
    float    elapsed_sec;
    float    last_replan_sec;
    float    last_dt;
    float    last_tick_us;             /* informational */

    /* Internal controller state */
    uint32_t cached_steer_handle;
    float    cached_max_steer;
    uint32_t has_prev_pos;
    float    prev_x, prev_y, prev_z;
    float    filt_v_fwd;
    float    avoid_lat_offset;
    int32_t  pass_dir;
    float    pass_hold_timer;
    float    road_lat_left;
    float    road_lat_right;
    float    last_steer_norm;
    float    last_desired_steer;
    float    last_throttle;
    float    last_brake;
    float    last_handbrake;
    float    speed_integral;
    float    stuck_timer;
    float    reverse_timer;
    float    reverse_steer;
    uint32_t recovery_count;
    float    recovery_win_start;
    float    yield_idle_timer;
    float    arrival_hold_timer;

    /* Native DriveAssist saved state */
    uint32_t native_saved;
    float    native_orig_speed;
    uint32_t native_orig_f0;
    uint32_t native_orig_f1;

    /* Active route state (A-star / cruise / direct stored in fixed arrays; GPS read in-place) */
    uint32_t route_source;
    uint32_t route_count;
    uint32_t route_index;
    uint32_t cruise_len;
    uint32_t cruise_addrs[32];
    float    route_total_dist;
    float    route_remaining;
    float    route_cte;
    float    route_lookahead;
    float    route_max_turn_deg;
    float    route_max_kappa;
    float    route_eta;

    /* Live ego & telemetry snapshot (read by JS only on status()/sense()) */
    uint32_t ego_handle;
    int32_t  ego_veh_kind;
    uint32_t ego_is_boat;
    float    ego_x, ego_y, ego_z;
    float    ego_fx, ego_fy, ego_fz;
    float    ego_rx, ego_ry, ego_rz;
    float    ego_ux, ego_uy, ego_uz;
    float    ego_heading;
    float    ego_vx, ego_vy, ego_vz;
    float    ego_v_fwd, ego_v_lat, ego_speed_mps;
    float    ego_half_w, ego_half_l, ego_half_h, ego_wheelbase;
    float    ego_damage_frac, ego_max_steer;

    float    road_speed_limit;
    uint32_t road_nearest_addr;
    float    road_nearest_x, road_nearest_y, road_nearest_z, road_nearest_dist;
    uint32_t road_nearest_kind, road_nearest_links;

    float    spd_target;
    float    spd_lim_base, spd_lim_curve, spd_lim_arrival, spd_lim_acc, spd_lim_obs;

    uint32_t manual_active;
    float    manual_steer, manual_accel, manual_brake, manual_handbrake;

    /* Cached nearby actors */
    uint32_t nearby_veh_count, nearby_ped_count;
    uint32_t left_lane_clear, right_lane_clear;
    uint32_t has_lead_veh;
    uint32_t lead_handle;
    float    lead_dist, lead_gap, lead_lat, lead_speed, lead_closing, lead_ttc, lead_half_w;
    uint32_t has_cross_veh;
    uint32_t cross_handle;
    float    cross_gap, cross_lat, cross_ttc;
    uint32_t has_closest_ped;
    uint32_t ped_handle;
    float    ped_dist, ped_gap, ped_lat, ped_ttc;

    /* Cached lidar rays (5 forward + 2 rear) */
    uint32_t probe_active_count;
    uint32_t probe_blocked;
    float    probe_min_dist;
    ApRay    rays[5];

    /* Native DriveAssist telemetry */
    uint32_t native_valid;
    float    native_speed;
    uint32_t native_f0, native_f1, native_gate;
    int32_t  native_task_state;

    /* Control readback */
    uint32_t ctrl_valid;
    float    rb_throttle, rb_brake, rb_steer, rb_desired_steer, rb_handbrake;
    uint32_t rb_act_cnt, rb_pend_cnt;

    /* Static route buffer for road-astar / cruise / direct / entity modes (4 floats per point) */
    float    route_pts[AP_MAX_ROUTE_PTS * 4];
    float    route_spd[AP_MAX_ROUTE_PTS];
    float    route_lat_left[AP_MAX_ROUTE_PTS];
    float    route_lat_right[AP_MAX_ROUTE_PTS];
} ApState;

typedef struct ApAStarNode {
    uint32_t addr;
    float    g;
    float    x, y, z, spd;
    float    lane_w, centre_w;
    int16_t  parent;
    uint8_t  lanes_a, lanes_b;
    uint8_t  lflags;
    uint8_t  closed;
} ApAStarNode;

typedef struct ApHeapItem {
    int16_t  idx;
    int16_t  _pad;
    float    f;
} ApHeapItem;

typedef struct ApAStarScratch {
    ApAStarNode nodes[AP_ASTAR_CAP];
    ApHeapItem  heap[AP_ASTAR_CAP];
    int16_t     hash[AP_ASTAR_HASH];
    int16_t     chain[AP_MAX_ROUTE_PTS];
} ApAStarScratch;

/* All writable state lives in JS-allocated RW memory (CModule .bss is r-x).
 * Access through pointer helpers to avoid TinyCC's x86-64 PIC GOT SSE operand bug. */
extern ApEnv          ap_env_sym;
extern ApState        ap_state_sym;
extern ApAStarScratch ap_astar_sym;

static ApEnv          *ap_get_env(void)   { return &ap_env_sym; }
static ApState        *ap_get_state(void) { return &ap_state_sym; }
static ApAStarScratch *ap_get_astar(void) { return &ap_astar_sym; }

#define ap_env     (*ap_get_env())
#define ap_state   (*ap_get_state())
#define g_as_nodes (ap_get_astar()->nodes)
#define g_as_hash  (ap_get_astar()->hash)
#define g_as_heap  (ap_get_astar()->heap)
#define g_as_chain (ap_get_astar()->chain)

/* ---- Self-contained fast math (zero libm dependency on Linux, Wine & Windows) ---- */
static inline float ap_fabsf(float x) { return x < 0.0f ? -x : x; }
static inline float ap_clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
static inline float ap_minf(float a, float b) { return a < b ? a : b; }
static inline float ap_maxf(float a, float b) { return a > b ? a : b; }

static inline int ap_isfinite(float x) {
    union { float f; uint32_t u; } v;
    v.f = x;
    return (v.u & 0x7f800000u) != 0x7f800000u;
}

static inline float ap_sqrtf(float x) {
    if (x <= 0.0f) return 0.0f;
    union { float f; uint32_t u; } v;
    v.f = x;
    /* Fast IEEE bit hack seed + 3 Newton-Raphson iterations (~24-bit precision) */
    v.u = 0x5f3759dfu - (v.u >> 1);
    float inv = v.f;
    float half = 0.5f * x;
    inv = inv * (1.5f - half * inv * inv);
    inv = inv * (1.5f - half * inv * inv);
    inv = inv * (1.5f - half * inv * inv);
    return x * inv;
}

static inline float ap_hypotf(float a, float b) { return ap_sqrtf(a * a + b * b); }

static inline float ap_sinf(float x) {
    /* Range reduce to [-PI, PI] */
    int k = (int)(x * (1.0f / AP_TWO_PI) + (x >= 0.0f ? 0.5f : -0.5f));
    x -= (float)k * AP_TWO_PI;
    if (x > AP_HALF_PI) x = AP_PI - x;
    else if (x < -AP_HALF_PI) x = -AP_PI - x;
    float x2 = x * x;
    return x * (1.0f + x2 * (-0.16666667f + x2 * (0.008333331f - x2 * 0.000198409f)));
}

static inline float ap_cosf(float x) { return ap_sinf(x + AP_HALF_PI); }

static inline float ap_atanf_unit(float z) {
    /* Accurate polynomial for |z| <= 1, max error < 1e-5 rad */
    float z2 = z * z;
    return z * (0.99997726f + z2 * (-0.33262347f + z2 * (0.19354346f + z2 * (-0.11643287f + z2 * (0.05265332f - z2 * 0.01172120f)))));
}

static inline float ap_atan2f(float y, float x) {
    if (x == 0.0f) return y > 0.0f ? AP_HALF_PI : (y < 0.0f ? -AP_HALF_PI : 0.0f);
    float ax = ap_fabsf(x), ay = ap_fabsf(y);
    float a;
    if (ay <= ax) {
        a = ap_atanf_unit(y / x);
        if (x < 0.0f) a += (y >= 0.0f ? AP_PI : -AP_PI);
    } else {
        a = (y >= 0.0f ? AP_HALF_PI : -AP_HALF_PI) - ap_atanf_unit(x / y);
    }
    return a;
}

static inline float ap_acosf(float x) {
    x = ap_clampf(x, -1.0f, 1.0f);
    return ap_atan2f(ap_sqrtf(ap_maxf(0.0f, 1.0f - x * x)), x);
}

static inline float ap_decode_f16(uint16_t h) {
    uint32_t sign = ((uint32_t)(h & 0x8000u)) << 16;
    uint32_t exp  = (h >> 10) & 0x1fu;
    uint32_t frac = h & 0x3ffu;
    union { uint32_t u; float f; } out;
    if (exp == 0) {
        if (frac == 0) return 0.0f;
        /* subnormal */
        float v = (float)frac * (1.0f / 16777216.0f);
        return sign ? -v : v;
    }
    if (exp == 31) return 0.0f;
    out.u = sign | ((exp + 112u) << 23) | (frac << 13);
    return out.f;
}

/* ---- Native call wrappers (Wine SysV trampoline on Linux, direct MS x64 on Windows) ---- */
static inline void ap_call_ctrl_write(void *ctrl, uint32_t hash32, float val, uint32_t flags, uint32_t dur_ms) {
    union { float f; uint32_t u; } v;
    v.f = val;
    ap_state.buf_val8[0] = v.u;
    ap_state.buf_val8[1] = 0;
    if (ap_env.is_windows) {
        ((FnWinCtrlWrite)ap_env.fn_ctrl_write)(ctrl, ((uint64_t)hash32) << 32, ap_state.buf_val8, flags, dur_ms);
    } else {
        ((FnWineCtrlWrite)ap_env.tr_ctrl_write)(ap_env.fn_ctrl_write, ctrl, hash32, ap_state.buf_val8, flags, dur_ms);
    }
}

static inline float ap_call_max_steer(uint32_t veh_handle, uint8_t veh_kind) {
    if (!ap_env.fn_max_steer) return (veh_kind >= 9 && veh_kind <= 11) ? 0.80f : 0.65f;
    if (ap_env.is_windows) return ((FnWinMaxSteer)ap_env.fn_max_steer)(veh_handle, veh_kind);
    return ((FnWineMaxSteer)ap_env.tr_max_steer)(ap_env.fn_max_steer, veh_handle, veh_kind);
}

static inline uint32_t ap_call_words(void *fn, void *a, void *b, void *c, void *d) {
    if (ap_env.is_windows) return ((FnWinWords)fn)(a, b, c, d);
    return ((FnWineWords)ap_env.tr_words)(fn, a, b, c, d);
}

static inline void ap_call_get_vel(void *phys, float *out4) {
    if (ap_env.is_windows) ((FnWinReadVel)ap_env.fn_get_velocity)(phys, out4);
    else ((FnWineReadVel)ap_env.tr_read_vel)(ap_env.fn_get_velocity, phys, out4);
}

/* ---- Direct pointer readers (ZERO JS/View overhead!) ---- */
static inline int ap_valid_ptr(const void *p) {
    uintptr_t a = (uintptr_t)p;
    return a >= 0x10000ull && a < 0x00007fffffffffffull;
}

static inline uint8_t *ap_pool_open(uint32_t kind) {
    if (kind >= 15 || !ap_valid_ptr(ap_env.g_entity_pools)) return NULL;
    uint8_t *p = *(uint8_t **)(ap_env.g_entity_pools + (size_t)kind * 8);
    if (!ap_valid_ptr(p)) return NULL;
    uint8_t *storage = *(uint8_t **)(p + 0);
    uint32_t stride  = *(uint32_t *)(p + 8);
    uint32_t cap     = *(uint32_t *)(p + 12);
    uint8_t *words   = *(uint8_t **)(p + 40);
    uint32_t mask    = *(uint32_t *)(p + 48);
    if (!ap_valid_ptr(storage) || !ap_valid_ptr(words) || cap == 0 || cap > 0x20000u ||
        mask != 0x1ffffu || stride < 176u || stride > 0x100000u)
        return NULL;
    return p;
}

static inline uint8_t *ap_pool_resolve(uint8_t *pool, uint32_t expected_kind, uint32_t handle) {
    if (!ap_valid_ptr(pool)) return NULL;
    uint32_t idx  = handle & 0x1ffffu;
    uint32_t kind = (handle >> 17) & 31u;
    uint32_t gen  = handle >> 22;
    uint32_t cap  = *(uint32_t *)(pool + 12);
    if (kind != expected_kind || idx >= cap || idx == 0x1ffffu) return NULL;
    uint32_t *words = *(uint32_t **)(pool + 40);
    if (!ap_valid_ptr(words)) return NULL;
    uint32_t w = words[idx];
    if ((w & 0x1ffffu) != 0x1ffffu || ((w >> 17) & 1023u) != gen) return NULL;
    uint8_t *stor = *(uint8_t **)(pool + 0);
    if (!ap_valid_ptr(stor)) return NULL;
    uint8_t *ent = stor + (size_t)idx * (*(uint32_t *)(pool + 8));
    if (*(uint8_t *)(ent + 48) != (uint8_t)expected_kind || *(uint32_t *)(ent + 156) != handle) return NULL;
    return ent;
}

static inline uint8_t *ap_entity_from_ptr(uint8_t *p, uint32_t expected_kind) {
    if (!ap_valid_ptr(p)) return NULL;
    if (*(uint8_t *)(p + 48) != (uint8_t)expected_kind) return NULL;
    uint32_t h = *(uint32_t *)(p + 156);
    uint8_t *pool = ap_pool_open(expected_kind);
    uint8_t *e = ap_pool_resolve(pool, expected_kind, h);
    return (e == p) ? e : NULL;
}

static inline uint8_t *ap_component_lookup(uint8_t *ent, uint32_t ent_kind, int is_shared, uint32_t comp_id, uint32_t *out_stride) {
    if (!ap_valid_ptr(ent)) return NULL;
    uint8_t *map_base;
    if (is_shared) map_base = ap_valid_ptr(ap_env.g_entity_type_comps) ? ap_env.g_entity_type_comps + (size_t)ent_kind * 568 : NULL;
    else if (ent_kind == 3) map_base = ap_env.g_ped_comp_map;
    else if (ent_kind == 2) map_base = ap_env.g_veh_comp_map;
    else return NULL;
    if (!ap_valid_ptr(map_base)) return NULL;
    uint32_t num_slots = *(uint32_t *)(map_base + 20);
    uint16_t *indices  = *(uint16_t **)(map_base + 32);
    uint8_t  *pools    = *(uint8_t **)(map_base + 48);
    if (!num_slots || num_slots > 256 || !ap_valid_ptr(indices) || !ap_valid_ptr(pools)) return NULL;
    uint32_t slot = is_shared ? (uint32_t)*(uint8_t *)(map_base + 56 + comp_id) : comp_id;
    if (slot == 255u || slot >= num_slots) return NULL;
    uint32_t ent_idx = (*(uint32_t *)(ent + 156)) & 0x1ffffu;
    uint16_t cidx = indices[ent_idx * num_slots + slot];
    if (cidx == 0xffffu) return NULL;
    uint8_t *cbase = *(uint8_t **)(pools + (size_t)slot * 16);
    uint64_t stride = *(uint64_t *)(pools + (size_t)slot * 16 + 8);
    if (!ap_valid_ptr(cbase) || stride == 0 || stride > 0x1000000u) return NULL;
    if (out_stride) *out_stride = (uint32_t)stride;
    return cbase + (size_t)stride * cidx;
}

static inline void ap_read_pos(const uint8_t *ent, float *x, float *y, float *z) {
    *x = *(const float *)(ent + 112) + (float)(*(const int16_t *)(ent + 124)) * 32.0f;
    *y = *(const float *)(ent + 116) + (float)(*(const int16_t *)(ent + 126)) * 32.0f;
    *z = *(const float *)(ent + 120);
}

static inline uint8_t *ap_player_vehicle(uint8_t *ped) {
    uint32_t stride = 0;
    uint8_t *tc = ap_component_lookup(ped, 3, 0, ap_env.ped_slot_transport, &stride);
    if (!tc || stride < 2208) return NULL;
    if ((*(uint32_t *)(tc + 16) & 0x20u) == 0) return NULL;
    uint8_t *vp = *(uint8_t **)(tc + 2200);
    return ap_entity_from_ptr(vp, 2);
}

static inline uint8_t *ap_veh_ctrl_ptr(uint8_t *veh) {
    uint32_t stride = 0;
    uint8_t *c = ap_component_lookup(veh, 2, 0, ap_env.ctrl_slot, &stride);
    if (!c || stride < ap_env.ctrl_pend_cnt + 16u) return NULL;
    uintptr_t owner = (*(uintptr_t *)(c + 8)) & ~(uintptr_t)0xf;
    if (owner && owner != (uintptr_t)veh) return NULL;
    return c;
}

static float ap_read_ctrl_chan(const uint8_t *ctrl, uint32_t h) {
    uint32_t pc = *(const uint32_t *)(ctrl + ap_env.ctrl_pend_cnt);
    const uint8_t *pa = *(const uint8_t **)(ctrl + ap_env.ctrl_pend_arr);
    if (pc > 0 && pc <= 128 && ap_valid_ptr(pa)) {
        for (uint32_t i = 0; i < pc; ++i) {
            const uint8_t *r = pa + (size_t)i * ap_env.ctrl_pend_stride;
            if (*(const uint32_t *)r == 0 && *(const uint32_t *)(r + 4) == h && *(const uint32_t *)(r + 12) == 0)
                return *(const float *)(r + 8);
        }
    }
    uint32_t ac = *(const uint32_t *)(ctrl + ap_env.ctrl_act_cnt);
    const uint8_t *aa = *(const uint8_t **)(ctrl + ap_env.ctrl_act_arr);
    if (ac > 0 && ac <= 128 && ap_valid_ptr(aa)) {
        for (uint32_t i = 0; i < ac; ++i) {
            const uint8_t *r = aa + (size_t)i * ap_env.ctrl_act_stride;
            if (*(const uint32_t *)r == 0 && *(const uint32_t *)(r + 4) == h && ((*(const uint8_t *)(r + 14)) & 3u) != 0)
                return *(const float *)(r + 8);
        }
    }
    return 0.0f;
}

static void ap_update_ctrl_readback(const uint8_t *ctrl) {
    if (!ctrl) { ap_state.ctrl_valid = 0; return; }
    ap_state.ctrl_valid = 1;
    ap_state.rb_throttle      = ap_read_ctrl_chan(ctrl, ap_env.h_throttle);
    ap_state.rb_brake         = ap_read_ctrl_chan(ctrl, ap_env.h_brake);
    ap_state.rb_steer         = ap_read_ctrl_chan(ctrl, ap_env.h_steer);
    ap_state.rb_desired_steer = ap_read_ctrl_chan(ctrl, ap_env.h_desired_steer);
    ap_state.rb_handbrake     = ap_read_ctrl_chan(ctrl, ap_env.h_handbrake);
    ap_state.rb_act_cnt       = *(const uint32_t *)(ctrl + ap_env.ctrl_act_cnt);
    ap_state.rb_pend_cnt      = *(const uint32_t *)(ctrl + ap_env.ctrl_pend_cnt);
}

static inline void ap_write_all_controls(uint8_t *ctrl, float thr, float brk, float str, float dstr, float hbrk, uint32_t flags) {
    ap_call_ctrl_write(ctrl, ap_env.h_throttle,      thr,  flags, 0);
    ap_call_ctrl_write(ctrl, ap_env.h_brake,         brk,  flags, 0);
    ap_call_ctrl_write(ctrl, ap_env.h_steer,         str,  flags, 0);
    ap_call_ctrl_write(ctrl, ap_env.h_desired_steer, dstr, flags, 0);
    ap_call_ctrl_write(ctrl, ap_env.h_handbrake,     hbrk, flags, 0);
    ap_state.last_throttle      = thr;
    ap_state.last_brake         = brk;
    ap_state.last_steer_norm    = str;
    ap_state.last_desired_steer = dstr;
    ap_state.last_handbrake     = hbrk;
}

/* ---- Native waypoint & GPS slot readers ---- */
static int ap_read_active_waypoint(float *ox, float *oy, float *oz) {
    if (!ap_valid_ptr(ap_env.g_waypoint_mgr)) return 0;
    const uint8_t *slot = ap_env.g_waypoint_mgr + 8; /* wmWaypointMgr.slots[0] */
    const uint8_t *blip = *(const uint8_t **)(slot + 0);
    uint8_t pending = *(const uint8_t *)(slot + 38);
    if (!ap_valid_ptr(blip) && !pending) return 0;
    if (ap_valid_ptr(blip)) {
        const uint8_t *src = *(const uint8_t **)(blip + 176);
        if (ap_valid_ptr(src) && *(const uint8_t **)(src + 0) == ap_env.wm_vt_blipsrc_coord) {
            float x = *(const float *)(src + 16), y = *(const float *)(src + 20), z = *(const float *)(src + 24);
            if (ap_isfinite(x) && ap_isfinite(y) && ap_isfinite(z)) { *ox = x; *oy = y; *oz = z; return 1; }
        }
    }
    float x = *(const float *)(slot + 12), y = *(const float *)(slot + 16);
    if (ap_isfinite(x) && ap_isfinite(y)) { *ox = x; *oy = y; *oz = 0.0f; return 1; }
    return 0;
}

static inline void ap_set_waypoint_native(float x, float y, float z) {
    ap_state.buf_wp_vec[0] = x;
    ap_state.buf_wp_vec[1] = y;
    ap_state.buf_wp_vec[2] = z;
    ap_state.buf_wp_vec[3] = 0.0f;
    ap_call_words(ap_env.fn_waypoint_set, ap_env.g_waypoint_mgr, ap_state.buf_wp_vec, NULL, NULL);
}

static inline void ap_clear_waypoint_native(void) {
    ap_call_words(ap_env.fn_waypoint_clear, ap_env.g_waypoint_mgr, NULL, NULL, NULL);
}

static const uint8_t *ap_gps_slot0_active(int32_t *out_count, float *dx, float *dy, float *dz, float *out_total) {
    if (!ap_valid_ptr(ap_env.g_gps_mgr_ptr)) return NULL;
    const uint8_t *mgr = *(const uint8_t **)ap_env.g_gps_mgr_ptr;
    if (!ap_valid_ptr(mgr)) return NULL;
    const uint8_t *slots = *(const uint8_t **)(mgr + ap_env.gps_slots_off);
    if (!ap_valid_ptr(slots)) return NULL;
    const uint8_t *s = slots; /* slot 0 */
    int32_t cnt = *(const int32_t *)(s + ap_env.gps_cnt_off);
    uint8_t act = *(const uint8_t *)(s + ap_env.gps_active_off);
    uint8_t ena = *(const uint8_t *)(s + ap_env.gps_enabled_off);
    uint8_t st  = *(const uint8_t *)(s + ap_env.gps_state_off);
    uint8_t val = *(const uint8_t *)(s + ap_env.gps_valid_off);
    if (!act || !ena || (val & 1u) == 0 || st != 2 || cnt < 2 || cnt > AP_MAX_GPS_POINTS) return NULL;
    float gx = *(const float *)(s + ap_env.gps_dest_off);
    float gy = *(const float *)(s + ap_env.gps_dest_off + 4);
    float gz = *(const float *)(s + ap_env.gps_dest_off + 8);
    if (!ap_isfinite(gx) || !ap_isfinite(gy)) {
        const float *last = (const float *)(s + ap_env.gps_pts_off + (size_t)(cnt - 1) * 16);
        gx = last[0]; gy = last[1]; gz = last[2];
    }
    if (out_count) *out_count = cnt;
    if (dx) *dx = gx;
    if (dy) *dy = gy;
    if (dz) *dz = ap_isfinite(gz) ? gz : 0.0f;
    if (out_total) {
        float t = *(const float *)(s + ap_env.gps_total_off);
        *out_total = ap_isfinite(t) ? t : 0.0f;
    }
    return s;
}

/* ---- Road network direct C readers, bounded A*, and cruise horizon ---- */
typedef struct {
    uint32_t addr;
    float    x, y, z;
    float    speed_limit;
    uint16_t first_link;
    uint8_t  kind;
    uint8_t  link_count;
    const uint8_t *links_ptr;
} ApRoadNode;

static inline const uint8_t *ap_road_net(void) {
    if (!ap_valid_ptr(ap_env.g_road_net_ptr)) return NULL;
    const uint8_t *net = *(const uint8_t **)ap_env.g_road_net_ptr;
    return ap_valid_ptr(net) ? net : NULL;
}

static inline float ap_road_node_speed(const uint8_t *np, uint8_t kind) {
    float s = ap_decode_f16(*(const uint16_t *)(np + ap_env.road_speed_off));
    if (ap_isfinite(s) && s >= 2.5f && s <= 85.0f) return s;
    return (kind == 5) ? 31.0f : 16.0f;
}

static inline int ap_node_is_vehicle_road(const uint8_t *np) {
    /* Verified against sub_140BBED00 (+12 & 0x40), sub_140272090 (+12 & 0x10),
     * navigation.h (+16 & 0x8020 search-excluded, +43 kind 2/3/4 = water/ped/off-road). */
    if ((*(const uint16_t *)(np + 16) & 0x8020u) != 0) return 0;
    if ((*(const uint8_t *)(np + 12) & 0x50u) != 0) return 0;
    uint8_t kind = *(const uint8_t *)(np + ap_env.road_kind_off);
    if (kind == 2u || kind == 3u || kind == 4u) return 0;
    return 1;
}

static inline int ap_link_is_drivable(const uint8_t *lp) {
    /* Verified against sub_141C87D00: skip disabled (+20 & 0x40) and zero forward vehicle lanes (+27 == 0).
     * Eliminates pedestrian park footpaths (lanes_b == 0) and wrong-way one-way links. */
    if ((*(const uint8_t *)(lp + 20) & 0x40u) != 0) return 0;
    if (*(const uint8_t *)(lp + 27) == 0) return 0;
    return 1;
}

static inline void ap_compute_lane_geom(float lw, float cw, uint8_t la, uint8_t lb, uint8_t lflags,
                                        float lane_frac, float ego_hw,
                                        float *out_shift, float *out_lat_l, float *out_lat_r) {
    /* Exact pavement width & lane layout verified against sub_14501B690 & sub_14000BF60 */
    if (!ap_isfinite(lw) || lw < 2.2f || lw > 12.0f) lw = 3.5f;
    if (!ap_isfinite(cw) || cw < 0.0f || cw > 16.0f) cw = 0.0f;
    float margin = ego_hw + 0.35f;
    if ((lflags & 0x20u) != 0 || (la == 0 && lb == 0)) {
        float half = lw * 0.5f;
        *out_shift = 0.0f;
        *out_lat_l = ap_maxf(0.0f, half - margin);
        *out_lat_r = ap_maxf(0.0f, half - margin);
        return;
    }
    if (la > 0 && lb > 0) {
        float right_edge = cw * 0.5f + (float)lb * lw;
        float left_pass_edge = (lb > 1)
            ? (cw * 0.5f)
            : -(cw * 0.5f + (float)la * lw);
        float sh = cw * 0.5f + ((float)lb - 1.0f + ap_clampf(lane_frac, 0.25f, 0.75f)) * lw;
        sh = ap_clampf(sh, 0.0f, ap_maxf(0.0f, right_edge - margin));
        *out_shift = sh;
        *out_lat_r = ap_maxf(0.0f, (right_edge - sh) - margin);
        *out_lat_l = ap_clampf((sh - left_pass_edge) - margin, 0.0f, 5.0f);
    } else {
        uint8_t n = lb > 0 ? lb : la;
        float half = 0.5f * (float)n * lw;
        float sh = (n > 1) ? (half - (1.0f - ap_clampf(lane_frac, 0.25f, 0.75f)) * lw) : 0.0f;
        sh = ap_clampf(sh, -(half - margin), half - margin);
        *out_shift = sh;
        *out_lat_r = ap_maxf(0.0f, (half - sh) - margin);
        *out_lat_l = ap_clampf((sh + half) - margin, 0.0f, 5.0f);
    }
}

static int ap_read_road_node(const uint8_t *net, uint32_t addr, ApRoadNode *out) {
    uint32_t reg_id = addr & 0xffffu;
    uint32_t idx    = addr >> 16;
    if (!ap_valid_ptr(net) || reg_id > 4799u) return 0;
    const uint8_t *reg = *(const uint8_t **)(net + 3120 + (size_t)reg_id * 8);
    if (!ap_valid_ptr(reg)) return 0;
    uint16_t ncnt = *(const uint16_t *)(reg + 8);
    const uint8_t *nodes = *(const uint8_t **)(reg + 0);
    if (idx >= ncnt || !ap_valid_ptr(nodes)) return 0;
    const uint8_t *np = nodes + (size_t)idx * 52;
    if (*(const uint32_t *)(np + 20) != addr) return 0;
    uint8_t kind = *(const uint8_t *)(np + ap_env.road_kind_off);
    const uint8_t *links = *(const uint8_t **)(reg + 16);
    out->addr        = addr;
    out->x           = *(const float *)(np + 0);
    out->y           = *(const float *)(np + 4);
    out->z           = *(const float *)(np + 8);
    out->first_link  = *(const uint16_t *)(np + 38);
    out->kind        = kind;
    out->link_count  = *(const uint8_t *)(np + 44);
    out->speed_limit = ap_road_node_speed(np, kind);
    out->links_ptr   = ap_valid_ptr(links) ? links : NULL;
    return 1;
}

static int ap_read_vehicle_road_node(const uint8_t *net, uint32_t addr, ApRoadNode *out) {
    uint32_t reg_id = addr & 0xffffu;
    uint32_t idx    = addr >> 16;
    if (!ap_valid_ptr(net) || reg_id > 4799u) return 0;
    const uint8_t *reg = *(const uint8_t **)(net + 3120 + (size_t)reg_id * 8);
    if (!ap_valid_ptr(reg)) return 0;
    uint16_t ncnt = *(const uint16_t *)(reg + 8);
    const uint8_t *nodes = *(const uint8_t **)(reg + 0);
    if (idx >= ncnt || !ap_valid_ptr(nodes)) return 0;
    const uint8_t *np = nodes + (size_t)idx * 52;
    if (*(const uint32_t *)(np + 20) != addr) return 0;
    if (!ap_node_is_vehicle_road(np)) return 0;
    uint8_t kind = *(const uint8_t *)(np + ap_env.road_kind_off);
    const uint8_t *links = *(const uint8_t **)(reg + 16);
    out->addr        = addr;
    out->x           = *(const float *)(np + 0);
    out->y           = *(const float *)(np + 4);
    out->z           = *(const float *)(np + 8);
    out->first_link  = *(const uint16_t *)(np + 38);
    out->kind        = kind;
    out->link_count  = *(const uint8_t *)(np + 44);
    out->speed_limit = ap_road_node_speed(np, kind);
    out->links_ptr   = ap_valid_ptr(links) ? links : NULL;
    return 1;
}

static int ap_find_nearest_road_node(float px, float py, float pz, int use_hdg, float fwd_x, float fwd_y,
                                     int require_outgoing, float max_dist, ApRoadNode *out, float *out_dist) {
    const uint8_t *net = ap_road_net();
    if (!net) return 0;
    int rx0 = (int)(px * (1.0f / 512.0f) + 30.0f);
    int ry0 = (int)(py * (1.0f / 512.0f) + 40.0f);
    if (rx0 < 0) rx0 = 0; else if (rx0 > 59) rx0 = 59;
    if (ry0 < 0) ry0 = 0; else if (ry0 > 79) ry0 = 79;
    float max_d2 = max_dist * max_dist;
    float best_score = 1e30f;
    float best_d2 = 0.0f;
    int found = 0;
    for (int dy = -1; dy <= 1; ++dy) {
        int ry = ry0 + dy;
        if (ry < 0 || ry > 79) continue;
        for (int dx = -1; dx <= 1; ++dx) {
            int rx = rx0 + dx;
            if (rx < 0 || rx > 59) continue;
            uint32_t reg_id = (uint32_t)(rx + 60 * ry);
            const uint8_t *reg = *(const uint8_t **)(net + 3120 + (size_t)reg_id * 8);
            if (!ap_valid_ptr(reg)) continue;
            uint16_t ncnt = *(const uint16_t *)(reg + 8);
            const uint8_t *nodes = *(const uint8_t **)(reg + 0);
            const uint8_t *links = *(const uint8_t **)(reg + 16);
            if (!ap_valid_ptr(nodes) || ncnt == 0) continue;
            if (!ap_valid_ptr(links)) links = NULL;
            uint32_t lim = ncnt > 4096 ? 4096 : ncnt;
            for (uint32_t i = 0; i < lim; ++i) {
                const uint8_t *np = nodes + (size_t)i * 52;
                if (!ap_node_is_vehicle_road(np)) continue;
                float nx = *(const float *)(np + 0), ny = *(const float *)(np + 4), nz = *(const float *)(np + 8);
                float ex = nx - px, ey = ny - py, ez = nz - pz;
                if (ap_fabsf(ez) > 12.0f) continue;
                float d2 = ex * ex + ey * ey;
                if (d2 > max_d2 || !ap_isfinite(d2)) continue;
                uint8_t lc = *(const uint8_t *)(np + 44);
                uint16_t fl = *(const uint16_t *)(np + 38);
                int drivable_links = 0;
                int main_links = 0;
                float bdot = -1.0f;
                if (links && lc > 0 && lc <= 16) {
                    for (uint8_t j = 0; j < lc; ++j) {
                        const uint8_t *lp = links + (size_t)(fl + j) * 32;
                        if (!ap_link_is_drivable(lp)) continue;
                        ApRoadNode tgt;
                        if (!ap_read_vehicle_road_node(net, *(const uint32_t *)(lp + 4), &tgt)) continue;
                        ++drivable_links;
                        uint8_t lf = *(const uint8_t *)(lp + 20);
                        if ((lf & 0x04u) == 0) ++main_links;
                        if (use_hdg) {
                            float lx = tgt.x - nx, ly = tgt.y - ny;
                            float ll = ap_hypotf(lx, ly);
                            if (ll > 0.5f) {
                                float dot = (lx * fwd_x + ly * fwd_y) / ll;
                                if ((lf & 0x04u) != 0) dot -= 0.25f;
                                if (dot > bdot) bdot = dot;
                            }
                        }
                    }
                }
                if (require_outgoing && drivable_links == 0) continue;
                float score = d2 + ez * ez * 16.0f;
                if (require_outgoing && main_links == 0) score += 200.0f;
                if (use_hdg && bdot > -1.0f) score += (1.0f - bdot) * 140.0f;
                if (score < best_score) {
                    best_score = score;
                    best_d2 = d2;
                    found = 1;
                    uint8_t kind = *(const uint8_t *)(np + ap_env.road_kind_off);
                    out->addr        = *(const uint32_t *)(np + 20);
                    out->x           = nx;
                    out->y           = ny;
                    out->z           = nz;
                    out->first_link  = fl;
                    out->kind        = kind;
                    out->link_count  = lc;
                    out->speed_limit = ap_road_node_speed(np, kind);
                    out->links_ptr   = links;
                }
            }
        }
    }
    if (found && out_dist) *out_dist = ap_sqrtf(best_d2);
    return found;
}

/* Scratch A* tables live in ap_astar_sym (RW JS-allocated memory; zero stack bloat, zero malloc!) */

static int16_t ap_as_find(uint32_t addr, int *count) {
    uint32_t h = ((addr * 2654435761u) >> 22) & (AP_ASTAR_HASH - 1u);
    for (uint32_t step = 0; step < AP_ASTAR_HASH; ++step) {
        uint32_t s = (h + step) & (AP_ASTAR_HASH - 1u);
        int16_t idx = g_as_hash[s];
        if (idx < 0) return -1;
        if (g_as_nodes[idx].addr == addr) return idx;
    }
    (void)count;
    return -1;
}

static int16_t ap_as_insert(uint32_t addr, const ApRoadNode *rn, int *count) {
    if (*count >= AP_ASTAR_CAP) return -1;
    uint32_t h = ((addr * 2654435761u) >> 22) & (AP_ASTAR_HASH - 1u);
    for (uint32_t step = 0; step < AP_ASTAR_HASH; ++step) {
        uint32_t s = (h + step) & (AP_ASTAR_HASH - 1u);
        if (g_as_hash[s] < 0) {
            int16_t idx = (int16_t)(*count)++;
            g_as_hash[s] = idx;
            ApAStarNode *n = &g_as_nodes[idx];
            n->addr = addr; n->g = 1e30f; n->parent = -1; n->closed = 0;
            n->x = rn->x; n->y = rn->y; n->z = rn->z; n->spd = rn->speed_limit;
            n->lane_w = 3.5f; n->centre_w = 0.0f; n->lanes_a = 0; n->lanes_b = 0; n->lflags = 0;
            return idx;
        }
    }
    return -1;
}

static void ap_heap_push(int *sz, int16_t idx, float f) {
    if (*sz >= AP_ASTAR_CAP) return;
    int i = (*sz)++;
    g_as_heap[i].idx = idx; g_as_heap[i].f = f;
    while (i > 0) {
        int p = (i - 1) >> 1;
        if (g_as_heap[p].f <= g_as_heap[i].f) break;
        ApHeapItem t = g_as_heap[p]; g_as_heap[p] = g_as_heap[i]; g_as_heap[i] = t;
        i = p;
    }
}

static int16_t ap_heap_pop(int *sz) {
    int16_t top = g_as_heap[0].idx;
    int n = --(*sz);
    if (n > 0) {
        g_as_heap[0] = g_as_heap[n];
        int i = 0;
        for (;;) {
            int l = i * 2 + 1, r = l + 1, s = i;
            if (l < n && g_as_heap[l].f < g_as_heap[s].f) s = l;
            if (r < n && g_as_heap[r].f < g_as_heap[s].f) s = r;
            if (s == i) break;
            ApHeapItem t = g_as_heap[i]; g_as_heap[i] = g_as_heap[s]; g_as_heap[s] = t;
            i = s;
        }
    }
    return top;
}

static inline void ap_set_route_pt(uint32_t i, float x, float y, float z, float spd, float lat_l, float lat_r) {
    ap_state.route_pts[i * 4 + 0] = x;
    ap_state.route_pts[i * 4 + 1] = y;
    ap_state.route_pts[i * 4 + 2] = z;
    ap_state.route_pts[i * 4 + 3] = 0.0f;
    ap_state.route_spd[i] = spd;
    ap_state.route_lat_left[i]  = lat_l;
    ap_state.route_lat_right[i] = lat_r;
}

static int ap_plan_road_astar(float sx, float sy, float sz, float fwd_x, float fwd_y,
                              float gx, float gy, float gz, float lane_frac) {
    const uint8_t *net = ap_road_net();
    if (!net) return 0;
    ApRoadNode sn, gn;
    if (!ap_find_nearest_road_node(sx, sy, sz, 1, fwd_x, fwd_y, 1, 95.0f, &sn, NULL)) return 0;
    if (!ap_find_nearest_road_node(gx, gy, gz, 0, 0.0f, 0.0f, 0, 140.0f, &gn, NULL)) return 0;
    if (sn.addr == gn.addr) {
        ap_set_route_pt(0, sn.x, sn.y, sn.z, sn.speed_limit, 2.5f, 0.6f);
        ap_set_route_pt(1, gx, gy, gz, sn.speed_limit, 2.5f, 0.6f);
        ap_state.route_count = 2;
        ap_state.route_total_dist = ap_hypotf(gx - sn.x, gy - sn.y);
        return 1;
    }
    for (int i = 0; i < AP_ASTAR_HASH; ++i) g_as_hash[i] = -1;
    int node_cnt = 0, heap_sz = 0;
    int16_t sidx = ap_as_insert(sn.addr, &sn, &node_cnt);
    if (sidx < 0) return 0;
    g_as_nodes[sidx].g = 0.0f;
    float best_h = ap_hypotf(gn.x - sn.x, gn.y - sn.y);
    int16_t best_idx = sidx;
    int reached = 0;
    ap_heap_push(&heap_sz, sidx, best_h);

    while (heap_sz > 0 && node_cnt < AP_ASTAR_CAP - 16) {
        int16_t ci = ap_heap_pop(&heap_sz);
        ApAStarNode *cn = &g_as_nodes[ci];
        if (cn->closed) continue;
        cn->closed = 1;
        if (cn->addr == gn.addr) { reached = 1; best_idx = ci; break; }
        float ch = ap_hypotf(gn.x - cn->x, gn.y - cn->y);
        if (ch < best_h) { best_h = ch; best_idx = ci; }
        ApRoadNode crn;
        if (!ap_read_road_node(net, cn->addr, &crn) || !crn.links_ptr) continue;
        uint8_t lc = crn.link_count > 16 ? 16 : crn.link_count;
        for (uint8_t j = 0; j < lc; ++j) {
            const uint8_t *lp = crn.links_ptr + (size_t)(crn.first_link + j) * 32;
            if (!ap_link_is_drivable(lp)) continue;
            uint32_t taddr = *(const uint32_t *)(lp + 4);
            if ((taddr & 0xffffu) > 4799u) continue;
            int16_t ti = ap_as_find(taddr, &node_cnt);
            ApRoadNode trn;
            if (ti < 0) {
                if (!ap_read_vehicle_road_node(net, taddr, &trn)) continue;
                ti = ap_as_insert(taddr, &trn, &node_cnt);
                if (ti < 0) continue;
            }
            if (g_as_nodes[ti].closed) continue;
            float seg = ap_hypotf(g_as_nodes[ti].x - cn->x, g_as_nodes[ti].y - cn->y);
            if (seg <= 0.1f || seg > 400.0f) continue;
            uint8_t lf = *(const uint8_t *)(lp + 20);
            float cost = (lf & 0x04u) ? (seg * 1.6f) : seg;
            float ng = cn->g + cost;
            if (ng < g_as_nodes[ti].g) {
                g_as_nodes[ti].g = ng;
                g_as_nodes[ti].parent = ci;
                float lw = *(const float *)(lp + 8), cw = *(const float *)(lp + 12);
                g_as_nodes[ti].lane_w   = (ap_isfinite(lw) && lw > 0.0f && lw < 16.0f) ? lw : 3.5f;
                g_as_nodes[ti].centre_w = (ap_isfinite(cw) && cw >= 0.0f && cw < 20.0f) ? cw : 0.0f;
                g_as_nodes[ti].lanes_a  = *(const uint8_t *)(lp + 26);
                g_as_nodes[ti].lanes_b  = *(const uint8_t *)(lp + 27);
                g_as_nodes[ti].lflags   = lf;
                ap_heap_push(&heap_sz, ti, ng + ap_hypotf(gn.x - g_as_nodes[ti].x, gn.y - g_as_nodes[ti].y));
            }
        }
    }

    int clen = 0;
    for (int16_t k = best_idx; k >= 0 && clen < AP_MAX_ROUTE_PTS - 2; k = g_as_nodes[k].parent)
        g_as_chain[clen++] = k;
    if (clen < 2 && !reached) return 0;

    /* Reverse chain into ap_state.route_pts with exact right-hand lane & paved corridor bounds */
    uint32_t out_n = 0;
    float ego_hw = ap_state.ego_half_w > 0.4f ? ap_state.ego_half_w : 1.05f;
    for (int i = clen - 1; i >= 0; --i) {
        const ApAStarNode *n = &g_as_nodes[g_as_chain[i]];
        const ApAStarNode *nxt = (i > 0) ? &g_as_nodes[g_as_chain[i - 1]] : NULL;
        const ApAStarNode *prv = (i < clen - 1) ? &g_as_nodes[g_as_chain[i + 1]] : NULL;
        float ox = 0.0f, oy = 0.0f, sh = 0.0f, ll = 2.5f, lr = 0.5f;
        const ApAStarNode *ln = nxt ? nxt : n;
        ap_compute_lane_geom(ln->lane_w, ln->centre_w, ln->lanes_a, ln->lanes_b, ln->lflags,
                             lane_frac, ego_hw, &sh, &ll, &lr);
        if (lane_frac > 0.0f && sh != 0.0f) {
            const ApAStarNode *a = nxt ? n : prv;
            const ApAStarNode *b = nxt ? nxt : n;
            if (a && b) {
                float dx = b->x - a->x, dy = b->y - a->y, len = ap_hypotf(dx, dy);
                if (len > 0.5f) { ox = (dy / len) * sh; oy = (-dx / len) * sh; }
            }
        }
        ap_set_route_pt(out_n, n->x + ox, n->y + oy, n->z, n->spd, ll, lr);
        ++out_n;
    }
    if (reached && out_n < AP_MAX_ROUTE_PTS) {
        float lx = ap_state.route_pts[(out_n - 1) * 4 + 0], ly = ap_state.route_pts[(out_n - 1) * 4 + 1];
        if (ap_hypotf(gx - lx, gy - ly) > 4.0f) {
            ap_set_route_pt(out_n, gx, gy, gz, ap_state.route_spd[out_n - 1],
                            ap_state.route_lat_left[out_n - 1], ap_state.route_lat_right[out_n - 1]);
            ++out_n;
        }
    }
    float total = 0.0f;
    for (uint32_t i = 1; i < out_n; ++i)
        total += ap_hypotf(ap_state.route_pts[i * 4 + 0] - ap_state.route_pts[(i - 1) * 4 + 0],
                           ap_state.route_pts[i * 4 + 1] - ap_state.route_pts[(i - 1) * 4 + 1]);
    ap_state.route_count = out_n;
    ap_state.route_total_dist = total;
    return out_n >= 2;
}

static int ap_node_has_forward_exit(const uint8_t *net, const ApRoadNode *rn, uint32_t prev_addr, float ux, float uy) {
    if (!rn->links_ptr || rn->link_count == 0) return 0;
    uint8_t lc = rn->link_count > 16 ? 16 : rn->link_count;
    for (uint8_t j = 0; j < lc; ++j) {
        const uint8_t *lp = rn->links_ptr + (size_t)(rn->first_link + j) * 32;
        if (!ap_link_is_drivable(lp)) continue;
        uint32_t ta = *(const uint32_t *)(lp + 4);
        if (ta == prev_addr) continue;
        ApRoadNode nxt;
        if (!ap_read_vehicle_road_node(net, ta, &nxt)) continue;
        float dx = nxt.x - rn->x, dy = nxt.y - rn->y, dl = ap_hypotf(dx, dy);
        if (dl > 1.0f && (dx * ux + dy * uy) / dl > -0.35f) return 1;
    }
    return 0;
}

static int ap_find_link_meta(const ApRoadNode *from, uint32_t to_addr,
                             float *lw, float *cw, uint8_t *la, uint8_t *lb, uint8_t *lf) {
    if (!from->links_ptr || from->link_count == 0) return 0;
    uint8_t lc = from->link_count > 16 ? 16 : from->link_count;
    for (uint8_t j = 0; j < lc; ++j) {
        const uint8_t *lp = from->links_ptr + (size_t)(from->first_link + j) * 32;
        if (*(const uint32_t *)(lp + 4) == to_addr) {
            float flw = *(const float *)(lp + 8), fcw = *(const float *)(lp + 12);
            *lw = (ap_isfinite(flw) && flw > 0.0f && flw < 16.0f) ? flw : 3.5f;
            *cw = (ap_isfinite(fcw) && fcw >= 0.0f && fcw < 20.0f) ? fcw : 0.0f;
            *la = *(const uint8_t *)(lp + 26);
            *lb = *(const uint8_t *)(lp + 27);
            *lf = *(const uint8_t *)(lp + 20);
            return 1;
        }
    }
    return 0;
}

/* Rolling street-hugging cruise horizon: shifts remaining chain forward and APPENDS new street nodes
 * without ever discarding the road currently under the car! */
static int ap_build_cruise_horizon(float px, float py, float pz, float fwd_x, float fwd_y, float lane_frac, int force_reset) {
    const uint8_t *net = ap_road_net();
    if (!net) return 0;

    uint32_t chain[32];
    float raw_x[32], raw_y[32], raw_z[32], raw_s[32], lw_arr[32], cw_arr[32];
    uint8_t la_arr[32], lb_arr[32], lf_arr[32];
    int n = 0;
    float accum = 0.0f;
    ApRoadNode cur;

    /* Preserve the current road chain starting at route_index when already cruising on-road */
    if (!force_reset && ap_state.route_source == AP_ROUTE_CRUISE && ap_state.cruise_len >= 2u &&
        ap_state.route_index < ap_state.cruise_len - 1u) {
        uint32_t start_i = ap_state.route_index;
        int valid = 1;
        for (uint32_t i = start_i; i < ap_state.cruise_len && n < 24; ++i) {
            ApRoadNode rn;
            if (!ap_read_vehicle_road_node(net, ap_state.cruise_addrs[i], &rn)) { valid = 0; break; }
            chain[n] = rn.addr;
            raw_x[n] = rn.x; raw_y[n] = rn.y; raw_z[n] = rn.z; raw_s[n] = rn.speed_limit;
            lw_arr[n] = 3.5f; cw_arr[n] = 0.0f; la_arr[n] = 1; lb_arr[n] = 1; lf_arr[n] = 0;
            if (n > 0) {
                accum += ap_hypotf(rn.x - raw_x[n - 1], rn.y - raw_y[n - 1]);
                ap_find_link_meta(&cur, rn.addr, &lw_arr[n], &cw_arr[n], &la_arr[n], &lb_arr[n], &lf_arr[n]);
            }
            cur = rn;
            ++n;
        }
        if (!valid || n < 2) { n = 0; accum = 0.0f; }
    }

    if (n == 0) {
        if (!ap_find_nearest_road_node(px, py, pz, 1, fwd_x, fwd_y, 1, 95.0f, &cur, NULL)) return 0;
        chain[0] = cur.addr;
        raw_x[0] = cur.x; raw_y[0] = cur.y; raw_z[0] = cur.z; raw_s[0] = cur.speed_limit;
        lw_arr[0] = 3.5f; cw_arr[0] = 0.0f; la_arr[0] = 1; lb_arr[0] = 1; lf_arr[0] = 0;
        n = 1;
    }

    float prev_x = (n >= 2) ? raw_x[n - 2] : (cur.x - fwd_x);
    float prev_y = (n >= 2) ? raw_y[n - 2] : (cur.y - fwd_y);

    for (int step = 0; step < 24 && accum < 280.0f && n < 26; ++step) {
        float vx = cur.x - prev_x, vy = cur.y - prev_y;
        float vl = ap_hypotf(vx, vy);
        if (vl < 1e-4f) { vx = fwd_x; vy = fwd_y; vl = 1.0f; }
        float ux = vx / vl, uy = vy / vl;
        ApRoadNode best;
        int found = 0;
        float best_score = -1e30f;
        float blw = 3.5f, bcw = 0.0f;
        uint8_t bla = 1, blb = 1, blf = 0;
        if (cur.links_ptr) {
            uint8_t lc = cur.link_count > 16 ? 16 : cur.link_count;
            for (uint8_t j = 0; j < lc; ++j) {
                const uint8_t *lp = cur.links_ptr + (size_t)(cur.first_link + j) * 32;
                if (!ap_link_is_drivable(lp)) continue;
                uint32_t taddr = *(const uint32_t *)(lp + 4);
                int dup = 0;
                for (int k = 0; k < n; ++k) if (chain[k] == taddr) { dup = 1; break; }
                if (dup) continue;
                ApRoadNode nxt;
                if (!ap_read_vehicle_road_node(net, taddr, &nxt)) continue;
                if (ap_fabsf(nxt.z - cur.z) > 14.0f) continue;
                float dx = nxt.x - cur.x, dy = nxt.y - cur.y, dl = ap_hypotf(dx, dy);
                if (dl < 1.0f || dl > 350.0f) continue;
                float dot = (dx * ux + dy * uy) / dl;
                if (dot < -0.25f) continue;
                uint8_t lf = *(const uint8_t *)(lp + 20);
                uint8_t la = *(const uint8_t *)(lp + 26);
                uint8_t lb = *(const uint8_t *)(lp + 27);
                float sc = dot;
                if (nxt.kind == cur.kind) sc += 0.22f;
                if ((lf & 0x04u) != 0) sc -= 0.75f; /* avoid alleys/driveways/parking shortcuts */
                if (lb >= 2u) sc += 0.15f;           /* prefer main multi-lane avenues */
                if (!ap_node_has_forward_exit(net, &nxt, cur.addr, dx / dl, dy / dl))
                    sc -= 1.20f;                     /* avoid cul-de-sacs / dead ends */
                if (sc > best_score) {
                    best_score = sc; best = nxt; found = 1;
                    float lw = *(const float *)(lp + 8), cw = *(const float *)(lp + 12);
                    blw = (ap_isfinite(lw) && lw > 0.0f && lw < 16.0f) ? lw : 3.5f;
                    bcw = (ap_isfinite(cw) && cw >= 0.0f && cw < 20.0f) ? cw : 0.0f;
                    bla = la; blb = lb; blf = lf;
                }
            }
        }
        if (!found) break;
        accum += ap_hypotf(best.x - cur.x, best.y - cur.y);
        prev_x = cur.x; prev_y = cur.y;
        cur = best;
        chain[n] = cur.addr;
        raw_x[n] = cur.x; raw_y[n] = cur.y; raw_z[n] = cur.z; raw_s[n] = cur.speed_limit;
        lw_arr[n] = blw; cw_arr[n] = bcw; la_arr[n] = bla; lb_arr[n] = blb; lf_arr[n] = blf;
        ++n;
    }
    if (n < 2) return 0;

    ap_state.cruise_len = (uint32_t)n;
    for (int i = 0; i < n; ++i) ap_state.cruise_addrs[i] = chain[i];

    float ego_hw = ap_state.ego_half_w > 0.4f ? ap_state.ego_half_w : 1.05f;
    for (int i = 0; i < n; ++i) {
        float ox = 0.0f, oy = 0.0f, sh = 0.0f, ll = 2.5f, lr = 0.5f;
        int li = (i < n - 1) ? i + 1 : i;
        ap_compute_lane_geom(lw_arr[li], cw_arr[li], la_arr[li], lb_arr[li], lf_arr[li],
                             lane_frac, ego_hw, &sh, &ll, &lr);
        if (lane_frac > 0.0f && sh != 0.0f) {
            int ia = (i < n - 1) ? i : i - 1;
            int ib = (i < n - 1) ? i + 1 : i;
            float dx = raw_x[ib] - raw_x[ia], dy = raw_y[ib] - raw_y[ia], len = ap_hypotf(dx, dy);
            if (len > 0.5f) { ox = (dy / len) * sh; oy = (-dx / len) * sh; }
        }
        ap_set_route_pt((uint32_t)i, raw_x[i] + ox, raw_y[i] + oy, raw_z[i], raw_s[i], ll, lr);
    }
    ap_state.route_count = (uint32_t)n;
    ap_state.route_total_dist = accum;
    return 1;
}

/* ---- Direct C manual player input reader (SC_G_CONTROL) ---- */
static float ap_read_action_val(uint32_t id, uint32_t expected_hash) {
    const uint8_t *ctrl = ap_env.g_control;
    if (!ap_valid_ptr(ctrl) || id >= 857u) return 0.0f;
    uint8_t cur_gen = *(const uint8_t *)(ctrl + 10821);
    const uint8_t *hptr = ctrl + 10832 + (size_t)id * 4;
    uint16_t rec_idx = *(const uint16_t *)(hptr + 0);
    uint8_t  rec_gen = *(const uint8_t *)(hptr + 2);
    if (!rec_idx || rec_gen != cur_gen) return 0.0f;
    const uint8_t *recs = *(const uint8_t **)(ctrl + 776);
    if (!ap_valid_ptr(recs)) return 0.0f;
    const uint8_t *rec = recs + (size_t)rec_idx * 352;
    if ((*(const uint8_t *)(rec + 344) & 2u) == 0 || *(const uint32_t *)(rec + 296) != expected_hash) return 0.0f;
    uint32_t cap = *(const uint32_t *)(rec + 208);
    uint32_t cnt = *(const uint32_t *)(rec + 212);
    const uint8_t *vptr = *(const uint8_t **)(rec + 216);
    if (cnt == 0 || cnt > cap || cnt > 16 || !ap_valid_ptr(vptr)) return 0.0f;
    float peak = 0.0f;
    for (uint32_t i = 0; i < cnt; ++i) {
        float v = *(const float *)(vptr + (size_t)i * 48 + 4);
        if (ap_fabsf(v) > ap_fabsf(peak)) peak = v;
    }
    return peak;
}

static void ap_read_manual_input(int is_boat) {
    float s = is_boat
        ? ap_read_action_val(ap_env.act_steer_boat, ap_env.act_hash_steer_boat)
        : ap_read_action_val(ap_env.act_steer_car, ap_env.act_hash_steer_car);
    if (s == 0.0f) s = ap_read_action_val(ap_env.act_steer_car2, ap_env.act_hash_steer_car2);
    float a = is_boat
        ? ap_read_action_val(ap_env.act_accel_boat, ap_env.act_hash_accel_boat)
        : ap_read_action_val(ap_env.act_accel_car, ap_env.act_hash_accel_car);
    if (a == 0.0f) a = ap_read_action_val(ap_env.act_accel_bike, ap_env.act_hash_accel_bike);
    float b = is_boat
        ? ap_read_action_val(ap_env.act_brake_boat, ap_env.act_hash_brake_boat)
        : ap_read_action_val(ap_env.act_brake_car, ap_env.act_hash_brake_car);
    if (b == 0.0f) b = ap_read_action_val(ap_env.act_brake_bike, ap_env.act_hash_brake_bike);
    float hb = ap_read_action_val(ap_env.act_handbrake, ap_env.act_hash_handbrake);
    ap_state.manual_steer     = s;
    ap_state.manual_accel     = a;
    ap_state.manual_brake     = b;
    ap_state.manual_handbrake = hb;
    ap_state.manual_active    = (ap_fabsf(s) > 0.25f || ap_fabsf(a) > 0.25f || ap_fabsf(b) > 0.25f || ap_fabsf(hb) > 0.35f) ? 1u : 0u;
}

/* ---- Native DriveAssist helpers (CPlayerInfo+18128 -> task 548/549/550 + 724) ---- */
static uint8_t *ap_native_da_info(uint8_t *ped) {
    uint32_t stride = 0;
    uint8_t *pc = ap_component_lookup(ped, 3, 0, ap_env.nd_player_slot, &stride);
    if (!pc || stride < ap_env.nd_info_off + 8u) return NULL;
    uint8_t *info = *(uint8_t **)(pc + ap_env.nd_info_off);
    return ap_valid_ptr(info) ? info : NULL;
}

static void ap_read_native_da(uint8_t *ped, uint8_t *veh) {
    uint8_t *info = ap_native_da_info(ped);
    if (!info) { ap_state.native_valid = 0; return; }
    ap_state.native_valid = 1;
    ap_state.native_speed = *(const float *)(info + ap_env.nd_ctrl_off);
    ap_state.native_f0    = *(const uint8_t *)(info + ap_env.nd_ctrl_off + 4);
    ap_state.native_f1    = *(const uint8_t *)(info + ap_env.nd_ctrl_off + 5);
    ap_state.native_gate  = *(const uint32_t *)(info + ap_env.nd_gate_off);
    ap_state.native_task_state = -1;
    if (veh) {
        uint32_t tstride = 0;
        uint8_t *tc = ap_component_lookup(veh, 2, 0, ap_env.nd_task_slot, &tstride);
        if (tc && tstride >= ap_env.nd_tree_off + 8u) {
            uint8_t *tree = *(uint8_t **)(tc + ap_env.nd_tree_off);
            if (ap_valid_ptr(tree)) {
                /* Per sub_144F3EA40 / sub_144F3EA60 / sub_144F3EAA0:
                 * tree+16 = int32 activePriority (-1 if none),
                 * tree+32+8*prio = root CTask*,
                 * task+208 = signed 11-bit type ID, task+104 = int32 childCount, task+32+8*k = child CTask*. */
                int32_t prio = *(const int32_t *)(tree + 16);
                if (prio >= 0 && prio < 16) {
                    uint8_t *root_task = *(uint8_t **)(tree + 32 + (size_t)prio * 8);
                    uint8_t *stack[16];
                    int sp = 0, visited = 0;
                    if (ap_valid_ptr(root_task)) stack[sp++] = root_task;
                    while (sp > 0 && ++visited <= 24) {
                        uint8_t *cur = stack[--sp];
                        int32_t tid = ((int32_t)(*(const uint32_t *)(cur + 208) << 21)) >> 21;
                        if (tid == 548 || tid == 549 || tid == 550) {
                            ap_state.native_task_state = (int32_t)(*(const uint8_t *)(cur + ap_env.nd_state_off));
                            break;
                        }
                        int32_t nch = *(const int32_t *)(cur + 104);
                        if (nch > 0 && nch <= 8) {
                            for (int32_t k = 0; k < nch && sp < 16; ++k) {
                                uint8_t *ch = *(uint8_t **)(cur + 32 + (size_t)k * 8);
                                if (ap_valid_ptr(ch)) stack[sp++] = ch;
                            }
                        }
                    }
                }
            }
        }
    }
}

static int ap_apply_native_da(uint8_t *ped) {
    uint8_t *info = ap_native_da_info(ped);
    if (!info) return 0;
    uint8_t *blk = info + ap_env.nd_ctrl_off;
    /* Native DriveAssist saved state */
    if (!ap_state.native_saved) {
        ap_state.native_saved      = 1;
        ap_state.native_orig_speed = *(const float *)(blk);
        ap_state.native_orig_f0    = (uint32_t)(*(const uint8_t *)(blk + 4));
        ap_state.native_orig_f1    = (uint32_t)(*(const uint8_t *)(blk + 5));
    }
    uint8_t f1 = (uint8_t)((ap_state.native_orig_f1 & ~0x10u) | 0x04u | 0x20u);
    if (ap_state.has_speed_override) {
        *(float *)blk = ap_state.speed_override;
        f1 |= (0x01u | 0x08u);
    } else {
        f1 &= (uint8_t)~(0x01u | 0x08u);
    }
    if (ap_state.style_id >= 2) f1 |= 0x40u;
    else f1 &= (uint8_t)~0x40u;
    *(uint8_t *)(blk + 5) = f1;
    return 1;
}

static void ap_restore_native_da(uint8_t *ped) {
    if (!ap_state.native_saved) return;
    ap_state.native_saved = 0;
    if (!ped) {
        uint8_t *pp = ap_env.g_local_player_ped ? *(uint8_t **)ap_env.g_local_player_ped : NULL;
        ped = ap_entity_from_ptr(pp, 3);
    }
    uint8_t *info = ped ? ap_native_da_info(ped) : NULL;
    if (!info) return;
    uint8_t *blk = info + ap_env.nd_ctrl_off;
    *(float *)blk = ap_state.native_orig_speed;
    *(uint8_t *)(blk + 4) = (uint8_t)ap_state.native_orig_f0;
    *(uint8_t *)(blk + 5) = (uint8_t)(ap_state.native_orig_f1 & ~0x04u);
}

/* ---- Ego kinematics, nearby actors, and staggered WorldProbe lidar ---- */
static void ap_read_ego(uint8_t *veh, float dt) {
    float px, py, pz;
    ap_read_pos(veh, &px, &py, &pz);
    float rx = *(const float *)(veh + 64),  ry = *(const float *)(veh + 68),  rz = *(const float *)(veh + 72);
    float fx = *(const float *)(veh + 80),  fy = *(const float *)(veh + 84),  fz = *(const float *)(veh + 88);
    float ux = *(const float *)(veh + 96),  uy = *(const float *)(veh + 100), uz = *(const float *)(veh + 104);
    float fl = ap_hypotf(fx, fy);
    if (fl < 1e-4f) { fx = 0.0f; fy = 1.0f; } else { fx /= fl; fy /= fl; }
    /* Right in XY plane (X-East/Y-North/Z-Up) = (fy, -fx) */
    rx = fy; ry = -fx;

    /* Velocity: fast path phInst->collider+Velocity, fallback Comp46_GetVelocity, fallback finite diff */
    float vx = 0.0f, vy = 0.0f, vz = 0.0f;
    int got_vel = 0;
    const uint8_t *inst = *(const uint8_t **)(veh + 56);
    if (ap_valid_ptr(inst) && *(const uint8_t **)(inst + 72) == veh && *(const uint8_t **)(inst + ap_env.off_kinematic) == NULL) {
        const uint8_t *col = *(const uint8_t **)(inst + ap_env.off_collider);
        if (ap_valid_ptr(col)) {
            float tx = *(const float *)(col + ap_env.off_velocity);
            float ty = *(const float *)(col + ap_env.off_velocity + 4);
            float tz = *(const float *)(col + ap_env.off_velocity + 8);
            if (ap_isfinite(tx) && ap_isfinite(ty) && ap_isfinite(tz)) { vx = tx; vy = ty; vz = tz; got_vel = 1; }
        }
    }
    if (!got_vel && ap_env.fn_get_velocity) {
        uint8_t *pc = ap_component_lookup(veh, 2, 1, ap_env.comp_physics, NULL);
        if (pc) {
            ap_call_get_vel(pc, ap_state.buf_vel_out);
            if (ap_isfinite(ap_state.buf_vel_out[0]) && ap_isfinite(ap_state.buf_vel_out[1])) {
                vx = ap_state.buf_vel_out[0]; vy = ap_state.buf_vel_out[1]; vz = ap_state.buf_vel_out[2];
                got_vel = 1;
            }
        }
    }
    if (!got_vel && ap_state.has_prev_pos && dt > 0.001f) {
        vx = (px - ap_state.prev_x) / dt;
        vy = (py - ap_state.prev_y) / dt;
        vz = (pz - ap_state.prev_z) / dt;
    }

    float v_fwd = vx * fx + vy * fy;
    float v_lat = vx * rx + vy * ry;
    float hw = 1.05f, hl = 2.35f, hh = 0.85f;
    const uint8_t *arch = *(const uint8_t **)(veh + 32);
    if (ap_valid_ptr(arch)) {
        float minx = *(const float *)(arch + 48), miny = *(const float *)(arch + 52), minz = *(const float *)(arch + 56);
        float maxx = *(const float *)(arch + 64), maxy = *(const float *)(arch + 68), maxz = *(const float *)(arch + 72);
        if (ap_isfinite(minx) && ap_isfinite(maxx) && maxx > minx) hw = ap_clampf((maxx - minx) * 0.5f, 0.55f, 2.4f);
        if (ap_isfinite(miny) && ap_isfinite(maxy) && maxy > miny) hl = ap_clampf((maxy - miny) * 0.5f, 1.1f, 5.5f);
        if (ap_isfinite(minz) && ap_isfinite(maxz) && maxz > minz) hh = ap_clampf((maxz - minz) * 0.5f, 0.5f, 2.2f);
    }

    float dmg = 0.0f;
    uint32_t dstride = 0;
    uint8_t *dc = ap_component_lookup(veh, 2, 1, ap_env.comp_damage, &dstride);
    if (dc && dstride >= 116u) {
        float df = *(const float *)(dc + 112);
        if (ap_isfinite(df)) dmg = df;
    }

    uint32_t vh = *(const uint32_t *)(veh + 156);
    int8_t vkind = *(const int8_t *)(veh + 250);
    uint32_t is_boat = (vkind == 9 || vkind == 10 || vkind == 11) ? 1u : 0u;
    if (ap_state.engine != AP_ENGINE_NATIVE && (ap_state.cached_steer_handle != vh || ap_state.cached_max_steer <= 0.1f)) {
        float lk = ap_call_max_steer(vh, (uint8_t)vkind);
        if (!ap_isfinite(lk) || lk < 0.2f || lk > 1.4f) lk = is_boat ? 0.80f : 0.65f;
        ap_state.cached_steer_handle = vh;
        ap_state.cached_max_steer    = lk;
    } else if (ap_state.cached_max_steer <= 0.1f) {
        ap_state.cached_max_steer = is_boat ? 0.80f : 0.65f;
    }

    ap_state.ego_handle      = vh;
    ap_state.ego_veh_kind    = (int32_t)vkind;
    ap_state.ego_is_boat     = is_boat;
    ap_state.ego_x = px; ap_state.ego_y = py; ap_state.ego_z = pz;
    ap_state.ego_fx = fx; ap_state.ego_fy = fy; ap_state.ego_fz = fz;
    ap_state.ego_rx = rx; ap_state.ego_ry = ry; ap_state.ego_rz = rz;
    ap_state.ego_ux = ux; ap_state.ego_uy = uy; ap_state.ego_uz = uz;
    ap_state.ego_heading     = ap_atan2f(-fx, fy);
    ap_state.ego_vx = vx; ap_state.ego_vy = vy; ap_state.ego_vz = vz;
    ap_state.ego_v_fwd       = v_fwd;
    ap_state.ego_v_lat       = v_lat;
    ap_state.ego_speed_mps   = ap_hypotf(vx, vy);
    ap_state.ego_half_w      = hw;
    ap_state.ego_half_l      = hl;
    ap_state.ego_half_h      = hh;
    ap_state.ego_wheelbase   = ap_clampf(hl * 1.25f, 1.8f, 4.8f);
    ap_state.ego_damage_frac = dmg;
    ap_state.ego_max_steer   = ap_state.cached_max_steer;
}

static void ap_sense_actors(uint8_t *veh, uint32_t player_h) {
    float r = ap_clampf(38.0f + 2.4f * ap_maxf(0.0f, ap_state.ego_v_fwd), 40.0f, 110.0f);
    float r2 = r * r;
    float ex = ap_state.ego_x, ey = ap_state.ego_y, ez = ap_state.ego_z;
    float fx = ap_state.ego_fx, fy = ap_state.ego_fy, rx = ap_state.ego_rx, ry = ap_state.ego_ry;

    /* Collect occupant handles to exclude passengers from ped obstacles */
    uint32_t occ[17];
    int occ_n = 0;
    occ[occ_n++] = player_h;
    uint32_t tstride = 0;
    uint8_t *tc = ap_component_lookup(veh, 2, 1, ap_env.comp_transport, &tstride);
    if (tc && tstride >= ap_env.off_seats + 136u) {
        const uint32_t *ph = (const uint32_t *)(tc + ap_env.off_seats + 68);
        for (int s = 0; s < 16; ++s) {
            uint32_t h = ph[s];
            if (((h >> 17) & 31u) == 3u) occ[occ_n++] = h;
        }
    }

    ap_state.nearby_veh_count = 0;
    ap_state.nearby_ped_count = 0;
    ap_state.left_lane_clear  = 1;
    ap_state.right_lane_clear = 1;
    ap_state.has_lead_veh     = 0;
    ap_state.has_cross_veh    = 0;
    ap_state.has_closest_ped  = 0;

    if (ap_state.avoid_vehicles) {
        uint8_t *vp = ap_pool_open(2);
        if (vp) {
            const uint32_t *words = *(const uint32_t **)(vp + 40);
            const uint8_t  *stor  = *(const uint8_t **)(vp + 0);
            uint32_t stride = *(const uint32_t *)(vp + 8);
            uint32_t cap    = *(const uint32_t *)(vp + 12);
            uint32_t live_seen = 0;
            for (uint32_t i = 0; i < cap; ++i) {
                uint32_t w = words[i];
                if ((w & 0x1ffffu) != 0x1ffffu) continue;
                uint32_t h = i | (2u << 17) | (((w >> 17) & 1023u) << 22);
                if (h == ap_state.ego_handle) continue;
                if (++live_seen > 512u) break;
                const uint8_t *ent = stor + (size_t)i * stride;
                if (*(const uint8_t *)(ent + 48) != 2 || *(const uint32_t *)(ent + 156) != h) continue;
                float ox, oy, oz;
                ap_read_pos(ent, &ox, &oy, &oz);
                float dx = ox - ex, dy = oy - ey, dz = oz - ez;
                if (ap_fabsf(dx) > r || ap_fabsf(dy) > r || ap_fabsf(dz) > 6.0f) continue;
                float d2 = dx * dx + dy * dy;
                if (d2 > r2 || !ap_isfinite(d2)) continue;
                ++ap_state.nearby_veh_count;

                float s = dx * fx + dy * fy;
                float d = dx * rx + dy * ry;
                float ovx = 0.0f, ovy = 0.0f;
                const uint8_t *oi = *(const uint8_t **)(ent + 56);
                if (ap_valid_ptr(oi) && *(const uint8_t **)(oi + 72) == ent && *(const uint8_t **)(oi + ap_env.off_kinematic) == NULL) {
                    const uint8_t *oc = *(const uint8_t **)(oi + ap_env.off_collider);
                    if (ap_valid_ptr(oc)) {
                        float tx = *(const float *)(oc + ap_env.off_velocity);
                        float ty = *(const float *)(oc + ap_env.off_velocity + 4);
                        if (ap_isfinite(tx) && ap_isfinite(ty)) { ovx = tx; ovy = ty; }
                    }
                }
                float ofwd = ovx * fx + ovy * fy;
                float olat = ovx * rx + ovy * ry;
                float ohw = 1.05f, ohl = 2.35f;
                const uint8_t *oa = *(const uint8_t **)(ent + 32);
                if (ap_valid_ptr(oa)) {
                    float wmin = *(const float *)(oa + 48), wmax = *(const float *)(oa + 64);
                    float lmin = *(const float *)(oa + 52), lmax = *(const float *)(oa + 68);
                    if (ap_isfinite(wmin) && ap_isfinite(wmax) && wmax > wmin) ohw = ap_clampf((wmax - wmin) * 0.5f, 0.55f, 2.4f);
                    if (ap_isfinite(lmin) && ap_isfinite(lmax) && lmax > lmin) ohl = ap_clampf((lmax - lmin) * 0.5f, 1.1f, 5.5f);
                }
                float gap = s - ap_state.ego_half_l - ohl;
                float corr_w = ap_state.ego_half_w + ohw + 0.75f;
                if (s > -8.0f && s < 30.0f) {
                    if (d < -1.4f && d > -(corr_w + 4.2f)) ap_state.left_lane_clear = 0;
                    if (d >  1.4f && d <  (corr_w + 4.2f)) ap_state.right_lane_clear = 0;
                }
                /* Also block left pass if an oncoming vehicle is closing in the left lane! */
                if (s > 0.0f && s < 65.0f && ofwd < -1.5f && d < -1.4f && d > -(corr_w + 4.2f)) {
                    float vclose_on = ap_maxf(1.0f, ap_state.ego_v_fwd - ofwd);
                    if ((s / vclose_on) < 4.5f) ap_state.left_lane_clear = 0;
                }
                if (gap > -1.5f && ap_fabsf(d) < corr_w) {
                    float gpos = ap_maxf(0.0f, gap);
                    if (!ap_state.has_lead_veh || gpos < ap_state.lead_gap) {
                        float vclose = ap_state.ego_v_fwd - ofwd;
                        ap_state.has_lead_veh = 1;
                        ap_state.lead_handle  = h;
                        ap_state.lead_dist    = ap_sqrtf(d2);
                        ap_state.lead_gap     = gpos;
                        ap_state.lead_lat     = d;
                        ap_state.lead_speed   = ofwd;
                        ap_state.lead_closing = vclose;
                        ap_state.lead_ttc     = (vclose > 0.3f && gpos > 0.0f) ? (gpos / vclose) : -1.0f;
                        ap_state.lead_half_w  = ohw;
                    }
                } else if (s > 1.0f && s < 35.0f && ap_fabsf(d) < 16.0f && ap_fabsf(olat) > 1.0f) {
                    float tcrs = -d / olat;
                    if (tcrs > 0.0f && tcrs < 2.6f) {
                        float sat = s + (ofwd - ap_state.ego_v_fwd) * tcrs;
                        if (ap_fabsf(sat) < ap_state.ego_half_l + ohl + 3.0f) {
                            if (!ap_state.has_cross_veh || tcrs < ap_state.cross_ttc) {
                                ap_state.has_cross_veh = 1;
                                ap_state.cross_handle  = h;
                                ap_state.cross_gap     = ap_maxf(0.0f, gap);
                                ap_state.cross_lat     = d;
                                ap_state.cross_ttc     = tcrs;
                            }
                        }
                    }
                }
            }
        }
    }

    if (ap_state.avoid_peds) {
        uint8_t *pp = ap_pool_open(3);
        if (pp) {
            float pr = ap_clampf(22.0f + 1.8f * ap_maxf(0.0f, ap_state.ego_v_fwd), 22.0f, 55.0f);
            float pr2 = pr * pr;
            const uint32_t *words = *(const uint32_t **)(pp + 40);
            const uint8_t  *stor  = *(const uint8_t **)(pp + 0);
            uint32_t stride = *(const uint32_t *)(pp + 8);
            uint32_t cap    = *(const uint32_t *)(pp + 12);
            uint32_t live_seen = 0;
            for (uint32_t i = 0; i < cap; ++i) {
                uint32_t w = words[i];
                if ((w & 0x1ffffu) != 0x1ffffu) continue;
                uint32_t h = i | (3u << 17) | (((w >> 17) & 1023u) << 22);
                int is_occ = 0;
                for (int k = 0; k < occ_n; ++k) if (occ[k] == h) { is_occ = 1; break; }
                if (is_occ) continue;
                if (++live_seen > 512u) break;
                const uint8_t *ent = stor + (size_t)i * stride;
                if (*(const uint8_t *)(ent + 48) != 3 || *(const uint32_t *)(ent + 156) != h) continue;
                float ox, oy, oz;
                ap_read_pos(ent, &ox, &oy, &oz);
                float dx = ox - ex, dy = oy - ey, dz = oz - ez;
                if (ap_fabsf(dx) > pr || ap_fabsf(dy) > pr || ap_fabsf(dz) > 4.0f) continue;
                float d2 = dx * dx + dy * dy;
                if (d2 > pr2 || !ap_isfinite(d2)) continue;
                ++ap_state.nearby_ped_count;
                float s = dx * fx + dy * fy;
                float d = dx * rx + dy * ry;
                float gap = s - ap_state.ego_half_l - 0.55f;
                if (gap > -0.5f && ap_fabsf(d) < ap_state.ego_half_w + 1.35f) {
                    float gpos = ap_maxf(0.0f, gap);
                    if (!ap_state.has_closest_ped || gpos < ap_state.ped_gap) {
                        ap_state.has_closest_ped = 1;
                        ap_state.ped_handle      = h;
                        ap_state.ped_dist        = ap_sqrtf(d2);
                        ap_state.ped_gap         = gpos;
                        ap_state.ped_lat         = d;
                        ap_state.ped_ttc         = (ap_state.ego_v_fwd > 0.3f && gpos > 0.0f) ? (gpos / ap_state.ego_v_fwd) : -1.0f;
                    }
                }
            }
        }
    }
}

static void ap_fire_one_ray(uint8_t *veh, int slot, float deg, float range, int reversing) {
    float rad = deg * (AP_PI / 180.0f);
    float c = ap_cosf(rad), s = ap_sinf(rad);
    float dx = ap_state.ego_fx * c + ap_state.ego_rx * s;
    float dy = ap_state.ego_fy * c + ap_state.ego_ry * s;
    float bshift = (reversing ? -1.0f : 1.0f) * (ap_state.ego_half_l * 0.65f);
    float zh = ap_maxf(0.65f, ap_state.ego_half_h * 0.45f);
    float ox = ap_state.ego_x + ap_state.ego_fx * bshift;
    float oy = ap_state.ego_y + ap_state.ego_fy * bshift;
    float oz = ap_state.ego_z + zh;

    ap_state.buf_probe_start[0] = ox;
    ap_state.buf_probe_start[1] = oy;
    ap_state.buf_probe_start[2] = oz;
    ap_state.buf_probe_start[3] = 0.0f;
    ap_state.buf_probe_end[0]   = ox + dx * range;
    ap_state.buf_probe_end[1]   = oy + dy * range;
    ap_state.buf_probe_end[2]   = oz;
    ap_state.buf_probe_end[3]   = 0.0f;

    /* Pre-init WorldProbe result64 sentinel per sub_1440E0FA0 / sub_1446D0E10 */
    uint8_t *rb = (uint8_t *)ap_state.buf_probe_res;
    for (int i = 0; i < 16; ++i) ap_state.buf_probe_res[i] = 0;
    *(uint32_t *)(rb + ap_env.probe_handle_off)     = 0;
    *(uint32_t *)(rb + ap_env.probe_handle_off + 4) = 0xffffffffu;
    *(uint16_t *)(rb + ap_env.probe_part_off)       = 0xffffu;

    uint32_t raw_hit = ap_call_words(ap_env.fn_world_probe, veh, ap_state.buf_probe_start, ap_state.buf_probe_end, rb) & 0xffu;
    ApRay *ray = &ap_state.rays[slot];
    ray->angle_deg = deg;
    ray->range     = range;
    ray->raw_hit   = raw_hit ? 1u : 0u;
    if (!raw_hit) {
        ray->hit = 0; ray->is_slope = 0; ray->distance = range; ray->normal_z = 0.0f;
    } else {
        const float *hp = (const float *)(rb + ap_env.probe_pos_off);
        const float *hn = (const float *)(rb + ap_env.probe_norm_off);
        float dist = range;
        if (ap_isfinite(hp[0]) && ap_isfinite(hp[1]) && ap_isfinite(hp[2])) {
            float hx = hp[0] - ox, hy = hp[1] - oy, hz = hp[2] - oz;
            dist = ap_sqrtf(hx * hx + hy * hy + hz * hz);
        }
        float nz = ap_isfinite(hn[2]) ? hn[2] : 0.0f;
        uint32_t is_slope = (nz >= 0.65f) ? 1u : 0u;
        ray->is_slope = is_slope;
        ray->hit      = is_slope ? 0u : 1u;
        ray->distance = is_slope ? range : dist;
        ray->normal_z = nz;
    }
}

static void ap_sense_lidar(uint8_t *veh, int reversing, int full_sweep) {
    if (!ap_state.avoid_obstacles || !ap_state.use_probes || !ap_env.fn_world_probe) {
        ap_state.probe_active_count = 0;
        ap_state.probe_blocked = 0;
        ap_state.probe_min_dist = -1.0f;
        return;
    }
    static const float fwd_deg[5]   = { -32.0f, -14.0f, 0.0f, 14.0f, 32.0f };
    static const float fwd_scale[5] = { 0.72f, 0.88f, 1.0f, 0.88f, 0.72f };
    static const float rear_deg[2]  = { -162.0f, 162.0f };
    /* Priority schedule: center ray every 2nd frame for 30 Hz frontal detection at 1 ray/frame! */
    static const uint8_t fwd_sched[8] = { 2, 1, 2, 3, 2, 0, 2, 4 };

    int n_rays = reversing ? 2 : 5;
    float base_r = reversing ? 10.0f : ap_clampf(12.0f + 1.15f * ap_maxf(0.0f, ap_state.ego_v_fwd), 12.0f, 42.0f);
    int prev_n = (int)ap_state.probe_active_count;
    int budget = (full_sweep || prev_n != n_rays) ? n_rays : (int)ap_state.rays_per_frame;
    if (budget < 1) budget = 1;
    if (budget > n_rays) budget = n_rays;

    if (budget == n_rays) {
        for (int i = 0; i < n_rays; ++i) {
            float deg = reversing ? rear_deg[i] : fwd_deg[i];
            float rng = reversing ? base_r : (base_r * fwd_scale[i]);
            ap_fire_one_ray(veh, i, deg, rng, reversing);
        }
    } else {
        for (int k = 0; k < budget; ++k) {
            uint32_t rr = ap_state.probe_rr_idx++;
            int slot = reversing ? (int)(rr & 1u) : (int)fwd_sched[rr & 7u];
            float deg = reversing ? rear_deg[slot] : fwd_deg[slot];
            float rng = reversing ? base_r : (base_r * fwd_scale[slot]);
            ap_fire_one_ray(veh, slot, deg, rng, reversing);
        }
    }

    ap_state.probe_active_count = (uint32_t)n_rays;
    float min_d = 1e30f;
    for (int i = 0; i < n_rays; ++i) {
        if (ap_state.rays[i].hit && ap_state.rays[i].distance < min_d) min_d = ap_state.rays[i].distance;
    }
    ap_state.probe_min_dist = (min_d < 1e20f) ? min_d : -1.0f;
    ap_state.probe_blocked  = (min_d < (reversing ? 2.5f : 3.5f)) ? 1u : 0u;
}

/* ---- In-place polyline projection, lookahead & braking-distance corner anticipation ---- */
static inline void ap_get_route_pt(const uint8_t *gps_slot, uint32_t i, float *x, float *y, float *z) {
    if (gps_slot) {
        const float *p = (const float *)(gps_slot + ap_env.gps_pts_off + (size_t)i * 16);
        *x = p[0]; *y = p[1]; *z = p[2];
    } else {
        *x = ap_state.route_pts[i * 4 + 0]; *y = ap_state.route_pts[i * 4 + 1]; *z = ap_state.route_pts[i * 4 + 2];
    }
}

typedef struct {
    uint32_t idx;
    float    t;
    float    cx, cy, cz;
    float    seg_dx, seg_dy;
    float    remaining;
} ApProj;

static void ap_project_polyline(const uint8_t *gps_slot, uint32_t count, float px, float py, uint32_t hint, ApProj *out) {
    if (count <= 1) {
        float x0 = px, y0 = py, z0 = 0.0f;
        if (count == 1) ap_get_route_pt(gps_slot, 0, &x0, &y0, &z0);
        out->idx = 0; out->t = 0.0f; out->cx = x0; out->cy = y0; out->cz = z0;
        out->seg_dx = ap_state.ego_fx; out->seg_dy = ap_state.ego_fy;
        out->remaining = ap_hypotf(x0 - px, y0 - py);
        return;
    }
    uint32_t last_seg = count - 2;
    uint32_t lo = hint > 6 ? hint - 6 : 0;
    uint32_t hi = hint + 36 < last_seg ? hint + 36 : last_seg;
    uint32_t best_i = lo;
    float best_t = 0.0f, best_d2 = 1e30f, bcx = 0.0f, bcy = 0.0f, bcz = 0.0f;
    for (int pass = 0; pass < 2; ++pass) {
        uint32_t a_i = (pass == 0) ? lo : 0;
        uint32_t b_i = (pass == 0) ? hi : last_seg;
        for (uint32_t i = a_i; i <= b_i; ++i) {
            float ax, ay, az, bx, by, bz;
            ap_get_route_pt(gps_slot, i, &ax, &ay, &az);
            ap_get_route_pt(gps_slot, i + 1, &bx, &by, &bz);
            float vx = bx - ax, vy = by - ay, len2 = vx * vx + vy * vy;
            float t = (len2 > 1e-6f) ? ap_clampf(((px - ax) * vx + (py - ay) * vy) / len2, 0.0f, 1.0f) : 0.0f;
            float cx = ax + vx * t, cy = ay + vy * t, cz = az + (bz - az) * t;
            float dx = px - cx, dy = py - cy, d2 = dx * dx + dy * dy;
            if (d2 < best_d2) { best_d2 = d2; best_i = i; best_t = t; bcx = cx; bcy = cy; bcz = cz; }
        }
        if (best_d2 <= 900.0f || (lo == 0 && hi == last_seg)) break;
    }
    float ax, ay, az, bx, by, bz;
    ap_get_route_pt(gps_slot, best_i, &ax, &ay, &az);
    ap_get_route_pt(gps_slot, best_i + 1, &bx, &by, &bz);
    float sx = bx - ax, sy = by - ay, sl = ap_hypotf(sx, sy);
    if (sl < 1e-4f) sl = 1.0f;

    /* Fast remaining distance: use precomputed GPS cumDist if available! */
    float rem = sl * (1.0f - best_t);
    if (gps_slot) {
        float tot = *(const float *)(gps_slot + ap_env.gps_total_off);
        float c_nxt = *(const float *)(gps_slot + ap_env.gps_cum_off + (size_t)(best_i + 1) * 4);
        if (ap_isfinite(tot) && ap_isfinite(c_nxt) && tot >= c_nxt && tot > 0.0f) {
            rem += (tot - c_nxt);
        } else {
            uint32_t lim = best_i + 64 < count - 1 ? best_i + 64 : count - 1;
            for (uint32_t i = best_i + 1; i < lim; ++i) {
                float p1x, p1y, p1z, p2x, p2y, p2z;
                ap_get_route_pt(gps_slot, i, &p1x, &p1y, &p1z);
                ap_get_route_pt(gps_slot, i + 1, &p2x, &p2y, &p2z);
                rem += ap_hypotf(p2x - p1x, p2y - p1y);
            }
        }
    } else {
        for (uint32_t i = best_i + 1; i < count - 1; ++i) {
            rem += ap_hypotf(ap_state.route_pts[(i + 1) * 4 + 0] - ap_state.route_pts[i * 4 + 0],
                             ap_state.route_pts[(i + 1) * 4 + 1] - ap_state.route_pts[i * 4 + 1]);
        }
    }
    out->idx = best_i; out->t = best_t;
    out->cx = bcx; out->cy = bcy; out->cz = bcz;
    out->seg_dx = sx / sl; out->seg_dy = sy / sl;
    out->remaining = rem;
}

static void ap_sample_lookahead(const uint8_t *gps_slot, uint32_t count, const ApProj *proj, float look_d, float *ox, float *oy) {
    if (count <= 1) { *ox = proj->cx; *oy = proj->cy; return; }
    uint32_t idx = proj->idx;
    float cx = proj->cx, cy = proj->cy, rem = look_d;
    while (idx < count - 1) {
        float nx, ny, nz;
        ap_get_route_pt(gps_slot, idx + 1, &nx, &ny, &nz);
        float dx = nx - cx, dy = ny - cy, len = ap_hypotf(dx, dy);
        if (len >= rem && len > 1e-4f) {
            float f = rem / len;
            *ox = cx + dx * f; *oy = cy + dy * f;
            return;
        }
        rem -= len;
        cx = nx; cy = ny;
        ++idx;
    }
    float lx, ly, lz;
    ap_get_route_pt(gps_slot, count - 1, &lx, &ly, &lz);
    *ox = lx; *oy = ly;
}

/* Braking-distance-aware curvature preview: begins slowing smoothly at the exact corner braking point! */
static float ap_preview_curve_speed(const uint8_t *gps_slot, uint32_t count, const ApProj *proj,
                                    float preview_d, float a_lat_max, float a_comfort, float max_cap,
                                    float *out_max_turn_deg, float *out_max_kappa) {
    float v_best = max_cap, max_turn = 0.0f, max_kappa = 0.0f;
    if (count >= 3) {
        float bx, by, bz;
        ap_get_route_pt(gps_slot, proj->idx + 1, &bx, &by, &bz);
        float dist_to_vtx = ap_hypotf(bx - proj->cx, by - proj->cy);
        float prev_dx = proj->seg_dx, prev_dy = proj->seg_dy;
        for (uint32_t i = proj->idx + 1; i < count - 1 && dist_to_vtx < preview_d; ++i) {
            float ax, ay, az, nx, ny, nz;
            ap_get_route_pt(gps_slot, i, &ax, &ay, &az);
            ap_get_route_pt(gps_slot, i + 1, &nx, &ny, &nz);
            float dx = nx - ax, dy = ny - ay, len = ap_hypotf(dx, dy);
            if (len < 0.8f) continue;
            float ux = dx / len, uy = dy / len;
            float dot = ap_clampf(prev_dx * ux + prev_dy * uy, -1.0f, 1.0f);
            float turn = ap_acosf(dot);
            if (turn > max_turn) max_turn = turn;
            float eff_len = (turn > 0.60f) ? ap_clampf(len, 5.0f, 12.0f) : ap_clampf(len, 6.0f, 16.0f);
            float kappa = turn / eff_len;
            if (kappa > max_kappa) max_kappa = kappa;
            if (kappa > 1e-4f) {
                float v_corner = ap_sqrtf(a_lat_max / kappa);
                float d_brake = ap_maxf(0.0f, dist_to_vtx - 10.0f);
                float v_entry = ap_sqrtf(v_corner * v_corner + 2.0f * a_comfort * d_brake);
                if (v_entry < v_best) v_best = v_entry;
            }
            prev_dx = ux; prev_dy = uy;
            dist_to_vtx += len;
        }
    }
    *out_max_turn_deg = max_turn * (180.0f / AP_PI);
    *out_max_kappa    = max_kappa;
    return v_best;
}

/* ---- Clean release & stop inside C ---- */
static void ap_release_controls(uint8_t *veh, int hold_brake) {
    uint8_t *ctrl = veh ? ap_veh_ctrl_ptr(veh) : NULL;
    if (!ctrl) return;
    float brk = hold_brake ? 1.0f : 0.0f;
    ap_write_all_controls(ctrl, 0.0f, brk, 0.0f, 0.0f, brk, AP_CTRL_FLAG_HIGH);
    ap_update_ctrl_readback(ctrl);
}

static void ap_finish_state(uint32_t final_state, uint8_t *ped, uint8_t *veh, int hold_brake) {
    int was_ctrl = (ap_state.active && ap_state.engine == AP_ENGINE_CTRL);
    ap_restore_native_da(ped);
    if (was_ctrl && veh) ap_release_controls(veh, hold_brake);
    ap_state.active             = 0;
    ap_state.auto_mode          = 0;
    ap_state.state              = final_state;
    ap_state.route_count        = 0;
    ap_state.route_index        = 0;
    ap_state.cruise_len         = 0;
    ap_state.has_prev_pos       = 0;
    ap_state.avoid_lat_offset   = 0.0f;
    ap_state.pass_dir           = 0;
    ap_state.pass_hold_timer    = 0.0f;
    ap_state.last_steer_norm    = 0.0f;
    ap_state.last_desired_steer = 0.0f;
    ap_state.last_throttle      = 0.0f;
    ap_state.last_brake         = 0.0f;
    ap_state.last_handbrake     = 0.0f;
    ap_state.speed_integral     = 0.0f;
    ap_state.stuck_timer        = 0.0f;
    ap_state.reverse_timer      = 0.0f;
    ap_state.recovery_count     = 0;
    ap_state.yield_idle_timer   = 0.0f;
    ap_state.arrival_hold_timer = 0.0f;
}

/* ---- Main native title-thread frame callback (ZERO JS!) ---- */
static void ap_step_core(uint8_t *ped, uint8_t *veh, float dt) {
    ++ap_state.ticks;
    ap_state.frame_counter++;
    ap_state.elapsed_sec += dt;
    ap_state.last_dt = dt;

    ap_read_ego(veh, dt);
    ap_state.has_prev_pos = 1;
    ap_state.prev_x = ap_state.ego_x;
    ap_state.prev_y = ap_state.ego_y;
    ap_state.prev_z = ap_state.ego_z;

    if (ap_state.ego_damage_frac >= 0.99f) {
        ap_finish_state(AP_STATE_IDLE, ped, veh, 0);
        ap_state.cmd_err = 10; /* vehicle wrecked */
        return;
    }

    /* Native DriveAssist engine */
    if (ap_state.engine == AP_ENGINE_NATIVE) {
        ap_read_native_da(ped, veh);
        ap_read_manual_input((int)ap_state.ego_is_boat);
        if (ap_state.takeover == AP_TAKEOVER_STOP && ap_state.manual_active) {
            ap_finish_state(AP_STATE_IDLE, ped, veh, 0);
            return;
        }
        ap_state.route_source = AP_ROUTE_NATIVE_GPS;
        ap_state.route_remaining = ap_state.has_target
            ? ap_hypotf(ap_state.target_x - ap_state.ego_x, ap_state.target_y - ap_state.ego_y) : -1.0f;
        ap_update_ctrl_readback(ap_veh_ctrl_ptr(veh));
        return;
    }

    uint8_t *ctrl = ap_veh_ctrl_ptr(veh);
    if (!ctrl) {
        ap_finish_state(AP_STATE_IDLE, ped, NULL, 0);
        ap_state.cmd_err = 11; /* lost ctrl comp */
        return;
    }

    /* Manual player takeover check */
    ap_read_manual_input((int)ap_state.ego_is_boat);
    if (ap_state.takeover == AP_TAKEOVER_STOP && ap_state.manual_active) {
        ap_finish_state(AP_STATE_IDLE, ped, veh, 0);
        return;
    }
    if (ap_state.takeover == AP_TAKEOVER_YIELD) {
        if (ap_state.manual_active) {
            ap_state.state = AP_STATE_YIELDING;
            ap_state.yield_idle_timer = 0.0f;
            ap_update_ctrl_readback(ctrl);
            return;
        }
        if (ap_state.state == AP_STATE_YIELDING) {
            ap_state.yield_idle_timer += dt;
            if (ap_state.yield_idle_timer < 1.0f) return;
            ap_state.state = AP_STATE_DRIVING;
        }
    }

    /* 1. Acquire / refresh route (in-place CGpsSlot[0] or fixed C A-star/cruise/direct buffer) */
    if (ap_state.mode == AP_MODE_CRUISE && ap_state.auto_mode) {
        float wx, wy, wz;
        if (ap_read_active_waypoint(&wx, &wy, &wz)) {
            ap_state.mode = AP_MODE_WAYPOINT;
            ap_state.has_target = 1;
            ap_state.target_x = wx; ap_state.target_y = wy; ap_state.target_z = wz;
            ap_state.route_count = 0;
            ap_state.last_replan_sec = -10.0f;
        }
    }

    const uint8_t *gps_slot = NULL;
    uint32_t pt_count = 0;
    float gps_total = 0.0f;

    if (ap_state.mode == AP_MODE_ENTITY) {
        uint32_t kind = (ap_state.entity_handle >> 17) & 31u;
        uint8_t *tp = ap_pool_open(kind);
        uint8_t *te = ap_pool_resolve(tp, kind, ap_state.entity_handle);
        if (!te) {
            ap_finish_state(AP_STATE_ARRIVED, ped, veh, 1);
            ap_state.cmd_err = 12; /* target entity lost */
            return;
        }
        ap_read_pos(te, &ap_state.target_x, &ap_state.target_y, &ap_state.target_z);
        ap_state.has_target = 1;
        float dist = ap_hypotf(ap_state.target_x - ap_state.ego_x, ap_state.target_y - ap_state.ego_y);
        if (!ap_state.ego_is_boat && dist > 35.0f &&
            (ap_state.route_source != AP_ROUTE_ASTAR || ap_state.elapsed_sec - ap_state.last_replan_sec >= 1.0f)) {
            ap_state.last_replan_sec = ap_state.elapsed_sec;
            if (ap_plan_road_astar(ap_state.ego_x, ap_state.ego_y, ap_state.ego_z, ap_state.ego_fx, ap_state.ego_fy,
                                   ap_state.target_x, ap_state.target_y, ap_state.target_z, ap_state.lane_offset)) {
                ap_state.route_source = AP_ROUTE_ASTAR;
                ap_state.route_index  = 0;
            }
        }
        if (ap_state.route_source != AP_ROUTE_ASTAR || dist <= 35.0f) {
            ap_set_route_pt(0, ap_state.ego_x, ap_state.ego_y, ap_state.ego_z, 22.0f, 3.0f, 1.5f);
            ap_set_route_pt(1, ap_state.target_x, ap_state.target_y, ap_state.target_z, 22.0f, 3.0f, 1.5f);
            ap_state.route_count = 2; ap_state.route_index = 0;
            ap_state.route_total_dist = dist;
            ap_state.route_source = AP_ROUTE_ENTITY;
        }
        pt_count = ap_state.route_count;
    } else if (ap_state.mode == AP_MODE_CRUISE) {
        if (ap_state.ego_is_boat) {
            ap_set_route_pt(0, ap_state.ego_x, ap_state.ego_y, ap_state.ego_z, 18.0f, 8.0f, 8.0f);
            ap_set_route_pt(1, ap_state.ego_x + ap_state.ego_fx * 120.0f,
                            ap_state.ego_y + ap_state.ego_fy * 120.0f, ap_state.ego_z, 18.0f, 8.0f, 8.0f);
            ap_state.route_count = 2; ap_state.route_index = 0; ap_state.route_total_dist = 120.0f;
            ap_state.route_source = AP_ROUTE_DIRECT;
        } else {
            int off_road = (ap_state.route_source == AP_ROUTE_CRUISE && ap_fabsf(ap_state.route_cte) > 24.0f &&
                            ap_state.elapsed_sec - ap_state.last_replan_sec >= 1.5f);
            int need_extend = (ap_state.route_source == AP_ROUTE_CRUISE && ap_state.route_index >= 1u &&
                               ap_state.route_index + 6u >= ap_state.route_count);
            int need_init = (ap_state.route_source != AP_ROUTE_CRUISE || ap_state.route_count < 2u);
            if (need_init || need_extend || off_road) {
                ap_state.last_replan_sec = ap_state.elapsed_sec;
                if (ap_build_cruise_horizon(ap_state.ego_x, ap_state.ego_y, ap_state.ego_z,
                                            ap_state.ego_fx, ap_state.ego_fy, ap_state.lane_offset,
                                            need_init || off_road)) {
                    ap_state.route_source = AP_ROUTE_CRUISE;
                    ap_state.route_index  = 0;
                } else if (need_init) {
                    ap_set_route_pt(0, ap_state.ego_x, ap_state.ego_y, ap_state.ego_z, 14.0f, 2.5f, 0.5f);
                    ap_set_route_pt(1, ap_state.ego_x + ap_state.ego_fx * 60.0f,
                                    ap_state.ego_y + ap_state.ego_fy * 60.0f, ap_state.ego_z, 14.0f, 2.5f, 0.5f);
                    ap_state.route_count = 2; ap_state.route_index = 0; ap_state.route_total_dist = 60.0f;
                    ap_state.route_source = AP_ROUTE_DIRECT;
                }
            }
        }
        pt_count = ap_state.route_count;
    } else {
        /* Waypoint or coords mode */
        if (ap_state.mode == AP_MODE_WAYPOINT) {
            float wx, wy, wz;
            if (ap_read_active_waypoint(&wx, &wy, &wz)) {
                ap_state.target_x = wx; ap_state.target_y = wy; ap_state.target_z = wz;
                ap_state.has_target = 1;
            }
        }
        if (!ap_state.has_target) { ap_finish_state(AP_STATE_IDLE, ped, veh, 1); return; }

        if (!ap_state.ego_is_boat) {
            int32_t gcnt = 0;
            float gdx = 0.0f, gdy = 0.0f, gdz = 0.0f;
            const uint8_t *gs = ap_gps_slot0_active(&gcnt, &gdx, &gdy, &gdz, &gps_total);
            if (gs && ap_hypotf(gdx - ap_state.target_x, gdy - ap_state.target_y) < 80.0f) {
                gps_slot = gs;
                pt_count = (uint32_t)gcnt;
                ap_state.route_source = AP_ROUTE_GPS;
                ap_state.route_count  = pt_count;
                ap_state.route_total_dist = gps_total;
            } else {
                float ddist = ap_hypotf(ap_state.target_x - ap_state.ego_x, ap_state.target_y - ap_state.ego_y);
                if (ddist > 22.0f && (ap_state.route_source != AP_ROUTE_ASTAR || ap_state.elapsed_sec - ap_state.last_replan_sec >= 1.0f)) {
                    ap_state.last_replan_sec = ap_state.elapsed_sec;
                    if (ap_plan_road_astar(ap_state.ego_x, ap_state.ego_y, ap_state.ego_z, ap_state.ego_fx, ap_state.ego_fy,
                                           ap_state.target_x, ap_state.target_y, ap_state.target_z, ap_state.lane_offset)) {
                        ap_state.route_source = AP_ROUTE_ASTAR;
                        ap_state.route_index  = 0;
                    }
                }
                if (ap_state.route_source == AP_ROUTE_ASTAR && ap_state.route_count >= 2) {
                    pt_count = ap_state.route_count;
                }
            }
        }
        if (!gps_slot && pt_count < 2) {
            float ddist = ap_hypotf(ap_state.target_x - ap_state.ego_x, ap_state.target_y - ap_state.ego_y);
            float corr = ap_state.ego_is_boat ? 8.0f : 2.5f;
            ap_set_route_pt(0, ap_state.ego_x, ap_state.ego_y, ap_state.ego_z, 18.0f, corr, ap_state.ego_is_boat ? 8.0f : 0.8f);
            ap_set_route_pt(1, ap_state.target_x, ap_state.target_y, ap_state.target_z, 18.0f, corr, ap_state.ego_is_boat ? 8.0f : 0.8f);
            ap_state.route_count = 2; ap_state.route_index = 0; ap_state.route_total_dist = ddist;
            ap_state.route_source = AP_ROUTE_DIRECT;
            pt_count = 2;
        }
    }

    /* 2. Project onto polyline */
    ApProj proj;
    ap_project_polyline(gps_slot, pt_count, ap_state.ego_x, ap_state.ego_y, ap_state.route_index, &proj);
    ap_state.route_index = proj.idx;

    float goal_dist = ap_state.has_target
        ? ap_hypotf(ap_state.target_x - ap_state.ego_x, ap_state.target_y - ap_state.ego_y)
        : proj.remaining;
    float eff_rem = (ap_state.mode == AP_MODE_CRUISE) ? 9999.0f
        : (ap_state.mode == AP_MODE_ENTITY ? ap_maxf(0.0f, goal_dist - ap_state.follow_distance)
           : ap_minf(proj.remaining, goal_dist + 8.0f));
    ap_state.route_remaining = (ap_state.mode == AP_MODE_CRUISE) ? -1.0f : eff_rem;

    uint32_t ctrl_flags = (ap_state.takeover == AP_TAKEOVER_LOCK) ? AP_CTRL_FLAG_LOCK : AP_CTRL_FLAG_HIGH;

    /* 3. Arrival check */
    if (ap_state.mode != AP_MODE_CRUISE && ap_state.mode != AP_MODE_ENTITY &&
        ap_state.stop_at_target && goal_dist <= ap_state.arrival_radius) {
        float hb = ap_state.ego_is_boat ? 0.0f : 1.0f;
        ap_write_all_controls(ctrl, 0.0f, 1.0f, 0.0f, 0.0f, hb, ctrl_flags);
        ap_update_ctrl_readback(ctrl);
        if (ap_fabsf(ap_state.ego_v_fwd) < 0.6f) {
            ap_state.arrival_hold_timer += dt;
            if (ap_state.arrival_hold_timer >= 0.4f) {
                ap_finish_state(AP_STATE_ARRIVED, ped, veh, !ap_state.ego_is_boat);
            }
        }
        return;
    }

    /* 4. Perception: actors every 2nd frame (~0.003 ms), staggered WorldProbe lidar (1 ray/frame!) */
    int reversing = (ap_state.state == AP_STATE_REVERSING);
    if ((ap_state.frame_counter & 1u) == 1u || ap_state.ticks <= 2u) {
        ap_sense_actors(veh, ap_state.player_handle);
    }
    ap_sense_lidar(veh, reversing, ap_state.ticks <= 1u);

    /* 5. Reverse-unstick recovery branch */
    if (reversing) {
        ap_state.reverse_timer -= dt;
        if (ap_state.reverse_timer <= 0.0f || ap_state.probe_blocked) {
            ap_state.state = AP_STATE_DRIVING;
            ap_state.stuck_timer = 0.0f;
            ap_state.last_replan_sec = -10.0f;
        } else {
            ap_write_all_controls(ctrl, -0.55f, 0.0f, ap_state.reverse_steer, ap_state.reverse_steer, 0.0f, ctrl_flags);
            ap_update_ctrl_readback(ctrl);
            return;
        }
    }

    /* 6. Road speed limit, paved corridor bounds, and braking-distance curvature preview */
    float v_pos = ap_maxf(0.0f, ap_state.ego_v_fwd);
    float road_lim = 18.0f;
    float cur_lat_l = ap_state.ego_is_boat ? 8.0f : 3.2f;
    float cur_lat_r = ap_state.ego_is_boat ? 8.0f : 0.75f;
    if (gps_slot) {
        uint32_t raddr = *(const uint32_t *)(gps_slot + ap_env.gps_nodes_off + (size_t)proj.idx * 4);
        ApRoadNode rn;
        if ((raddr & 0xffffu) <= 4799u && ap_read_road_node(ap_road_net(), raddr, &rn)) {
            road_lim = rn.speed_limit;
            if (proj.idx + 1u < pt_count) {
                uint32_t naddr = *(const uint32_t *)(gps_slot + ap_env.gps_nodes_off + (size_t)(proj.idx + 1u) * 4);
                float lw = 3.5f, cw = 0.0f, sh = 0.0f;
                uint8_t la = 1, lb = 1, lf = 0;
                if (ap_find_link_meta(&rn, naddr, &lw, &cw, &la, &lb, &lf))
                    ap_compute_lane_geom(lw, cw, la, lb, lf, ap_state.lane_offset, ap_state.ego_half_w, &sh, &cur_lat_l, &cur_lat_r);
            }
        }
    } else if (proj.idx < ap_state.route_count) {
        if (ap_state.route_spd[proj.idx] > 1.0f) road_lim = ap_state.route_spd[proj.idx];
        cur_lat_l = ap_state.route_lat_left[proj.idx];
        cur_lat_r = ap_state.route_lat_right[proj.idx];
    } else if (!ap_state.ego_is_boat && (ap_state.frame_counter & 7u) == 0u) {
        ApRoadNode rn;
        if (ap_find_nearest_road_node(ap_state.ego_x, ap_state.ego_y, ap_state.ego_z, 1,
                                      ap_state.ego_fx, ap_state.ego_fy, 0, 45.0f, &rn, NULL))
            road_lim = rn.speed_limit;
    }
    ap_state.road_speed_limit = road_lim;
    ap_state.road_lat_left    = cur_lat_l;
    ap_state.road_lat_right   = cur_lat_r;

    float max_cap = ap_state.has_max_speed ? ap_state.max_speed : ap_state.style_max_speed;
    float v_base  = ap_state.has_speed_override
        ? ap_state.speed_override
        : ap_clampf(road_lim * ap_state.style_speed_scale, 5.0f, max_cap);

    float prev_d = ap_clampf(28.0f + 2.6f * v_pos, 28.0f, 115.0f);
    float v_curve = ap_preview_curve_speed(gps_slot, pt_count, &proj, prev_d,
                                           ap_state.style_a_lat_max, ap_state.style_a_comfort, max_cap,
                                           &ap_state.route_max_turn_deg, &ap_state.route_max_kappa);

    /* 7. Lateral guidance: corner-tight Pure Pursuit + strong Stanley + road-bounded passing */
    float look_d;
    if (ap_state.ego_is_boat) {
        look_d = ap_clampf(10.0f + 0.52f * v_pos, 10.0f, 30.0f);
    } else if (ap_state.route_max_turn_deg > 25.0f) {
        /* Hug corners tightly instead of chord-cutting across sidewalks/parks */
        look_d = ap_clampf(4.5f + 0.28f * v_pos, 4.5f, 13.0f);
    } else {
        look_d = ap_clampf(4.8f + 0.38f * v_pos, 4.8f, 22.0f);
    }
    ap_state.route_lookahead = look_d;

    float lpx, lpy;
    ap_sample_lookahead(gps_slot, pt_count, &proj, look_d, &lpx, &lpy);

    /* Compute road-bounded obstacle / slow-vehicle passing offset in meters (positive = right, negative = left) */
    float target_lat = 0.0f;
    float center_obs_dist = 1e30f;
    int left_lidar_clear = 1, right_lidar_clear = 1;
    if (ap_state.probe_active_count >= 5u) {
        const ApRay *rL2 = &ap_state.rays[0], *rL1 = &ap_state.rays[1], *rC = &ap_state.rays[2],
                    *rR1 = &ap_state.rays[3], *rR2 = &ap_state.rays[4];
        if (rC->hit) center_obs_dist = rC->distance;
        float side_chk = ap_maxf(12.0f, v_pos * 0.9f);
        if ((rL1->hit && rL1->distance < side_chk) || (rL2->hit && rL2->distance < side_chk * 0.75f))
            left_lidar_clear = 0;
        if ((rR1->hit && rR1->distance < side_chk) || (rR2->hit && rR2->distance < side_chk * 0.75f))
            right_lidar_clear = 0;

        float react_d = ap_maxf(14.0f, v_pos * 1.3f);
        if (rC->hit && rC->distance < react_d) {
            /* Shift ONLY toward a side that has paved road corridor + clear lidar! */
            float urg = ap_clampf(1.0f - rC->distance / react_d, 0.0f, 1.0f);
            if (left_lidar_clear && cur_lat_l >= 1.2f)
                target_lat -= ap_minf(cur_lat_l, urg * 2.8f);
            else if (right_lidar_clear && cur_lat_r >= 1.2f)
                target_lat += ap_minf(cur_lat_r, urg * 2.8f);
        } else {
            float l_risk = (rL1->hit ? (1.0f - rL1->distance / rL1->range) : 0.0f) + 0.4f * (rL2->hit ? (1.0f - rL2->distance / rL2->range) : 0.0f);
            float r_risk = (rR1->hit ? (1.0f - rR1->distance / rR1->range) : 0.0f) + 0.4f * (rR2->hit ? (1.0f - rR2->distance / rR2->range) : 0.0f);
            if (l_risk > 0.15f || r_risk > 0.15f)
                target_lat += ap_clampf((l_risk - r_risk) * 2.0f, -cur_lat_l, cur_lat_r);
        }
    }

    /* Smooth road-bounded overtaking around slower / stopped vehicles ahead */
    int actively_passing = 0;
    if (!ap_state.ego_is_boat && ap_state.mode != AP_MODE_ENTITY &&
        ap_state.has_lead_veh && ap_state.lead_gap < ap_maxf(26.0f, v_pos * 1.6f) &&
        ap_state.lead_speed < ap_maxf(5.0f, v_base * ap_state.style_pass_thresh)) {
        float pass_need = ap_state.ego_half_w + ap_state.lead_half_w + 0.90f;
        float want_left  = ap_state.lead_lat - pass_need;  /* negative */
        float want_right = ap_state.lead_lat + pass_need;  /* positive */
        int can_left  = ap_state.left_lane_clear  && left_lidar_clear  && (-want_left  <= cur_lat_l + 0.25f) && cur_lat_l >= 2.0f;
        int can_right = ap_state.right_lane_clear && right_lidar_clear && ( want_right <= cur_lat_r + 0.25f) && cur_lat_r >= 2.0f;
        if (ap_state.pass_dir == -1 && can_left) {
            target_lat = want_left;
            ap_state.pass_hold_timer = 1.1f;
            actively_passing = 1;
        } else if (ap_state.pass_dir == 1 && can_right) {
            target_lat = want_right;
            ap_state.pass_hold_timer = 1.1f;
            actively_passing = 1;
        } else if (can_left) {
            ap_state.pass_dir = -1;
            target_lat = want_left;
            ap_state.pass_hold_timer = 1.1f;
            actively_passing = 1;
        } else if (can_right) {
            ap_state.pass_dir = 1;
            target_lat = want_right;
            ap_state.pass_hold_timer = 1.1f;
            actively_passing = 1;
        }
    } else if (ap_state.pass_dir != 0 && ap_state.pass_hold_timer > 0.0f) {
        /* Hold smooth lateral clearance briefly while clearing the passed car's bumper */
        ap_state.pass_hold_timer -= dt;
        float hold_shift = (ap_state.pass_dir < 0) ? -ap_minf(cur_lat_l, 2.8f) : ap_minf(cur_lat_r, 2.8f);
        if (ap_state.pass_hold_timer > 0.0f) target_lat = hold_shift;
        else ap_state.pass_dir = 0;
    } else {
        ap_state.pass_dir = 0;
        ap_state.pass_hold_timer = 0.0f;
    }

    /* Strictly clamp ALL lateral avoidance inside the paved road corridor — NEVER swerve into parks/trees! */
    target_lat = ap_clampf(target_lat, -cur_lat_l, cur_lat_r);
    float lat_tau = (ap_fabsf(target_lat) > ap_fabsf(ap_state.avoid_lat_offset)) ? 0.22f : 0.45f;
    float lat_alpha = ap_clampf(dt / lat_tau, 0.05f, 1.0f);
    ap_state.avoid_lat_offset += (target_lat - ap_state.avoid_lat_offset) * lat_alpha;

    float seg_rx = proj.seg_dy, seg_ry = -proj.seg_dx;
    lpx += seg_rx * ap_state.avoid_lat_offset;
    lpy += seg_ry * ap_state.avoid_lat_offset;

    float dxl = lpx - ap_state.ego_x, dyl = lpy - ap_state.ego_y;
    float lx = dxl * ap_state.ego_fx + dyl * ap_state.ego_fy;
    float ly = dxl * ap_state.ego_rx + dyl * ap_state.ego_ry; /* >0 right, <0 left */
    float alpha_right = ap_atan2f(ly, ap_maxf(0.5f, lx));

    /* Pure Pursuit: Scarlett Steering > 0 = LEFT, < 0 = RIGHT */
    float steer_rad = -ap_atan2f(2.0f * ap_state.ego_wheelbase * ap_sinf(alpha_right), ap_maxf(4.0f, look_d));

    /* Stronger Stanley cross-track damping (vehicle right of path => e_ct > 0 => steer LEFT (+)) */
    float e_ct = (ap_state.ego_x - proj.cx) * seg_rx + (ap_state.ego_y - proj.cy) * seg_ry - ap_state.avoid_lat_offset;
    ap_state.route_cte = e_ct;
    steer_rad += ap_atan2f(0.85f * ap_clampf(e_ct, -12.0f, 12.0f), v_pos + 2.5f);

    /* Scarlett speed-sensitive max steering envelope matching sub_1408EE460 */
    float max_lock = ap_state.ego_max_steer;
    float slope_f  = 0.016666668f + 0.016666668f * ap_clampf(max_lock * 1.4285715f - 1.0f, 0.0f, 1.0f);
    float max_safe = ap_clampf(0.3f + slope_f * (40.0f - ap_fabsf(ap_state.ego_v_fwd)), 0.3f, max_lock);
    float max_norm = ap_clampf(max_safe / max_lock, 0.25f, 1.0f);
    float desired_steer = ap_clampf(steer_rad / max_lock, -max_norm, max_norm);
    float max_step = (ap_state.ego_is_boat ? 3.5f : 4.2f) * dt;
    float steer_norm = ap_clampf(desired_steer, ap_state.last_steer_norm - max_step, ap_state.last_steer_norm + max_step);

    /* 8. Longitudinal speed planner (arrival, ACC with clean-pass relaxation, lidar, ped) */
    float v_arr = max_cap;
    if (ap_state.mode == AP_MODE_ENTITY) {
        if (goal_dist <= ap_state.follow_distance) v_arr = 0.0f;
        else v_arr = ap_minf(max_cap, ap_sqrtf(2.0f * ap_state.style_a_comfort * (goal_dist - ap_state.follow_distance)) + 1.5f);
    } else if (ap_state.mode != AP_MODE_CRUISE && ap_state.stop_at_target) {
        float d_stop = ap_maxf(0.0f, eff_rem - ap_state.arrival_radius * 0.5f);
        v_arr = ap_sqrtf(2.0f * ap_state.style_a_comfort * d_stop);
    }

    float v_acc = max_cap;
    if (ap_state.has_lead_veh) {
        /* If we have already moved laterally clear into an adjacent paved lane to overtake, don't slam brakes! */
        int clear_pass = actively_passing && ap_state.lead_gap > 3.5f &&
            ap_fabsf(ap_state.lead_lat - ap_state.avoid_lat_offset) >= (ap_state.ego_half_w + ap_state.lead_half_w + 0.55f);
        if (!clear_pass) {
            float d_des = ap_state.style_min_gap + ap_state.style_headway * v_pos;
            if (ap_state.lead_gap <= 3.5f) {
                v_acc = 0.0f;
            } else if (ap_state.lead_gap < d_des * 1.4f) {
                float ratio = ap_clampf((ap_state.lead_gap - 3.5f) / ap_maxf(1.0f, d_des - 3.5f), 0.0f, 1.3f);
                v_acc = ap_maxf(0.0f, ap_state.lead_speed + (ratio - 0.85f) * 8.0f);
                if (ap_state.lead_gap < d_des) v_acc = ap_minf(v_acc, ap_maxf(0.0f, ap_state.lead_speed * ratio));
            }
        }
    }
    if (ap_state.has_cross_veh && ap_state.cross_ttc < 1.8f) v_acc = ap_minf(v_acc, 2.0f);

    float v_obs = max_cap;
    if (center_obs_dist < 1e20f) {
        float d_obs = ap_maxf(0.0f, center_obs_dist - 3.5f);
        v_obs = (center_obs_dist < 4.5f) ? 0.0f : ap_sqrtf(2.0f * 7.5f * d_obs);
    }
    if (ap_state.has_closest_ped) {
        float d_ped = ap_maxf(0.0f, ap_state.ped_gap - 2.5f);
        float v_ped = (ap_state.ped_gap < 4.5f) ? 0.0f : ap_sqrtf(2.0f * 8.0f * d_ped);
        v_obs = ap_minf(v_obs, v_ped);
    }

    float v_tgt = ap_maxf(0.0f, ap_minf(ap_minf(v_base, v_curve), ap_minf(v_arr, ap_minf(v_acc, v_obs))));
    ap_state.spd_target    = v_tgt;
    ap_state.spd_lim_base  = v_base;
    ap_state.spd_lim_curve = v_curve;
    ap_state.spd_lim_arrival = v_arr;
    ap_state.spd_lim_acc   = v_acc;
    ap_state.spd_lim_obs   = v_obs;

    float err = v_tgt - ap_state.ego_v_fwd;
    ap_state.speed_integral = ap_clampf(ap_state.speed_integral + err * dt, -3.0f, 3.0f);

    float thr = 0.0f, brk = 0.0f, hbrk = 0.0f;
    if (v_tgt <= 0.25f && ap_state.ego_v_fwd < 1.5f) {
        brk = 1.0f;
        hbrk = (!ap_state.ego_is_boat && ap_fabsf(ap_state.ego_v_fwd) < 0.35f) ? 1.0f : 0.0f;
        ap_state.speed_integral = 0.0f;
    } else if (err > 0.3f) {
        thr = ap_clampf(err * 0.22f + ap_state.speed_integral * 0.08f, 0.08f, 1.0f);
    } else if (err < -0.65f) {
        brk = ap_clampf((-err) * 0.26f, 0.1f, 1.0f);
        if (ap_state.speed_integral > 0.0f) ap_state.speed_integral = 0.0f;
    }

    /* 8. Stuck detection -> reverse-unstick */
    int blocked = !ap_state.ego_is_boat &&
        ((thr > 0.35f && v_tgt > 2.0f && ap_fabsf(ap_state.ego_v_fwd) < 0.6f) ||
         (center_obs_dist < 3.2f && ap_fabsf(ap_state.ego_v_fwd) < 1.0f));
    if (blocked) {
        ap_state.stuck_timer += dt;
        if (ap_state.stuck_timer >= 1.6f) {
            if (ap_state.elapsed_sec - ap_state.recovery_win_start > 15.0f) {
                ap_state.recovery_win_start = ap_state.elapsed_sec;
                ap_state.recovery_count = 0;
            }
            if (++ap_state.recovery_count > 3u) {
                ap_finish_state(AP_STATE_STUCK, ped, veh, 1);
                ap_state.cmd_err = 13; /* stuck */
                return;
            }
            float lc = (ap_state.probe_active_count >= 5u) ? (ap_state.rays[0].distance + ap_state.rays[1].distance) : 1.0f;
            float rc = (ap_state.probe_active_count >= 5u) ? (ap_state.rays[3].distance + ap_state.rays[4].distance) : 1.0f;
            ap_state.state = AP_STATE_REVERSING;
            ap_state.reverse_timer = 1.6f;
            ap_state.reverse_steer = (lc >= rc) ? -0.75f : 0.75f;
            ap_state.stuck_timer = 0.0f;
        }
    } else {
        ap_state.stuck_timer = ap_maxf(0.0f, ap_state.stuck_timer - 2.0f * dt);
    }

    /* 9. Actuate CVehicleControlComponent directly in C (durationMs = 0 auto-clears next frame) */
    ap_write_all_controls(ctrl, thr, brk, steer_norm, desired_steer, hbrk, ctrl_flags);
    ap_update_ctrl_readback(ctrl);
    ap_state.route_eta = (ap_state.mode != AP_MODE_CRUISE && v_pos > 1.0f) ? (eff_rem / v_pos) : -1.0f;
}

static void ap_handle_command(uint8_t *ped, uint8_t *veh, float dt) {
    uint32_t c = ap_state.cmd;
    if (c == AP_CMD_NONE) return;
    ap_state.cmd = AP_CMD_NONE;
    ap_state.cmd_err = 0;

    if (c == AP_CMD_SET_WP) {
        ap_set_waypoint_native(ap_state.wp_cmd_x, ap_state.wp_cmd_y, ap_state.wp_cmd_z);
        ap_state.cmd_ack = ap_state.cmd_seq;
        return;
    }
    if (c == AP_CMD_CLEAR_WP) {
        ap_clear_waypoint_native();
        ap_state.cmd_ack = ap_state.cmd_seq;
        return;
    }
    if (c == AP_CMD_STOP) {
        ap_finish_state(AP_STATE_IDLE, ped, veh, 0);
        ap_state.cmd_ack = ap_state.cmd_seq;
        return;
    }
    if (c == AP_CMD_SENSE) {
        if (!ped || !veh) { ap_state.cmd_err = 1; ap_state.cmd_ack = ap_state.cmd_seq; return; }
        ap_read_ego(veh, 0.016f);
        uint32_t sv = ap_state.avoid_vehicles, sp = ap_state.avoid_peds, so = ap_state.avoid_obstacles;
        ap_state.avoid_vehicles = 1; ap_state.avoid_peds = 1; ap_state.avoid_obstacles = 1;
        ap_sense_actors(veh, *(const uint32_t *)(ped + 156));
        ap_sense_lidar(veh, 0, 1);
        ap_state.avoid_vehicles = sv; ap_state.avoid_peds = sp; ap_state.avoid_obstacles = so;
        ApRoadNode rn;
        float rdist = 0.0f;
        if (ap_find_nearest_road_node(ap_state.ego_x, ap_state.ego_y, ap_state.ego_z, 1,
                                      ap_state.ego_fx, ap_state.ego_fy, 0, 85.0f, &rn, &rdist)) {
            ap_state.road_nearest_addr  = rn.addr;
            ap_state.road_nearest_x     = rn.x;
            ap_state.road_nearest_y     = rn.y;
            ap_state.road_nearest_z     = rn.z;
            ap_state.road_nearest_dist  = rdist;
            ap_state.road_speed_limit   = rn.speed_limit;
            ap_state.road_nearest_kind  = rn.kind;
            ap_state.road_nearest_links = rn.link_count;
        } else {
            ap_state.road_nearest_addr = 0xffffffffu;
        }
        ap_read_manual_input((int)ap_state.ego_is_boat);
        ap_read_native_da(ped, veh);
        ap_update_ctrl_readback(ap_veh_ctrl_ptr(veh));
        ap_state.cmd_ack = ap_state.cmd_seq;
        return;
    }
    if (c == AP_CMD_CONFIG) {
        if (ap_state.set_waypoint && ap_state.mode == AP_MODE_COORDS && ap_state.has_target)
            ap_set_waypoint_native(ap_state.target_x, ap_state.target_y, ap_state.target_z);
        if (ap_state.engine == AP_ENGINE_NATIVE) {
            if (!ped || !ap_apply_native_da(ped)) ap_state.cmd_err = 5;
            else ap_state.state = AP_STATE_NATIVE;
        } else {
            ap_restore_native_da(ped);
            if (ap_state.state == AP_STATE_NATIVE) ap_state.state = AP_STATE_DRIVING;
        }
        ap_state.cmd_ack = ap_state.cmd_seq;
        return;
    }
    if (c == AP_CMD_START) {
        if (!ped) { ap_state.cmd_err = 1; ap_state.cmd_ack = ap_state.cmd_seq; return; }
        if (!veh) { ap_state.cmd_err = 2; ap_state.cmd_ack = ap_state.cmd_seq; return; }
        int8_t vk = *(const int8_t *)(veh + 250);
        if (!ap_state.allow_unsupported && (vk == 1 || vk == 5 || vk == 6 || vk == 14)) {
            ap_state.cmd_err = 3; ap_state.cmd_ack = ap_state.cmd_seq; return;
        }
        if (ap_state.engine == AP_ENGINE_CTRL && !ap_veh_ctrl_ptr(veh)) {
            ap_state.cmd_err = 4; ap_state.cmd_ack = ap_state.cmd_seq; return;
        }
        if (ap_state.mode == AP_MODE_COORDS && ap_state.set_waypoint && ap_state.has_target)
            ap_set_waypoint_native(ap_state.target_x, ap_state.target_y, ap_state.target_z);

        ap_restore_native_da(ped);
        ap_state.active              = 1;
        ap_state.vehicle_handle      = *(const uint32_t *)(veh + 156);
        ap_state.player_handle       = *(const uint32_t *)(ped + 156);
        ap_state.pending_release_handle = 0;
        ap_state.route_count         = 0;
        ap_state.route_index         = 0;
        ap_state.route_source        = AP_ROUTE_NONE;
        ap_state.cruise_len          = 0;
        ap_state.last_replan_sec     = -10.0f;
        ap_state.has_prev_pos        = 0;
        ap_state.avoid_lat_offset    = 0.0f;
        ap_state.pass_dir            = 0;
        ap_state.pass_hold_timer     = 0.0f;
        ap_state.last_steer_norm     = 0.0f;
        ap_state.last_desired_steer  = 0.0f;
        ap_state.last_throttle       = 0.0f;
        ap_state.last_brake          = 0.0f;
        ap_state.last_handbrake      = 0.0f;
        ap_state.speed_integral      = 0.0f;
        ap_state.stuck_timer         = 0.0f;
        ap_state.reverse_timer       = 0.0f;
        ap_state.recovery_count      = 0;
        ap_state.yield_idle_timer    = 0.0f;
        ap_state.arrival_hold_timer  = 0.0f;
        ap_state.ticks               = 0;
        ap_state.probe_active_count  = 0;
        ap_state.cached_steer_handle = 0;

        if (ap_state.engine == AP_ENGINE_NATIVE) {
            if (!ap_apply_native_da(ped)) {
                ap_state.active = 0; ap_state.state = AP_STATE_IDLE; ap_state.cmd_err = 5;
            } else {
                ap_state.state = AP_STATE_NATIVE;
                ap_read_native_da(ped, veh);
            }
        } else {
            ap_state.state = AP_STATE_DRIVING;
            ap_step_core(ped, veh, dt);
        }
        ap_state.cmd_ack = ap_state.cmd_seq;
    }
}

/* Runtime ABI / symbol-binding / float self-test run by JS before attaching to rage_AppFrame */
uint32_t ap_selftest(uint32_t magic) {
    if (!ap_valid_ptr(&ap_env_sym) || !ap_valid_ptr(&ap_state_sym) || !ap_valid_ptr(&ap_astar_sym))
        return 0;
    if (ap_env.h_throttle != magic) return 0;
    float d = ap_hypotf(ap_state.buf_wp_vec[0] - 120.0f, ap_state.buf_wp_vec[1] - 120.0f);
    if (!ap_isfinite(d) || d > 0.01f) return 0;
    return (uint32_t)sizeof(ApEnv) ^ ((uint32_t)sizeof(ApState) << 16);
}

/* Native Interceptor.attach(frameTarget, { onLeave: ap_on_frame }) entry point */
void ap_on_frame(GumInvocationContext *ic) {
    (void)ic;
    if (!ap_state.active && ap_state.cmd == AP_CMD_NONE && ap_state.pending_release_handle == 0) return;

    /* Pause / app state check (3 loads!) */
    if (!ap_env.g_capp || *(const int16_t *)(ap_env.g_capp + 16) != 3) return;
    if ((ap_env.game_paused && *ap_env.game_paused) || (ap_env.sys_paused && *ap_env.sys_paused)) {
        if (ap_state.cmd == AP_CMD_STOP) {
            ap_finish_state(AP_STATE_IDLE, NULL, NULL, 0);
            ap_state.cmd = AP_CMD_NONE;
            ap_state.cmd_ack = ap_state.cmd_seq;
        }
        return;
    }

    /* Native game dt from fwTimerInstance (+12 = stepSec), safe fallback 16ms */
    float dt = 0.016f;
    if (ap_env.fw_timer_game) {
        float step = *(const float *)(ap_env.fw_timer_game + 12);
        if (ap_isfinite(step) && step >= 0.002f && step <= 0.10f) dt = step;
    }

    uint8_t *ped_raw = ap_env.g_local_player_ped ? *(uint8_t **)ap_env.g_local_player_ped : NULL;
    uint8_t *ped = ap_entity_from_ptr(ped_raw, 3);
    uint8_t *veh = ped ? ap_player_vehicle(ped) : NULL;

    if (ap_state.cmd != AP_CMD_NONE) {
        uint32_t c = ap_state.cmd;
        ap_handle_command(ped, veh, dt);
        /* Avoid even a 1-frame actuation blip on live config/waypoint commands while active. */
        if (c == AP_CMD_START || c == AP_CMD_STOP || c == AP_CMD_SENSE || !ap_state.active) return;
    }

    if (!ap_state.active) {
        if (ap_state.pending_release_handle != 0) {
            uint32_t rh = ap_state.pending_release_handle;
            ap_state.pending_release_handle = 0;
            uint8_t *rv = ap_pool_resolve(ap_pool_open(2), 2, rh);
            if (rv) ap_release_controls(rv, 0);
        }
        return;
    }

    if (!ped || *(const uint32_t *)(ped + 156) != ap_state.player_handle ||
        !veh || *(const uint32_t *)(veh + 156) != ap_state.vehicle_handle) {
        ap_finish_state(AP_STATE_IDLE, ped, NULL, 0);
        return;
    }

    ap_step_core(ped, veh, dt);
}
