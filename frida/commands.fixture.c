// Stand-ins for the PE routines. Record what the MS x64 callee actually received.
#include <stdint.h>
void *receiver;
float destination[4];
unsigned flags;
__attribute__((ms_abi)) unsigned simulated_words(void *entity, uintptr_t level, void *c, void *d)
{
    receiver = entity;
    return c || d ? 99 : (unsigned)level;
}
uintptr_t word_args[4];
__attribute__((ms_abi)) unsigned simulated_words4(void *a, uintptr_t b, uintptr_t c, uintptr_t d)
{
    receiver = a;
    word_args[0] = (uintptr_t)a;
    word_args[1] = b;
    word_args[2] = c;
    word_args[3] = d;
    return (unsigned)b;
}
float float_arg;
unsigned word_flag_arg;
__attribute__((ms_abi)) void simulated_float_word(void *target, float value, unsigned arg_flags)
{
    receiver = target;
    float_arg = value;
    word_flag_arg = arg_flags;
}
__attribute__((ms_abi,noinline)) unsigned simulated_crime_submit(unsigned char *crime, void *witness)
{
    (void)witness;
    return *(uint32_t *)(crime + 192);
}
unsigned submit_crime(unsigned char *crime, void *witness)
{
    return simulated_crime_submit(crime, witness);
}
__attribute__((ms_abi)) void simulated_ratio(float *out, float ratio) { *out = ratio; }
// Exercise the real interceptor with a Win64 ECX argument and AL result.
volatile uint32_t last_item;
__attribute__((ms_abi,noinline)) unsigned char simulated_item_query(uint32_t key)
{
    last_item = key;
    return key == 15;
}
unsigned query_item(uint32_t key) { return simulated_item_query(key); }
uint64_t *shared_cash, *pickup_cash, *bank_cash;
uint32_t buckme_other_override;
uint64_t buckme_other_sum;
uint16_t *account_count;
uint32_t create_template, credit_template, credit_parameter;
__attribute__((ms_abi)) uint64_t cashOtherGroups(void) { return buckme_other_override ? buckme_other_sum : *bank_cash; }
__attribute__((ms_abi)) uint64_t cashTotal(void) { return *shared_cash + *pickup_cash + cashOtherGroups(); }
__attribute__((ms_abi)) uint64_t cashSharedGroup(void) { return *shared_cash; }
__attribute__((ms_abi)) uint64_t cashPickupGroup(void) { return *pickup_cash; }

struct CashParameter { uint32_t key; float value; uint32_t flags; };
struct CashContext {
    void *vtable;
    uint64_t reserved;
    uint32_t reason, flags, template_id, extra, capacity, count;
    struct CashParameter *records;
    uint64_t empty[2];
};
unsigned cash_mode, cash_calls;
__attribute__((ms_abi)) void simulated_cash(void *inventory, unsigned *out,
                                          const struct CashContext *ctx, const unsigned char *options)
{
    ++cash_calls;
    receiver = inventory;
    if (*options || !ctx->vtable || ctx->reserved || ctx->flags || ctx->extra ||
        ctx->empty[0] || ctx->empty[1] || ctx->reason != 0xbc9403c8 || cash_mode == 1) return;
    if (ctx->template_id == create_template) {
        if (ctx->capacity || ctx->count || ctx->records || *account_count) return;
        *out = 43;
        if (cash_mode == 0) *account_count = 1;
        return;
    }
    if (ctx->capacity != 1 || ctx->count != 1 || !ctx->records || ctx->records->flags) return;
    if (ctx->template_id == credit_template) {
        if (*account_count != 1 || ctx->records->key != credit_parameter) return;
        *out = 44;
        if (cash_mode == 0) *bank_cash += (uint64_t)ctx->records->value;
        return;
    }
    if (ctx->template_id != 0xe9458527 || ctx->records->key != 0x64c35a35) return;
    *out = 42;
    if (cash_mode == 0) *pickup_cash += (uint64_t)ctx->records->value;
}

