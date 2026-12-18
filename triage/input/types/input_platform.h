/*
 * input_platform.h - platform/device input layer of game_scarlett_master.exe
 * DB db5572009a4f, image base 0x140000000. Ledger: mod/findings.md I-001..I-014.
 * Field names are descriptive; offsets are decompile-verified unless marked
 * "(medium)" / "(low)". GameInput ABI from the April 2026 GDK GameInput.h.
 */
#ifndef INPUT_PLATFORM_H
#define INPUT_PLATFORM_H

#include <stdint.h>
#include <stddef.h>

/* ---- GameInput ABI subset actually used by the title (I-002, I-003) ---- */

enum GameInputKind_used {
    GI_KIND_KEYBOARD = 0x00000010, /* requested: keyboard callback + poll   */
    GI_KIND_MOUSE    = 0x00000020, /* NEVER requested by the title           */
    GI_KIND_GAMEPAD  = 0x00040000  /* requested: pad callback + poll         */
};

/* IGameInput vtable byte offsets used */
enum IGameInput_vtbl {
    IGI_GetCurrentReading      = 0x20,
    IGI_GetNextReading         = 0x28,
    IGI_GetPreviousReading     = 0x30,
    IGI_RegisterDeviceCallback = 0x48,
    IGI_UnregisterCallback     = 0x68,
    IGI_FindDeviceFromId       = 0x80
};
/* IGameInputReading vtable byte offsets used */
enum IGameInputReading_vtbl {
    IGIR_GetKeyCount     = 0x70,
    IGIR_GetKeyState     = 0x78,
    IGIR_GetMouseState   = 0x80, /* never called */
    IGIR_GetGamepadState = 0xB0
};
/* IGameInputDevice vtable byte offsets used */
enum IGameInputDevice_vtbl {
    IGID_GetDeviceInfo  = 0x18,
    IGID_SetRumbleState = 0x50
};

typedef struct GI_GamepadState {      /* 28 bytes, GetGamepadState out */
    uint32_t buttons;                 /* GameInputGamepadButtons */
    float leftTrigger, rightTrigger;
    float leftThumbstickX, leftThumbstickY;
    float rightThumbstickX, rightThumbstickY;
} GI_GamepadState;
_Static_assert(sizeof(GI_GamepadState) == 28, "GamepadState");

typedef struct GI_KeyState {          /* 12 bytes, GetKeyState out */
    uint32_t scanCode;                /* extended keys: (scan & 0xE000)==0xE000 */
    uint32_t codePoint;
    uint8_t  virtualKey;
    uint8_t  isDeadKey;
    uint8_t  _pad[2];
} GI_KeyState;
_Static_assert(sizeof(GI_KeyState) == 12, "KeyState");

typedef struct GI_RumbleParams {      /* SetRumbleState in */
    float lowFrequency, highFrequency, leftTrigger, rightTrigger;
} GI_RumbleParams;

typedef struct GI_AppLocalDeviceId { uint8_t value[32]; } GI_AppLocalDeviceId;

/* ---- Globals (I-002, I-004, I-006, I-007, I-009, I-011) ---- */
#define ADDR_g_IGameInput          0x149AB15E8ULL /* IGameInput*                    */
#define ADDR_g_KeyBuffers          0x149AB17E8ULL /* uint8_t[2][256], 0x80 = down   */
#define ADDR_g_KeyLatched          0x149AB19E8ULL /* uint8_t[256]                   */
#define ADDR_g_KeyBufIndex         0x149AB1AE8ULL /* uint32_t: current half         */
#define ADDR_g_KbdGI_Lock          0x149AB1B68ULL
#define ADDR_g_KbdGI_Devices       0x149AB1B88ULL /* KbdGI_DeviceArray              */
#define ADDR_g_KbdGI_CbToken       0x149AB1BA0ULL
#define ADDR_g_KbdCurRaw_ptr       0x149AB1BB0ULL /* uint8_t* [256] this poll       */
#define ADDR_g_KbdPrevRaw_ptr      0x149AB1BB8ULL /* uint8_t* [256] last poll       */
#define ADDR_g_KbmDevice           0x149AB1BC0ULL /* object, vtable 0x1465F2100     */
#define ADDR_g_InputDeviceSlots    0x149AB14C8ULL /* void*[32] device registry      */
#define ADDR_g_PadGI               0x149AB1CE0ULL /* PadGI[4], stride 0x4B0         */
#define ADDR_g_InputUserMgr        0x149AB3020ULL /* InputUserMgr (medium)          */
#define ADDR_g_PadSlots            0x14A943DF8ULL /* PadDevice*[4], player slots    */
#define ADDR_g_MouseScaleX         0x14A9E8890ULL /* float 1/width  (x 0.0 constant) */
#define ADDR_g_MouseScaleY         0x14A9E8894ULL /* float 1/height (x 0.0 constant) */
#define ADDR_g_LastInputSource     0x14AB7B114ULL /* u32 slot | source<<8 (I-012)   */

