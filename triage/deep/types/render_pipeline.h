/* render_pipeline.h — game_scarlett_master.exe (IDA DB db5572009a4f, base 0x140000000)
 * Each field: offset, evidence address, confidence (H direct dump evidence / M inferred / L guess).
 * Ledger: findings.md P-001..P-008. Unknown gaps are padded. Not compiled against the game. */
#pragma once
#include <stdint.h>

typedef struct { float m[4][4]; } Mat44;   /* row-vector convention (P-007) */

/* ---- Draw-list command (P-001) ---- */
typedef struct dlCmd {
    struct dlCmd *next;          /* +0x00  sub_14032B530 link                         H */
    void (*fn)(void *payload);   /* +0x08  e.g. sub_14328EEA0                         H */
    /* payload at ((uintptr_t)cmd + 31) & ~15                    sub_14032B530        H */
} dlCmd;

/* ---- Draw-list node, 0x30 bytes (P-001, sub_144FF03C0) ---- */
typedef struct dlNode {
    void     *viewport;          /* +0x00  arg a5                                     H */
    void     *buildFn;           /* +0x08  arg fn                                     H */
    void     *phase;             /* +0x10  arg a4 (CRenderPhase*)                     H */
    uint32_t  a6;                /* +0x18  arg a6                                     H */
    uint32_t  type;              /* +0x1C  DL type id (P-002)                         H */
    uint64_t  seq;               /* +0x20  from mgr+0x10 counter                      H */
    dlCmd    *cmds;              /* +0x28  command list head                          H */
} dlNode;

/* ---- Draw-list manager, global qword_149C3B740 (P-001) ---- */
typedef struct dlDrawListMgr {
    uint8_t   _pad00[0x10];
    uint64_t  seq;               /* +0x10  sequence counter                           H */
    uint8_t   _pad18[0x38];
    dlNode   *ring[128];         /* +0x50  node ring (8*idx)                          H */
    uint32_t  writeIdx;          /* +0x450                                            H */
    uint32_t  readIdx;           /* +0x454                                            H */
    uint32_t  count;             /* +0x458                                            H */
    uint32_t  _pad45C;
    void     *nodeAlloc;         /* +0x460 node allocator                             H */
    uint8_t   _pad468[0x38];
    uint8_t   lock[0x20];        /* +0x4A0 critical section / lock                    M */
    uint8_t   event[0x60];       /* +0x4C0 wake event                                 M */
    void     *typeTable;         /* +0x520 per-type info                              H */
    uint8_t   _pad528[8];
    void     *execTable;         /* +0x530 per-type inline/subrender mode             H (meaning M) */
} dlDrawListMgr;

/* ---- Render phase (CRenderPhase analogue), base ctor sub_145766AF0 (P-003) ---- */
typedef struct CRenderPhaseVtbl {   /* 23 slots, vtables 0x1463DD810.. spaced 0xB8 */
    void *slots_00[12];             /* +0x00..+0x58 unknown                            - */
    int  (*IsActive)(void *);       /* +0x60                                           M */
    void (*BuildDrawList)(void *);  /* +0x68  emits DL types (P-003 table)             H */
    void (*EarlyBuild)(void *);     /* +0x70  called first in sub_140804940            H */
    void (*SecondaryBuild)(void *); /* +0x78  DL 83..89                                H */
    void *slots_80[7];
} CRenderPhaseVtbl;

typedef struct CRenderPhase {
    CRenderPhaseVtbl *vtbl;      /* +0x000                                            H */
    uint8_t   _pad008[4];
    uint32_t  slot;              /* +0x00C  manager slot                              H */
    uint8_t   _pad010[0x758];
    uint8_t   disabled;          /* +0x751 (inside pad; byte flag)                    H */
    /* NOTE: offsets below overlap the pad above on purpose; use accessor macros. */
} CRenderPhase;
#define PHASE_DISABLED(p)  (*(uint8_t *)((char *)(p) + 0x751))   /* H */
#define PHASE_ENABLED(p)   (*(uint8_t *)((char *)(p) + 0x753))   /* H */
#define PHASE_SETTINGS(p)  (*(void   **)((char *)(p) + 0x768))   /* H */
#define PHASE_SCAN(p)      (*(void   **)((char *)(p) + 0x770))   /* H 416-byte scan obj, sub_141AA4900 */
#define PHASE_PARENT(p)    (*(void   **)((char *)(p) + 0x778))   /* H */
#define PHASE_ID(p)        (*(int32_t *)((char *)(p) + 0x7A4))   /* H e.g. 106 main, 72, 64, 104 */
/* sub_144FF0330: viewport = *(void**)(PHASE_SCAN(p) + 0x20) when visibility counters nonzero  H */

