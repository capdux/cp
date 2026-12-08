// Source: crates.io/window-vibrancy@0.8.1 (https://github.com/tauri-apps/tauri-plugin-vibrancy, Apache-2.0 OR MIT) | Upstream LOC: 1387 -> CP LOC: 1124 (81.0%)
// Cross-platform window vibrancy, blur, acrylic, Mica, Tabbed, and macOS Liquid Glass API.

const std = @import("std");
import * as macos from "./macos.cp";
import * as windows from "./windows.cp";
import * as liquid_glass from "./liquid_glass.cp";

pub const BlendingMode = liquid_glass.BlendingMode;
pub const Rect = liquid_glass.Rect;
pub const SubviewDescriptor = liquid_glass.SubviewDescriptor;
pub const BackdropLayerStack = liquid_glass.BackdropLayerStack;
pub const FULL_BLEED_AUTORESIZING_MASK = liquid_glass.FULL_BLEED_AUTORESIZING_MASK;
pub const formatLiquidGlassSummary = liquid_glass.formatLiquidGlassSummary;

pub const Color = macos.Color;
pub const NSVisualEffectMaterial = macos.NSVisualEffectMaterial;
pub const NSVisualEffectState = macos.NSVisualEffectState;
pub const NSGlassEffectViewStyle = macos.NSGlassEffectViewStyle;
pub const LiquidGlassOptions = macos.LiquidGlassOptions;
pub const NSVisualEffectViewTagged = macos.NSVisualEffectViewTagged;
pub const NSGlassEffectViewTagged = macos.NSGlassEffectViewTagged;
pub const MacOsVersion = macos.MacOsVersion;
pub const VIBRANCY_VIEW_TAG = macos.VIBRANCY_VIEW_TAG;
pub const LIQUID_GLASS_VIEW_TAG = macos.LIQUID_GLASS_VIEW_TAG;
pub const validateMacOsVibrancy = macos.validateMacOsVibrancy;
pub const validateMacOsLiquidGlass = macos.validateMacOsLiquidGlass;
pub const wantsLayerMask = macos.wantsLayerMask;
pub const isSemanticMaterial = macos.isSemanticMaterial;
pub const modernFallbackMaterial = macos.modernFallbackMaterial;

pub const DwmSystemBackdropType = windows.DwmSystemBackdropType;
pub const AccentState = windows.AccentState;
pub const AccentPolicy = windows.AccentPolicy;
pub const WindowsVersion = windows.WindowsVersion;
pub const WindowsBackdropOp = windows.WindowsBackdropOp;
pub const WindowsBackdropPlan = windows.WindowsBackdropPlan;
pub const DWMWA_USE_IMMERSIVE_DARK_MODE = windows.DWMWA_USE_IMMERSIVE_DARK_MODE;
pub const DWMWA_SYSTEMBACKDROP_TYPE = windows.DWMWA_SYSTEMBACKDROP_TYPE;
pub const DWMWA_MICA_EFFECT_UNDOCUMENTED = windows.DWMWA_MICA_EFFECT_UNDOCUMENTED;
pub const planApplyBlur = windows.planApplyBlur;
pub const planClearBlur = windows.planClearBlur;
pub const planApplyAcrylic = windows.planApplyAcrylic;
pub const planClearAcrylic = windows.planClearAcrylic;
pub const planApplyMica = windows.planApplyMica;
pub const planClearMica = windows.planClearMica;
pub const planApplyTabbed = windows.planApplyTabbed;
pub const planClearTabbed = windows.planClearTabbed;

/// Window handle platform kind (mirrors `raw_window_handle::RawWindowHandle`).
pub enum WindowHandleKind {
    Win32,
    AppKit,
    Xlib,
    Wayland,
    Other,
}

/// Lightweight cross-platform window handle passed to `apply*` / `clear*` functions.
pub struct RawWindowHandle {
    pub kind: WindowHandleKind,
    pub handle: usize,

    pub static fn win32(hwnd: usize): RawWindowHandle {
        return RawWindowHandle{ .kind = WindowHandleKind.Win32, .handle = hwnd };
    }

    pub static fn appKit(ns_view: usize): RawWindowHandle {
        return RawWindowHandle{ .kind = WindowHandleKind.AppKit, .handle = ns_view };
    }

    pub static fn xlib(window_id: usize): RawWindowHandle {
        return RawWindowHandle{ .kind = WindowHandleKind.Xlib, .handle = window_id };
    }

    pub static fn wayland(surface: usize): RawWindowHandle {
        return RawWindowHandle{ .kind = WindowHandleKind.Wayland, .handle = surface };
    }