/* ---- Functions ---- */
#define FN_GameInput_GetInstance   0x1459258A0ULL
#define FN_Input_InitDevices       0x1443A0EC0ULL
#define FN_Input_UpdateDevices     0x140A1C260ULL /* per frame (I-008)              */
#define FN_KbdGI_Init              0x1443A0F00ULL
#define FN_KbdGI_OnDevice          0x1443A11D0ULL
#define FN_KbdGI_Poll              0x1443A1C30ULL
#define FN_KbdGI_MapKey            0x1443A1F60ULL
#define FN_KbdDevice_Update        0x145457890ULL
#define FN_KbdDevice_GetSourceVal  0x1452399B0ULL
#define FN_KbmDevice_MouseValue    0x145239A60ULL /* stubbed mouse (I-005)          */
#define FN_PadGI_UpdateAll         0x1407A40F0ULL
#define FN_PadGI_Update            0x1407A4150ULL /* injection point (I-014a)       */
#define FN_PadGI_SetButton         0x14439EEB0ULL
#define FN_PadGI_OnDevice          0x142211CC0ULL
#define FN_PadSlots_EmitSources    0x140323890ULL
#define FN_PadDevice_EmitSources   0x140323930ULL /* device -> control boundary     */
#define FN_InputDeviceRegistry_Add 0x145C18620ULL

/* ---- Keyboard device bookkeeping (I-004) ---- */
typedef struct KbdGI_DeviceRec {      /* 40 bytes */
    void               *device;       /* +0  IGameInputDevice* (NULL when gone) */
    GI_AppLocalDeviceId id;           /* +8  from GetDeviceInfo()+32            */
} KbdGI_DeviceRec;
_Static_assert(sizeof(KbdGI_DeviceRec) == 40, "KbdGI_DeviceRec");

typedef struct KbdGI_DeviceArray {    /* at 0x149AB1B88 */
    uint32_t         capacity;        /* +0 */
    uint32_t         count;           /* +4 */
    KbdGI_DeviceRec *items;           /* +8 */
} KbdGI_DeviceArray;

/* ---- Source ids (I-006) ---- */
enum InputSourceType {                /* (id & 0xF000) */
    SRC_KEYBOARD    = 0x0000,         /* low byte = VK index into g_KeyBuffers */
    SRC_MOUSE_BTN   = 0x1000,         /* 0x1000-0x100B, constant 0 (I-005)     */
    SRC_MOUSE_AXIS  = 0x2000,         /* 0x2000/0x2001 = 0.0*scale             */
    SRC_PAD         = 0x3000
};
enum PadSourceId {
    SRC_PAD_DUP = 0x3000, SRC_PAD_DRIGHT, SRC_PAD_DDOWN, SRC_PAD_DLEFT,
    SRC_PAD_Y, SRC_PAD_B, SRC_PAD_A, SRC_PAD_X,
    SRC_PAD_L1, SRC_PAD_L2, SRC_PAD_L3, SRC_PAD_R1,
    SRC_PAD_R2, SRC_PAD_R3, SRC_PAD_SELECT, SRC_PAD_START,
    SRC_PAD_AXIS0, SRC_PAD_AXIS1, SRC_PAD_AXIS2, SRC_PAD_AXIS3   /* 0x3010-0x3013 */
};

typedef struct InputSourceEvent {     /* 16 bytes, passed to device listeners */
    uint32_t code;                    /* deviceSlot | (sourceId << 8) */
    uint32_t kindOrPrev;              /* buttons: 7 pressed / 11 released; axes: previous value bits */
    float    zero;
    float    value;
} InputSourceEvent;

/* ---- Pad button bits in PadGI.buttons / rawButtons (I-007) ---- */
enum PadButtonBit {
    PADBIT_L2 = 0, PADBIT_R2, PADBIT_L1, PADBIT_R1,
    PADBIT_Y, PADBIT_B, PADBIT_A, PADBIT_X,
    PADBIT_SELECT, PADBIT_L3, PADBIT_R3, PADBIT_START,
    PADBIT_DUP, PADBIT_DRIGHT, PADBIT_DDOWN, PADBIT_DLEFT
};