/* ---- Phase manager, global qword_14983C0E0 (P-003) ---- */
typedef struct CRenderPhaseMgr {
    CRenderPhase **phases;       /* +0x00                                             H */
    uint16_t      count;         /* +0x08  31 after sub_141D87EF0                     H */
} CRenderPhaseMgr;

/* ---- grcViewport, 0x730 bytes at CViewport+0x10 (P-007) ---- */
typedef struct grcViewport {
    uint8_t  _pad000[0x40];
    float    sectorRef[4];       /* +0x040 read as floats 64..76 in sub_144FA2370      L */
    uint8_t  _pad050[0x30];
    Mat44    projJittered;       /* +0x080 sub_144FA2370                              H (role M) */
    uint8_t  _pad0C0[0x80];
    Mat44    view;               /* +0x140 sub_140875BC0 (R^T, row3 = -pos·R)         H */
    Mat44    projMain;           /* +0x180 sub_144FA2370 from copy set                H (role M) */
    Mat44    camWorld;           /* +0x1C0 right,fwd,up,pos(w=1) sub_140875BC0        H */
    uint8_t  _pad200[0xC0];      /*        +0x200/+0x214 used for aspect when 0       H */
    Mat44    projJitteredCopy;   /* +0x2C0 copy of +0x080 (written as +704)           H */
    uint8_t  _pad300[0x80];
    float    rot3x3_copy[12];    /* +0x380 rotation copy                              H */
    uint8_t  _pad3B0[0x10];
    Mat44    projMainCopy;       /* +0x3C0 copy of +0x180                             H */
    uint8_t  _pad400[0x110];
    float    composite[12];      /* +0x510..+0x53F 3 vec4 products                    H (meaning L) */
    uint8_t  _pad540[0x80];
    Mat44    inverse;            /* +0x5C0 4x4 inverse-like                           H (meaning L) */
    uint8_t  _pad600[0xCC];
    uint8_t  reverseNF;          /* +0x6CC (a1+1740) swaps near/far in sub_144FA2370 M */
    uint8_t  _pad6CD[3];
    float    nearZ;              /* +0x6D0 sub_1451D15D0                              H */
    float    farZ;               /* +0x6D4                                            H */
    float    fovDeg;             /* +0x6D8                                            H */
    float    aspect;             /* +0x6DC                                            H */
    float    nearZ2, farZ2, fovDeg2, aspect2;  /* +0x6E0..+0x6EC main copy set        H */
    float    aspectTanHalf;      /* +0x6F0                                            H */
    float    tanHalfFov;         /* +0x6F4                                            H */
    float    jitterA[2];         /* +0x6F8                                            H (meaning M) */
    float    jitterB[2];         /* +0x700                                            H */
    float    jitterScaled[2];    /* +0x708 sub_144FA0510                              H */
    float    zBias;              /* +0x710                                            M */
    uint8_t  projDirty;          /* +0x714 set by sub_1451D15D0                       H */
    uint8_t  _pad715[0xB];
    float    width, height;      /* +0x720/+0x724                                     M */
    uint8_t  _pad728[8];
} grcViewport;                   /* sizeof 0x730, memcpy size in sub_140A81940        H */

/* All offsets above are grcViewport-relative: sub_140875BC0 / sub_1451D15D0 / sub_144FA2370 receive
 * grcViewport* = CViewport+0x10 (sub_14073B020 / sub_144E3BFA0 return a1+16), so their decimal a1 offsets
 * (e.g. 1744 = 0x6D0) map directly. */