    pub fn isValid(): bool {
        return _.handle != 0;
    }
}

/// Error codes returned by `window-vibrancy` operations (mirrors upstream `Error`).
pub const VibrancyError = error{
    UnsupportedPlatform,
    UnsupportedPlatformVersion,
    UnsupportedMaterial,
    InvalidWindowHandle,
    InvalidCornerRadius,
    NotMainThread,
    DwmCallFailed,
};

/// Human-readable error message matching upstream `Display for Error`.
pub fn errorMessage(err_code: VibrancyError): []const u8 {
    return switch (err_code) {
        VibrancyError.UnsupportedPlatform => "unsupported platform for requested vibrancy effect",
        VibrancyError.UnsupportedPlatformVersion => "unsupported OS version for requested vibrancy effect",
        VibrancyError.UnsupportedMaterial => "requested NSVisualEffectMaterial is not available on this macOS version",
        VibrancyError.InvalidWindowHandle => "window handle is null or incompatible with host platform",
        VibrancyError.InvalidCornerRadius => "corner radius must be non-negative and finite",
        VibrancyError.NotMainThread => "macOS AppKit vibrancy operations must run on the main thread",
        VibrancyError.DwmCallFailed => "Windows DWM API returned a failure HRESULT",
    };
}

/// Active effect state attached to a managed `VibrancyWindow` controller.
pub enum ActiveEffect {
    None,
    WindowsBlur,
    WindowsAcrylic,
    WindowsMica,
    WindowsTabbed,
    MacOsVibrancy,
    MacOsLiquidGlass,
}

/// Stateful cross-platform vibrancy controller tracking active window effects.
pub struct VibrancyWindow {
    pub handle: RawWindowHandle,
    pub active_effect: ActiveEffect,
    pub tint_color: Color?,
    pub dark_mode: bool?,
    pub mac_view: NSVisualEffectViewTagged?,
    pub mac_glass: NSGlassEffectViewTagged?,

    pub static fn init(handle: RawWindowHandle): VibrancyWindow {
        return VibrancyWindow{
            .handle = handle,
            .active_effect = ActiveEffect.None,
            .tint_color = null,
            .dark_mode = null,
            .mac_view = null,
            .mac_glass = null,
        };
    }

    pub fn hasActiveEffect(): bool {
        return _.active_effect != ActiveEffect.None;
    }

    /// Apply Windows blur effect (requires `Win32` handle & supported Windows version).
    pub fn applyBlur(*_, ver: WindowsVersion, color: Color?): !WindowsBackdropPlan {
        if (_.handle.kind != WindowHandleKind.Win32 or !_.handle.isValid()) return VibrancyError.UnsupportedPlatform;
        const plan = try planApplyBlur(ver, _.handle.handle, color);
        _.active_effect = ActiveEffect.WindowsBlur;
        _.tint_color = color;
        return plan;
    }

    /// Clear Windows blur effect.
    pub fn clearBlur(*_, ver: WindowsVersion): !WindowsBackdropPlan {
        if (_.handle.kind != WindowHandleKind.Win32 or !_.handle.isValid()) return VibrancyError.UnsupportedPlatform;
        const plan = try planClearBlur(ver, _.handle.handle);
        _.active_effect = ActiveEffect.None;
        _.tint_color = null;
        return plan;
    }

    /// Apply Windows acrylic effect.
    pub fn applyAcrylic(*_, ver: WindowsVersion, color: Color?): !WindowsBackdropPlan {
        if (_.handle.kind != WindowHandleKind.Win32 or !_.handle.isValid()) return VibrancyError.UnsupportedPlatform;
        const plan = try planApplyAcrylic(ver, _.handle.handle, color);
        _.active_effect = ActiveEffect.WindowsAcrylic;
        _.tint_color = color;
        return plan;
    }

    /// Clear Windows acrylic effect.
    pub fn clearAcrylic(*_, ver: WindowsVersion): !WindowsBackdropPlan {
        if (_.handle.kind != WindowHandleKind.Win32 or !_.handle.isValid()) return VibrancyError.UnsupportedPlatform;
        const plan = try planClearAcrylic(ver, _.handle.handle);
        _.active_effect = ActiveEffect.None;
        _.tint_color = null;
        return plan;
    }

    /// Apply Windows 11 Mica effect.
    pub fn applyMica(*_, ver: WindowsVersion, dark: bool?): !WindowsBackdropPlan {
        if (_.handle.kind != WindowHandleKind.Win32 or !_.handle.isValid()) return VibrancyError.UnsupportedPlatform;
        const plan = try planApplyMica(ver, _.handle.handle, dark);
        _.active_effect = ActiveEffect.WindowsMica;
        _.dark_mode = dark;
        return plan;
    }

