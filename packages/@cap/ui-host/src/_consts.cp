// Origin: Derived from _ref/blood/pkg/ui/{ui_host_abi.h,mac/ui_types.h} (MIT, anomalyco/blood, commit 302a713fa5f2)
// @cap/ui-host — ABI constants for window kinds, events, keys, modifiers, cursors, capabilities,
// external texture slots, and 2-layer 6-band GPU frame flags.

pub const CAP_UI_HOST_ABI_VERSION: u32 = 1;

// Window open kinds & flags
pub const UI_WINDOW_STANDARD: u64 = 0;
pub const UI_WINDOW_FLOATING_PANEL: u64 = 1;
pub const UI_WINDOW_OVERLAY_HUD: u64 = 2;
pub const UI_WINDOW_KIND_MASK: u64 = 0x7F;
pub const UI_WINDOW_START_HIDDEN: u64 = 0x80;
pub const UI_WINDOW_HEADLESS_DAEMON: u64 = 0x100;
pub const UI_WINDOW_NO_KEY: u64 = 0x200;
pub const UI_WINDOW_IGNORES_MOUSE: u64 = 0x400;
pub const UI_WINDOW_ACTIVATING: u64 = 0x800;
pub const UI_WINDOW_UNIFIED_TOOLBAR: u64 = 0x1000;
pub const UI_WINDOW_SCALE_1X: u64 = 0x2000;
pub const UI_WINDOW_LIGHT: u64 = 0x4000;
pub const UI_WINDOW_TABBED: u64 = 0x8000;

pub const UI_MAX_WINDOWS: u32 = 16;

// Window stacking levels
pub const UI_WINDOW_LEVEL_NORMAL: u64 = 0;
pub const UI_WINDOW_LEVEL_FLOATING: u64 = 1;
pub const UI_WINDOW_LEVEL_STATUS: u64 = 2;
pub const UI_WINDOW_LEVEL_POPUP: u64 = 3;
pub const UI_WINDOW_LEVEL_SCREEN_SAVER: u64 = 4;

// Pointer cursor shapes
pub const UI_CURSOR_DEFAULT: u32 = 0;
pub const UI_CURSOR_POINTER: u32 = 1;
pub const UI_CURSOR_TEXT: u32 = 2;
pub const UI_CURSOR_RESIZE_EW: u32 = 3;
pub const UI_CURSOR_RESIZE_NS: u32 = 4;

// Present flags
pub const UI_PRESENT_OFFSCREEN: u64 = 0x8;
pub const UI_PRESENT_SYNC_TX: u64 = 0x10;

// Native host backend kinds
pub const CAP_UI_BACKEND_HEADLESS: u32 = 0;
pub const CAP_UI_BACKEND_WAYLAND: u32 = 1;
pub const CAP_UI_BACKEND_X11: u32 = 2;
pub const CAP_UI_BACKEND_METAL: u32 = 3;
pub const CAP_UI_BACKEND_D3D12: u32 = 4;

// HostEvent.kind discriminants
pub const UI_EV_TICK: u32 = 1;
pub const UI_EV_RESIZE: u32 = 2;
pub const UI_EV_MOVE: u32 = 3;
pub const UI_EV_DOWN: u32 = 4;
pub const UI_EV_UP: u32 = 5;
pub const UI_EV_SCROLL: u32 = 6;
pub const UI_EV_KEY: u32 = 7;
pub const UI_EV_TEXT: u32 = 8;
pub const UI_EV_QUIT: u32 = 10;
pub const UI_EV_HOTKEY: u32 = 11;
pub const UI_EV_BLUR: u32 = 12;
pub const UI_EV_FOCUS: u32 = 13;
pub const UI_EV_MODS: u32 = 14;
pub const UI_EV_PREEDIT: u32 = 15;
pub const UI_EV_COMMIT: u32 = 16;
pub const UI_EV_A11Y_ACTION: u32 = 17;
pub const UI_EV_KEY_UP: u32 = 18;
pub const UI_EV_REOPEN: u32 = 19;

pub const UI_COMMIT_COMPOSED: u32 = 1;
pub const UI_QUIT_APP: u32 = 1;

