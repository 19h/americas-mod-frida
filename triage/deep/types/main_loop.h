/*
 * Main-loop types for game_scarlett_master.exe.
 * DB: db5572009a4f. Image base: 0x140000000.
 * Fork agent main-loop, 2026-12-09.
 * Each field notes its offset, the evidence address it came from and a confidence
 * level: H = high, M = medium, L = low. The ledger refs are L-001 to L-012 in mod/findings.md.
 * Padding fields (_pad*) are bytes that have not been identified.
 */
#pragma once
#include <stdint.h>

/* ---- fsmMachine (CApp is g_CApp @0x1471273A0, which is a fsmMachine) ---- L-001 */
typedef struct fsmMachine {
    void   **vtbl;          /* +0x00 vtbl[1] = UpdateState(fsm,state,x,evt); for CApp it is 0x1453EBFE0 [H] */
    float    stateTime;     /* +0x08 += game dt every update (0x1453EBEA0) [H] */
    uint32_t _pad0C;
    int16_t  state;         /* +0x10 current state; CApp uses 0..6 [H] */
    int16_t  requested;     /* +0x12 set by sub_140813660(fsm, s) [H] */
    int16_t  pending;       /* +0x14 -1 = none / previous [M] */
    uint16_t flags;         /* +0x16 bit 2 = just entered [M] */
} fsmMachine;
enum fsmEvent { FSM_EXIT_CB = 0, FSM_UPDATE = 1, FSM_ENTER = 2, FSM_EXIT = 3 };       /* [H] 0x1453EBEA0 */
enum CAppState { CAPP_PREINIT = 0, CAPP_COREINIT = 1, CAPP_GAMEINIT = 2, CAPP_RUNGAME = 3,
                 CAPP_RESTART = 4, CAPP_SHUTDOWN = 5, CAPP_QUIT = 6 };                /* [H] structure, [M] names; L-002 */

/* ---- fwTimer instance (stride 0x28) ---- L-011 (sub_142226040, sub_142226130) */
typedef struct fwTimerInstance {
    uint32_t timeMs;        /* +0x00 accumulated time in ms [H] */
    uint32_t frameCount;    /* +0x04 +1 per step [H]; script tick compares this (sub_140B1AE10) */
    uint32_t prevTimeMs;    /* +0x08 [H] */
    float    stepSec;       /* +0x0C dt; init 0.05 [H]; the FSM reads this */
    uint32_t stepMs;        /* +0x10 init 50 [H] */
    float    invStep;       /* +0x14 init 20.0 [H] */
    float    msCarry;       /* +0x18 fractional ms [M] */
    uint8_t  _pad1C[0x0C];  /* +0x1C..0x28 stride [M] */
} fwTimerInstance;
/* Instances [H addresses, M roles]:
 *   0x14AB5D010  scaled, clipped, always
 *   0x14ABBEF40  GAME: scaled, clipped, unpaused only (g_fwTimer_Game)
 *   0x1474FA558  scaled, unclipped, unpaused
 *   0x14A943768  unscaled, clipped, unpaused
 *   0x14856C6B4  scaled, clipped, unpaused
 *   0x14A943788  SYSTEM: unscaled, unclipped, always; frameCount -> dword_14ABCE29C (global frame id)
 *   0x14A958358  unscaled, clipped, unpaused (when paused only the step is recomputed)
 *   0x14A958380  unscaled, clipped, always
 *   0x14AB73138  unscaled, clipped, always
 * Globals:
 *   dword_146DF5B80 = effective time scale (min of 7 requesters, or max if dword_14AB778B0)
 *   byte_147453CC0  = fixed-step mode
 *   pause flags     = byte_14ABBE2E0, byte_14ABBE2E1, sub_144F7B6A0()
 *   ymmword_14ABCE278 = { dt, 1/dt, prevTimeSec, timeSec } [M]
 */

/* ---- gameSkeleton update-tree node ---- L-006/L-007 (gameSkeleton_Update 0x1454267A0) */
typedef struct gameSkelUpdateNode {
    void   **vtbl;          /* +0x00 0x145EA6BF0 = element thunk; 0x145EA6C00 = group; other = virtual [H] */
    uint32_t nameHash;      /* +0x08 lowercase joaat of class name [M offset] */
    uint32_t _pad0C;
    struct gameSkelUpdateNode *next;   /* +0x10 sibling [H] */
    union {                 /* +0x18 */
        void (*fn)(void);                       /* element: called directly [H] */
        struct gameSkelUpdateNode *firstChild;  /* group [H] */
    } u;
} gameSkelUpdateNode;
typedef struct gameSkelModeList {   /* list head at skel+320 */
    uint32_t type;          /* +0x00 update type (1 or 2) [H] */
    uint32_t _pad04;
    gameSkelUpdateNode *first; /* +0x08 [H] */
    struct gameSkelModeList *next; /* +0x10 [H] */
} gameSkelModeList;
/* Registration helper sub_142225EF0(type, fn): list qword_147127598 = {u32 type; fn; next} [H] */

/* ---- 32-byte render closure (std::function-like) ---- L-009 */
typedef struct RenderClosure {
    void *ctx;              /* +0x00 [M] */
    void *invokeOrMgr;      /* +0x08 [L] */
    void *mgr;              /* +0x10 [L] */
    void (*fn)(struct RenderClosure *); /* +0x18 called as fn(&closure) in RenderThread_Frame [H] */
} RenderClosure;

