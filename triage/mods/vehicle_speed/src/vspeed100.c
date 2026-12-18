/*
 * SUPERSEDED by mod/vspeed100/ (F-057). The plane hook below is wrong: it compares
 * the wrong object, so it never runs. Kept for reference only.
 *
 * vspeed100.c: 100x speed for the player's car, plane or boat.
 * Specification: ../SPEC.md. Evidence: findings.md section B and F-051..F-056.
 *
 * Derived from static analysis and never run.
 *
 * Syntax check:
 *   x86_64-w64-mingw32-gcc -fsyntax-only -std=c11 -Wall -Wextra vspeed100.c
 * Build:
 *   x86_64-w64-mingw32-gcc -shared -O2 -o amd_fidelityfx_loader_xbox.dll vspeed100.c vspeed100.def
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <string.h>

/* ------------------------------------------------------------------ policy */
#define SPEED_FACTOR      100.0f
#define CAP_AIR_MPS       20000.0f  /* physics speed limits while the mod is active */
#define CAP_GROUND_MPS    10000.0f
#define CAP_WATER_MPS     4000.0f
#define GROUND_MAX_STEP_M 100.0f    /* metres per frame; keeps cars on loaded collision */
#define STREAM_JUMP_M     300.0f    /* the game pauses map streaming above this */
#define LIFT_REF_MPS      80.0f     /* above this, plane lift is held constant */

/* --------------------------------------------------------------- addresses */
#define IDB_BASE 0x140000000ULL
static uintptr_t g_base;
#define VA(idb) (g_base + (uintptr_t)((idb) - IDB_BASE))

#define PE_TIMESTAMP   0x6AF783D4u  /* B-208, F-053 */
#define PE_SIZEOFIMAGE 0x0B06D000u
#define PE_CHECKSUM    0x072AA97Fu
#define PE_ENTRY_RVA   0x056A1EC8u

#define VA_APPFRAME_FNPTR   0x146845E20ULL /* B-202 */
#define VA_APPFRAME_DEFAULT 0x1400661E0ULL
#define VA_G_CAPP           0x1471273A0ULL /* i16 state +16, next +18; 3 = RunGame */
#define VA_GAME_DT          0x14ABBEF4CULL /* float, seconds */

#define VA_VEHICLE_POOL_PTR 0x14ABBE8C8ULL /* E-008, E-009 */
#define VA_LOCAL_PLAYER_PED 0x14AB56E38ULL
#define VA_PED_GET_TU       0x144DD7540ULL /* all of these: ptr fn(u32 handle) */
#define VA_GET_HANDLING     0x144FE37F0ULL
#define VA_GET_FLIGHTMODEL  0x145057780ULL
#define VA_GET_VEHPHYS      0x144DB7A10ULL
#define VA_GET_PHYSHOLDER   0x144E25990ULL

#define VA_PLANE_SLOT126    0x1465125C0ULL /* vtable 0x1465121D0 + 126*8 (B-111) */
#define VA_PLANE_FLIGHT     0x1456AE7C0ULL /* its value: void (vehphys, float dt) */

/* Two-byte code patches, each active only while needed. */
#define VA_STREAM_JBE       0x140CA3473ULL /* 76 05 -> EB 05 (B-207) */
#define VA_FORCE_CLAMP_JNB  0x1402C92C4ULL /* 73 3E -> 90 90 (F-055) */
#define VA_BOAT_500_JZ      0x1402D023FULL /* 74 05 -> EB 05 (B-117) */

/* ----------------------------------------------------------------- layouts */
#define ENT_TYPEBYTE     0x30
#define ENT_PHINST       0x38
#define ENT_HANDLE       0x9C
#define VEH_TYPE         0xFA
#define INST_ARCH        0x08
#define INST_COLLIDER    0x20   /* null while asleep */
#define INST_KINEMATIC   0x28   /* non-null: leave alone */
#define ARCH_TYPE        0x10   /* <= 0: engine uses a hardcoded 150 m/s */
#define ARCH_MAXSPEED    0x64
#define ARCH_LINEAR_V    0x80   /* damping, vec3 */
#define ARCH_LINEAR_V2   0x90
#define COL_VELOCITY     0xD0
#define COL_VT_SETVEL    0x38   /* void (collider, const vec4 *aligned16) */
#define VP_SPEED_PCT     0x460  /* top-speed percentage (B-016) */
#define FM_SIDESLIP      80
#define FM_LIFT          112
#define FM_VCLAMP        116    /* airspeed limit used by the thrust fall-off */
#define HASH_BOAT        0x8E179807u
#define BOAT_TOPSPEED    32     /* m/s (B-116) */
#define BOAT_SLIP        52
#define BOAT_LOAD        56

