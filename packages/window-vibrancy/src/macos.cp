// macOS AppKit `NSVisualEffectMaterial`, `NSVisualEffectState`, `NSGlassEffectViewStyle`,
// and Liquid Glass / vibrancy configuration (mirrors `src/macos/*.rs`).

const std = @import("std");

/// RGBA color tuple `(r, g, b, a)` with 0..255 channel values.
pub struct Color {
    pub r: u8,
    pub g: u8,
    pub b: u8,
    pub a: u8,

    pub static fn init(r: u8, g: u8, b: u8, a: u8): Color {
        return Color{ .r = r, .g = g, .b = b, .a = a };
    }

    /// Pack into Windows ABGR `u32` (`0xAABBGGRR`) used by `ACCENT_POLICY.GradientColor`.
    pub fn toAbgrU32(): u32 {
        return (@as(u32, _.a) << 24) | (@as(u32, _.b) << 16) | (@as(u32, _.g) << 8) | @as(u32, _.r);
    }

    /// Convert channels into normalized `[0.0, 1.0]` RGBA floats for AppKit `NSColor`.
    pub fn toNormalizedRgba(): [4]f64 {
        return .{
            @as(f64, @floatFromInt(_.r)) / 255.0,
            @as(f64, @floatFromInt(_.g)) / 255.0,
            @as(f64, @floatFromInt(_.b)) / 255.0,
            @as(f64, @floatFromInt(_.a)) / 255.0,
        };
    }

    pub fn eql(other: Color): bool {
        return _.r == other.r and _.g == other.g and _.b == other.b and _.a == other.a;
    }
}

/// AppKit `NSVisualEffectView.Material` enum values.
pub enum NSVisualEffectMaterial: u64 {
    AppearanceBased = 0,
    Light = 1,
    Dark = 2,
    Titlebar = 3,
    Selection = 4,
    Menu = 5,
    Popover = 6,
    Sidebar = 7,
    MediumLight = 8,
    UltraDark = 9,
    HeaderView = 10,
    Sheet = 11,
    WindowBackground = 12,
    HudWindow = 13,
    FullScreenUI = 15,
    Tooltip = 17,
    ContentBackground = 18,
    UnderWindowBackground = 21,
    UnderPageBackground = 22,

    pub fn rawValue(): u64 {
        return @intFromEnum(_);
    }

    pub fn isDeprecated(): bool {
        return switch (_) {
            .AppearanceBased, .Light, .Dark, .MediumLight, .UltraDark => true,
            else => false,
        };
    }

    /// Minimum macOS minor version (10.x) introducing this material.
    pub fn minMacOsMinor(): u32 {
        return switch (_) {
            .AppearanceBased, .Light, .Dark, .Titlebar, .Selection => 10,
            .Menu, .Popover, .Sidebar, .MediumLight, .UltraDark => 11,
            else => 14,
        };
    }

    pub fn name(): []const u8 {
        return @tagName(_);
    }
}

/// AppKit `NSVisualEffectView.State` enum values.
pub enum NSVisualEffectState: u64 {
    FollowsWindowActiveState = 0,
    Active = 1,
    Inactive = 2,

    pub fn rawValue(): u64 {
        return @intFromEnum(_);
    }
}

/// AppKit `NSGlassEffectView.Style` (macOS 26.0+ Liquid Glass).
pub enum NSGlassEffectViewStyle: u64 {
    Regular = 0,
    Clear = 1,
    Dock = 2,
    AppIcons = 3,
    Widgets = 4,
    Text = 5,
    Avplayer = 6,
    Facetime = 7,
    ControlCenter = 8,
    NotificationCenter = 9,
    Monogram = 10,
    Bubbles = 11,
    Identity = 12,
    FocusBorder = 13,
    FocusPlatter = 14,
    Keyboard = 15,
    Sidebar = 16,
    AbuttedSidebar = 17,
    Inspector = 18,
    Control = 19,
    Loupe = 20,
    Slider = 21,
    Camera = 22,
    CartouchePopover = 23,

    pub fn rawValue(): u64 {
        return @intFromEnum(_);
    }

    /// Only `Regular` (0) and `Clear` (1) are officially documented public AppKit styles.
    pub fn isOfficiallySupported(): bool {
        return _ == NSGlassEffectViewStyle.Regular or _ == NSGlassEffectViewStyle.Clear;
    }
}

/// Configuration for macOS 26.0+ `NSGlassEffectView` Liquid Glass effect.
pub struct LiquidGlassOptions {
    pub style: NSGlassEffectViewStyle,
    pub corner_radius: f64?,
    pub tint_color: Color?,

    pub static fn default(): LiquidGlassOptions {
        return LiquidGlassOptions{
            .style = NSGlassEffectViewStyle.Regular,
            .corner_radius = null,
            .tint_color = null,
        };
    }

    pub static fn init(style: NSGlassEffectViewStyle, corner_radius: f64?, tint_color: Color?): LiquidGlassOptions {
        return LiquidGlassOptions{
            .style = style,
            .corner_radius = corner_radius,
            .tint_color = tint_color,
        };
    }