/* ---- Render-thread control block @0x14A210CB8 ---- L-009 (sub_1423CEED0, sub_145BC9DE0, sub_1423CF6A0, sub_1423CF210) */
typedef struct RenderThreadCtl {
    void   **vtbl;          /* +0x00 0x1461CE318 [H] */
    void    *iface;         /* +0x08 -> render interface @0x14A210CC8, vtbl 0x1461CFD40 [H]
                               vfn +0x18 kicked, +0x28 start, +0x30 stop, +0x38 after-sync (main),
                               +0x40 render-fn changed, +0x48/+0x50 flush [M] */
    uint8_t  _pad10[0x18];
    void    *hQuit;         /* +0x28 polled in RenderThread_Main loop [H] */
    void    *hStarted;      /* +0x30 released after the thread starts [H] */
    void    *hKick;         /* +0x38 0x14A210CF0; main releases it (sub_141F6E540), render polls with timeout 0 [H] */
    void    *hDone;         /* +0x40 0x14A210CF8; render releases it (sub_141F6E8E0), main waits on it [H] */
    uint8_t  _pad48[0x10];  /* +0x48 used by sub_140433420(+72) [L] */
    int32_t  mainBufIdx;    /* +0x58 qword_14A210D10; toggled 1-x by sub_140511AD0 [H] */
    int32_t  renderBufIdx;  /* +0x5C toggled by sub_1423CF3E0 [H] */
    void    *threadStartFn; /* +0x60 0x1422406F0 [H] */
    RenderClosure pending;  /* +0x68 0x14A210D20; written by SetRenderFunction sub_141B507A0 [H] */
    RenderClosure lastReq;  /* +0x88 0x14A210D40 [M] */
    RenderClosure current;  /* +0xA8 0x14A210D60; copied from pending in sub_1423CF3F0 [H] */
    uint16_t w200;          /* +0xC8 word_14A210D80 [L] */
    uint8_t  b202;          /* +0xCA [L] */
    uint8_t  b203;          /* +0xCB [L] */
    uint8_t  closureChanged;/* +0xCC 0x14A210D84 [H] */
    uint8_t  b205;          /* +0xCD [L] */
} RenderThreadCtl;
/* Adjacent globals [H]:
 *   qword_14A210D08 = thread handle
 *   dword_14A210D8C = pre-sync timing
 *   dword_14A210D90 = sync elapsed
 *   qword_14A210D98 = QPC at kick
 *   qword_14A210DA0 = QPC at done
 */

/* ---- Render command queue @qword_149C3B740 ---- L-010 (sub_140511B10, sub_1443C4690) */
typedef struct RenderCmdNode {
    struct RenderCmdNode *next; /* +0x00 [H] */
    void (*fn)(void *payload);  /* +0x08 [H] */
    /* +0x10 payload, 16-byte aligned [H] */
} RenderCmdNode;
typedef struct RenderCmdSlot { uint8_t _pad[0x28]; RenderCmdNode *head; /* +0x28 [H] */ uint8_t _rest[0]; } RenderCmdSlot; /* slot stride: unknown */
typedef struct RenderCmdQueue {
    void   **vtbl;          /* +0x000 vfn +0x10 = close [H] */
    int32_t  state;         /* +0x008 1 = recording, 2 = closing, 3 = submitted [H] */
    uint8_t  _pad0C[0x44];
    uint8_t  ring[0x400];   /* +0x050 128 slots [H count, M stride=8 → pointer array] */
    uint32_t writeIdx;      /* +0x450 (1104) [H] */
    uint32_t readIdx;       /* +0x454 (1108) [H] */
    uint32_t count;         /* +0x458 (1112) [H] */
    uint32_t _pad45C;
    void    *freeList;      /* +0x460 (1120) [M] */
    uint8_t  _pad468[0x18];
    uint8_t  lock[0x20];    /* +0x480 (1184) [M] */
    void    *hSema;         /* +0x4C0 (1216) released on close, waited by the render drain [H] */
} RenderCmdQueue;

/* ---- World task graph object @qword_14A02DFB8 (0x1090 = 4240 bytes, ctor sub_141E20A70) ---- L-008 */
typedef struct WorldTaskGraph {
    uint8_t  _pad0[0x7C8];
    uint32_t phase;         /* +0x7C8 (1992) set to 2 at kick [M] */
    uint8_t  running;       /* +0x7CC (1996) 1 between kick (sub_1404AB570) and wait (sub_140B18E10) [H] */
    uint8_t  _rest[0x1090 - 0x7CD];
} WorldTaskGraph;
/* Task closure passed to sub_141C86590(closure*, u32 hash, flags) [H for layout, from disasm @0x141F12956..65]:
 *   { ctx*, fn, nullsub_4 (mgr), nullsub_1 }
 * Node dispatch: sub_1453B0D60 -> funcs_1453B0D6E[*(u8*)(*node+20)] [H]
 */

/* ---- Profiler / frame stats @qword_149AB39D8 (vtbl 0x146195020) ---- L-012 */
typedef struct FrameProfiler {
    void   **vtbl;          /* +0x10 frame start, +0x18 frame end, +0x20 wait start, +0x28 wait end, +0x40 shutdown [H] */
    uint8_t  _pad8[0x218];
    int64_t  waitStartQpc;  /* +0x220 (544) [M] */
    uint8_t  _pad228[0x8];
    float    waitMsAccum;   /* +0x230 (560) [M] */
} FrameProfiler;
/* Globals [H]:
 *   qword_149AB3B28 = frame count
 *   dword_149AB3B24 = frame mod 3
 *   stru_1475280B0[5], qword_1475280E0[5] = QPC rings indexed by frameId % 5
 */