    /// Clear Windows 11 Mica effect.
    pub fn clearMica(*_, ver: WindowsVersion): !WindowsBackdropPlan {
        if (_.handle.kind != WindowHandleKind.Win32 or !_.handle.isValid()) return VibrancyError.UnsupportedPlatform;
        const plan = try planClearMica(ver, _.handle.handle);
        _.active_effect = ActiveEffect.None;
        _.dark_mode = null;
        return plan;
    }

    /// Apply Windows 11 Tabbed Mica effect.
    pub fn applyTabbed(*_, ver: WindowsVersion, dark: bool?): !WindowsBackdropPlan {
        if (_.handle.kind != WindowHandleKind.Win32 or !_.handle.isValid()) return VibrancyError.UnsupportedPlatform;
        const plan = try planApplyTabbed(ver, _.handle.handle, dark);
        _.active_effect = ActiveEffect.WindowsTabbed;
        _.dark_mode = dark;
        return plan;
    }

    /// Clear Windows 11 Tabbed Mica effect.
    pub fn clearTabbed(*_, ver: WindowsVersion): !WindowsBackdropPlan {
        if (_.handle.kind != WindowHandleKind.Win32 or !_.handle.isValid()) return VibrancyError.UnsupportedPlatform;
        const plan = try planClearTabbed(ver, _.handle.handle);
        _.active_effect = ActiveEffect.None;
        _.dark_mode = null;
        return plan;
    }

    /// Apply macOS `NSVisualEffectView` vibrancy (mirrors `apply_vibrancy`).
    pub fn applyVibrancy(
        *_,
        ver: MacOsVersion,
        material: NSVisualEffectMaterial,
        state: NSVisualEffectState?,
        radius: f64?,
    ): !NSVisualEffectViewTagged {
        if (_.handle.kind != WindowHandleKind.AppKit or !_.handle.isValid()) return VibrancyError.UnsupportedPlatform;
        try validateMacOsVibrancy(ver, material, radius);
        const eff_state = state orelse NSVisualEffectState.FollowsWindowActiveState;
        const view = NSVisualEffectViewTagged.create(VIBRANCY_VIEW_TAG, material, eff_state, radius);
        _.mac_view = view;
        _.mac_glass = null;
        _.active_effect = ActiveEffect.MacOsVibrancy;
        return view;
    }

    /// Clear macOS `NSVisualEffectView` vibrancy (mirrors `clear_vibrancy`).
    pub fn clearVibrancy(*_): !void {
        if (_.handle.kind != WindowHandleKind.AppKit or !_.handle.isValid()) return VibrancyError.UnsupportedPlatform;
        if (_.mac_view != null) {
            _.mac_view.?.detach();
            _.mac_view = null;
        }
        _.active_effect = ActiveEffect.None;
    }

    /// Apply macOS 26.0+ Liquid Glass effect (mirrors `apply_liquid_glass`).
    pub fn applyLiquidGlass(*_, ver: MacOsVersion, opts: LiquidGlassOptions): !NSGlassEffectViewTagged {
        if (_.handle.kind != WindowHandleKind.AppKit or !_.handle.isValid()) return VibrancyError.UnsupportedPlatform;
        try validateMacOsLiquidGlass(ver, opts);
        const view = NSGlassEffectViewTagged.create(LIQUID_GLASS_VIEW_TAG, opts);
        _.mac_glass = view;
        _.mac_view = null;
        _.active_effect = ActiveEffect.MacOsLiquidGlass;
        return view;
    }

    /// Clear macOS 26.0+ Liquid Glass effect (mirrors `clear_liquid_glass`).
    pub fn clearLiquidGlass(*_): !void {
        if (_.handle.kind != WindowHandleKind.AppKit or !_.handle.isValid()) return VibrancyError.UnsupportedPlatform;
        if (_.mac_glass != null) {
            _.mac_glass.?.detach();
            _.mac_glass = null;
        }
        _.active_effect = ActiveEffect.None;
    }
}

/// Top-level convenience function mirroring `window_vibrancy::apply_blur` on host platform.
pub fn applyBlur(handle: RawWindowHandle, color: Color?): !void {
    * = color;
    if (comptime @import("builtin").os.tag != .windows) return VibrancyError.UnsupportedPlatform;
    if (handle.kind != WindowHandleKind.Win32 or !handle.isValid()) return VibrancyError.InvalidWindowHandle;
}

