/*
 * navigation.h -- navmesh, path-server, road-network and route layouts for
 * game_scarlett_master.exe (image base 0x140000000, IDB db5572009a4f).
 *
 * Static analysis only; nothing here has been checked at runtime.
 * Ledger references: N-001..N-007 (findings.md). Confidence per field: H/M/L.
 * Unknown bytes are padding. Structures marked "partial" have no recovered size.
 *
 * Check: gcc -fsyntax-only -std=c11 navigation.h
 */
#ifndef GTA6_MOD_NAVIGATION_H
#define GTA6_MOD_NAVIGATION_H

#include <stddef.h>
#include <stdint.h>

typedef struct NavVec4 { float x, y, z, w; } NavVec4;

/* ------------------------------------------------------------------ */
/* Navmesh sector grid (N-004): 512 x 512 sectors of 128 m             */
/* ------------------------------------------------------------------ */
#define NAV_SECTOR_SIZE      128.0f
#define NAV_SECTOR_DIM       512
#define NAV_SECTOR_INVALID   0x40000u

static inline uint32_t nav_sector_index(float x, float y)
{
    int cx = (int)(x * 0.0078125f + 256.0f);   /* SpatialNav_RequestCellsAroundFocus uses floor() */
    int cy = (int)(y * 0.0078125f + 256.0f);
    if ((unsigned)cx >= NAV_SECTOR_DIM || (unsigned)cy >= NAV_SECTOR_DIM)
        return NAV_SECTOR_INVALID;
    return ((uint32_t)cy << 9) | (uint32_t)cx;
}

/* Polygon reference {sector/navmesh index, poly index}; poly 0xFFFF = none (N-004, M) */
typedef struct NavPolyRef {
    uint32_t navmesh;
    uint32_t poly;
} NavPolyRef;

/* navmesh resource object -- partial (N-004) */
typedef struct NavMesh {
    uint8_t  _pad000[0x98];
    void    *poly_pages;       /* +0x98 (152) container; +16 -> page array (16-B entries), 372 polys x 44 B per page (M) */
    struct NavMeshBounds *bounds; /* +0xA0 (160) (H) */
    uint8_t  _pad0A8[0xC8 - 0xA8];
    uint32_t sector_index;     /* +0xC8 (200) (H) */
    uint8_t  _pad0CC[0xE0 - 0xCC];
    uint8_t *header;           /* +0xE0 (224) +20 stamp, +28/+32/+36/+40 neighbour stamps -1,+1,-512,+512 (M) */
} NavMesh;

typedef struct NavMeshBounds {
    NavVec4  min;              /* +0x00 (H) */
    NavVec4  max;              /* +0x10 (H) */
    int16_t  qmin_x, qmax_x, qmin_y, qmax_y; /* +0x20 quantised XY (M) */
} NavMeshBounds;

#define NAV_POLY_STRIDE   44
#define NAV_POLY_PER_PAGE 372

/* ------------------------------------------------------------------ */
/* Path server request header (N-003) -- common to all 18 pools        */
/* ------------------------------------------------------------------ */
enum PathReqState {
    PATHREQ_FREE = 0, PATHREQ_ALLOCATED = 1, PATHREQ_QUEUED = 2,
    PATHREQ_PROCESSING_A = 3, PATHREQ_PROCESSING_B = 4,
    PATHREQ_COMPLETE = 5, PATHREQ_READ = 6
};
enum PathResult {
    PATHRES_OK = 0, PATHRES_NOT_IN_POOL = 2, PATHRES_NO_HANDLE = 19,
    PATHRES_NOT_READY = 21, PATHRES_YIELD = 22
};

typedef struct PathRequestHeader {
    void    *vtbl;             /* +0x00 */
    uint32_t handle;           /* +0x08 (H) */
    uint32_t type;             /* +0x0C pool index 0..17 (H) */
    uint32_t priority;         /* +0x10 (M) */
    uint8_t  _pad14[4];
    uint32_t result;           /* +0x18 (H) */
    uint32_t time;             /* +0x1C (M) */
    uint8_t  _pad20[0xCD - 0x20];
    uint8_t  state;            /* +0xCD (205) enum PathReqState (H) */
} PathRequestHeader;

