// khronos_egl::extensions — EGL extension registry, platform constants & context creation flags
const std = @import("std");
import { ManagedVec } from "cap:col";

import {
    CONTEXT_OPENGL_COMPATIBILITY_PROFILE_BIT,
    CONTEXT_OPENGL_CORE_PROFILE_BIT,
} from "./constants.cp";

/// EGL platform enums (`EGL_KHR_platform_*` / `EGL_EXT_platform_*`).
pub const PLATFORM_GBM_KHR: u32 = 0x31D7;
pub const PLATFORM_WAYLAND_KHR: u32 = 0x31D8;
pub const PLATFORM_X11_KHR: u32 = 0x31D5;
pub const PLATFORM_ANDROID_KHR: u32 = 0x3141;
pub const PLATFORM_DEVICE_EXT: u32 = 0x313F;
pub const PLATFORM_SURFACELESS_MESA: u32 = 0x31DD;
pub const PLATFORM_ANGLE_ANGLE: u32 = 0x3202;

/// Well-known EGL extension names.
pub const EXT_CLIENT_EXTENSIONS = "EGL_EXT_client_extensions";
pub const EXT_PLATFORM_BASE = "EGL_EXT_platform_base";
pub const EXT_PLATFORM_WAYLAND = "EGL_EXT_platform_wayland";
pub const EXT_PLATFORM_X11 = "EGL_EXT_platform_x11";
pub const EXT_PLATFORM_DEVICE = "EGL_EXT_platform_device";
pub const EXT_SWAP_BUFFERS_WITH_DAMAGE = "EGL_EXT_swap_buffers_with_damage";
pub const KHR_CREATE_CONTEXT = "EGL_KHR_create_context";
pub const KHR_FENCE_SYNC = "EGL_KHR_fence_sync";
pub const KHR_IMAGE_BASE = "EGL_KHR_image_base";
pub const KHR_SURFACELESS_CONTEXT = "EGL_KHR_surfaceless_context";
pub const KHR_PLATFORM_WAYLAND = "EGL_KHR_platform_wayland";
pub const KHR_PLATFORM_X11 = "EGL_KHR_platform_x11";
pub const KHR_PLATFORM_GBM = "EGL_KHR_platform_gbm";
pub const MESA_PLATFORM_SURFACELESS = "EGL_MESA_platform_surfaceless";

/// Structured EGL platform kind.
pub const PlatformKind = enum {
    Wayland,
    X11,
    Gbm,
    Device,
    Surfaceless,
    Android,
    Angle,
    Default,

    pub fn toPlatformEnum(): u32 {
        return switch (_) {
            .Wayland => PLATFORM_WAYLAND_KHR,
            .X11 => PLATFORM_X11_KHR,
            .Gbm => PLATFORM_GBM_KHR,
            .Device => PLATFORM_DEVICE_EXT,
            .Surfaceless => PLATFORM_SURFACELESS_MESA,
            .Android => PLATFORM_ANDROID_KHR,
            .Angle => PLATFORM_ANGLE_ANGLE,
            .Default => 0,
        };
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .Wayland => "wayland",
            .X11 => "x11",
            .Gbm => "gbm",
            .Device => "device",
            .Surfaceless => "surfaceless",
            .Android => "android",
            .Angle => "angle",
            .Default => "default",
        };
    }
};

/// Parsed space-separated EGL extension set (`eglQueryString(dpy, EGL_EXTENSIONS)`).
pub struct ExtensionSet {
    pub names: std.ArrayList([]u8),

    pub static fn parse(allocator: std.mem.Allocator, ext_str: []const u8): !ExtensionSet {
        let names = ManagedVec<[]u8>.init(allocator);
        errdefer {
            for (n of names.items) unsafe { allocator.free(n); }
            names.deinit();
        }
        let it = std.mem.tokenizeAny(u8, ext_str, " \t\r\n");
        while (tok := it.next()) {
            try names.push(try unsafe { allocator.dupe(u8, tok) });
        }
        return .{ .names = names };
    }

    pub fn contains(ext_name: []const u8): bool {
        for (n of _.names.items) {
            if (std.mem.eql(u8, n, ext_name)) return true;
        }
        return false;
    }

    pub fn len(): usize {
        return _.names.items.len;
    }

    pub fn supportsSurfaceless(): bool {
        return _.contains(KHR_SURFACELESS_CONTEXT);
    }

    pub fn supportsFenceSync(): bool {
        return _.contains(KHR_FENCE_SYNC);
    }

    pub fn supportsImageBase(): bool {
        return _.contains(KHR_IMAGE_BASE);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (n of _.names.items) unsafe { allocator.free(n); }
        _.names.deinit(allocator);
    }
}

/// OpenGL context profile selection for EGL 1.5 / `EGL_KHR_create_context`.
pub const ContextProfile = enum {
    Core,
    Compatibility,
    None,

    pub fn toBit(): i32 {
        return switch (_) {
            .Core => CONTEXT_OPENGL_CORE_PROFILE_BIT,
            .Compatibility => CONTEXT_OPENGL_COMPATIBILITY_PROFILE_BIT,
            .None => 0,
        };
    }
};

/// Structured context creation options.
pub struct ContextConfig {
    pub major_version: i32 = 3,
    pub minor_version: i32 = 0,
    pub profile: ContextProfile = .Core,
    pub debug: bool = false,
    pub forward_compatible: bool = false,
    pub robust_access: bool = false,

    pub static fn gles3(): ContextConfig {
        return .{ .major_version = 3, .minor_version = 0, .profile = .None };
    }

    pub static fn gles2(): ContextConfig {
        return .{ .major_version = 2, .minor_version = 0, .profile = .None };
    }

    pub static fn gl45Core(): ContextConfig {
        return .{ .major_version = 4, .minor_version = 5, .profile = .Core };
    }
}

/// Default client & display extension string advertised by the portable EGL 1.5 instance.
pub const DEFAULT_EXTENSIONS_STRING =
    "EGL_EXT_client_extensions EGL_EXT_platform_base EGL_EXT_platform_wayland EGL_EXT_platform_x11 " ++
    "EGL_EXT_platform_device EGL_EXT_swap_buffers_with_damage EGL_KHR_create_context " ++
    "EGL_KHR_fence_sync EGL_KHR_image_base EGL_KHR_surfaceless_context " ++
    "EGL_KHR_platform_wayland EGL_KHR_platform_x11 EGL_KHR_platform_gbm EGL_MESA_platform_surfaceless";
