// khronos_egl::constants — Complete EGL 1.0 - 1.5 specification constants
const std = @import("std");

/// EGL integer types matching `<EGL/egl.h>`.
pub const Int = i32;
pub const Enum = u32;
pub const Boolean = u32;
pub const Attrib = isize;
pub const Time = u64;

/// EGL boolean & sentinel values.
pub const FALSE: Boolean = 0;
pub const TRUE: Boolean = 1;
pub const DONT_CARE: Int = -1;
pub const UNKNOWN: Int = -1;
pub const NO_DISPLAY: usize = 0;
pub const NO_CONTEXT: usize = 0;
pub const NO_SURFACE: usize = 0;
pub const NO_SYNC: usize = 0;
pub const NO_IMAGE: usize = 0;
pub const DEFAULT_DISPLAY: usize = 0;
pub const FOREVER: Time = 0xFFFFFFFFFFFFFFFF;

/// EGL error codes (`0x3000..=0x300E`).
pub const SUCCESS: Int = 0x3000;
pub const NOT_INITIALIZED: Int = 0x3001;
pub const BAD_ACCESS: Int = 0x3002;
pub const BAD_ALLOC: Int = 0x3003;
pub const BAD_ATTRIBUTE: Int = 0x3004;
pub const BAD_CONFIG: Int = 0x3005;
pub const BAD_CONTEXT: Int = 0x3006;
pub const BAD_CURRENT_SURFACE: Int = 0x3007;
pub const BAD_DISPLAY: Int = 0x3008;
pub const BAD_MATCH: Int = 0x3009;
pub const BAD_NATIVE_PIXMAP: Int = 0x300A;
pub const BAD_NATIVE_WINDOW: Int = 0x300B;
pub const BAD_PARAMETER: Int = 0x300C;
pub const BAD_SURFACE: Int = 0x300D;
pub const CONTEXT_LOST: Int = 0x300E;

/// EGL 1.0 Config attributes.
pub const BUFFER_SIZE: Int = 0x3020;
pub const ALPHA_SIZE: Int = 0x3021;
pub const BLUE_SIZE: Int = 0x3022;
pub const GREEN_SIZE: Int = 0x3023;
pub const RED_SIZE: Int = 0x3024;
pub const DEPTH_SIZE: Int = 0x3025;
pub const STENCIL_SIZE: Int = 0x3026;
pub const CONFIG_CAVEAT: Int = 0x3027;
pub const CONFIG_ID: Int = 0x3028;
pub const LEVEL: Int = 0x3029;
pub const MAX_PBUFFER_HEIGHT: Int = 0x302A;
pub const MAX_PBUFFER_PIXELS: Int = 0x302B;
pub const MAX_PBUFFER_WIDTH: Int = 0x302C;
pub const NATIVE_RENDERABLE: Int = 0x302D;
pub const NATIVE_VISUAL_ID: Int = 0x302E;
pub const NATIVE_VISUAL_TYPE: Int = 0x302F;
pub const SAMPLES: Int = 0x3031;
pub const SAMPLE_BUFFERS: Int = 0x3032;
pub const SURFACE_TYPE: Int = 0x3033;
pub const TRANSPARENT_TYPE: Int = 0x3034;
pub const TRANSPARENT_BLUE_VALUE: Int = 0x3035;
pub const TRANSPARENT_GREEN_VALUE: Int = 0x3036;
pub const TRANSPARENT_RED_VALUE: Int = 0x3037;
pub const NONE: Int = 0x3038;
pub const BIND_TO_TEXTURE_RGB: Int = 0x3039;
pub const BIND_TO_TEXTURE_RGBA: Int = 0x303A;
pub const MIN_SWAP_INTERVAL: Int = 0x303B;
pub const MAX_SWAP_INTERVAL: Int = 0x303C;
pub const LUMINANCE_SIZE: Int = 0x303D;
pub const ALPHA_MASK_SIZE: Int = 0x303E;
pub const COLOR_BUFFER_TYPE: Int = 0x303F;
pub const RENDERABLE_TYPE: Int = 0x3040;
pub const MATCH_NATIVE_PIXMAP: Int = 0x3041;
pub const CONFORMANT: Int = 0x3042;

/// Config caveat values.
pub const SLOW_CONFIG: Int = 0x3050;
pub const NON_CONFORMANT_CONFIG: Int = 0x3051;
pub const TRANSPARENT_RGB: Int = 0x3052;
pub const RGB_BUFFER: Int = 0x308E;
pub const LUMINANCE_BUFFER: Int = 0x308F;

/// QueryString targets.
pub const VENDOR: Int = 0x3053;
pub const VERSION: Int = 0x3054;
pub const EXTENSIONS: Int = 0x3055;
pub const CLIENT_APIS: Int = 0x308D;

/// Surface attributes & types.
pub const HEIGHT: Int = 0x3056;
pub const WIDTH: Int = 0x3057;
pub const LARGEST_PBUFFER: Int = 0x3058;
pub const DRAW: Int = 0x3059;
pub const READ: Int = 0x305A;
pub const CORE_NATIVE_ENGINE: Int = 0x305B;
pub const NO_TEXTURE: Int = 0x305C;
pub const TEXTURE_RGB: Int = 0x305D;
pub const TEXTURE_RGBA: Int = 0x305E;
pub const TEXTURE_2D: Int = 0x305F;
pub const TEXTURE_FORMAT: Int = 0x3080;
pub const TEXTURE_TARGET: Int = 0x3081;
pub const MIPMAP_TEXTURE: Int = 0x3082;
pub const MIPMAP_LEVEL: Int = 0x3083;
pub const RENDER_BUFFER: Int = 0x3086;
pub const BACK_BUFFER: Int = 0x3084;
pub const SINGLE_BUFFER: Int = 0x3085;
pub const SWAP_BEHAVIOR: Int = 0x3093;
pub const BUFFER_PRESERVED: Int = 0x3094;
pub const BUFFER_DESTROYED: Int = 0x3095;
pub const HORIZONTAL_RESOLUTION: Int = 0x3090;
pub const VERTICAL_RESOLUTION: Int = 0x3091;
pub const PIXEL_ASPECT_RATIO: Int = 0x3092;
pub const DISPLAY_SCALING: Int = 10000;
pub const GL_COLORSPACE: Int = 0x309D;
pub const GL_COLORSPACE_SRGB: Int = 0x3089;
pub const GL_COLORSPACE_LINEAR: Int = 0x308A;