/* ------------------------------------------------------------------ */
/* Path request parameter block (N-005) -- partial, ~0x5C78 bytes      */
/* Initialise with PathRequestParams_Init 0x140EDC170, submit with     */
/* PathServer_RequestPath 0x140EDCAA0.                                 */
/* ------------------------------------------------------------------ */
typedef struct PathRequestParams {
    uint8_t  _pad000[0x10];
    NavVec4  start;            /* +0x10 (H) */
    NavVec4  end;              /* +0x20 (H) */
    uint8_t  _pad030[0xA0 - 0x30];
    NavPolyRef start_poly;     /* +0xA0 default 0xFFFFFFFFFFFF (M) */
    uint8_t  _pad0A8[0xAC - 0xA8];
    float    unk_0AC;          /* +0xAC 0.25 default (L) */
    uint8_t  _pad0B0[0xC1 - 0xB0];
    uint8_t  flags_c1;         /* +0xC1 wrapper ORs 0x85 (L) */
    uint8_t  _pad0C2[0xC6 - 0xC2];
    uint8_t  flags_c6;         /* +0xC6 wrapper ORs 0x04 (L) */
    uint8_t  _pad0C7[0xCD - 0xC7];
    uint8_t  flags_cd;         /* +0xCD wrapper ORs 0x80 (L) */
    uint8_t  _pad0CE[0xE0 - 0xCE];
    uint8_t  influence[32][96];/* +0xE0 .. +0xCE0 (M) */
    uint32_t ped_handle_lo;    /* +0xCE0 0x1FFFF = none (M) */
    uint32_t ped_handle_hi;
    uint8_t  _pad0CE8[0xCF0 - 0xCE8];
    int32_t  navmesh_override; /* +0xCF0 (M) */
    uint8_t  _pad0CF4[0x1C10 - 0xCF4];
    float    unk_1C10[2];      /* +0x1C10 {10,10} default; wrapper sets +0x1C14 = 5000 (L) */
    uint8_t  _pad1C18[0x1C20 - 0x1C18];
    NavVec4  unk_1C20;         /* +0x1C20 wrapper {100,100,100,100} (L) */
    float    unk_1C30;         /* +0x1C30 0.3 (L) */
    uint8_t  _pad1C34[0x1C3C - 0x1C34];
    uint32_t context;          /* +0x1C3C copied to req+40 (M) */
} PathRequestParams;

/* ------------------------------------------------------------------ */
/* Road network (N-006): g_RoadNetwork = *(RoadNetwork**)0x14A9E88C0   */
/* 60 x 80 regions of 512 m                                            */
/* ------------------------------------------------------------------ */
#define ROAD_REGION_SIZE 512.0f
#define ROAD_REGIONS_X   60
#define ROAD_REGIONS_Y   80
#define ROAD_REGION_MAX  4799u           /* 0x12BF */

static inline uint32_t road_region_index(float x, float y)
{
    int rx = (int)(x * 0.001953125f + 30.0f);
    int ry = (int)(y * 0.001953125f + 40.0f);
    if (rx > 59) rx = 59;
    if (rx < 0)  rx = 0;
    if (ry > 79) ry = 79;
    if (ry < 0)  ry = 0;
    return (uint32_t)(rx + ROAD_REGIONS_X * ry);
}

/* Node address: low 16 = region, high 16 = node index; region 0xFFFF = none (H) */
typedef uint32_t RoadNodeAddr;
#define ROAD_ADDR_REGION(a) ((a) & 0xFFFFu)
#define ROAD_ADDR_INDEX(a)  ((a) >> 16)

typedef struct RoadNode {      /* 52 bytes (H stride) */
    float    x, y, z;          /* +0x00 (H) */
    uint8_t  flags0c;          /* +0x0C bit 3 tested by link walks (L) */
    uint8_t  _pad0D[3];
    uint16_t flags10;          /* +0x10 0x8020 excludes from searches (L) */
    uint8_t  _pad12[2];
    RoadNodeAddr self;         /* +0x14 (H) */
    uint8_t  _pad18[0x26 - 0x18];
    uint16_t first_link;       /* +0x26 index into region link array (H) */
    uint8_t  _pad28[0x2B - 0x28];
    uint8_t  kind;             /* +0x2B values 2/3/4 filtered (L) */
    uint8_t  link_count;       /* +0x2C (H) */
    uint8_t  _pad2D[52 - 0x2D];
} RoadNode;

typedef struct RoadLink {      /* 32 bytes (H stride) */
    uint8_t  _pad00[4];
    RoadNodeAddr target;       /* +0x04 (H) */
    float    lane_width;       /* +0x08 (M) */
    float    centre_width;     /* +0x0C (M) */
    uint8_t  _pad10[4];
    uint8_t  flags;            /* +0x14 0x20 single width, 0x40 skip (M/L) */
    uint8_t  _pad15[0x1A - 0x15];
    uint8_t  lanes_a;          /* +0x1A (M) */
    uint8_t  lanes_b;          /* +0x1B (M) */
    uint8_t  _pad1C[4];
} RoadLink;

typedef struct RoadRegion {    /* partial */
    RoadNode *nodes;           /* +0x00 (H) */
    uint16_t  node_count;      /* +0x08 (H) */
    uint8_t   _pad0A[6];
    RoadLink *links;           /* +0x10 (H) */
    uint8_t   _pad18[0x48 - 0x18];
    uint16_t  count2;          /* +0x48 checked with node_count (L) */
} RoadRegion;

typedef struct RoadNetwork {   /* partial */
    uint8_t     _pad0000[3120];
    RoadRegion *regions[ROAD_REGION_MAX + 1]; /* +3120 (H) */
} RoadNetwork;