    pub fn withCornerRadius(radius: f64): LiquidGlassOptions {
        return LiquidGlassOptions{
            .style = _.style,
            .corner_radius = radius,
            .tint_color = _.tint_color,
        };
    }

    pub fn withTintColor(color: Color): LiquidGlassOptions {
        return LiquidGlassOptions{
            .style = _.style,
            .corner_radius = _.corner_radius,
            .tint_color = color,
        };
    }

    pub fn hasValidCornerRadius(): bool {
        if (r := _.corner_radius) {
            return r >= 0.0 and !std.math.isNan(r);
        }
        return true;
    }
}

/// Tagged subview state tracking an applied `NSVisualEffectView` attached to an `NSWindow`.
pub struct NSVisualEffectViewTagged {
    pub tag_id: u64,
    pub material: NSVisualEffectMaterial,
    pub state: NSVisualEffectState,
    pub corner_radius: f64?,
    pub attached: bool,

    pub static fn create(
        tag_id: u64,
        material: NSVisualEffectMaterial,
        state: NSVisualEffectState,
        corner_radius: f64?,
    ): NSVisualEffectViewTagged {
        return NSVisualEffectViewTagged{
            .tag_id = tag_id,
            .material = material,
            .state = state,
            .corner_radius = corner_radius,
            .attached = true,
        };
    }

    pub fn detach(*_) {
        _.attached = false;
    }

    pub fn setMaterial(*_, mat: NSVisualEffectMaterial) {
        _.material = mat;
    }

    pub fn setState(*_, st: NSVisualEffectState) {
        _.state = st;
    }
}

/// Tagged subview state tracking an applied `NSGlassEffectView` (macOS 26.0+ Liquid Glass).
pub struct NSGlassEffectViewTagged {
    pub tag_id: u64,
    pub options: LiquidGlassOptions,
    pub attached: bool,

    pub static fn create(tag_id: u64, options: LiquidGlassOptions): NSGlassEffectViewTagged {
        return NSGlassEffectViewTagged{
            .tag_id = tag_id,
            .options = options,
            .attached = true,
        };
    }

    pub fn detach(*_) {
        _.attached = false;
    }

    pub fn updateOptions(*_, opts: LiquidGlassOptions) {
        _.options = opts;
    }
}

/// macOS operating system version triple for runtime API availability checks.
pub struct MacOsVersion {
    pub major: u32,
    pub minor: u32,
    pub patch: u32,

    pub static fn init(major: u32, minor: u32, patch: u32): MacOsVersion {
        return MacOsVersion{ .major = major, .minor = minor, .patch = patch };
    }

    pub fn supportsVisualEffect(): bool {
        return _.major > 10 or (_.major == 10 and _.minor >= 10);
    }

    pub fn supportsMaterial(mat: NSVisualEffectMaterial): bool {
        if (_.major > 10) return true;
        if (_.major < 10) return false;
        return _.minor >= mat.minMacOsMinor();
    }

    pub fn supportsLiquidGlass(): bool {
        return _.major >= 26;
    }
}

/// Validate a vibrancy application request against a target macOS version.
pub fn validateMacOsVibrancy(ver: MacOsVersion, material: NSVisualEffectMaterial, radius: f64?): !void {
    if (!ver.supportsVisualEffect()) return error.UnsupportedPlatformVersion;
    if (!ver.supportsMaterial(material)) return error.UnsupportedMaterial;
    if (r := radius) {
        if (r < 0.0 or std.math.isNan(r)) return error.InvalidCornerRadius;
    }
}

/// Validate a Liquid Glass request against a target macOS version.
pub fn validateMacOsLiquidGlass(ver: MacOsVersion, opts: LiquidGlassOptions): !void {
    if (!ver.supportsLiquidGlass()) return error.UnsupportedPlatformVersion;
    if (!opts.hasValidCornerRadius()) return error.InvalidCornerRadius;
}

/// Default AppKit `NSVisualEffectView` tag identifier used by `window-vibrancy`.
pub const VIBRANCY_VIEW_TAG: u64 = 0x5649_4252;
/// Default AppKit `NSGlassEffectView` tag identifier used by `window-vibrancy`.
pub const LIQUID_GLASS_VIEW_TAG: u64 = 0x4C47_4C53;

/// Compute the effective corner mask flags for a rounded vibrancy view.
pub fn wantsLayerMask(corner_radius: f64?): bool {
    if (r := corner_radius) {
        return r > 0.0;
    }
    return false;
}

/// Check whether an `NSVisualEffectMaterial` is a semantic material introduced in macOS 10.14+.
pub fn isSemanticMaterial(mat: NSVisualEffectMaterial): bool {
    return !mat.isDeprecated();
}

/// Return a recommended modern semantic fallback for deprecated macOS 10.10–10.11 materials.
pub fn modernFallbackMaterial(mat: NSVisualEffectMaterial): NSVisualEffectMaterial {
    return switch (mat) {
        .AppearanceBased, .Light, .Dark, .MediumLight, .UltraDark => NSVisualEffectMaterial.UnderWindowBackground,
        else => mat,
    };
}