/* ---- Viewport snapshot ring at 0x14A94BBB0 (P-007) ---- */
typedef struct ViewportSnapshots {
    grcViewport vp[4];           /* +0x0000 stride 0x730, index (int)qword_14A210D10  H */
    uint8_t     camFrame[4][0xB0]; /* +0x1CC0 camFrame copy from CViewport+0x740      H */
} ViewportSnapshots;

/* ---- Render thread context (P-005) ---- */
typedef struct RenderThreadIface {
    void *vtbl;  /* vfn+0x08 BeginFrame, vfn+0x10 EndFrame                            H */
} RenderThreadIface;
#define RTCTX_SIGNAL_EVT(c) ((void *)((char *)(c) + 0x40))   /* H */
#define RTCTX_FLIP(c)       (*(uint32_t *)((char *)(c) + 0x5C)) /* H */

/* ---- Display-change notifier qword_1475DE450, vtable off_1461ECC90 (P-005) ---- */
/* vfn+0x08 set resolution (writes +40/+44 = width/height, M), vfn+0x80 fire, vfn+0xA0 pending  H */

/* ---- Frame timing history qword_1475DE4B0 (P-006) ---- */
typedef struct FrameTimingSlot {  /* 18 qwords, 16 slots, index frame & 0xF */
    uint64_t q0;
    uint64_t frameEventToken;    /* +0x08 [18*i+1] WaitFrameEventX token              H */
    uint8_t  _rest[0x80];        /* stage stamps written by sub_140A1C290(frame,stage) H */
} FrameTimingSlot;

/* ---- D3D12.X globals (P-006) ----
 * qword_148759D00  ID3D12Device (D3D12XboxCreateDevice in sub_142478440)          H
 *   +0x40 CreateCommandQueue, +0x180 CreateCommandQueueX, +0x278 ScheduleFrameEventX,
 *   +0x280 WaitFrameEventX   (slot names from work/wine/dlls/d3d12_xs/device.c)      M
 * qword_148759FF8  main ID3D12CommandQueue                                          H
 *   +0x80 Signal, +0xB8 SuspendX, +0xC0 ResumeX, +0x100 PresentX,
 *   +0x118 ExecuteCommandLists2X (queue.c)                                          M
 * qword_1475E7038/40/48/50  CreateCommandQueueX queues                               H
 * qword_1475E0E88  current frame-event token                                         H
 * sub_142481E90    GPU submit/present thread                                         H
 */

/* ======================= Gap pass (P-009 … P-017) ======================= */

/* Render stage marker: sub_140369A50(ctx, id) -> ctx->stageId = id (P-009)  H
 * ctx = *(void**)(TLS[0] + 4776) (per-thread render context)
 *   +0x0008  u32  current stage id (0..192, pipeline-ordered)               M-H
 *   +75500   f32  1/targetWidth   (sub_14073D000)                            H
 *   +75504   f32  1/targetHeight  (sub_14073CFC0)                            H
 *   +74120   ptr  mirror object, its +8 also receives the stage id           H
 */

/* Queue wrapper (0x6050 bytes, ctor sub_142472560, init sub_145A86180) (P-012) */
typedef struct grcQueueWrapper {
    void    *queue;          /* +0x00 ID3D12CommandQueue*                       H */
    uint8_t  index;          /* +0x08 0 = main DIRECT, 1..4 = COMPUTE            H */
    uint8_t  _p[7];
    void    *fence;          /* +0x10 from sub_141D0B2B0                         H */
    /* ... 0x6050 total; +20536/+20544/+20552/+20556 sync fields            L */
} grcQueueWrapper;
/* grcQueueWrapper *off_1468929D0[5]: [0]=&unk_1475E0E98 (qword_148759FF8),
 * [1..4]=qword_1468929D8/E0/E8/F0 (qword_1475E7038/40/48/50)                  H
 * fence handle: high byte selects the wrapper index (sub_144DAD000)          M */

