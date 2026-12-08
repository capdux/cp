// Windows DWM & undocumented `SetWindowCompositionAttribute` structures and version gates
// (mirrors upstream `src/windows.rs` from `crates.io/window-vibrancy@0.8.1`).

const std = @import("std");
import * as macos from "./macos.cp";

pub const Color = macos.Color;

/// Windows `DWM_SYSTEMBACKDROP_TYPE` values for `DWMWA_SYSTEMBACKDROP_TYPE` (attribute 38, Win11 22621+).
pub enum DwmSystemBackdropType: u32 {
    Auto = 0,
    None = 1,
    MainWindow = 2,      // Mica
    TransientWindow = 3, // Acrylic
    TabbedWindow = 4,    // Tabbed Mica

    pub fn rawValue(): u32 {
        return @intFromEnum(_);
    }
}

/// Windows `DwmWindowAttribute` constants used by `DwmSetWindowAttribute`.
pub const DWMWA_USE_IMMERSIVE_DARK_MODE: u32 = 20;
pub const DWMWA_SYSTEMBACKDROP_TYPE: u32 = 38;
pub const DWMWA_MICA_EFFECT_UNDOCUMENTED: u32 = 1029;

/// Windows `ACCENT_STATE` values for `SetWindowCompositionAttribute`.
pub enum AccentState: u32 {
    Disabled = 0,
    EnableGradient = 1,
    EnableTransparentGradient = 2,
    EnableBlurBehind = 3,
    EnableAcrylicBlurBehind = 4,
    EnableHostBackdrop = 5,
    InvalidState = 6,

    pub fn rawValue(): u32 {
        return @intFromEnum(_);
    }
}

/// Windows `ACCENT_POLICY` C-layout structure passed via `WINDOWCOMPOSITIONATTRIBDATA`.
pub struct AccentPolicy {
    pub accent_state: u32,
    pub accent_flags: u32,
    pub gradient_color: u32,
    pub animation_id: u32,

    pub static fn disabled(): AccentPolicy {
        return AccentPolicy{
            .accent_state = AccentState.Disabled.rawValue(),
            .accent_flags = 0,
            .gradient_color = 0,
            .animation_id = 0,
        };
    }

    pub static fn blurBehind(color: Color?): AccentPolicy {
        const c = color orelse Color.init(0, 0, 0, 0);
        return AccentPolicy{
            .accent_state = AccentState.EnableBlurBehind.rawValue(),
            .accent_flags = 2,
            .gradient_color = c.toAbgrU32(),
            .animation_id = 0,
        };
    }

    pub static fn acrylic(color: Color?): AccentPolicy {
        const c = color orelse Color.init(0, 0, 0, 0);
        // Zero alpha disables acrylic on Win10 1903+, so clamp minimum alpha to 1 if all-zero.
        const eff = if (c.r == 0 and c.g == 0 and c.b == 0 and c.a == 0)
            Color.init(0, 0, 0, 1)
        else
            c;
        return AccentPolicy{
            .accent_state = AccentState.EnableAcrylicBlurBehind.rawValue(),
            .accent_flags = 2,
            .gradient_color = eff.toAbgrU32(),
            .animation_id = 0,
        };
    }
}

/// Windows OS version triple `(major, minor, build)` for feature gating.
pub struct WindowsVersion {
    pub major: u32,
    pub minor: u32,
    pub build: u32,

    pub static fn init(major: u32, minor: u32, build: u32): WindowsVersion {
        return WindowsVersion{ .major = major, .minor = minor, .build = build };
    }

    pub fn isWin7(): bool {
        return _.major == 6 and _.minor == 1;
    }

    pub fn isWin10OrNewer(): bool {
        return _.major >= 10;
    }

    /// Windows 10 v1809 (build 17763) or newer supports Blur & Acrylic via `SetWindowCompositionAttribute`.
    pub fn supportsBlurAndAcrylic(): bool {
        return _.isWin7() or (_.major == 10 and _.build >= 17763) or _.major > 10;
    }

    /// Windows 11 build 22000+ supports Mica (build 22000..22620 via undocumented attr 1029, 22621+ via attr 38).
    pub fn supportsMica(): bool {
        return (_.major == 10 and _.build >= 22000) or _.major > 10;
    }