struct Motion {
    void *vtable;
    uintptr_t owner;
    float *linear;
    float angular[4];
};

__attribute__((ms_abi)) void simulated_linear(struct Motion *body, float *out)
{
    receiver = body;
    for (int i = 0; i < 4; ++i) out[i] = body->linear[i];
}

__attribute__((ms_abi)) void simulated_angular(struct Motion *body, float *out)
{
    receiver = body;
    for (int i = 0; i < 4; ++i) out[i] = body->angular[i];
}

__attribute__((ms_abi)) void simulated_velocities(struct Motion *body, const float *linear, const float *angular)
{
    receiver = body;
    if (((uintptr_t)linear | (uintptr_t)angular) & 15) return;
    for (int i = 0; i < 4; ++i)
        if (linear[i] != 0 || angular[i] != body->angular[i]) return;
    for (int i = 0; i < 4; ++i) body->linear[i] = linear[i];
}

__attribute__((ms_abi)) void simulated_move(void *entity, const float *world, unsigned update,
                                           unsigned char physics, unsigned char warp)
{
    receiver = entity;
    flags = update | (physics << 8) | (warp << 16);
    if (((uintptr_t)world & 15) != 0) flags = 0;
    for (int i = 0; i < 4; ++i) destination[i] = world[i];
}

__attribute__((ms_abi)) void simulated_effects(void *vehicle)
{
    receiver = vehicle;
    flags = 0;
}

uint32_t last_ctrl_key, last_ctrl_flags, last_ctrl_dur, ctrl_write_calls;
float last_ctrl_val;
__attribute__((ms_abi)) void simulated_veh_ctrl_write(unsigned char *ctrl, uint64_t key64,
                                                      const uint32_t *val8, uint32_t arg_flags, uint32_t dur_ms)
{
    receiver = ctrl;
    ++ctrl_write_calls;
    if ((key64 & 0xffffffffull) != 0 || val8[1] != 0) {
        last_ctrl_key = 0xffffffffu;
        return;
    }
    uint32_t h = (uint32_t)(key64 >> 32);
    float v = *(const float *)val8;
    last_ctrl_key = h;
    last_ctrl_val = v;
    last_ctrl_flags = arg_flags;
    last_ctrl_dur = dur_ms;
    uint32_t *countp = (uint32_t *)(ctrl + 92);
    unsigned char *arr = *(unsigned char **)(ctrl + 96);
    if (!arr) return;
    uint32_t n = *countp;
    for (uint32_t i = 0; i < n && i < 32; ++i) {
        unsigned char *row = arr + 24u * i;
        if (*(uint32_t *)row == 0 && *(uint32_t *)(row + 4) == h) {
            *(float *)(row + 8) = v;
            *(uint32_t *)(row + 12) = 0;
            *(uint32_t *)(row + 16) = arg_flags;
            *(uint32_t *)(row + 20) = dur_ms;
            return;
        }
    }
    if (n < 32) {
        unsigned char *row = arr + 24u * n;
        *(uint32_t *)row = 0;
        *(uint32_t *)(row + 4) = h;
        *(float *)(row + 8) = v;
        *(uint32_t *)(row + 12) = 0;
        *(uint32_t *)(row + 16) = arg_flags;
        *(uint32_t *)(row + 20) = dur_ms;
        *countp = n + 1;
    }
}

uint32_t last_steer_handle;
uint8_t last_steer_kind;
__attribute__((ms_abi)) float simulated_veh_max_steer(uint32_t veh_handle, uint8_t veh_kind)
{
    last_steer_handle = veh_handle;
    last_steer_kind = veh_kind;
    return (veh_kind >= 9 && veh_kind <= 11) ? 0.80f : 0.65f;
}