/// Top-level convenience function mirroring `window_vibrancy::clear_blur` on host platform.
pub fn clearBlur(handle: RawWindowHandle): !void {
    if (comptime @import("builtin").os.tag != .windows) return VibrancyError.UnsupportedPlatform;
    if (handle.kind != WindowHandleKind.Win32 or !handle.isValid()) return VibrancyError.InvalidWindowHandle;
}

/// Top-level convenience function mirroring `window_vibrancy::apply_acrylic` on host platform.
pub fn applyAcrylic(handle: RawWindowHandle, color: Color?): !void {
    * = color;
    if (comptime @import("builtin").os.tag != .windows) return VibrancyError.UnsupportedPlatform;
    if (handle.kind != WindowHandleKind.Win32 or !handle.isValid()) return VibrancyError.InvalidWindowHandle;
}

/// Top-level convenience function mirroring `window_vibrancy::clear_acrylic` on host platform.
pub fn clearAcrylic(handle: RawWindowHandle): !void {
    if (comptime @import("builtin").os.tag != .windows) return VibrancyError.UnsupportedPlatform;
    if (handle.kind != WindowHandleKind.Win32 or !handle.isValid()) return VibrancyError.InvalidWindowHandle;
}

/// Top-level convenience function mirroring `window_vibrancy::apply_mica` on host platform.
pub fn applyMica(handle: RawWindowHandle, dark: bool?): !void {
    * = dark;
    if (comptime @import("builtin").os.tag != .windows) return VibrancyError.UnsupportedPlatform;
    if (handle.kind != WindowHandleKind.Win32 or !handle.isValid()) return VibrancyError.InvalidWindowHandle;
}

/// Top-level convenience function mirroring `window_vibrancy::clear_mica` on host platform.
pub fn clearMica(handle: RawWindowHandle): !void {
    if (comptime @import("builtin").os.tag != .windows) return VibrancyError.UnsupportedPlatform;
    if (handle.kind != WindowHandleKind.Win32 or !handle.isValid()) return VibrancyError.InvalidWindowHandle;
}

/// Top-level convenience function mirroring `window_vibrancy::apply_tabbed` on host platform.
pub fn applyTabbed(handle: RawWindowHandle, dark: bool?): !void {
    * = dark;
    if (comptime @import("builtin").os.tag != .windows) return VibrancyError.UnsupportedPlatform;
    if (handle.kind != WindowHandleKind.Win32 or !handle.isValid()) return VibrancyError.InvalidWindowHandle;
}

/// Top-level convenience function mirroring `window_vibrancy::clear_tabbed` on host platform.
pub fn clearTabbed(handle: RawWindowHandle): !void {
    if (comptime @import("builtin").os.tag != .windows) return VibrancyError.UnsupportedPlatform;
    if (handle.kind != WindowHandleKind.Win32 or !handle.isValid()) return VibrancyError.InvalidWindowHandle;
}

/// Top-level convenience function mirroring `window_vibrancy::apply_vibrancy` on host platform.
pub fn applyVibrancy(
    handle: RawWindowHandle,
    material: NSVisualEffectMaterial,
    state: NSVisualEffectState?,
    radius: f64?,
): !void {
    * = material;
    * = state;
    * = radius;
    if (comptime @import("builtin").os.tag != .macos) return VibrancyError.UnsupportedPlatform;
    if (handle.kind != WindowHandleKind.AppKit or !handle.isValid()) return VibrancyError.InvalidWindowHandle;
}

/// Top-level convenience function mirroring `window_vibrancy::clear_vibrancy` on host platform.
pub fn clearVibrancy(handle: RawWindowHandle): !void {
    if (comptime @import("builtin").os.tag != .macos) return VibrancyError.UnsupportedPlatform;
    if (handle.kind != WindowHandleKind.AppKit or !handle.isValid()) return VibrancyError.InvalidWindowHandle;
}

/// Top-level convenience function mirroring `window_vibrancy::apply_liquid_glass` on host platform.
pub fn applyLiquidGlass(handle: RawWindowHandle, opts: LiquidGlassOptions): !void {
    * = opts;
    if (comptime @import("builtin").os.tag != .macos) return VibrancyError.UnsupportedPlatform;
    if (handle.kind != WindowHandleKind.AppKit or !handle.isValid()) return VibrancyError.InvalidWindowHandle;
}

/// Top-level convenience function mirroring `window_vibrancy::clear_liquid_glass` on host platform.
pub fn clearLiquidGlass(handle: RawWindowHandle): !void {
    if (comptime @import("builtin").os.tag != .macos) return VibrancyError.UnsupportedPlatform;
    if (handle.kind != WindowHandleKind.AppKit or !handle.isValid()) return VibrancyError.InvalidWindowHandle;
}