// Wire key codes
pub const UI_KEY_TAB: i32 = 9;
pub const UI_KEY_ENTER: i32 = 13;
pub const UI_KEY_ESCAPE: i32 = 27;
pub const UI_KEY_SPACE: i32 = 32;
pub const UI_KEY_BACKSPACE: i32 = 127;
pub const UI_KEY_UP: i32 = 0xF700;
pub const UI_KEY_DOWN: i32 = 0xF701;
pub const UI_KEY_LEFT: i32 = 0xF702;
pub const UI_KEY_RIGHT: i32 = 0xF703;
pub const UI_KEY_F1: i32 = 0xF704;
pub const UI_KEY_F2: i32 = 0xF705;
pub const UI_KEY_F3: i32 = 0xF706;
pub const UI_KEY_F4: i32 = 0xF707;
pub const UI_KEY_F5: i32 = 0xF708;
pub const UI_KEY_F6: i32 = 0xF709;
pub const UI_KEY_F7: i32 = 0xF70A;
pub const UI_KEY_F8: i32 = 0xF70B;
pub const UI_KEY_F9: i32 = 0xF70C;
pub const UI_KEY_F10: i32 = 0xF70D;
pub const UI_KEY_F11: i32 = 0xF70E;
pub const UI_KEY_F12: i32 = 0xF70F;
pub const UI_KEY_INSERT: i32 = 0xF727;
pub const UI_KEY_DELETE: i32 = 0xF728;
pub const UI_KEY_HOME: i32 = 0xF729;
pub const UI_KEY_END: i32 = 0xF72B;
pub const UI_KEY_PAGE_UP: i32 = 0xF72C;
pub const UI_KEY_PAGE_DOWN: i32 = 0xF72D;

// Modifiers, pointer buttons & wheel phases
pub const UI_MOD_CMD: u32 = 1;
pub const UI_MOD_SHIFT: u32 = 2;
pub const UI_MOD_OPT: u32 = 4;
pub const UI_MOD_CTRL: u32 = 8;
pub const UI_MOD_REPEAT: u32 = 16;

pub const UI_BUTTON_LEFT: u32 = 0;
pub const UI_BUTTON_RIGHT: u32 = 1;
pub const UI_BUTTON_MIDDLE: u32 = 2;
pub const UI_BUTTON_SHIFT: u32 = 16;
pub const UI_BUTTON_MASK: u32 = 0x00030000;

pub const UI_WHEEL_PHASE_NONE: u32 = 0;
pub const UI_WHEEL_PHASE_MAY_BEGIN: u32 = 1;
pub const UI_WHEEL_PHASE_BEGAN: u32 = 2;
pub const UI_WHEEL_PHASE_CHANGED: u32 = 3;
pub const UI_WHEEL_PHASE_STATIONARY: u32 = 4;
pub const UI_WHEEL_PHASE_ENDED: u32 = 5;
pub const UI_WHEEL_PHASE_CANCELLED: u32 = 6;
pub const UI_WHEEL_PHASE_SHIFT: u32 = 16;
pub const UI_WHEEL_MOMENTUM_SHIFT: u32 = 19;
pub const UI_WHEEL_PHASE_MASK: u32 = 0x00070000;
pub const UI_WHEEL_MOMENTUM_MASK: u32 = 0x00380000;
pub const UI_WHEEL_PRECISE: u32 = 0x00400000;

// A11y roles & flags
pub const UI_A11Y_ACT_PRESS: u32 = 1;
pub const UI_A11Y_ACT_FOCUS: u32 = 2;
pub const UI_A11Y_ACT_VOICE: u32 = 3;
pub const UI_A11Y_ROLE_GROUP: u8 = 0;
pub const UI_A11Y_ROLE_GRID: u8 = 1;
pub const UI_A11Y_ROLE_SCROLL_VIEW: u8 = 2;
pub const UI_A11Y_ROLE_LIST: u8 = 3;
pub const UI_A11Y_ROLE_LIST_ITEM: u8 = 4;
pub const UI_A11Y_ROLE_HEADING: u8 = 5;
pub const UI_A11Y_ROLE_LABEL: u8 = 6;
pub const UI_A11Y_ROLE_BUTTON: u8 = 7;
pub const UI_A11Y_ROLE_TEXT_FIELD: u8 = 8;
pub const UI_A11Y_ROLE_SWITCH: u8 = 9;
pub const UI_A11Y_ROLE_DIALOG: u8 = 10;
pub const UI_A11Y_ROLE_EMBED: u8 = 11;
pub const UI_A11Y_ROLE_RADIO_BUTTON: u8 = 12;
pub const UI_A11Y_ROLE_IMAGE: u8 = 13;