uint32_t probe_calls, probe_obs_enabled;
float probe_obs_x, probe_obs_y, probe_obs_r, probe_obs_nz;
__attribute__((ms_abi)) unsigned simulated_world_probe(void *ignore_entity, const float *s,
                                                       const float *e, unsigned char *res)
{
    receiver = ignore_entity;
    ++probe_calls;
    if ((((uintptr_t)s | (uintptr_t)e) & 15u) != 0) return 0;
    if (*(uint32_t *)(res + 36) != 0xffffffffu || *(uint16_t *)(res + 40) != 0xffffu) return 0;
    if (!probe_obs_enabled) return 0;
    float dx = e[0] - s[0], dy = e[1] - s[1];
    float fx = s[0] - probe_obs_x, fy = s[1] - probe_obs_y;
    float a = dx * dx + dy * dy;
    if (a < 1e-6f) return 0;
    float b = 2.0f * (fx * dx + fy * dy);
    float c = fx * fx + fy * fy - probe_obs_r * probe_obs_r;
    float disc = b * b - 4.0f * a * c;
    if (disc < 0.0f) return 0;
    // Newton-Raphson sqrt to keep fixture freestanding-simple without -lm
    float r = disc > 0.0f ? disc : 0.0f;
    if (r > 0.0f) {
        float x = r > 1.0f ? r * 0.5f : 1.0f;
        for (int k = 0; k < 12; ++k) x = 0.5f * (x + r / x);
        r = x;
    }
    float t = (-b - r) / (2.0f * a);
    if (t < 0.0f || t > 1.0f) return 0;
    float *pos = (float *)(res + 0);
    float *nrm = (float *)(res + 16);
    pos[0] = s[0] + dx * t;
    pos[1] = s[1] + dy * t;
    pos[2] = s[2];
    pos[3] = 0.0f;
    nrm[0] = 0.0f;
    nrm[1] = probe_obs_nz >= 0.5f ? 0.0f : -1.0f;
    nrm[2] = probe_obs_nz;
    nrm[3] = 0.0f;
    return 1;
}

float wp_set_xyz[3];
uint32_t wp_set_calls, wp_clear_calls;
__attribute__((ms_abi)) unsigned simulated_waypoint_set(unsigned char *mgr, const float *xyz, void *c, void *d)
{
    (void)c; (void)d;
    receiver = mgr;
    ++wp_set_calls;
    wp_set_xyz[0] = xyz[0];
    wp_set_xyz[1] = xyz[1];
    wp_set_xyz[2] = xyz[2];
    *(float *)(mgr + 20) = xyz[0];
    *(float *)(mgr + 24) = xyz[1];
    *(uint8_t *)(mgr + 46) = 1;
    return 1;
}

__attribute__((ms_abi)) unsigned simulated_waypoint_clear(unsigned char *mgr, uintptr_t b, void *c, void *d)
{
    (void)b; (void)c; (void)d;
    receiver = mgr;
    ++wp_clear_calls;
    *(uint8_t *)(mgr + 46) = 0;
    *(uint64_t *)(mgr + 8) = 0;
    return 1;
}

uintptr_t ptr4_args[4];
uint32_t ptr4_calls;
void *ptr4_ret;
__attribute__((ms_abi)) void *simulated_ptr4(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)
{
    ++ptr4_calls;
    receiver = (void *)a;
    ptr4_args[0] = a;
    ptr4_args[1] = b;
    ptr4_args[2] = c;
    ptr4_args[3] = d;
    return ptr4_ret;
}

uint32_t reg_resolve_calls, reg_resolve_item, reg_resolve_null_extra;
int64_t reg_resolve_qty;
void *reg_resolve_out;
__attribute__((ms_abi)) uint32_t simulated_inv_resolve_dest(
    void *inv, uint32_t item, int64_t qty, void *out_list, void *e, void *f)
{
    ++reg_resolve_calls;
    receiver = inv;
    reg_resolve_item = item;
    reg_resolve_qty = qty;
    reg_resolve_out = out_list;
    reg_resolve_null_extra = (e == 0 && f == 0) ? 1u : 0u;
    return reg_resolve_null_extra;
}