/// Surface type bitmask flags.
pub const PBUFFER_BIT: Int = 0x0001;
pub const PIXMAP_BIT: Int = 0x0002;
pub const WINDOW_BIT: Int = 0x0004;
pub const VG_COLORSPACE_LINEAR_BIT: Int = 0x0020;
pub const VG_ALPHA_FORMAT_PRE_BIT: Int = 0x0040;
pub const MULTISAMPLE_RESOLVE_BOX_BIT: Int = 0x0200;
pub const SWAP_BEHAVIOR_PRESERVED_BIT: Int = 0x0400;

/// Renderable type & client API bitmasks (EGL 1.2 - 1.5).
pub const OPENGL_ES_BIT: Int = 0x0001;
pub const OPENVG_BIT: Int = 0x0002;
pub const OPENGL_ES2_BIT: Int = 0x0004;
pub const OPENGL_BIT: Int = 0x0008;
pub const OPENGL_ES3_BIT: Int = 0x0040;

pub const OPENGL_ES_API: Enum = 0x30A0;
pub const OPENVG_API: Enum = 0x30A1;
pub const OPENGL_API: Enum = 0x30A2;

/// Context attributes (EGL 1.3 - 1.5).
pub const CONTEXT_CLIENT_TYPE: Int = 0x3097;
pub const CONTEXT_CLIENT_VERSION: Int = 0x3098;
pub const CONTEXT_MAJOR_VERSION: Int = 0x3098;
pub const CONTEXT_MINOR_VERSION: Int = 0x30FB;
pub const CONTEXT_OPENGL_PROFILE_MASK: Int = 0x30FD;
pub const CONTEXT_OPENGL_RESET_NOTIFICATION_STRATEGY: Int = 0x31BD;
pub const CONTEXT_OPENGL_DEBUG: Int = 0x31B0;
pub const CONTEXT_OPENGL_FORWARD_COMPATIBLE: Int = 0x31B1;
pub const CONTEXT_OPENGL_ROBUST_ACCESS: Int = 0x31B2;
pub const CONTEXT_OPENGL_CORE_PROFILE_BIT: Int = 0x00000001;
pub const CONTEXT_OPENGL_COMPATIBILITY_PROFILE_BIT: Int = 0x00000002;
pub const NO_RESET_NOTIFICATION: Int = 0x31BE;
pub const LOSE_CONTEXT_ON_RESET: Int = 0x31BF;

/// EGL 1.5 Sync & Image constants.
pub const SYNC_FENCE: Enum = 0x30F9;
pub const SYNC_CL_EVENT: Enum = 0x30FE;
pub const SYNC_TYPE: Int = 0x30F7;
pub const SYNC_STATUS: Int = 0x30F1;
pub const SYNC_CONDITION: Int = 0x30F8;
pub const SIGNALED: Int = 0x30F2;
pub const UNSIGNALED: Int = 0x30F3;
pub const SYNC_PRIOR_COMMANDS_COMPLETE: Int = 0x30F0;
pub const SYNC_FLUSH_COMMANDS_BIT: Int = 0x0001;
pub const TIMEOUT_EXPIRED: Int = 0x30F5;
pub const CONDITION_SATISFIED: Int = 0x30F6;
pub const IMAGE_PRESERVED: Int = 0x30D2;
pub const GL_TEXTURE_2D: Enum = 0x30B1;
pub const GL_TEXTURE_3D: Enum = 0x30B2;
pub const GL_TEXTURE_CUBE_MAP_POSITIVE_X: Enum = 0x30B3;
pub const GL_RENDERBUFFER: Enum = 0x30B9;

/// Return a human-readable constant name for a standard EGL error code.
pub fn errorCodeName(code: Int): []const u8 {
    return switch (code) {
        SUCCESS => "EGL_SUCCESS",
        NOT_INITIALIZED => "EGL_NOT_INITIALIZED",
        BAD_ACCESS => "EGL_BAD_ACCESS",
        BAD_ALLOC => "EGL_BAD_ALLOC",
        BAD_ATTRIBUTE => "EGL_BAD_ATTRIBUTE",
        BAD_CONFIG => "EGL_BAD_CONFIG",
        BAD_CONTEXT => "EGL_BAD_CONTEXT",
        BAD_CURRENT_SURFACE => "EGL_BAD_CURRENT_SURFACE",
        BAD_DISPLAY => "EGL_BAD_DISPLAY",
        BAD_MATCH => "EGL_BAD_MATCH",
        BAD_NATIVE_PIXMAP => "EGL_BAD_NATIVE_PIXMAP",
        BAD_NATIVE_WINDOW => "EGL_BAD_NATIVE_WINDOW",
        BAD_PARAMETER => "EGL_BAD_PARAMETER",
        BAD_SURFACE => "EGL_BAD_SURFACE",
        CONTEXT_LOST => "EGL_CONTEXT_LOST",
        else => "EGL_UNKNOWN_ERROR",
    };
}