// External surface & pixel format constants
pub const UI_IMAGE_EXTERNAL: u32 = 0x80000000;
pub const UI_MAX_EXTERNAL: u32 = 64;
pub const UI_MAX_IMAGES: u32 = 128;
pub const UI_PIXEL_RGBA8: u32 = 0;
pub const UI_PIXEL_BGRA8: u32 = 1;

// Display flags
pub const UI_DISPLAY_HAS_NOTCH: u32 = 1;
pub const UI_DISPLAY_IS_PRIMARY: u32 = 2;
pub const UI_DISPLAY_TOP_LEFT_ORIGIN: u32 = 4;

// Capability bits
pub const UI_CAP_TRIS: u64 = 1 << 0;
pub const UI_CAP_ICONS: u64 = 1 << 1;
pub const UI_CAP_GLASS: u64 = 1 << 2;
pub const UI_CAP_HAPTICS: u64 = 1 << 3;
pub const UI_CAP_HOTKEYS: u64 = 1 << 4;
pub const UI_CAP_EXTERNAL_TEX: u64 = 1 << 5;
pub const UI_CAP_SHADER_RELOAD: u64 = 1 << 6;
pub const UI_CAP_UI_SCALE: u64 = 1 << 7;
pub const UI_CAP_PANEL_ORIGIN: u64 = 1 << 8;
pub const UI_CAP_LAYER_OVERLAY: u64 = 1 << 9;
pub const UI_CAP_SCREEN_SHARE_PRIV: u64 = 1 << 10;
pub const UI_CAP_DOCK_ICON: u64 = 1 << 11;
pub const UI_CAP_HIDE_TO_APP: u64 = 1 << 12;
pub const UI_CAP_A11Y: u64 = 1 << 13;
pub const UI_CAP_IME: u64 = 1 << 14;
pub const UI_CAP_QUAD_FROST: u64 = 1 << 18;
pub const UI_CAP_HSCROLL: u64 = 1 << 19;
pub const UI_CAP_VULKAN_GPU: u64 = 1 << 20;

// 2-Layer 6-Band GPU instance flags
pub const UI_QUAD_RECT: u32 = 0;
pub const UI_QUAD_VIBRANCY: u32 = 1;
pub const UI_QUAD_GLASS: u32 = 2;
pub const UI_QUAD_GLASS_PILL: u32 = 3;
pub const UI_QUAD_GLOW: u32 = 4;
pub const UI_QUAD_GRADIENT: u32 = 5;
pub const UI_QUAD_SQUIRCLE: u32 = 1;
pub const UI_QUAD_OVERLAY: u32 = 4;
pub const UI_QUAD_FROST: u32 = 16;
pub const UI_QUAD_CLIP_INDEX: u32 = 32;
pub const UI_IMAGE_CLIP_INDEX: u32 = 32;
pub const UI_DRAW_BAND_SHIFT: u32 = 8;
pub const UI_DRAW_BAND_MASK: u32 = 0xFF00;
pub const UI_RUN_BANDED: u8 = 8;
pub const UI_RUN_CLIP_INDEX: u8 = 64;
pub const UI_RUN_OVERLAY: u8 = 128;
pub const UI_STROKE_LINE: u32 = 0;
pub const UI_STROKE_BEZIER: u32 = 1;
pub const UI_STROKE_ARC: u32 = 2;
pub const UI_STROKE_OVERLAY: u32 = 4;
pub const UI_NO_CLIP: u32 = 0xFFFFFFFF;