uint32_t reg_add_init_calls, reg_add_init_item, reg_add_init_slot, reg_add_init_reason;
uint8_t reg_add_init_flag6, reg_add_init_flag10;
int64_t reg_add_init_qty;
void *reg_add_init_action, *reg_add_init_dest, *reg_add_init_null, *reg_add_init_ud;
__attribute__((ms_abi)) void *simulated_inv_add_action_init(
    void *action, uint32_t item, int64_t qty, void *dest_guid, uint32_t slot,
    uint8_t flag6, uint32_t reason, void *null_guid, void *user_data, uint8_t flag10)
{
    ++reg_add_init_calls;
    receiver = action;
    reg_add_init_action = action;
    reg_add_init_item = item;
    reg_add_init_qty = qty;
    reg_add_init_dest = dest_guid;
    reg_add_init_slot = slot;
    reg_add_init_flag6 = flag6;
    reg_add_init_reason = reason;
    reg_add_init_null = null_guid;
    reg_add_init_ud = user_data;
    reg_add_init_flag10 = flag10;
    return action;
}

uint32_t reg_add_comp_calls, reg_add_comp_flags, reg_add_comp_id, reg_add_comp_prio, reg_add_comp_ok;
void *reg_add_comp_entity;
__attribute__((ms_abi)) void *simulated_entity_add_comp33(
    void *mgr, void *entity, uint32_t comp_flags, uint32_t comp_id,
    uint8_t a5, uint8_t a6, uint8_t a7, uint8_t a8, uint32_t prio)
{
    ++reg_add_comp_calls;
    receiver = mgr;
    reg_add_comp_entity = entity;
    reg_add_comp_flags = comp_flags;
    reg_add_comp_id = comp_id;
    reg_add_comp_prio = prio;
    reg_add_comp_ok = ((comp_id == 30u || comp_id == 33u) && a5 == 1u && a6 == 1u && a7 == 1u && a8 == 1u && prio == 5u) ? 1u : 0u;
    return entity;
}

uintptr_t rel_key_arg;
float rel_float_arg;
uint32_t rel_key_float_calls;
__attribute__((ms_abi)) void simulated_key_float(void *key, float value)
{
    ++rel_key_float_calls;
    receiver = key;
    rel_key_arg = (uintptr_t)key;
    rel_float_arg = value;
}

uint32_t veh_dirt_calls, veh_dirt_layer_arg, veh_dirt_ok;
float veh_dirt_level_arg;
__attribute__((ms_abi)) unsigned char simulated_veh_dirt_layer(
    void *gfx, float level, uint32_t layer, uint8_t lock, uint8_t force, void *shader)
{
    ++veh_dirt_calls;
    receiver = gfx;
    veh_dirt_level_arg = level;
    veh_dirt_layer_arg = layer;
    veh_dirt_ok = (lock == 0u && force == 1u && shader == 0) ? 1u : 0u;
    return (unsigned char)veh_dirt_ok;
}

uint32_t veh_wash_float_calls, veh_wash_float_ok;
float veh_wash_float_arg;
__attribute__((ms_abi)) void simulated_veh_wash_float(
    void *gfx, float level, uint8_t lock, void *shader)
{
    ++veh_wash_float_calls;
    receiver = gfx;
    veh_wash_float_arg = level;
    veh_wash_float_ok = (lock == 0u && shader == 0) ? 1u : 0u;
}

uint32_t veh_wash_grime_calls, veh_wash_grime_ok;
float veh_wash_grime_arg;
__attribute__((ms_abi)) unsigned char simulated_veh_wash_grime(
    void *gfx, float level, uint8_t lock, uint8_t force, void *shader)
{
    ++veh_wash_grime_calls;
    receiver = gfx;
    veh_wash_grime_arg = level;
    veh_wash_grime_ok = (lock == 0u && force == 1u && shader == 0) ? 1u : 0u;
    return (unsigned char)veh_wash_grime_ok;
}
