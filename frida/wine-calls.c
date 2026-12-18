// Linux Frida uses SysV x86-64. The Scarlett PE uses Microsoft x64.
// Keep these leaf adapters freestanding and relocation-free.
typedef void (__attribute__((ms_abi)) *SetPosition)(void *, const float *, unsigned, unsigned char, unsigned char);
typedef void (__attribute__((ms_abi)) *ExplosionEffects)(void *);
typedef void (__attribute__((ms_abi)) *ReadVelocity)(void *, float *);
typedef void (__attribute__((ms_abi)) *SetVelocities)(void *, const float *, const float *);
typedef unsigned long long (__attribute__((ms_abi)) *ReadMoney)(void);
typedef void (__attribute__((ms_abi)) *SubmitCash)(void *, unsigned *, const void *, const unsigned char *);
typedef unsigned (__attribute__((ms_abi)) *GameWords)(void *, void *, void *, void *);
typedef void (__attribute__((ms_abi)) *DoorRatio)(void *, float);
typedef void (__attribute__((ms_abi)) *FloatWord)(void *, float, unsigned);
typedef void (__attribute__((ms_abi)) *VehCtrlWrite)(void *, unsigned long long, const void *, unsigned, unsigned);
typedef float (__attribute__((ms_abi)) *VehMaxSteer)(unsigned, unsigned char);
typedef void *(__attribute__((ms_abi)) *GamePtr4)(void *, void *, void *, void *);
typedef unsigned (__attribute__((ms_abi)) *InvResolveDest)(void *, unsigned, long long, void *, void *, void *);
typedef void *(__attribute__((ms_abi)) *InvAddActionInit)(
    void *, unsigned, long long, const void *, unsigned, unsigned char, unsigned, const void *, const void *, unsigned char);
typedef void *(__attribute__((ms_abi)) *EntityAddComp)(
    void *, void *, unsigned, unsigned, unsigned char, unsigned char, unsigned char, unsigned char, unsigned);
typedef unsigned char (__attribute__((ms_abi)) *VehDirtLayer)(
    void *, float, unsigned, unsigned char, unsigned char, void *);
typedef void (__attribute__((ms_abi)) *VehWashFloat)(void *, float, unsigned char, void *);
typedef unsigned char (__attribute__((ms_abi)) *VehWashGrime)(
    void *, float, unsigned char, unsigned char, void *);

typedef struct {
    void *action;
    const void *dest_guid;
    const void *null_guid;
    const void *user_data;
    long long quantity;
    unsigned item_hash;
    unsigned slot_hash;
    unsigned reason_hash;
    unsigned _pad;
} InvAddInitArgs;

void *game_ptr4(GamePtr4 fn, void *a, void *b, void *c, void *d)
{
    return fn(a, b, c, d);
}

unsigned inv_resolve_dest(InvResolveDest fn, void *inv, unsigned item_hash, long long qty, void *out_list)
{
    return fn(inv, item_hash, qty, out_list, (void *)0, (void *)0);
}

void *inv_add_action_init(InvAddActionInit fn, const InvAddInitArgs *args)
{
    return fn(args->action, args->item_hash, args->quantity, args->dest_guid, args->slot_hash,
              0, args->reason_hash, args->null_guid, args->user_data, 1);
}

void *entity_add_comp33(EntityAddComp fn, void *mgr, void *entity, unsigned comp_flags)
{
    return fn(mgr, entity, comp_flags, 33, 1, 1, 1, 1, 5);
}

void *entity_add_comp(EntityAddComp fn, void *mgr, void *entity, unsigned comp_flags, unsigned comp_id)
{
    return fn(mgr, entity, comp_flags, comp_id, 1, 1, 1, 1, 5);
}

unsigned game_words(GameWords fn, void *a, void *b, void *c, void *d)
{
    return fn(a, b, c, d);
}

void door_ratio(DoorRatio fn, void *door, float ratio)
{
    fn(door, ratio);
}

void float_word(FloatWord fn, void *target, float value, unsigned flags)
{
    fn(target, value, flags);
}

void veh_ctrl_write(VehCtrlWrite fn, void *ctrl, unsigned key_hi, const void *val8, unsigned flags, unsigned duration_ms)
{
    fn(ctrl, ((unsigned long long)key_hi) << 32, val8, flags, duration_ms);
}

float veh_max_steer(VehMaxSteer fn, unsigned veh_handle, unsigned char veh_kind)
{
    return fn(veh_handle, veh_kind);
}

void submit_cash(SubmitCash submit, void *inventory, unsigned *out, const void *context, const unsigned char *flags)
{
    submit(inventory, out, context, flags);
}

unsigned long long read_money(ReadMoney read)
{
    return read();
}

void read_velocity(ReadVelocity read, void *physics, float *out)
{
    read(physics, out);
}

void set_velocities(SetVelocities set, void *physics, const float *linear, const float *angular)
{
    set(physics, linear, angular);
}

void move_player(SetPosition move, void *entity, const float *world)
{
    move(entity, world, 1, 1, 1);
}

void vehicle_effects(ExplosionEffects submit, void *vehicle)
{
    submit(vehicle);
}

void veh_dirt_layer(VehDirtLayer fn, void *gfx, float level, unsigned layer)
{
    fn(gfx, level, layer, 0, 1, (void *)0);
}

void veh_wash_float(VehWashFloat fn, void *gfx, float level)
{
    fn(gfx, level, 0, (void *)0);
}

void veh_wash_grime(VehWashGrime fn, void *gfx, float level)
{
    fn(gfx, level, 0, 1, (void *)0);
}