    /// Windows 11 build 22621+ supports official `DWMWA_SYSTEMBACKDROP_TYPE` (Mica, Tabbed, Acrylic).
    pub fn supportsSystemBackdropType(): bool {
        return (_.major == 10 and _.build >= 22621) or _.major > 10;
    }

    /// Windows 11 build 22621+ supports Tabbed Mica backdrop.
    pub fn supportsTabbed(): bool {
        return _.supportsSystemBackdropType();
    }

    /// Returns true if `apply_blur` has known drag-lag on Win11 22621+.
    pub fn hasBlurResizeLag(): bool {
        return _.major == 10 and _.build >= 22621;
    }
}

/// Planned DWM / Win32 API call emitted by the Windows vibrancy backend.
pub enum WindowsBackdropOp {
    SetCompositionAccent,
    SetDwmSystemBackdrop,
    SetUndocumentedMica,
    EnableDwmBlurBehindWin7,
}

/// Recorded Windows DWM backdrop command (enables deterministic testing on all platforms).
pub struct WindowsBackdropPlan {
    pub hwnd: usize,
    pub op: WindowsBackdropOp,
    pub accent: AccentPolicy,
    pub dwm_attr: u32,
    pub dwm_value: u32,
    pub dark_mode: bool?,

    pub fn isCleared(): bool {
        return switch (_.op) {
            .SetCompositionAccent => _.accent.accent_state == AccentState.Disabled.rawValue(),
            .SetDwmSystemBackdrop => _.dwm_value == DwmSystemBackdropType.None.rawValue(),
            .SetUndocumentedMica => _.dwm_value == 0,
            .EnableDwmBlurBehindWin7 => _.dwm_value == 0,
        };
    }
}

/// Plan `apply_blur` for a Win32 `HWND` on a specific `WindowsVersion`.
pub fn planApplyBlur(ver: WindowsVersion, hwnd: usize, color: Color?): !WindowsBackdropPlan {
    if (!ver.supportsBlurAndAcrylic()) return error.UnsupportedPlatformVersion;
    if (ver.isWin7()) {
        return WindowsBackdropPlan{
            .hwnd = hwnd,
            .op = WindowsBackdropOp.EnableDwmBlurBehindWin7,
            .accent = AccentPolicy.disabled(),
            .dwm_attr = 0,
            .dwm_value = 1,
            .dark_mode = null,
        };
    }
    return WindowsBackdropPlan{
        .hwnd = hwnd,
        .op = WindowsBackdropOp.SetCompositionAccent,
        .accent = AccentPolicy.blurBehind(color),
        .dwm_attr = 0,
        .dwm_value = 0,
        .dark_mode = null,
    };
}

/// Plan `clear_blur` for a Win32 `HWND`.
pub fn planClearBlur(ver: WindowsVersion, hwnd: usize): !WindowsBackdropPlan {
    if (!ver.supportsBlurAndAcrylic()) return error.UnsupportedPlatformVersion;
    return WindowsBackdropPlan{
        .hwnd = hwnd,
        .op = if (ver.isWin7()) WindowsBackdropOp.EnableDwmBlurBehindWin7 else WindowsBackdropOp.SetCompositionAccent,
        .accent = AccentPolicy.disabled(),
        .dwm_attr = 0,
        .dwm_value = 0,
        .dark_mode = null,
    };
}

/// Plan `apply_acrylic` for a Win32 `HWND`.
pub fn planApplyAcrylic(ver: WindowsVersion, hwnd: usize, color: Color?): !WindowsBackdropPlan {
    if (!ver.isWin10OrNewer() or ver.build < 17763) return error.UnsupportedPlatformVersion;
    return WindowsBackdropPlan{
        .hwnd = hwnd,
        .op = WindowsBackdropOp.SetCompositionAccent,
        .accent = AccentPolicy.acrylic(color),
        .dwm_attr = 0,
        .dwm_value = 0,
        .dark_mode = null,
    };
}