/* Submit packet (ring of 96 at thread ctx, index +0x1B2C) (P-012/P-016) */
typedef struct SubmitPacket {          /* 9 qwords = 72 bytes                  H */
    void    *queue;          /* +0x00 ID3D12CommandQueue*                       H */
    uint64_t queueIndex;     /* +0x08 low byte used                             H */
    uint8_t *entries;        /* +0x10 array of SubmitEntry (80 bytes each)      H */
    uint32_t count, start;   /* +0x18                                          M */
    uint64_t _q4_8[5];       /* +0x20..+0x47                                   L */
} SubmitPacket;

typedef struct PresentPlaneRec {       /* 24 bytes                              H */
    void    *resource;       /* +0x00 ID3D12Resource*                           H */
    uint32_t colorSpace;     /* +0x08 DXGI_COLOR_SPACE_TYPE                     H */
    int32_t  right;          /* +0x0C src rect right  (width)                   M */
    int32_t  bottom;         /* +0x10 src rect bottom (height)                  M */
    uint32_t _pad;
} PresentPlaneRec;

typedef struct SubmitEntry {           /* 80 bytes                              H */
    uint8_t  kind;           /* +0x00 0=cmdlist,1=callback,3=frame token,else present */
    uint8_t  _p0[7];
    PresentPlaneRec planes[2];/* +0x08 (present kind); cmdlist kind uses +8/+16/+24 */
    uint32_t planeCount;     /* +0x38                                           H */
    uint16_t hdrCheck;       /* +0x3C sub_142482780 / sub_14247AB10             L */
    uint8_t  noFlags;        /* +0x3E PresentParams.Flags = (noFlags == 0)      M */
    uint8_t  _p1[5];
    uint8_t  signal;         /* +0x44                                           M */
    uint8_t  _p2[3];
    uint64_t frameId;        /* +0x48 timing stamp id (sub_140A1C290)           H */
} SubmitEntry;
/* PresentX call: queue->vfn[+0x100](queue, planeCount,
 *   D3D12XBOX_PRESENT_PLANE_PARAMETERS[planeCount]{Token=qword_1475E0E88, 1, &res,
 *   &RECT{0,0,right,bottom}, &xmmword_146159CD0={0,0,1,1}, colorSpace},
 *   &D3D12XBOX_PRESENT_PARAMETERS{0..., Flags})                                 H */

/* Script HUD draw buffer (P-013) */
typedef struct HudDrawEntry {          /* 80 bytes                              H */
    void    *texture;        /* +0x00 0 for plain rect                           H */
    float    rect[4];        /* +0x08..+0x17 x0,y0,x1,y1 (sub_1429E2E70)         M */
    uint8_t  _p0[4];
    float    rotation;       /* +0x1C                                           H */
    uint8_t  _p1[12];
    uint32_t rgba;           /* +0x2C r | g<<8 | b<<16 | a<<24                   H */
    uint8_t  _p2[4];
    uint8_t  flags;          /* +0x34 |=0x20 for sprite/rect                    M */
    uint8_t  _p3[3];
    uint8_t  kind;           /* +0x38 low 5 bits; 4 = sprite/rect               M */
    uint8_t  _p4[7];
    uint64_t uv[2];          /* +0x40 uv0 / uv1                                 M */
} HudDrawEntry;
typedef struct HudDrawBuffer {         /* 32008 bytes                           H */
    HudDrawEntry e[400];     /* +0x0000                                         H */
    uint32_t     count;      /* +0x7D00                                         H */
    uint32_t     _pad;
} HudDrawBuffer;
/* HudDrawBuffer g_hudBuf[2] @ 0x1492C76F0; write idx (int)qword_14A210D10,
 * read idx HIDWORD(qword_14A210D10); lock qword_14AAD44E0 (sub_140004B40 /
 * sub_144D9DAB0); alloc sub_1429E31F0; writer sub_143C34710; render
 * sub_1429E4920(layer 2/4/8/0x10) -> sub_1450A69B0 -> sub_1401E9FF0         H */

/* Viewport corrections (P-015): grcViewport +0x720/+0x724 = float pixel
 * width/height (H). View +0x140 is ABSOLUTE world (pos = xyz + 32*sector) (H).
 * +0x380..+0x3BF = rotation + (raw - smoothed) relative translation (M).
 * Upscaler singleton qword_147B98E08, vtable off_146300B50, +0x60 execute (M). */