enum vclass { VC_SKIP, VC_GROUND, VC_AIR, VC_HELI, VC_WATER };

static enum vclass classify(int8_t t)
{
    switch (t) {
    case 0: case 2: case 7: case 8:  return VC_GROUND; /* car, quad, bike, bicycle */
    case 1:                          return VC_AIR;    /* plane */
    case 5: case 6:                  return VC_HELI;   /* heli, blimp */
    case 9: case 10: case 11:        return VC_WATER;  /* boat, canoe, unknown 11 */
    default:                         return VC_SKIP;
    }
}

typedef uint8_t *(*fn_comp)(uint32_t);
static uint8_t *comp(uint64_t va, uint32_t handle) { return ((fn_comp)VA(va))(handle); }

/* ------------------------------------------------------------ code patches */
struct patch { uint64_t va; uint8_t orig[2], repl[2]; BOOL on; };
static struct patch g_stream = { VA_STREAM_JBE,      { 0x76, 0x05 }, { 0xEB, 0x05 }, FALSE };
static struct patch g_clamp  = { VA_FORCE_CLAMP_JNB, { 0x73, 0x3E }, { 0x90, 0x90 }, FALSE };
static struct patch g_boat   = { VA_BOAT_500_JZ,     { 0x74, 0x05 }, { 0xEB, 0x05 }, FALSE };

static BOOL patch_matches(const struct patch *p)
{
    return memcmp((const void *)VA(p->va), p->orig, 2) == 0;
}

static void patch_set(struct patch *p, BOOL on)
{
    void *at = (void *)VA(p->va);
    DWORD old, tmp;
    if (p->on == on || !VirtualProtect(at, 2, PAGE_EXECUTE_READWRITE, &old)) return;
    memcpy(at, on ? p->repl : p->orig, 2);
    VirtualProtect(at, 2, old, &tmp);
    FlushInstructionCache(GetCurrentProcess(), at, 2);
    p->on = on;
}

/* ---------------------------------------------------------- identity guard */
static BOOL identity_ok(void)
{
    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)g_base;
    const IMAGE_NT_HEADERS64 *nt = (const IMAGE_NT_HEADERS64 *)(g_base + (uintptr_t)dos->e_lfanew);

    if (nt->FileHeader.TimeDateStamp != PE_TIMESTAMP) return FALSE;
    if (nt->OptionalHeader.SizeOfImage != PE_SIZEOFIMAGE) return FALSE;
    if (nt->OptionalHeader.CheckSum != PE_CHECKSUM) return FALSE;
    if (nt->OptionalHeader.AddressOfEntryPoint != PE_ENTRY_RVA) return FALSE;
    return patch_matches(&g_stream) && patch_matches(&g_clamp) && patch_matches(&g_boat)
        && *(uintptr_t *)VA(VA_PLANE_SLOT126) == VA(VA_PLANE_FLIGHT);
}

/* ----------------------------------------------------------- game lookups */
static uint8_t *player_vehicle(void)
{
    uint8_t *ped = *(uint8_t **)VA(VA_LOCAL_PLAYER_PED);
    uint8_t *tu = ped ? comp(VA_PED_GET_TU, *(uint32_t *)(ped + ENT_HANDLE)) : NULL;
    if (!tu || !(*(uint32_t *)(tu + 0x10) & 0x20)) return NULL;
    return *(uint8_t **)(tu + 0x898);
}

/* Handle = index:17 | type:5 | generation:10. */
static BOOL handle_alive(uint32_t h)
{
    uint8_t *pool = *(uint8_t **)VA(VA_VEHICLE_POOL_PTR);
    uint32_t i = h & 0x1FFFF, slot;
    if (!pool || i >= *(uint32_t *)(pool + 0x0C)) return FALSE;
    slot = (*(uint32_t **)(pool + 0x28))[i];
    return (*(uint32_t *)(pool + 0x30) & ~slot) == 0 && ((slot >> 17) & 0x3FF) == h >> 22;
}

/* vehicles.md section 6: 144-byte groups of {s8 ctrl[16]; {u32 hash, index}[16]}. */
static uint8_t *find_handling(uint32_t handle, uint32_t hash)
{
    uint8_t *c = comp(VA_GET_HANDLING, handle);
    uint32_t n, g, s;
    if (!c) return NULL;
    n = *(uint32_t *)(c + 0x30);
    for (g = 0; g < n; g++) {
        uint8_t *grp = *(uint8_t **)(c + 0x38) + 144u * g;
        for (s = 0; s < 16; s++)
            if ((int8_t)grp[s] >= 0 && *(uint32_t *)(grp + 16 + 8 * s) == hash)
                return (*(uint8_t ***)(c + 0x28))[*(uint32_t *)(grp + 20 + 8 * s)];
    }
    return NULL;
}