/* Nearest-node query (RoadNet_FindNearestNode 0x14513BD30), init 0x140BBED00 -- partial */
typedef struct RoadNearestNodeQuery {
    NavVec4  pos;              /* +0x00 (H) */
    float    max_dist;         /* +0x10 callers use 30.0 (H) */
    uint8_t  _pad14[0x28 - 0x14];
    uint8_t (*filter)(const RoadNode *node, void *user); /* +0x28 (H) */
    void    *user;             /* +0x30 (H) */
    int32_t  filter_args[8];   /* +0x38..+0x57 used when filter == NULL (M) */
    uint8_t  _pad58[0x68 - 0x58];
    uint8_t  xy_only;          /* +0x68 (M) */
    uint8_t  _pad69[0x70 - 0x69];
    RoadNodeAddr result;       /* +0x70 (H) */
} RoadNearestNodeQuery;

/* ------------------------------------------------------------------ */
/* Script route slots (N-007): 8 x 32000 B at 0x1491F94A0              */
/* ------------------------------------------------------------------ */
#define ROUTE_SLOT_BASE   0x1491F94A0ull
#define ROUTE_SLOT_STRIDE 32000u
#define ROUTE_SLOT_COUNT  8

typedef struct RouteSlot {
    int32_t  owner;            /* +0 0 = free (H) */
    uint8_t  _pad0004[23700 - 4];
    int32_t  result_flags;     /* +23700 bit0/bit1 (M) */
    uint32_t path_handle;      /* +23704 (H) */
    int32_t  route_id;         /* +23708 (H) */
    int32_t  result;           /* +23712 -1 pending, 0 ok (H) */
    uint8_t  _pad23716[23748 - 23716];
    int32_t  point_count;      /* +23748 (H) */
    uint8_t  _pad23752[23760 - 23752];
    struct { NavVec4 pos; uint8_t _rest[48]; } points[128]; /* +23760 (H stride; capacity 128 is an upper bound, M) */
    uint8_t  _pad31952[31984 - 31952];
    int32_t  request_time;     /* +31984 (M) */
    uint8_t  _pad31988[ROUTE_SLOT_STRIDE - 31988];
} RouteSlot;

_Static_assert(sizeof(RoadNode) == 52, "RoadNode");
_Static_assert(sizeof(RoadLink) == 32, "RoadLink");
_Static_assert(offsetof(RoadNode, self) == 0x14, "RoadNode.self");
_Static_assert(offsetof(RoadNode, link_count) == 0x2C, "RoadNode.link_count");
_Static_assert(offsetof(RoadNetwork, regions) == 3120, "RoadNetwork.regions");
_Static_assert(offsetof(RoadNearestNodeQuery, result) == 0x70, "query.result");
_Static_assert(offsetof(NavMesh, sector_index) == 200, "NavMesh.sector_index");
_Static_assert(offsetof(NavMesh, header) == 224, "NavMesh.header");
_Static_assert(offsetof(PathRequestHeader, state) == 205, "req.state");
_Static_assert(offsetof(PathRequestParams, navmesh_override) == 0xCF0, "params.navmesh");
_Static_assert(offsetof(PathRequestParams, context) == 0x1C3C, "params.context");
_Static_assert(offsetof(RouteSlot, result) == 23712, "slot.result");
_Static_assert(offsetof(RouteSlot, points) == 23760, "slot.points");
_Static_assert(offsetof(RouteSlot, request_time) == 31984, "slot.time");
_Static_assert(sizeof(RouteSlot) == ROUTE_SLOT_STRIDE, "slot size");

/* ------------------------------------------------------------------ */
/* Function addresses (IDB names as renamed by agent N)                */
/* ------------------------------------------------------------------ */
#define ADDR_NavMesh_GetByIndex              0x144F0EB80ull /* (idx, domain) -> NavMesh* or 0 */
#define ADDR_NavMesh_FindClosestLoaded       0x143A81300ull
#define ADDR_PathRequestParams_Init          0x140EDC170ull
#define ADDR_PathServer_RequestPath          0x140EDCAA0ull /* (params*) -> handle */
#define ADDR_PathServer_IsRequestComplete    0x1402561B0ull
#define ADDR_PathServer_GetPathResult        0x1455034A0ull
#define ADDR_PathServer_CancelRequest        0x14025A010ull
#define ADDR_RoadNet_FindNearestNode         0x14513BD30ull /* (RoadNetwork*, query*) */
#define ADDR_RoadNet_NearestNodeParams_Init  0x140BBED00ull
#define ADDR_RoadNet_ClosestRoadPointWithHeading 0x141C879D0ull
#define ADDR_ScriptRoute_Request             0x143A8DEF0ull /* (owner, ped*, start*, end*, flags) -> id/-1 */
#define ADDR_ScriptRoute_GetStatus           0x144BE6820ull /* 0 unknown, 1 done, 2 pending */
#define ADDR_ScriptRoute_GetPointCount       0x144BE68B0ull
#define ADDR_ScriptRoute_GetPoint            0x144BE6880ull /* (out vec4*, id, i) */
#define ADDR_ScriptRoute_Cancel              0x143A8E480ull
#define ADDR_g_RoadNetwork                   0x14A9E88C0ull

#endif /* GTA6_MOD_NAVIGATION_H */