/* ---- Pad device object (base vtable 0x1465F1C40, GameInput-derived 0x1465F1CC0) ---- */
typedef struct PadGI {                /* sizeof 0x4B0 (operator delete size) */
    void    *vtable;                  /* +0    0x1465F1CC0; +0x10 = Update      */
    void    *listeners;               /* +8    event listener list              */
    uint8_t  _p10[0x18];              /* +16                                    */
    /* +32: listener re-entrancy guard lives at +32 (pointer) */
    uint8_t  lastReportedConnected;   /* +40                                    */
    uint8_t  _p29[3];
    int32_t  padIndex;                /* +44   player slot, -1 = unassigned     */
    uint32_t buttons;                 /* +48   PadButtonBit mask (this frame)   */
    uint32_t prevButtons;             /* +52                                    */
    float    leftStickProc[2];        /* +56   processed (deadzoned) L stick    */
    float    rightStickProc[2];       /* +64   processed R stick                */
    float    analogButtons[16];       /* +72   [0]=L2,[1]=R2 analog, rest 0/1   */
    uint8_t  _p88[1084 - 136];        /* +136  incl. 148-byte filter objects at +152,+300,+488,+636,+784,+932 */
    float    sourceAxes[4];           /* +1084 emitted as 0x3010-0x3013 (medium-low) */
    float    sourceL2;                /* +1100 emitted as 0x3009 (medium)       */
    float    sourceR2;                /* +1104 emitted as 0x300C (medium)       */
    uint8_t  _p450[1116 - 1108];
    uint8_t  connected;               /* +1116                                  */
    uint8_t  wasConnected;            /* +1117                                  */
    uint8_t  connectedEdge;           /* +1118                                  */
    uint8_t  rumbleActive;            /* +1119                                  */
    uint8_t  rumbleDirty;             /* +1120                                  */
    uint8_t  _p461[1132 - 1121];
    uint8_t  rumbleEnabled;           /* +1132                                  */
    uint8_t  _p46d[3];
    float    tuning[8];               /* +1136 {0.25,0.25,0,0,0.039,0.039,0,0}  */
    float    rumbleHigh;              /* +1168 -> GameInputRumbleParams.highFrequency */
    float    rumbleLow;               /* +1172 -> lowFrequency                  */
    float    rawSticks[4];            /* +1176 {LX, -LY, RX, -RY} from GameInput */
    uint32_t rawButtons;              /* +1192 PadButtonBit mask from GameInput */
    uint8_t  _p4ac[4];
} PadGI;
_Static_assert(offsetof(PadGI, padIndex) == 44, "padIndex");
_Static_assert(offsetof(PadGI, buttons) == 48, "buttons");
_Static_assert(offsetof(PadGI, leftStickProc) == 56, "lstick");
_Static_assert(offsetof(PadGI, analogButtons) == 72, "analog");
_Static_assert(offsetof(PadGI, sourceAxes) == 1084, "srcaxes");
_Static_assert(offsetof(PadGI, connected) == 1116, "connected");
_Static_assert(offsetof(PadGI, rumbleEnabled) == 1132, "rumbleEnabled");
_Static_assert(offsetof(PadGI, tuning) == 1136, "tuning");
_Static_assert(offsetof(PadGI, rumbleHigh) == 1168, "rumbleHigh");
_Static_assert(offsetof(PadGI, rawSticks) == 1176, "rawSticks");
_Static_assert(offsetof(PadGI, rawButtons) == 1192, "rawButtons");
_Static_assert(sizeof(PadGI) == 0x4B0, "PadGI size");

/* ---- GameInput gamepad device record kept by the user manager (I-011) ---- */
typedef struct PadDevRec {            /* 72 bytes */
    GI_AppLocalDeviceId id;           /* +0                                     */
    void    *device;                  /* +32 IGameInputDevice* (AddRef'd)       */
    uint8_t  lock[32];                /* +40 spin lock (127 spins, 1000 @+68)   */
} PadDevRec;
_Static_assert(sizeof(PadDevRec) == 72, "PadDevRec");

/* User manager: user record u at +680 + 160*u (u<=3): +36 devCount, +40 PadDevRec*.
 * +1360 XUser change token, +1368 GameInput callback token, +1380/+1384 all-device
 * list (count, PadDevRec*), +1468/+1472 extra list, +1488 lock. (medium) */
#define USERMGR_USER_REC(u)  (680u + 160u * (u))

#endif /* INPUT_PLATFORM_H */