/* ------------------------------------------------------ the active vehicle */
struct edit { float *field, orig; };
static struct {
    uint32_t handle;
    enum vclass cls;
    uint8_t *vehphys, *fm;
    float lift, sideslip;           /* stock values, scaled by airspeed */
    struct edit edits[8];
    int n;
} g_cur;

static void edit(uint8_t *base, int off, float value)
{
    float *f = (float *)(base + off);
    if (g_cur.n == 8) return;
    g_cur.edits[g_cur.n].field = f;
    g_cur.edits[g_cur.n++].orig = *f;
    *f = value;
}

static float get(uint8_t *base, int off) { return *(float *)(base + off); }

static void leave_vehicle(void)
{
    /* A despawned vehicle's components may be freed, so do not touch them. Its
     * shared boat handling then stays edited until the model reloads. */
    if (g_cur.handle && handle_alive(g_cur.handle)) {
        int i;
        for (i = g_cur.n - 1; i >= 0; i--) *g_cur.edits[i].field = g_cur.edits[i].orig;
    }
    memset(&g_cur, 0, sizeof(g_cur));
    patch_set(&g_stream, FALSE);
    patch_set(&g_clamp, FALSE);
    patch_set(&g_boat, FALSE);
}

static void enter_vehicle(uint8_t *veh, uint32_t handle)
{
    const float S = SPEED_FACTOR;
    uint8_t *inst = *(uint8_t **)(veh + ENT_PHINST);
    uint8_t *arch = inst ? *(uint8_t **)(inst + INST_ARCH) : NULL;
    uint8_t *b;

    g_cur.cls = classify((int8_t)veh[VEH_TYPE]);
    g_cur.handle = handle;
    if (g_cur.cls == VC_SKIP) return;
    g_cur.vehphys = comp(VA_GET_VEHPHYS, handle);
    if (arch && *(int32_t *)(arch + ARCH_TYPE) > 0)
        edit(arch, ARCH_MAXSPEED, g_cur.cls == VC_GROUND ? CAP_GROUND_MPS
                                : g_cur.cls == VC_WATER ? CAP_WATER_MPS : CAP_AIR_MPS);
    switch (g_cur.cls) {
    case VC_GROUND:
        /* The game then does gearing / S, drag / S^2 and torque x S itself. */
        if (g_cur.vehphys) edit(g_cur.vehphys, VP_SPEED_PCT, (S - 1.0f) * 100.0f);
        break;
    case VC_AIR:
        /* Drag and lift are handled in hooked_plane_flight. */
        if ((g_cur.fm = comp(VA_GET_FLIGHTMODEL, handle))) {
            g_cur.lift = get(g_cur.fm, FM_LIFT);
            g_cur.sideslip = get(g_cur.fm, FM_SIDESLIP);
            edit(g_cur.fm, FM_LIFT, g_cur.lift);
            edit(g_cur.fm, FM_SIDESLIP, g_cur.sideslip);
            edit(g_cur.fm, FM_VCLAMP, get(g_cur.fm, FM_VCLAMP) / S);
        }
        break;
    case VC_WATER:
        if ((b = find_handling(handle, HASH_BOAT))) {
            edit(b, BOAT_TOPSPEED, get(b, BOAT_TOPSPEED) * S);
            edit(b, BOAT_SLIP, get(b, BOAT_SLIP) * S);
            edit(b, BOAT_LOAD, get(b, BOAT_LOAD) / (S * S * S));
        }
        patch_set(&g_boat, TRUE);
        break;
    case VC_HELI:
        /* TODO: rotor thrust scaling. Both physics caps are lifted. */
        patch_set(&g_clamp, TRUE);
        break;
    default:
        break;
    }
}

/* ---------------------------------------------------------------- velocity */
static uint8_t *dynamic_collider(uint8_t *veh)
{
    uint8_t *inst = *(uint8_t **)(veh + ENT_PHINST);
    if (!inst || *(void **)(inst + INST_KINEMATIC)) return NULL;
    return *(uint8_t **)(inst + INST_COLLIDER);
}

static float speed_of(uint8_t *col)
{
    const float *v = (const float *)(col + COL_VELOCITY);
    return __builtin_sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
}

static void scale_velocity(uint8_t *col, float k)
{
    typedef void (*fn_setvel)(void *, const float *);
    const float *v = (const float *)(col + COL_VELOCITY);
    _Alignas(16) float a[4] = { v[0] * k, v[1] * k, v[2] * k, 0.0f };
    (*(fn_setvel *)(*(uint8_t **)col + COL_VT_SETVEL))(col, a);
}

/* ---------------------------------------------------------- plane vtable hook */
/* The game rewrites a plane's damping on every call, so scale it afterwards. */
typedef void (*fn_flight)(uint8_t *vehphys, float dt);
static fn_flight g_orig_flight;