/// Plan `clear_acrylic` for a Win32 `HWND`.
pub fn planClearAcrylic(ver: WindowsVersion, hwnd: usize): !WindowsBackdropPlan {
    if (!ver.isWin10OrNewer() or ver.build < 17763) return error.UnsupportedPlatformVersion;
    return WindowsBackdropPlan{
        .hwnd = hwnd,
        .op = WindowsBackdropOp.SetCompositionAccent,
        .accent = AccentPolicy.disabled(),
        .dwm_attr = 0,
        .dwm_value = 0,
        .dark_mode = null,
    };
}

/// Plan `apply_mica` for a Win32 `HWND` (`dark` toggles `DWMWA_USE_IMMERSIVE_DARK_MODE`).
pub fn planApplyMica(ver: WindowsVersion, hwnd: usize, dark: bool?): !WindowsBackdropPlan {
    if (!ver.supportsMica()) return error.UnsupportedPlatformVersion;
    if (ver.supportsSystemBackdropType()) {
        return WindowsBackdropPlan{
            .hwnd = hwnd,
            .op = WindowsBackdropOp.SetDwmSystemBackdrop,
            .accent = AccentPolicy.disabled(),
            .dwm_attr = DWMWA_SYSTEMBACKDROP_TYPE,
            .dwm_value = DwmSystemBackdropType.MainWindow.rawValue(),
            .dark_mode = dark,
        };
    }
    return WindowsBackdropPlan{
        .hwnd = hwnd,
        .op = WindowsBackdropOp.SetUndocumentedMica,
        .accent = AccentPolicy.disabled(),
        .dwm_attr = DWMWA_MICA_EFFECT_UNDOCUMENTED,
        .dwm_value = 1,
        .dark_mode = dark,
    };
}

/// Plan `clear_mica` for a Win32 `HWND`.
pub fn planClearMica(ver: WindowsVersion, hwnd: usize): !WindowsBackdropPlan {
    if (!ver.supportsMica()) return error.UnsupportedPlatformVersion;
    if (ver.supportsSystemBackdropType()) {
        return WindowsBackdropPlan{
            .hwnd = hwnd,
            .op = WindowsBackdropOp.SetDwmSystemBackdrop,
            .accent = AccentPolicy.disabled(),
            .dwm_attr = DWMWA_SYSTEMBACKDROP_TYPE,
            .dwm_value = DwmSystemBackdropType.None.rawValue(),
            .dark_mode = null,
        };
    }
    return WindowsBackdropPlan{
        .hwnd = hwnd,
        .op = WindowsBackdropOp.SetUndocumentedMica,
        .accent = AccentPolicy.disabled(),
        .dwm_attr = DWMWA_MICA_EFFECT_UNDOCUMENTED,
        .dwm_value = 0,
        .dark_mode = null,
    };
}

/// Plan `apply_tabbed` for a Win32 `HWND` (Windows 11 22621+).
pub fn planApplyTabbed(ver: WindowsVersion, hwnd: usize, dark: bool?): !WindowsBackdropPlan {
    if (!ver.supportsTabbed()) return error.UnsupportedPlatformVersion;
    return WindowsBackdropPlan{
        .hwnd = hwnd,
        .op = WindowsBackdropOp.SetDwmSystemBackdrop,
        .accent = AccentPolicy.disabled(),
        .dwm_attr = DWMWA_SYSTEMBACKDROP_TYPE,
        .dwm_value = DwmSystemBackdropType.TabbedWindow.rawValue(),
        .dark_mode = dark,
    };
}

/// Plan `clear_tabbed` for a Win32 `HWND`.
pub fn planClearTabbed(ver: WindowsVersion, hwnd: usize): !WindowsBackdropPlan {
    if (!ver.supportsTabbed()) return error.UnsupportedPlatformVersion;
    return WindowsBackdropPlan{
        .hwnd = hwnd,
        .op = WindowsBackdropOp.SetDwmSystemBackdrop,
        .accent = AccentPolicy.disabled(),
        .dwm_attr = DWMWA_SYSTEMBACKDROP_TYPE,
        .dwm_value = DwmSystemBackdropType.None.rawValue(),
        .dark_mode = null,
    };
}