static void scale3(uint8_t *at, float k)
{
    float *f = (float *)at;
    f[0] *= k; f[1] *= k; f[2] *= k;
}

static void hooked_plane_flight(uint8_t *vehphys, float dt)
{
    uint8_t *holder, *inst, *arch;
    if (g_cur.cls != VC_AIR || vehphys != g_cur.vehphys) {
        g_orig_flight(vehphys, dt);
        return;
    }
    g_orig_flight(vehphys, dt);
    holder = comp(VA_GET_PHYSHOLDER, g_cur.handle);
    inst = holder ? *(uint8_t **)(holder + 24) : NULL;
    arch = inst ? *(uint8_t **)(inst + INST_ARCH) : NULL;
    if (!arch) return;
    scale3(arch + ARCH_LINEAR_V, 1.0f / SPEED_FACTOR);
    scale3(arch + ARCH_LINEAR_V2, 1.0f / (SPEED_FACTOR * SPEED_FACTOR));
}

/* ---------------------------------------------------------- per-frame hook */
typedef BOOLEAN (*fn_appframe)(void);
static fn_appframe g_orig_appframe;

static void mod_tick(void)
{
    uint8_t *app = (uint8_t *)VA(VA_G_CAPP), *veh, *col;
    uint32_t handle;
    float v, step;

    if (*(int16_t *)(app + 16) != 3 || *(int16_t *)(app + 18) != 3) return;
    veh = player_vehicle();
    if (veh && veh[ENT_TYPEBYTE] != 2) veh = NULL;
    handle = veh ? *(uint32_t *)(veh + ENT_HANDLE) : 0;
    if (handle != g_cur.handle) {
        leave_vehicle();
        if (veh) enter_vehicle(veh, handle);
    }
    if (!veh || g_cur.cls == VC_SKIP || !(col = dynamic_collider(veh))) return;

    v = speed_of(col);
    step = v * *(float *)VA(VA_GAME_DT);
    if (g_cur.cls == VC_GROUND && step > GROUND_MAX_STEP_M) {
        /* TODO: use a line probe ahead (Q-014) instead of a fixed distance. */
        scale_velocity(col, GROUND_MAX_STEP_M / step);
        step = GROUND_MAX_STEP_M;
    }
    if (g_cur.cls == VC_AIR && g_cur.fm) {
        /* Lift grows with v^2; hold it constant above the reference speed. */
        float k = v > LIFT_REF_MPS ? (LIFT_REF_MPS / v) * (LIFT_REF_MPS / v) : 1.0f;
        *(float *)(g_cur.fm + FM_LIFT) = g_cur.lift * k;
        *(float *)(g_cur.fm + FM_SIDESLIP) = g_cur.sideslip * k;
    }
    patch_set(&g_stream, step > STREAM_JUMP_M);
}

static BOOLEAN hooked_appframe(void)
{
    BOOLEAN r = g_orig_appframe();
    mod_tick();
    return r;
}

/* ----------------------------------------------------------------- install */
static DWORD WINAPI worker(LPVOID unused)
{
    PVOID volatile *frame, *flight;
    DWORD old, tmp;
    int i;

    (void)unused;
    g_base = (uintptr_t)GetModuleHandleW(NULL);
    if (!identity_ok()) {
        OutputDebugStringA("vspeed100: unknown build, staying inert\n");
        return 0;
    }
    frame = (PVOID volatile *)VA(VA_APPFRAME_FNPTR);
    for (i = 0; i < 600 && (uintptr_t)*frame != VA(VA_APPFRAME_DEFAULT); i++) Sleep(100);
    if ((uintptr_t)*frame != VA(VA_APPFRAME_DEFAULT)) {
        OutputDebugStringA("vspeed100: frame hook slot not ready\n");
        return 0;
    }

    flight = (PVOID volatile *)VA(VA_PLANE_SLOT126);
    g_orig_flight = (fn_flight)*flight;
    if (VirtualProtect((void *)flight, sizeof(*flight), PAGE_READWRITE, &old)) {
        InterlockedExchangePointer(flight, (PVOID)hooked_plane_flight);
        VirtualProtect((void *)flight, sizeof(*flight), old, &tmp);
    }

    g_orig_appframe = (fn_appframe)*frame;
    InterlockedCompareExchangePointer(frame, (PVOID)hooked_appframe, (PVOID)g_orig_appframe);
    OutputDebugStringA("vspeed100: installed\n");
    return 0;
}

/* Stays loaded for the life of the process, so there is no unload path. */
BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        HANDLE t;
        DisableThreadLibraryCalls(inst);
        t = CreateThread(NULL, 0, worker, NULL, 0, NULL);
        if (t) CloseHandle(t);
    }
    return TRUE;
}
