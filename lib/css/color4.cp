// lib/css/color4.cp
// Pure CP CSS Color Level 4 & Level 5 Unified Parser, Gamut Conversion Engine,
// and CSSOM Specified/Computed Value Serializer (Strict-RAII, zero FFI, zero unsafe).

const std = @import("std");
import { OwnedBytes } from "cap:col";

/// CSS Color 4/5 parsing & serialization error set.
pub err CssColor4Error {
    InvalidSyntax,
    InvalidColorSpace,
    InvalidComponent,
    InvalidFunction,
    MaxDepthExceeded,
    OutOfMemory,
}

/// CSS Color Level 4/5 color spaces and special color kinds.
pub enum CssColorSpace: u8 {
    Srgb = 0,
    SrgbLinear = 1,
    DisplayP3 = 2,
    A98Rgb = 3,
    ProphotoRgb = 4,
    Rec2020 = 5,
    XyzD50 = 6,
    XyzD65 = 7,
    Hsl = 8,
    Hwb = 9,
    Lab = 10,
    Lch = 11,
    Oklab = 12,
    Oklch = 13,
    System = 14,
    CurrentColor = 15,

    /// Canonical CSS identifier for this color space.
    fn toCssName(): []const u8 {
        return switch (_) {
            .Srgb => "srgb",
            .SrgbLinear => "srgb-linear",
            .DisplayP3 => "display-p3",
            .A98Rgb => "a98-rgb",
            .ProphotoRgb => "prophoto-rgb",
            .Rec2020 => "rec2020",
            .XyzD50 => "xyz-d50",
            .XyzD65 => "xyz-d65",
            .Hsl => "hsl",
            .Hwb => "hwb",
            .Lab => "lab",
            .Lch => "lch",
            .Oklab => "oklab",
            .Oklch => "oklch",
            .System => "system",
            .CurrentColor => "currentcolor",
        };
    }

    /// Returns true if this space uses a polar hue channel.
    fn isPolar(): bool {
        return _ == .Hsl || _ == .Hwb || _ == .Lch || _ == .Oklch;
    }

    /// Returns true if this space serializes with `color(<space> ...)`.
    fn isColorFunctionSpace(): bool {
        return switch (_) {
            .Srgb, .SrgbLinear, .DisplayP3, .A98Rgb, .ProphotoRgb, .Rec2020, .XyzD50, .XyzD65 => true,
            else => false,
        };
    }
}

/// CSS Color 4 hue interpolation method for polar color spaces.
pub enum CssHueInterpolation: u8 {
    Shorter = 0,
    Longer = 1,
    Increasing = 2,
    Decreasing = 3,
}

/// Inline stack storage for the dark-scheme branch of `light-dark(<light>, <dark>)`.
pub struct CssColor4Branch {
    space: CssColorSpace = .Srgb,
    c0: f64 = 0.0,
    c1: f64 = 0.0,
    c2: f64 = 0.0,
    none_mask: u8 = 0,
    alpha: f64 = 1.0,
    alpha_none: bool = false,
    system_color_id: u8 = 0,
    is_legacy_srgb: bool = false,
}

/// Unified CSS Color Level 4/5 representation (zero-heap POD struct).
///
/// Channel conventions:
/// - `Srgb`, `SrgbLinear`, `DisplayP3`, `A98Rgb`, `ProphotoRgb`, `Rec2020`, `XyzD50`, `XyzD65`:
///   normalized floating-point values (`100% = 1.0`, out-of-gamut values preserved for modern syntax).
/// - `Hsl`: `c0` = hue `[0, 360)`, `c1` = saturation `[0, 100]`, `c2` = lightness `[0, 100]`.
/// - `Hwb`: `c0` = hue `[0, 360)`, `c1` = whiteness `[0, 100]`, `c2` = blackness `[0, 100]`.
/// - `Lab`: `c0` = L `[0, 100]`, `c1` = a (`100% = 125`), `c2` = b (`100% = 125`).
/// - `Lch`: `c0` = L `[0, 100]`, `c1` = C `>= 0` (`100% = 150`), `c2` = H `[0, 360)`.
/// - `Oklab`: `c0` = L `[0, 1]`, `c1` = a (`100% = 0.4`), `c2` = b (`100% = 0.4`).
/// - `Oklch`: `c0` = L `[0, 1]`, `c1` = C `>= 0` (`100% = 0.4`), `c2` = H `[0, 360)`.
/// - `none_mask`: bit 0 = `c0` is `none`, bit 1 = `c1` is `none`, bit 2 = `c2` is `none`.
pub struct CssColor4 {
    space: CssColorSpace = .Srgb,
    c0: f64 = 0.0,
    c1: f64 = 0.0,
    c2: f64 = 0.0,
    none_mask: u8 = 0,
    alpha: f64 = 1.0,
    alpha_none: bool = false,
    system_color_id: u8 = 0,
    is_legacy_srgb: bool = false,
    is_light_dark: bool = false,
    dark_branch: CssColor4Branch = CssColor4Branch{},

    /// Parses any CSS Color Level 4 / Level 5 color value.
    pub static fn parse(raw: []const u8): CssColor4! {
        return parseColor4Inner(raw, 0);
    }

    /// Returns whether channel `idx` (`0`, `1`, or `2`) was specified as `none`.
    pub fn isChannelNone(idx: u8): bool {
        if (idx == 0) return (_.none_mask & 1) != 0;
        if (idx == 1) return (_.none_mask & 2) != 0;
        if (idx == 2) return (_.none_mask & 4) != 0;
        return false;
    }

    /// Returns the canonical lowercase CSS system color keyword, or `""` if not a system color.
    pub fn systemColorName(): []const u8 {
        if (_.space != .System) return "";
        return systemColorNameById(_.system_color_id);
    }

    fn toBaseValue(): CssColor4 {
        return CssColor4{
            space: _.space,
            c0: _.c0,
            c1: _.c1,
            c2: _.c2,
            none_mask: _.none_mask,
            alpha: _.alpha,
            alpha_none: _.alpha_none,
            system_color_id: _.system_color_id,
            is_legacy_srgb: _.is_legacy_srgb,
        };
    }

    fn toFullValue(): CssColor4 {
        return CssColor4{
            space: _.space,
            c0: _.c0,
            c1: _.c1,
            c2: _.c2,
            none_mask: _.none_mask,
            alpha: _.alpha,
            alpha_none: _.alpha_none,
            system_color_id: _.system_color_id,
            is_legacy_srgb: _.is_legacy_srgb,
            is_light_dark: _.is_light_dark,
            dark_branch: _.dark_branch,
        };
    }

    /// Turns an infinite or NaN polar hue into 0 degrees (computed / used value resolution).
    pub fn zeroNonFiniteHue(*_) {
        if (_.space == .Hsl || _.space == .Hwb) {
            if (!std.math.isFinite(_.c0)) _.c0 = 0.0;
        } else if (_.space == .Lch || _.space == .Oklch) {
            if (!std.math.isFinite(_.c2)) _.c2 = 0.0;
        }
    }

    /// Converts this color to `target` color space using W3C CSS Color 4 matrices.
    pub fn convertTo(target: CssColorSpace): CssColor4 {
        return convertColor4Space(_.toBaseValue(), target);
    }

    /// Converts this color to 8-bit sRGB `[r, g, b, a]` (default light color scheme).
    pub fn toSrgbU8(): [4]u8 {
        return _.toSrgbU8WithScheme(false);
    }

    /// Converts this color to 8-bit sRGB `[r, g, b, a]`, honoring `light-dark()` and system colors.
    pub fn toSrgbU8WithScheme(dark_mode: bool): [4]u8 {
        const eff = if (_.is_light_dark && dark_mode) branchToColor4(_.dark_branch) else _.toBaseValue();
        if (eff.space == .CurrentColor) {
            return [0, 0, 0, 255];
        }
        if (eff.space == .System) {
            return systemColorRgbaU8(eff.system_color_id, dark_mode);
        }
        const a_val: f64 = if (eff.alpha_none) 0.0 else std.math.clamp(eff.alpha, 0.0, 1.0);
        const a_u8 = c4ClampU8(a_val * 255.0);
        if (eff.space == .Srgb) {
            const r0 = if ((eff.none_mask & 1) != 0) 0.0 else eff.c0;
            const g0 = if ((eff.none_mask & 2) != 0) 0.0 else eff.c1;
            const b0 = if ((eff.none_mask & 4) != 0) 0.0 else eff.c2;
            return [c4ClampU8(r0 * 255.0), c4ClampU8(g0 * 255.0), c4ClampU8(b0 * 255.0), a_u8];
        }
        const srgb = convertColor4Space(eff, .Srgb);
        return [c4ClampU8(srgb.c0 * 255.0), c4ClampU8(srgb.c1 * 255.0), c4ClampU8(srgb.c2 * 255.0), a_u8];
    }

    /// Serializes this color according to CSSOM Specified Value rules.
    pub fn serializeSpecified(alloc: std.mem.Allocator): OwnedBytes! {
        let out = OwnedBytes.init(alloc);
        appendSerializedSpecified(*out, _.toFullValue())?;
        return out;
    }

    /// Serializes this color according to CSSOM Computed Value rules (default light scheme).
    pub fn serializeComputed(alloc: std.mem.Allocator): OwnedBytes! {
        return _.serializeComputedWithScheme(alloc, false);
    }

    /// Serializes this color according to CSSOM Computed Value rules for a given color scheme.
    pub fn serializeComputedWithScheme(alloc: std.mem.Allocator, dark_mode: bool): OwnedBytes! {
        let out = OwnedBytes.init(alloc);
        const eff = if (_.is_light_dark && dark_mode) branchToColor4(_.dark_branch) else _.toBaseValue();
        appendSerializedComputed(*out, eff, dark_mode)?;
        return out;
    }
}

// ============================================================================
// Internal Helpers & Constants
// ============================================================================

const MAX_PARSE_DEPTH: usize = 16;

struct Vec3 {
    x: f64,
    y: f64,
    z: f64,
}

struct CompVal {
    val: f64,
    is_none: bool,
}

enum C4CalcUnit: u8 {
    none = 0,
    percent = 1,
    deg = 2,
}

struct C4CalcVal {
    val: f64,
    unit: C4CalcUnit,
}

struct RelChannelEnv {
    active: bool = false,
    n0: []const u8 = "",
    n1: []const u8 = "",
    n2: []const u8 = "",
    v0: f64 = 0.0,
    v1: f64 = 0.0,
    v2: f64 = 0.0,
    va: f64 = 1.0,
    m0: bool = false,
    m1: bool = false,
    m2: bool = false,
    ma: bool = false,
}

fn c4IsWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == 0x0C;
}

fn c4ClampU8(v: f64): u8 {
    if (std.math.isNan(v) || v <= 0.0) return 0;
    if (v >= 255.0) return 255;
    return @intFromFloat(@round(v + 1e-10));
}

fn c4NormHue(h_in: f64): f64 {
    if (!std.math.isFinite(h_in)) return 0.0;
    let h = @mod(h_in, 360.0);
    if (h < 0.0) h += 360.0;
    if (@abs(h - 360.0) < 1e-7 || @abs(h) < 1e-7) h = 0.0;
    return h;
}

/// Normalize a finite hue into [0, 360), preserving non-finite hues (+inf, -inf, NaN)
/// at parse time so specified-value serialization emits `calc(infinity)` / `calc(-infinity)` / `calc(NaN)`.
fn c4NormSpecifiedHue(h_in: f64): f64 {
    if (!std.math.isFinite(h_in)) return h_in;
    return c4NormHue(h_in);
}

fn c4ClampComp(v: f64, lo: f64, hi: f64): f64 {
    if (std.math.isNan(v)) return lo;
    return std.math.clamp(v, lo, hi);
}

fn zeroNonFiniteHueVal(c: CssColor4): CssColor4 {
    let out = c;
    if (out.space == .Hsl || out.space == .Hwb) {
        if (!std.math.isFinite(out.c0)) out.c0 = 0.0;
    } else if (out.space == .Lch || out.space == .Oklch) {
        if (!std.math.isFinite(out.c2)) out.c2 = 0.0;
    }
    return out;
}

fn c4HexDigit(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

fn stripLightDark(c: CssColor4): CssColor4 {
    return CssColor4{
        space: c.space,
        c0: c.c0,
        c1: c.c1,
        c2: c.c2,
        none_mask: c.none_mask,
        alpha: c.alpha,
        alpha_none: c.alpha_none,
        system_color_id: c.system_color_id,
        is_legacy_srgb: c.is_legacy_srgb,
    };
}

fn color4ToBranch(c: CssColor4): CssColor4Branch {
    return CssColor4Branch{
        space: c.space,
        c0: c.c0,
        c1: c.c1,
        c2: c.c2,
        none_mask: c.none_mask,
        alpha: c.alpha,
        alpha_none: c.alpha_none,
        system_color_id: c.system_color_id,
        is_legacy_srgb: c.is_legacy_srgb,
    };
}

fn branchToColor4(b: CssColor4Branch): CssColor4 {
    return CssColor4{
        space: b.space,
        c0: b.c0,
        c1: b.c1,
        c2: b.c2,
        none_mask: b.none_mask,
        alpha: b.alpha,
        alpha_none: b.alpha_none,
        system_color_id: b.system_color_id,
        is_legacy_srgb: b.is_legacy_srgb,
    };
}

fn c4StripComments(input: []const u8, buf: []u8): ([]const u8)? {
    if (std.mem.indexOf(u8, input, "/*") == null) {
        return std.mem.trim(u8, input, " \t\r\n");
    }
    let out_len: usize = 0;
    let i: usize = 0;
    while (i < input.len) {
        if (i + 1 < input.len && input[i] == '/' && input[i + 1] == '*') {
            let j = i + 2;
            let closed = false;
            while (j + 1 < input.len) {
                if (input[j] == '*' && input[j + 1] == '/') {
                    closed = true;
                    j += 2;
                    break;
                }
                j += 1;
            }
            if (!closed) return null;
            if (out_len < buf.len) {
                buf[out_len] = ' ';
                out_len += 1;
            }
            i = j;
        } else {
            if (out_len >= buf.len) return null;
            buf[out_len] = input[i];
            out_len += 1;
            i += 1;
        }
    }
    return std.mem.trim(u8, buf[0..out_len], " \t\r\n");
}

// ============================================================================
// W3C CSS Color 4 System Colors & 148 Named Colors
// ============================================================================

const SYSTEM_COLOR_NAMES: [19][]const u8 = [
    "accentcolor",
    "accentcolortext",
    "activetext",
    "buttonborder",
    "buttonface",
    "buttontext",
    "canvas",
    "canvastext",
    "field",
    "fieldtext",
    "graytext",
    "highlight",
    "highlighttext",
    "linktext",
    "mark",
    "marktext",
    "selecteditem",
    "selecteditemtext",
    "visitedtext",
];

// Packed 0xRRGGBB for light and dark schemes
const SYSTEM_COLOR_LIGHT_RGB: [19]u32 = [
    0x0078D7, 0xFFFFFF, 0xFF0000, 0x767676, 0xEFEFEF,
    0x000000, 0xFFFFFF, 0x000000, 0xFFFFFF, 0x000000,
    0x6D6D6D, 0x0078D7, 0xFFFFFF, 0x0000EE, 0xFFFF00,
    0x000000, 0x0078D7, 0xFFFFFF, 0x551A8B,
];

const SYSTEM_COLOR_DARK_RGB: [19]u32 = [
    0x4CC2FF, 0x000000, 0xFF6666, 0x858585, 0x3B3B3B,
    0xFFFFFF, 0x121212, 0xFFFFFF, 0x2B2B2B, 0xFFFFFF,
    0x9E9E9E, 0x0078D7, 0xFFFFFF, 0x8AB4F8, 0xFFFF00,
    0x000000, 0x0078D7, 0xFFFFFF, 0xC58AF9,
];

fn lookupSystemColorId(name: []const u8): u8? {
    let lo: usize = 0;
    let hi: usize = SYSTEM_COLOR_NAMES.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const ord = std.ascii.orderIgnoreCase(name, SYSTEM_COLOR_NAMES[mid]);
        if (ord == .eq) return @intCast(mid + 1);
        if (ord == .lt) {
            hi = mid;
        } else {
            lo = mid + 1;
        }
    }
    return null;
}

fn systemColorNameById(id: u8): []const u8 {
    if (id == 0 || id > SYSTEM_COLOR_NAMES.len) return "";
    return SYSTEM_COLOR_NAMES[id - 1];
}

fn systemColorRgbaU8(id: u8, dark_mode: bool): [4]u8 {
    if (id == 0 || id > SYSTEM_COLOR_NAMES.len) return [0, 0, 0, 255];
    const rgb = if (dark_mode) SYSTEM_COLOR_DARK_RGB[id - 1] else SYSTEM_COLOR_LIGHT_RGB[id - 1];
    return [
        ((rgb >> 16) & 0xFF) as u8,
        ((rgb >> 8) & 0xFF) as u8,
        (rgb & 0xFF) as u8,
        255,
    ];
}

const C4_NAMED_NAMES: [149][]const u8 = [
    "aliceblue", "antiquewhite", "aqua", "aquamarine", "azure",
    "beige", "bisque", "black", "blanchedalmond", "blue",
    "blueviolet", "brown", "burlywood", "cadetblue", "chartreuse",
    "chocolate", "coral", "cornflowerblue", "cornsilk", "crimson",
    "cyan", "darkblue", "darkcyan", "darkgoldenrod", "darkgray",
    "darkgreen", "darkgrey", "darkkhaki", "darkmagenta", "darkolivegreen",
    "darkorange", "darkorchid", "darkred", "darksalmon", "darkseagreen",
    "darkslateblue", "darkslategray", "darkslategrey", "darkturquoise", "darkviolet",
    "deeppink", "deepskyblue", "dimgray", "dimgrey", "dodgerblue",
    "firebrick", "floralwhite", "forestgreen", "fuchsia", "gainsboro",
    "ghostwhite", "gold", "goldenrod", "gray", "green",
    "greenyellow", "grey", "honeydew", "hotpink", "indianred",
    "indigo", "ivory", "khaki", "lavender", "lavenderblush",
    "lawngreen", "lemonchiffon", "lightblue", "lightcoral", "lightcyan",
    "lightgoldenrodyellow", "lightgray", "lightgreen", "lightgrey", "lightpink",
    "lightsalmon", "lightseagreen", "lightskyblue", "lightslategray", "lightslategrey",
    "lightsteelblue", "lightyellow", "lime", "limegreen", "linen",
    "magenta", "maroon", "mediumaquamarine", "mediumblue", "mediumorchid",
    "mediumpurple", "mediumseagreen", "mediumslateblue", "mediumspringgreen", "mediumturquoise",
    "mediumvioletred", "midnightblue", "mintcream", "mistyrose", "moccasin",
    "navajowhite", "navy", "oldlace", "olive", "olivedrab",
    "orange", "orangered", "orchid", "palegoldenrod", "palegreen",
    "paleturquoise", "palevioletred", "papayawhip", "peachpuff", "peru",
    "pink", "plum", "powderblue", "purple", "rebeccapurple",
    "red", "rosybrown", "royalblue", "saddlebrown", "salmon",
    "sandybrown", "seagreen", "seashell", "sienna", "silver",
    "skyblue", "slateblue", "slategray", "slategrey", "snow",
    "springgreen", "steelblue", "tan", "teal", "thistle",
    "tomato", "transparent", "turquoise", "violet", "wheat",
    "white", "whitesmoke", "yellow", "yellowgreen",
];

const C4_NAMED_RGBA: [149]u32 = [
    0xF0F8FFFF, 0xFAEBD7FF, 0x00FFFFFF, 0x7FFFD4FF, 0xF0FFFFFF,
    0xF5F5DCFF, 0xFFE4C4FF, 0x000000FF, 0xFFEBCDFF, 0x0000FFFF,
    0x8A2BE2FF, 0xA52A2AFF, 0xDEB887FF, 0x5F9EA0FF, 0x7FFF00FF,
    0xD2691EFF, 0xFF7F50FF, 0x6495EDFF, 0xFFF8DCFF, 0xDC143CFF,
    0x00FFFFFF, 0x00008BFF, 0x008B8BFF, 0xB8860BFF, 0xA9A9A9FF,
    0x006400FF, 0xA9A9A9FF, 0xBDB76BFF, 0x8B008BFF, 0x556B2FFF,
    0xFF8C00FF, 0x9932CCFF, 0x8B0000FF, 0xE9967AFF, 0x8FBC8FFF,
    0x483D8BFF, 0x2F4F4FFF, 0x2F4F4FFF, 0x00CED1FF, 0x9400D3FF,
    0xFF1493FF, 0x00BFFFFF, 0x696969FF, 0x696969FF, 0x1E90FFFF,
    0xB22222FF, 0xFFFAF0FF, 0x228B22FF, 0xFF00FFFF, 0xDCDCDCFF,
    0xF8F8FFFF, 0xFFD700FF, 0xDAA520FF, 0x808080FF, 0x008000FF,
    0xADFF2FFF, 0x808080FF, 0xF0FFF0FF, 0xFF69B4FF, 0xCD5C5CFF,
    0x4B0082FF, 0xFFFFF0FF, 0xF0E68CFF, 0xE6E6FAFF, 0xFFF0F5FF,
    0x7CFC00FF, 0xFFFACDFF, 0xADD8E6FF, 0xF08080FF, 0xE0FFFFFF,
    0xFAFAD2FF, 0xD3D3D3FF, 0x90EE90FF, 0xD3D3D3FF, 0xFFB6C1FF,
    0xFFA07AFF, 0x20B2AAFF, 0x87CEFAFF, 0x778899FF, 0x778899FF,
    0xB0C4DEFF, 0xFFFFE0FF, 0x00FF00FF, 0x32CD32FF, 0xFAF0E6FF,
    0xFF00FFFF, 0x800000FF, 0x66CDAAFF, 0x0000CDFF, 0xBA55D3FF,
    0x9370DBFF, 0x3CB371FF, 0x7B68EEFF, 0x00FA9AFF, 0x48D1CCFF,
    0xC71585FF, 0x191970FF, 0xF5FFFAFF, 0xFFE4E1FF, 0xFFE4B5FF,
    0xFFDEADFF, 0x000080FF, 0xFDF5E6FF, 0x808000FF, 0x6B8E23FF,
    0xFFA500FF, 0xFF4500FF, 0xDA70D6FF, 0xEEE8AAFF, 0x98FB98FF,
    0xAFEEEEFF, 0xDB7093FF, 0xFFEFD5FF, 0xFFDAB9FF, 0xCD853FFF,
    0xFFC0CBFF, 0xDDA0DDFF, 0xB0E0E6FF, 0x800080FF, 0x663399FF,
    0xFF0000FF, 0xBC8F8FFF, 0x4169E1FF, 0x8B4513FF, 0xFA8072FF,
    0xF4A460FF, 0x2E8B57FF, 0xFFF5EEFF, 0xA0522DFF, 0xC0C0C0FF,
    0x87CEEBFF, 0x6A5ACDFF, 0x708090FF, 0x708090FF, 0xFFFAFAFF,
    0x00FF7FFF, 0x4682B4FF, 0xD2B48CFF, 0x008080FF, 0xD8BFD8FF,
    0xFF6347FF, 0x00000000, 0x40E0D0FF, 0xEE82EEFF, 0xF5DEB3FF,
    0xFFFFFFFF, 0xF5F5F5FF, 0xFFFF00FF, 0x9ACD32FF,
];

fn lookupNamedColorRgba(name: []const u8): u32? {
    let lo: usize = 0;
    let hi: usize = C4_NAMED_NAMES.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const ord = std.ascii.orderIgnoreCase(name, C4_NAMED_NAMES[mid]);
        if (ord == .eq) return C4_NAMED_RGBA[mid];
        if (ord == .lt) {
            hi = mid;
        } else {
            lo = mid + 1;
        }
    }
    return null;
}

// ============================================================================
// Transfer Functions & Gamut Conversion Matrices (W3C CSS Color 4 §17)
// ============================================================================

fn c4SrgbToLinear(v: f64): f64 {
    const sign: f64 = if (v < 0.0) -1.0 else 1.0;
    const av = @abs(v);
    if (av <= 0.04045) return v / 12.92;
    return sign * std.math.pow(f64, (av + 0.055) / 1.055, 2.4);
}

fn c4LinearToSrgb(v: f64): f64 {
    const sign: f64 = if (v < 0.0) -1.0 else 1.0;
    const av = @abs(v);
    if (av <= 0.0031308) return v * 12.92;
    return sign * (1.055 * std.math.pow(f64, av, 1.0 / 2.4) - 0.055);
}

fn c4A98ToLinear(v: f64): f64 {
    const sign: f64 = if (v < 0.0) -1.0 else 1.0;
    return sign * std.math.pow(f64, @abs(v), 563.0 / 256.0);
}

fn c4LinearToA98(v: f64): f64 {
    const sign: f64 = if (v < 0.0) -1.0 else 1.0;
    return sign * std.math.pow(f64, @abs(v), 256.0 / 563.0);
}

fn c4ProphotoToLinear(v: f64): f64 {
    const sign: f64 = if (v < 0.0) -1.0 else 1.0;
    const av = @abs(v);
    if (av <= 16.0 / 512.0) return v / 16.0;
    return sign * std.math.pow(f64, av, 1.8);
}

fn c4LinearToProphoto(v: f64): f64 {
    const sign: f64 = if (v < 0.0) -1.0 else 1.0;
    const av = @abs(v);
    if (av >= 1.0 / 512.0) return sign * std.math.pow(f64, av, 1.0 / 1.8);
    return 16.0 * v;
}

fn c4Rec2020ToLinear(v: f64): f64 {
    const sign: f64 = if (v < 0.0) -1.0 else 1.0;
    const av = @abs(v);
    const alpha: f64 = 1.09929682680944;
    const beta: f64 = 0.018053968510807;
    if (av < beta * 4.5) return v / 4.5;
    return sign * std.math.pow(f64, (av + alpha - 1.0) / alpha, 1.0 / 0.45);
}

fn c4LinearToRec2020(v: f64): f64 {
    const sign: f64 = if (v < 0.0) -1.0 else 1.0;
    const av = @abs(v);
    const alpha: f64 = 1.09929682680944;
    const beta: f64 = 0.018053968510807;
    if (av > beta) return sign * (alpha * std.math.pow(f64, av, 0.45) - (alpha - 1.0));
    return 4.5 * v;
}

fn c4Cbrt(v: f64): f64 {
    if (v == 0.0) return 0.0;
    if (v < 0.0) return -std.math.pow(f64, -v, 1.0 / 3.0);
    return std.math.pow(f64, v, 1.0 / 3.0);
}

fn linSrgbToXyzD65(c: Vec3): Vec3 {
    return Vec3{
        x: 0.4123907992659595 * c.x + 0.3575843393838780 * c.y + 0.1804807884018343 * c.z,
        y: 0.21263900587151036 * c.x + 0.7151686787677560 * c.y + 0.07219231536073371 * c.z,
        z: 0.01933081871559185 * c.x + 0.11919477979462599 * c.y + 0.9505321522496607 * c.z,
    };
}

fn xyzD65ToLinSrgb(c: Vec3): Vec3 {
    return Vec3{
        x: 3.2409699419045213 * c.x - 1.5373831775700935 * c.y - 0.4986107602930033 * c.z,
        y: -0.9692436362808798 * c.x + 1.8759675015077206 * c.y + 0.04155505740717561 * c.z,
        z: 0.05563007969699361 * c.x - 0.20397695888897657 * c.y + 1.0569715142428786 * c.z,
    };
}

fn xyzD50ToXyzD65(c: Vec3): Vec3 {
    return Vec3{
        x: 0.9554734527042182 * c.x - 0.023098536874261423 * c.y + 0.0632593086610217 * c.z,
        y: -0.028369706963208136 * c.x + 1.0099954580058226 * c.y + 0.021041398966943008 * c.z,
        z: 0.012314001688319899 * c.x - 0.020507696433477912 * c.y + 1.3303659366080753 * c.z,
    };
}

fn xyzD65ToXyzD50(c: Vec3): Vec3 {
    return Vec3{
        x: 1.0479298208405488 * c.x + 0.022946793341019088 * c.y - 0.05019222954313557 * c.z,
        y: 0.029627815688159344 * c.x + 0.9904344845732490 * c.y - 0.01707382502938514 * c.z,
        z: -0.009243058152591178 * c.x + 0.015055144896577895 * c.y + 0.7518742899580008 * c.z,
    };
}

fn linP3ToXyzD65(c: Vec3): Vec3 {
    return Vec3{
        x: 0.4865709486482162 * c.x + 0.26566769316909306 * c.y + 0.1982172852343625 * c.z,
        y: 0.2289745640697488 * c.x + 0.6917385218365064 * c.y + 0.079286914093745 * c.z,
        z: 0.0000000000000000 * c.x + 0.04511338185890264 * c.y + 1.043944368900976 * c.z,
    };
}

fn xyzD65ToLinP3(c: Vec3): Vec3 {
    return Vec3{
        x: 2.493496911941425 * c.x - 0.9313836179191239 * c.y - 0.40271078445071684 * c.z,
        y: -0.8294889695615747 * c.x + 1.7626640603183463 * c.y + 0.023624685841943577 * c.z,
        z: 0.03584583024378447 * c.x - 0.07617238926804182 * c.y + 0.9568845240076872 * c.z,
    };
}

fn linA98ToXyzD65(c: Vec3): Vec3 {
    return Vec3{
        x: 0.5766690429101305 * c.x + 0.1855582379065463 * c.y + 0.1882286462349947 * c.z,
        y: 0.29734497525053605 * c.x + 0.6273635662554661 * c.y + 0.07529145849399788 * c.z,
        z: 0.02703136138641234 * c.x + 0.07068885253582723 * c.y + 0.9913375368376388 * c.z,
    };
}

fn xyzD65ToLinA98(c: Vec3): Vec3 {
    return Vec3{
        x: 2.0415879038107465 * c.x - 0.5650069742788596 * c.y - 0.34473135077832956 * c.z,
        y: -0.9692436362808795 * c.x + 1.8759675015077202 * c.y + 0.04155505740717557 * c.z,
        z: 0.013444280632031142 * c.x - 0.11836239223101838 * c.y + 1.0151749943912054 * c.z,
    };
}

fn linProphotoToXyzD50(c: Vec3): Vec3 {
    return Vec3{
        x: 0.7977604896723027 * c.x + 0.13518583717574031 * c.y + 0.0313493495815248 * c.z,
        y: 0.2880711282292934 * c.x + 0.7118432178101014 * c.y + 0.00008565396060525902 * c.z,
        z: 0.0 * c.x + 0.0 * c.y + 0.8251046025104601 * c.z,
    };
}

fn xyzD50ToLinProphoto(c: Vec3): Vec3 {
    return Vec3{
        x: 1.3457989731028281 * c.x - 0.25558010007997534 * c.y - 0.05110628506753401 * c.z,
        y: -0.5446224939028347 * c.x + 1.5082327413132781 * c.y + 0.02053603239147973 * c.z,
        z: 0.0 * c.x + 0.0 * c.y + 1.2119675456389454 * c.z,
    };
}

fn linRec2020ToXyzD65(c: Vec3): Vec3 {
    return Vec3{
        x: 0.6369580483012914 * c.x + 0.14461690358620832 * c.y + 0.1688809751641721 * c.z,
        y: 0.2627002120112671 * c.x + 0.6779980715188708 * c.y + 0.05930171646986196 * c.z,
        z: 0.000000000000000 * c.x + 0.028072693049087428 * c.y + 1.060985057710791 * c.z,
    };
}

fn xyzD65ToLinRec2020(c: Vec3): Vec3 {
    return Vec3{
        x: 1.7166511879712674 * c.x - 0.35567078377639233 * c.y - 0.25336628137365974 * c.z,
        y: -0.6666843518324892 * c.x + 1.6164812366349395 * c.y + 0.01576854581391113 * c.z,
        z: 0.017639857445310783 * c.x - 0.042770613257808524 * c.y + 0.9421031212354738 * c.z,
    };
}

fn labToXyzD50(lab: Vec3): Vec3 {
    const kappa: f64 = 24389.0 / 27.0;
    const epsilon: f64 = 216.0 / 24389.0;
    const fy = (lab.x + 16.0) / 116.0;
    const fx = lab.y / 500.0 + fy;
    const fz = fy - lab.z / 200.0;
    const fx3 = fx * fx * fx;
    const fz3 = fz * fz * fz;
    const xr = if (fx3 > epsilon) fx3 else ((116.0 * fx - 16.0) / kappa);
    const yr = if (lab.x > kappa * epsilon) std.math.pow(f64, fy, 3.0) else (lab.x / kappa);
    const zr = if (fz3 > epsilon) fz3 else ((116.0 * fz - 16.0) / kappa);
    const d50_x: f64 = 0.3457 / 0.3585;
    const d50_y: f64 = 1.0;
    const d50_z: f64 = (1.0 - 0.3457 - 0.3585) / 0.3585;
    return Vec3{ x: xr * d50_x, y: yr * d50_y, z: zr * d50_z };
}

fn xyzD50ToLab(xyz: Vec3): Vec3 {
    const kappa: f64 = 24389.0 / 27.0;
    const epsilon: f64 = 216.0 / 24389.0;
    const d50_x: f64 = 0.3457 / 0.3585;
    const d50_y: f64 = 1.0;
    const d50_z: f64 = (1.0 - 0.3457 - 0.3585) / 0.3585;
    const xr = xyz.x / d50_x;
    const yr = xyz.y / d50_y;
    const zr = xyz.z / d50_z;
    const fx = if (xr > epsilon) c4Cbrt(xr) else ((kappa * xr + 16.0) / 116.0);
    const fy = if (yr > epsilon) c4Cbrt(yr) else ((kappa * yr + 16.0) / 116.0);
    const fz = if (zr > epsilon) c4Cbrt(zr) else ((kappa * zr + 16.0) / 116.0);
    return Vec3{
        x: 116.0 * fy - 16.0,
        y: 500.0 * (fx - fy),
        z: 200.0 * (fy - fz),
    };
}

fn oklabToLinSrgb(ok: Vec3): Vec3 {
    const l_ = ok.x + 0.3963377774 * ok.y + 0.2158037573 * ok.z;
    const m_ = ok.x - 0.1055613458 * ok.y - 0.0638541728 * ok.z;
    const s_ = ok.x - 0.0894841775 * ok.y - 1.2914855480 * ok.z;
    const l3 = l_ * l_ * l_;
    const m3 = m_ * m_ * m_;
    const s3 = s_ * s_ * s_;
    return Vec3{
        x: 4.0767416621 * l3 - 3.3077115913 * m3 + 0.2309699292 * s3,
        y: -1.2684380046 * l3 + 2.6097574011 * m3 - 0.3413193965 * s3,
        z: -0.0041960863 * l3 - 0.7034186147 * m3 + 1.7076147010 * s3,
    };
}

fn linSrgbToOklab(lin: Vec3): Vec3 {
    const l = 0.4122214708 * lin.x + 0.5363325363 * lin.y + 0.0514459929 * lin.z;
    const m = 0.2119034982 * lin.x + 0.6806995451 * lin.y + 0.1073969566 * lin.z;
    const s = 0.0883024619 * lin.x + 0.2817188376 * lin.y + 0.6299787005 * lin.z;
    const l_ = c4Cbrt(l);
    const m_ = c4Cbrt(m);
    const s_ = c4Cbrt(s);
    return Vec3{
        x: 0.2104542553 * l_ + 0.7936177850 * m_ - 0.0040720468 * s_,
        y: 1.9779984951 * l_ - 2.4285922050 * m_ + 0.4505937099 * s_,
        z: 0.0259040371 * l_ + 0.7827717662 * m_ - 0.8086757660 * s_,
    };
}

fn hslToSrgbVec(h_deg: f64, s_pct: f64, l_pct: f64): Vec3 {
    const h = c4NormHue(h_deg);
    const s = s_pct / 100.0;
    const l = l_pct / 100.0;
    const a_coef = s * @min(l, 1.0 - l);
    const k0 = @mod(0.0 + h / 30.0, 12.0);
    const k8 = @mod(8.0 + h / 30.0, 12.0);
    const k4 = @mod(4.0 + h / 30.0, 12.0);
    const r = l - a_coef * @max(-1.0, @min(k0 - 3.0, @min(9.0 - k0, 1.0)));
    const g = l - a_coef * @max(-1.0, @min(k8 - 3.0, @min(9.0 - k8, 1.0)));
    const b = l - a_coef * @max(-1.0, @min(k4 - 3.0, @min(9.0 - k4, 1.0)));
    return Vec3{ x: r, y: g, z: b };
}

fn srgbToHslVec(rgb: Vec3): Vec3 {
    const max_c = @max(rgb.x, @max(rgb.y, rgb.z));
    const min_c = @min(rgb.x, @min(rgb.y, rgb.z));
    const d = max_c - min_c;
    const l = (max_c + min_c) / 2.0;
    let h: f64 = 0.0;
    let s: f64 = 0.0;
    if (d > 1e-12) {
        s = if (l == 0.0 || l == 1.0) 0.0 else ((max_c - l) / @min(l, 1.0 - l));
        if (max_c == rgb.x) {
            h = (rgb.y - rgb.z) / d + (if (rgb.y < rgb.z) 6.0 else 0.0);
        } else if (max_c == rgb.y) {
            h = (rgb.z - rgb.x) / d + 2.0;
        } else {
            h = (rgb.x - rgb.y) / d + 4.0;
        }
        h *= 60.0;
    }
    if (s < 0.0) {
        h = c4NormHue(h + 180.0);
        s = @abs(s);
    }
    return Vec3{ x: c4NormHue(h), y: s * 100.0, z: l * 100.0 };
}

fn hwbToSrgbVec(h_deg: f64, w_pct: f64, b_pct: f64): Vec3 {
    if (w_pct + b_pct >= 100.0) {
        const gray = w_pct / (w_pct + b_pct);
        return Vec3{ x: gray, y: gray, z: gray };
    }
    const pure = hslToSrgbVec(h_deg, 100.0, 50.0);
    const scale_pct = 100.0 - w_pct - b_pct;
    return Vec3{
        x: (pure.x * scale_pct + w_pct) / 100.0,
        y: (pure.y * scale_pct + w_pct) / 100.0,
        z: (pure.z * scale_pct + w_pct) / 100.0,
    };
}

fn srgbToHwbVec(rgb: Vec3): Vec3 {
    const hsl = srgbToHslVec(rgb);
    const white = @min(rgb.x, @min(rgb.y, rgb.z));
    const black = 1.0 - @max(rgb.x, @max(rgb.y, rgb.z));
    return Vec3{ x: hsl.x, y: white * 100.0, z: black * 100.0 };
}

fn color4ToXyzD65(c: CssColor4): Vec3 {
    const v0 = if ((c.none_mask & 1) != 0) 0.0 else c.c0;
    const v1 = if ((c.none_mask & 2) != 0) 0.0 else c.c1;
    const v2 = if ((c.none_mask & 4) != 0) 0.0 else c.c2;
    if (c.space == .Srgb) {
        return linSrgbToXyzD65(Vec3{ x: c4SrgbToLinear(v0), y: c4SrgbToLinear(v1), z: c4SrgbToLinear(v2) });
    }
    if (c.space == .SrgbLinear) {
        return linSrgbToXyzD65(Vec3{ x: v0, y: v1, z: v2 });
    }
    if (c.space == .DisplayP3) {
        return linP3ToXyzD65(Vec3{ x: c4SrgbToLinear(v0), y: c4SrgbToLinear(v1), z: c4SrgbToLinear(v2) });
    }
    if (c.space == .A98Rgb) {
        return linA98ToXyzD65(Vec3{ x: c4A98ToLinear(v0), y: c4A98ToLinear(v1), z: c4A98ToLinear(v2) });
    }
    if (c.space == .ProphotoRgb) {
        return xyzD50ToXyzD65(linProphotoToXyzD50(Vec3{ x: c4ProphotoToLinear(v0), y: c4ProphotoToLinear(v1), z: c4ProphotoToLinear(v2) }));
    }
    if (c.space == .Rec2020) {
        return linRec2020ToXyzD65(Vec3{ x: c4Rec2020ToLinear(v0), y: c4Rec2020ToLinear(v1), z: c4Rec2020ToLinear(v2) });
    }
    if (c.space == .XyzD50) {
        return xyzD50ToXyzD65(Vec3{ x: v0, y: v1, z: v2 });
    }
    if (c.space == .XyzD65) {
        return Vec3{ x: v0, y: v1, z: v2 };
    }
    if (c.space == .Hsl) {
        const rgb = hslToSrgbVec(v0, v1, v2);
        return linSrgbToXyzD65(Vec3{ x: c4SrgbToLinear(rgb.x), y: c4SrgbToLinear(rgb.y), z: c4SrgbToLinear(rgb.z) });
    }
    if (c.space == .Hwb) {
        const rgb = hwbToSrgbVec(v0, v1, v2);
        return linSrgbToXyzD65(Vec3{ x: c4SrgbToLinear(rgb.x), y: c4SrgbToLinear(rgb.y), z: c4SrgbToLinear(rgb.z) });
    }
    if (c.space == .Lab) {
        return xyzD50ToXyzD65(labToXyzD50(Vec3{ x: v0, y: v1, z: v2 }));
    }
    if (c.space == .Lch) {
        const h_rad = c4NormHue(v2) * (std.math.pi / 180.0);
        return xyzD50ToXyzD65(labToXyzD50(Vec3{ x: v0, y: v1 * @cos(h_rad), z: v1 * @sin(h_rad) }));
    }
    if (c.space == .Oklab) {
        return linSrgbToXyzD65(oklabToLinSrgb(Vec3{ x: v0, y: v1, z: v2 }));
    }
    if (c.space == .Oklch) {
        const h_rad = c4NormHue(v2) * (std.math.pi / 180.0);
        return linSrgbToXyzD65(oklabToLinSrgb(Vec3{ x: v0, y: v1 * @cos(h_rad), z: v1 * @sin(h_rad) }));
    }
    if (c.space == .System) {
        const rgba = systemColorRgbaU8(c.system_color_id, false);
        const r = @as(f64, @floatFromInt(rgba[0])) / 255.0;
        const g = @as(f64, @floatFromInt(rgba[1])) / 255.0;
        const b = @as(f64, @floatFromInt(rgba[2])) / 255.0;
        return linSrgbToXyzD65(Vec3{ x: c4SrgbToLinear(r), y: c4SrgbToLinear(g), z: c4SrgbToLinear(b) });
    }
    return Vec3{ x: 0.0, y: 0.0, z: 0.0 };
}

fn color4ToSrgbDirect(c: CssColor4): Vec3 {
    const v0 = if ((c.none_mask & 1) != 0) 0.0 else c.c0;
    const v1 = if ((c.none_mask & 2) != 0) 0.0 else c.c1;
    const v2 = if ((c.none_mask & 4) != 0) 0.0 else c.c2;
    if (c.space == .Srgb) return Vec3{ x: v0, y: v1, z: v2 };
    if (c.space == .Hsl) return hslToSrgbVec(v0, v1, v2);
    if (c.space == .Hwb) return hwbToSrgbVec(v0, v1, v2);
    if (c.space == .Oklab) {
        const lin = oklabToLinSrgb(Vec3{ x: v0, y: v1, z: v2 });
        return Vec3{ x: c4LinearToSrgb(lin.x), y: c4LinearToSrgb(lin.y), z: c4LinearToSrgb(lin.z) };
    }
    if (c.space == .Oklch) {
        const h_rad = c4NormHue(v2) * (std.math.pi / 180.0);
        const lin = oklabToLinSrgb(Vec3{ x: v0, y: v1 * @cos(h_rad), z: v1 * @sin(h_rad) });
        return Vec3{ x: c4LinearToSrgb(lin.x), y: c4LinearToSrgb(lin.y), z: c4LinearToSrgb(lin.z) };
    }
    const xyz = color4ToXyzD65(c);
    const lin = xyzD65ToLinSrgb(xyz);
    return Vec3{ x: c4LinearToSrgb(lin.x), y: c4LinearToSrgb(lin.y), z: c4LinearToSrgb(lin.z) };
}

fn convertColor4Space(src_in: CssColor4, target: CssColorSpace): CssColor4 {
    const src = stripLightDark(src_in);
    if (src.space == target) return src;
    if (target == .CurrentColor || target == .System) return src;

    // Preserve analogous missing components per CSS Color 4 §12.2
    let out = CssColor4{
        space: target,
        alpha: src.alpha,
        alpha_none: src.alpha_none,
        is_legacy_srgb: false,
    };

    // Direct sRGB <-> HSL/HWB and Oklab <-> Oklch and Lab <-> Lch fast paths
    if (target == .Srgb) {
        const rgb = color4ToSrgbDirect(src);
        out.c0 = rgb.x;
        out.c1 = rgb.y;
        out.c2 = rgb.z;
        if (src.space == .SrgbLinear || src.space == .DisplayP3 || src.space == .A98Rgb || src.space == .ProphotoRgb || src.space == .Rec2020) {
            out.none_mask = src.none_mask;
        }
        return out;
    }

    if (target == .Hsl) {
        const rgb = color4ToSrgbDirect(src);
        const hsl = srgbToHslVec(rgb);
        out.c0 = hsl.x;
        out.c1 = hsl.y;
        out.c2 = hsl.z;
        if (hsl.y < 1e-6 || hsl.z < 1e-6 || hsl.z > 100.0 - 1e-6) {
            out.none_mask |= 1; // powerless hue
        }
        return out;
    }

    if (target == .Hwb) {
        const rgb = color4ToSrgbDirect(src);
        const hwb = srgbToHwbVec(rgb);
        out.c0 = hwb.x;
        out.c1 = hwb.y;
        out.c2 = hwb.z;
        if (hwb.y + hwb.z >= 100.0 - 1e-6) {
            out.none_mask |= 1; // powerless hue
        }
        return out;
    }

    if (target == .Oklab) {
        if (src.space == .Oklch) {
            const h_rad = c4NormHue(if ((src.none_mask & 4) != 0) 0.0 else src.c2) * (std.math.pi / 180.0);
            out.c0 = src.c0;
            out.c1 = src.c1 * @cos(h_rad);
            out.c2 = src.c1 * @sin(h_rad);
            if ((src.none_mask & 1) != 0) out.none_mask |= 1;
            return out;
        }
        const xyz = color4ToXyzD65(src);
        const lin = xyzD65ToLinSrgb(xyz);
        const ok = linSrgbToOklab(lin);
        out.c0 = ok.x;
        out.c1 = ok.y;
        out.c2 = ok.z;
        return out;
    }

    if (target == .Oklch) {
        const ok = if (src.space == .Oklab)
            Vec3{
                x: if ((src.none_mask & 1) != 0) 0.0 else src.c0,
                y: if ((src.none_mask & 2) != 0) 0.0 else src.c1,
                z: if ((src.none_mask & 4) != 0) 0.0 else src.c2,
            }
        else
            linSrgbToOklab(xyzD65ToLinSrgb(color4ToXyzD65(src)));
        const chroma = @sqrt(ok.y * ok.y + ok.z * ok.z);
        out.c0 = ok.x;
        out.c1 = chroma;
        if (chroma < 1e-6) {
            out.c2 = 0.0;
            out.none_mask |= 4; // powerless hue
        } else {
            out.c2 = c4NormHue(std.math.atan2(ok.z, ok.y) * (180.0 / std.math.pi));
        }
        if (src.space == .Oklab && (src.none_mask & 1) != 0) out.none_mask |= 1;
        return out;
    }

    if (target == .Lab) {
        if (src.space == .Lch) {
            const h_rad = c4NormHue(if ((src.none_mask & 4) != 0) 0.0 else src.c2) * (std.math.pi / 180.0);
            out.c0 = src.c0;
            out.c1 = src.c1 * @cos(h_rad);
            out.c2 = src.c1 * @sin(h_rad);
            if ((src.none_mask & 1) != 0) out.none_mask |= 1;
            return out;
        }
        const xyz50 = if (src.space == .XyzD50)
            Vec3{
                x: if ((src.none_mask & 1) != 0) 0.0 else src.c0,
                y: if ((src.none_mask & 2) != 0) 0.0 else src.c1,
                z: if ((src.none_mask & 4) != 0) 0.0 else src.c2,
            }
        else
            xyzD65ToXyzD50(color4ToXyzD65(src));
        const lab = xyzD50ToLab(xyz50);
        out.c0 = lab.x;
        out.c1 = lab.y;
        out.c2 = lab.z;
        return out;
    }

    if (target == .Lch) {
        const lab = if (src.space == .Lab)
            Vec3{
                x: if ((src.none_mask & 1) != 0) 0.0 else src.c0,
                y: if ((src.none_mask & 2) != 0) 0.0 else src.c1,
                z: if ((src.none_mask & 4) != 0) 0.0 else src.c2,
            }
        else
            xyzD50ToLab(xyzD65ToXyzD50(color4ToXyzD65(src)));
        const chroma = @sqrt(lab.y * lab.y + lab.z * lab.z);
        out.c0 = lab.x;
        out.c1 = chroma;
        if (chroma < 1e-5) {
            out.c2 = 0.0;
            out.none_mask |= 4;
        } else {
            out.c2 = c4NormHue(std.math.atan2(lab.z, lab.y) * (180.0 / std.math.pi));
        }
        if (src.space == .Lab && (src.none_mask & 1) != 0) out.none_mask |= 1;
        return out;
    }

    const xyz65 = color4ToXyzD65(src);
    switch (target) {
        .XyzD65 => {
            out.c0 = xyz65.x;
            out.c1 = xyz65.y;
            out.c2 = xyz65.z;
        },
        .XyzD50 => {
            const d50 = xyzD65ToXyzD50(xyz65);
            out.c0 = d50.x;
            out.c1 = d50.y;
            out.c2 = d50.z;
        },
        .SrgbLinear => {
            const lin = xyzD65ToLinSrgb(xyz65);
            out.c0 = lin.x;
            out.c1 = lin.y;
            out.c2 = lin.z;
        },
        .DisplayP3 => {
            const lin = xyzD65ToLinP3(xyz65);
            out.c0 = c4LinearToSrgb(lin.x);
            out.c1 = c4LinearToSrgb(lin.y);
            out.c2 = c4LinearToSrgb(lin.z);
        },
        .A98Rgb => {
            const lin = xyzD65ToLinA98(xyz65);
            out.c0 = c4LinearToA98(lin.x);
            out.c1 = c4LinearToA98(lin.y);
            out.c2 = c4LinearToA98(lin.z);
        },
        .ProphotoRgb => {
            const d50 = xyzD65ToXyzD50(xyz65);
            const lin = xyzD50ToLinProphoto(d50);
            out.c0 = c4LinearToProphoto(lin.x);
            out.c1 = c4LinearToProphoto(lin.y);
            out.c2 = c4LinearToProphoto(lin.z);
        },
        .Rec2020 => {
            const lin = xyzD65ToLinRec2020(xyz65);
            out.c0 = c4LinearToRec2020(lin.x);
            out.c1 = c4LinearToRec2020(lin.y);
            out.c2 = c4LinearToRec2020(lin.z);
        },
        else => {},
    }
    return out;
}

// ============================================================================
// Expression / `calc()` Evaluator (with Relative Color Channel Variables)
// ============================================================================

struct C4CalcParser {
    src: []const u8,
    pos: usize = 0,
    env: RelChannelEnv = RelChannelEnv{},

    fn skipWs(*_) {
        while (_.pos < _.src.len && c4IsWs(_.src[_.pos])) {
            _.pos += 1;
        }
    }

    fn parseExpr(*_): C4CalcVal? {
        let lhs = _.parseTerm() ?? return null;
        while (true) {
            _.skipWs();
            if (_.pos >= _.src.len) break;
            const op = _.src[_.pos];
            if (op != '+' && op != '-') break;
            _.pos += 1;
            const rhs = _.parseTerm() ?? return null;
            if (lhs.unit != rhs.unit) {
                if (lhs.unit == .none) {
                    lhs.unit = rhs.unit;
                } else if (rhs.unit == .none) {
                    // keep lhs.unit (supports e.g. calc(h + 120deg) or calc(s - 20%))
                } else {
                    return null;
                }
            }
            if (op == '+') {
                lhs.val += rhs.val;
            } else {
                lhs.val -= rhs.val;
            }
        }
        return lhs;
    }

    fn parseTerm(*_): C4CalcVal? {
        let lhs = _.parseFactor() ?? return null;
        while (true) {
            _.skipWs();
            if (_.pos >= _.src.len) break;
            const op = _.src[_.pos];
            if (op != '*' && op != '/') break;
            _.pos += 1;
            const rhs = _.parseFactor() ?? return null;
            if (op == '*') {
                if (lhs.unit == .none) {
                    lhs = C4CalcVal{ val: lhs.val * rhs.val, unit: rhs.unit };
                } else if (rhs.unit == .none) {
                    lhs.val *= rhs.val;
                } else {
                    return null;
                }
            } else {
                if (rhs.unit != .none) return null;
                lhs.val /= rhs.val;
            }
        }
        return lhs;
    }

    fn parseFactor(*_): C4CalcVal? {
        _.skipWs();
        if (_.pos >= _.src.len) return null;
        if (_.src[_.pos] == '+') {
            _.pos += 1;
            return _.parseFactor();
        }
        if (_.src[_.pos] == '-') {
            _.pos += 1;
            let v = _.parseFactor() ?? return null;
            v.val = -v.val;
            return v;
        }
        if (_.src[_.pos] == '(') {
            _.pos += 1;
            const v = _.parseExpr() ?? return null;
            _.skipWs();
            if (_.pos >= _.src.len || _.src[_.pos] != ')') return null;
            _.pos += 1;
            return v;
        }

        // Number + optional unit
        const start = _.pos;
        let has_digit = false;
        let has_dot = false;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c >= '0' && c <= '9') {
                has_digit = true;
                _.pos += 1;
            } else if (c == '.' && !has_dot) {
                has_dot = true;
                _.pos += 1;
            } else if ((c == 'e' || c == 'E') && has_digit && _.pos + 1 < _.src.len) {
                const nxt = _.src[_.pos + 1];
                if ((nxt >= '0' && nxt <= '9') || nxt == '+' || nxt == '-') {
                    _.pos += 2;
                    while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                        _.pos += 1;
                    }
                }
                break;
            } else {
                break;
            }
        }

        if (has_digit) {
            const num = std.fmt.parseFloat(f64, _.src[start.._.pos]) catch return null;
            if (_.pos < _.src.len && _.src[_.pos] == '%') {
                _.pos += 1;
                return C4CalcVal{ val: num, unit: .percent };
            }
            const u_start = _.pos;
            while (_.pos < _.src.len && ((_.src[_.pos] >= 'a' && _.src[_.pos] <= 'z') || (_.src[_.pos] >= 'A' && _.src[_.pos] <= 'Z'))) {
                _.pos += 1;
            }
            if (_.pos == u_start) {
                return C4CalcVal{ val: num, unit: .none };
            }
            const unit_s = _.src[u_start.._.pos];
            if (std.ascii.eqlIgnoreCase(unit_s, "deg")) return C4CalcVal{ val: num, unit: .deg };
            if (std.ascii.eqlIgnoreCase(unit_s, "grad")) return C4CalcVal{ val: num * 0.9, unit: .deg };
            if (std.ascii.eqlIgnoreCase(unit_s, "turn")) return C4CalcVal{ val: num * 360.0, unit: .deg };
            if (std.ascii.eqlIgnoreCase(unit_s, "rad")) return C4CalcVal{ val: num * (180.0 / std.math.pi), unit: .deg };
            return null;
        }

        // Identifier or math function (`calc`, `min`, `max`, `clamp`, `abs`, `sign`, constants, relative vars)
        const id_start = _.pos;
        while (_.pos < _.src.len && ((_.src[_.pos] >= 'a' && _.src[_.pos] <= 'z') || (_.src[_.pos] >= 'A' && _.src[_.pos] <= 'Z') || _.src[_.pos] == '-' || _.src[_.pos] == '_')) {
            _.pos += 1;
        }
        if (_.pos == id_start) return null;
        const ident = _.src[id_start.._.pos];

        if (_.pos < _.src.len && _.src[_.pos] == '(') {
            _.pos += 1;
            if (std.ascii.eqlIgnoreCase(ident, "calc")) {
                const v = _.parseExpr() ?? return null;
                _.skipWs();
                if (_.pos >= _.src.len || _.src[_.pos] != ')') return null;
                _.pos += 1;
                return v;
            }
            if (std.ascii.eqlIgnoreCase(ident, "abs")) {
                let v = _.parseExpr() ?? return null;
                _.skipWs();
                if (_.pos >= _.src.len || _.src[_.pos] != ')') return null;
                _.pos += 1;
                v.val = @abs(v.val);
                return v;
            }
            if (std.ascii.eqlIgnoreCase(ident, "sign")) {
                const v = _.parseExpr() ?? return null;
                _.skipWs();
                if (_.pos >= _.src.len || _.src[_.pos] != ')') return null;
                _.pos += 1;
                const sv: f64 = if (std.math.isNan(v.val)) std.math.nan(f64) else if (v.val > 0.0) 1.0 else if (v.val < 0.0) -1.0 else v.val;
                return C4CalcVal{ val: sv, unit: .none };
            }
            if (std.ascii.eqlIgnoreCase(ident, "min") || std.ascii.eqlIgnoreCase(ident, "max")) {
                const is_min = std.ascii.eqlIgnoreCase(ident, "min");
                let acc = _.parseExpr() ?? return null;
                while (true) {
                    _.skipWs();
                    if (_.pos < _.src.len && _.src[_.pos] == ',') {
                        _.pos += 1;
                        const nxt = _.parseExpr() ?? return null;
                        if (std.math.isNan(acc.val) || std.math.isNan(nxt.val)) {
                            acc.val = std.math.nan(f64);
                        } else if (is_min) {
                            if (nxt.val < acc.val) acc.val = nxt.val;
                        } else {
                            if (nxt.val > acc.val) acc.val = nxt.val;
                        }
                    } else {
                        break;
                    }
                }
                if (_.pos >= _.src.len || _.src[_.pos] != ')') return null;
                _.pos += 1;
                return acc;
            }
            if (std.ascii.eqlIgnoreCase(ident, "clamp")) {
                const lo_v = _.parseExpr() ?? return null;
                _.skipWs();
                if (_.pos >= _.src.len || _.src[_.pos] != ',') return null;
                _.pos += 1;
                const mid_v = _.parseExpr() ?? return null;
                _.skipWs();
                if (_.pos >= _.src.len || _.src[_.pos] != ',') return null;
                _.pos += 1;
                const hi_v = _.parseExpr() ?? return null;
                _.skipWs();
                if (_.pos >= _.src.len || _.src[_.pos] != ')') return null;
                _.pos += 1;
                if (std.math.isNan(lo_v.val) || std.math.isNan(mid_v.val) || std.math.isNan(hi_v.val)) {
                    return C4CalcVal{ val: std.math.nan(f64), unit: mid_v.unit };
                }
                const clamped = @max(lo_v.val, @min(mid_v.val, hi_v.val));
                return C4CalcVal{ val: clamped, unit: mid_v.unit };
            }
            return null;
        }

        if (_.env.active) {
            if (_.env.n0.len > 0 && std.ascii.eqlIgnoreCase(ident, _.env.n0)) {
                return C4CalcVal{ val: _.env.v0, unit: .none };
            }
            if (_.env.n1.len > 0 && std.ascii.eqlIgnoreCase(ident, _.env.n1)) {
                return C4CalcVal{ val: _.env.v1, unit: .none };
            }
            if (_.env.n2.len > 0 && std.ascii.eqlIgnoreCase(ident, _.env.n2)) {
                return C4CalcVal{ val: _.env.v2, unit: .none };
            }
            if (std.ascii.eqlIgnoreCase(ident, "alpha")) {
                return C4CalcVal{ val: _.env.va, unit: .none };
            }
        }

        if (std.ascii.eqlIgnoreCase(ident, "pi")) return C4CalcVal{ val: std.math.pi, unit: .none };
        if (std.ascii.eqlIgnoreCase(ident, "e")) return C4CalcVal{ val: std.math.e, unit: .none };
        if (std.ascii.eqlIgnoreCase(ident, "infinity")) return C4CalcVal{ val: std.math.inf(f64), unit: .none };
        if (std.ascii.eqlIgnoreCase(ident, "nan")) return C4CalcVal{ val: std.math.nan(f64), unit: .none };
        return null;
    }
}

fn evalMathFunc(raw: []const u8, env: RelChannelEnv): C4CalcVal? {
    const s = std.mem.trim(u8, raw, " \t\r\n");
    if (s.len < 6 || s[s.len - 1] != ')') return null;
    const is_math_fn =
        (s.len >= 6 && std.ascii.eqlIgnoreCase(s[0..5], "calc(")) ||
        (s.len >= 5 && std.ascii.eqlIgnoreCase(s[0..4], "min(")) ||
        (s.len >= 5 && std.ascii.eqlIgnoreCase(s[0..4], "max(")) ||
        (s.len >= 7 && std.ascii.eqlIgnoreCase(s[0..6], "clamp(")) ||
        (s.len >= 5 && std.ascii.eqlIgnoreCase(s[0..4], "abs(")) ||
        (s.len >= 6 && std.ascii.eqlIgnoreCase(s[0..5], "sign("));
    if (!is_math_fn) return null;
    let parser = C4CalcParser{ src: s, env: env };
    const res = parser.parseExpr() ?? return null;
    parser.skipWs();
    if (parser.pos != parser.src.len) return null;
    return res;
}

fn resolveBareRelVar(raw: []const u8, env: RelChannelEnv): CompVal? {
    if (!env.active) return null;
    if (env.n0.len > 0 && std.ascii.eqlIgnoreCase(raw, env.n0)) {
        return CompVal{ val: env.v0, is_none: env.m0 };
    }
    if (env.n1.len > 0 && std.ascii.eqlIgnoreCase(raw, env.n1)) {
        return CompVal{ val: env.v1, is_none: env.m1 };
    }
    if (env.n2.len > 0 && std.ascii.eqlIgnoreCase(raw, env.n2)) {
        return CompVal{ val: env.v2, is_none: env.m2 };
    }
    if (std.ascii.eqlIgnoreCase(raw, "alpha")) {
        return CompVal{ val: env.va, is_none: env.ma };
    }
    return null;
}

fn parseCompExpr(raw: []const u8, pct_scale: f64, env: RelChannelEnv): CompVal? {
    const s = std.mem.trim(u8, raw, " \t\r\n");
    if (s.len == 0) return null;
    if (std.ascii.eqlIgnoreCase(s, "none")) return CompVal{ val: 0.0, is_none: true };
    if (rv := resolveBareRelVar(s, env)) return rv;
    if (cv := evalMathFunc(s, env)) {
        if (cv.unit == .deg) return null;
        if (cv.unit == .percent) {
            return CompVal{ val: (cv.val / 100.0) * pct_scale, is_none: false };
        }
        return CompVal{ val: cv.val, is_none: false };
    }
    if (s[s.len - 1] == '%') {
        const num = std.fmt.parseFloat(f64, s[0 .. s.len - 1]) catch return null;
        return CompVal{ val: (num / 100.0) * pct_scale, is_none: false };
    }
    const num = std.fmt.parseFloat(f64, s) catch return null;
    return CompVal{ val: num, is_none: false };
}

fn parseAngleExpr(raw: []const u8, env: RelChannelEnv): CompVal? {
    const s = std.mem.trim(u8, raw, " \t\r\n");
    if (s.len == 0) return null;
    if (std.ascii.eqlIgnoreCase(s, "none")) return CompVal{ val: 0.0, is_none: true };
    if (rv := resolveBareRelVar(s, env)) return rv;
    if (cv := evalMathFunc(s, env)) {
        if (cv.unit == .percent) return null;
        return CompVal{ val: cv.val, is_none: false };
    }
    if (s.len > 4 && std.ascii.eqlIgnoreCase(s[s.len - 4 ..], "grad")) {
        const v = std.fmt.parseFloat(f64, s[0 .. s.len - 4]) catch return null;
        return CompVal{ val: v * 0.9, is_none: false };
    }
    if (s.len > 4 && std.ascii.eqlIgnoreCase(s[s.len - 4 ..], "turn")) {
        const v = std.fmt.parseFloat(f64, s[0 .. s.len - 4]) catch return null;
        return CompVal{ val: v * 360.0, is_none: false };
    }
    if (s.len > 3 && std.ascii.eqlIgnoreCase(s[s.len - 3 ..], "deg")) {
        const v = std.fmt.parseFloat(f64, s[0 .. s.len - 3]) catch return null;
        return CompVal{ val: v, is_none: false };
    }
    if (s.len > 3 && std.ascii.eqlIgnoreCase(s[s.len - 3 ..], "rad")) {
        const v = std.fmt.parseFloat(f64, s[0 .. s.len - 3]) catch return null;
        return CompVal{ val: v * (180.0 / std.math.pi), is_none: false };
    }
    const v = std.fmt.parseFloat(f64, s) catch return null;
    return CompVal{ val: v, is_none: false };
}

fn parseAlphaExpr(raw: []const u8, env: RelChannelEnv): CompVal? {
    const c = parseCompExpr(raw, 1.0, env) ?? return null;
    if (c.is_none) return c;
    return CompVal{ val: c4ClampComp(c.val, 0.0, 1.0), is_none: false };
}

// ============================================================================
// Tokenization Helpers (Paren-Aware Splitting)
// ============================================================================

fn splitTopCommas(inner: []const u8, out: *[4][]const u8): usize {
    let count: usize = 0;
    let depth: usize = 0;
    let start: usize = 0;
    let i: usize = 0;
    while (i < inner.len) {
        const ch = inner[i];
        if (ch == '(') {
            depth += 1;
        } else if (ch == ')') {
            if (depth == 0) return 0;
            depth -= 1;
        } else if (ch == ',' && depth == 0) {
            if (count >= 4) return 0;
            out[count] = std.mem.trim(u8, inner[start..i], " \t\r\n");
            count += 1;
            start = i + 1;
        }
        i += 1;
    }
    if (depth != 0 || count >= 4) return 0;
    out[count] = std.mem.trim(u8, inner[start..], " \t\r\n");
    count += 1;
    return count;
}

fn splitTopWsTokens(src: []const u8, out: *[8][]const u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < src.len) {
        while (i < src.len && c4IsWs(src[i])) {
            i += 1;
        }
        if (i >= src.len) break;
        const start = i;
        let depth: usize = 0;
        while (i < src.len) {
            const c = src[i];
            if (c == '(') {
                depth += 1;
            } else if (c == ')') {
                if (depth == 0) return 0;
                depth -= 1;
            } else if (depth == 0 && c4IsWs(c)) {
                break;
            }
            i += 1;
        }
        if (depth != 0 || count >= 8) return 0;
        out[count] = src[start..i];
        count += 1;
    }
    return count;
}

struct SlashSplit {
    main: []const u8,
    alpha: ([]const u8)?,
    valid: bool,
}

fn splitTopSlash(src: []const u8): SlashSplit {
    let slash_pos: usize? = null;
    let depth: usize = 0;
    let i: usize = 0;
    while (i < src.len) {
        const c = src[i];
        if (c == '(') {
            depth += 1;
        } else if (c == ')') {
            if (depth == 0) return SlashSplit{ main: "", alpha: null, valid: false };
            depth -= 1;
        } else if (c == '/' && depth == 0) {
            if (slash_pos != null) return SlashSplit{ main: "", alpha: null, valid: false };
            slash_pos = i;
        }
        i += 1;
    }
    if (depth != 0) return SlashSplit{ main: "", alpha: null, valid: false };
    if (sp := slash_pos) {
        const lhs = std.mem.trim(u8, src[0..sp], " \t\r\n");
        const rhs = std.mem.trim(u8, src[sp + 1 ..], " \t\r\n");
        if (lhs.len == 0 || rhs.len == 0) return SlashSplit{ main: "", alpha: null, valid: false };
        return SlashSplit{ main: lhs, alpha: rhs, valid: true };
    }
    return SlashSplit{ main: std.mem.trim(u8, src, " \t\r\n"), alpha: null, valid: true };
}

fn hasTopLevelComma(src: []const u8): bool {
    let depth: usize = 0;
    let i: usize = 0;
    while (i < src.len) {
        if (src[i] == '(') {
            depth += 1;
        } else if (src[i] == ')') {
            if (depth > 0) depth -= 1;
        } else if (src[i] == ',' && depth == 0) {
            return true;
        }
        i += 1;
    }
    return false;
}

fn parseNamedColorSpace(raw: []const u8): CssColorSpace? {
    if (std.ascii.eqlIgnoreCase(raw, "srgb")) return .Srgb;
    if (std.ascii.eqlIgnoreCase(raw, "srgb-linear")) return .SrgbLinear;
    if (std.ascii.eqlIgnoreCase(raw, "display-p3")) return .DisplayP3;
    if (std.ascii.eqlIgnoreCase(raw, "a98-rgb")) return .A98Rgb;
    if (std.ascii.eqlIgnoreCase(raw, "prophoto-rgb")) return .ProphotoRgb;
    if (std.ascii.eqlIgnoreCase(raw, "rec2020")) return .Rec2020;
    if (std.ascii.eqlIgnoreCase(raw, "xyz") || std.ascii.eqlIgnoreCase(raw, "xyz-d65")) return .XyzD65;
    if (std.ascii.eqlIgnoreCase(raw, "xyz-d50")) return .XyzD50;
    return null;
}

fn parseInterpColorSpace(raw: []const u8): CssColorSpace? {
    if (sp := parseNamedColorSpace(raw)) return sp;
    if (std.ascii.eqlIgnoreCase(raw, "hsl")) return .Hsl;
    if (std.ascii.eqlIgnoreCase(raw, "hwb")) return .Hwb;
    if (std.ascii.eqlIgnoreCase(raw, "lab")) return .Lab;
    if (std.ascii.eqlIgnoreCase(raw, "lch")) return .Lch;
    if (std.ascii.eqlIgnoreCase(raw, "oklab")) return .Oklab;
    if (std.ascii.eqlIgnoreCase(raw, "oklch")) return .Oklch;
    return null;
}

fn makeNoneMask(m0: bool, m1: bool, m2: bool): u8 {
    let mask: u8 = 0;
    if (m0) mask |= 1;
    if (m1) mask |= 2;
    if (m2) mask |= 4;
    return mask;
}

// ============================================================================
// `color-mix()` Interpolation Engine (CSS Color Level 5 §2)
// ============================================================================

struct MixStop {
    col: CssColor4,
    pct: f64?,
}

fn parseMixStop(raw: []const u8, depth: usize): MixStop! {
    const s = std.mem.trim(u8, raw, " \t\r\n");
    if (s.len == 0) return CssColor4Error.InvalidSyntax;

    let toks: [8][]const u8 = ["", "", "", "", "", "", "", ""];
    const n = splitTopWsTokens(s, *toks);
    if (n == 1) {
        const col = parseColor4Inner(toks[0], depth + 1)?;
        return MixStop{ col: col, pct: null };
    }
    if (n == 2) {
        // `<color> <pct>%`
        const t1 = toks[1];
        if (t1.len > 1 && t1[t1.len - 1] == '%') {
            const pv = std.fmt.parseFloat(f64, t1[0 .. t1.len - 1]) catch return CssColor4Error.InvalidComponent;
            const col = parseColor4Inner(toks[0], depth + 1)?;
            return MixStop{ col: col, pct: pv };
        }
        // `<pct>% <color>`
        const t0 = toks[0];
        if (t0.len > 1 && t0[t0.len - 1] == '%') {
            const pv = std.fmt.parseFloat(f64, t0[0 .. t0.len - 1]) catch return CssColor4Error.InvalidComponent;
            const col = parseColor4Inner(toks[1], depth + 1)?;
            return MixStop{ col: col, pct: pv };
        }
    }
    return CssColor4Error.InvalidSyntax;
}

fn interpolateHue(h1_in: f64, h2_in: f64, w1: f64, w2: f64, method: CssHueInterpolation): f64 {
    let h1 = c4NormHue(h1_in);
    let h2 = c4NormHue(h2_in);
    const diff = h2 - h1;
    switch (method) {
        .Shorter => {
            if (diff > 180.0) {
                h1 += 360.0;
            } else if (diff < -180.0) {
                h2 += 360.0;
            }
        },
        .Longer => {
            if (diff > 0.0 && diff < 180.0) {
                h1 += 360.0;
            } else if (diff > -180.0 && diff <= 0.0) {
                h2 += 360.0;
            }
        },
        .Increasing => {
            if (h2 < h1) h2 += 360.0;
        },
        .Decreasing => {
            if (h1 < h2) h1 += 360.0;
        },
    }
    return c4NormHue(h1 * w1 + h2 * w2);
}

fn interpNonPolarChan(v1: f64, m1: bool, a1: f64, v2: f64, m2: bool, a2: f64, w1: f64, w2: f64, a_interp: f64): CompVal {
    if (m1 && m2) return CompVal{ val: 0.0, is_none: true };
    if (m1) return CompVal{ val: v2, is_none: false };
    if (m2) return CompVal{ val: v1, is_none: false };
    if (a_interp > 1e-12) {
        return CompVal{ val: (v1 * a1 * w1 + v2 * a2 * w2) / a_interp, is_none: false };
    }
    return CompVal{ val: v1 * w1 + v2 * w2, is_none: false };
}

fn interpHueChan(h1: f64, m1: bool, h2: f64, m2: bool, w1: f64, w2: f64, method: CssHueInterpolation): CompVal {
    if (m1 && m2) return CompVal{ val: 0.0, is_none: true };
    if (m1) return CompVal{ val: c4NormHue(h2), is_none: false };
    if (m2) return CompVal{ val: c4NormHue(h1), is_none: false };
    return CompVal{ val: interpolateHue(h1, h2, w1, w2, method), is_none: false };
}

fn parseColorMix(inner: []const u8, depth: usize): CssColor4! {
    let args: [4][]const u8 = ["", "", "", ""];
    const argc = splitTopCommas(inner, *args);
    if (argc != 3) return CssColor4Error.InvalidFunction;

    // 1. Parse `in <space> [<hue-method> hue]`
    let mtoks: [8][]const u8 = ["", "", "", "", "", "", "", ""];
    const mn = splitTopWsTokens(args[0], *mtoks);
    if (mn < 2 || mn > 4 || !std.ascii.eqlIgnoreCase(mtoks[0], "in")) {
        return CssColor4Error.InvalidColorSpace;
    }
    const space = parseInterpColorSpace(mtoks[1]) ?? return CssColor4Error.InvalidColorSpace;
    let hue_method: CssHueInterpolation = .Shorter;
    if (mn == 3) return CssColor4Error.InvalidColorSpace;
    if (mn == 4) {
        if (!space.isPolar() || !std.ascii.eqlIgnoreCase(mtoks[3], "hue")) {
            return CssColor4Error.InvalidColorSpace;
        }
        if (std.ascii.eqlIgnoreCase(mtoks[2], "shorter")) {
            hue_method = .Shorter;
        } else if (std.ascii.eqlIgnoreCase(mtoks[2], "longer")) {
            hue_method = .Longer;
        } else if (std.ascii.eqlIgnoreCase(mtoks[2], "increasing")) {
            hue_method = .Increasing;
        } else if (std.ascii.eqlIgnoreCase(mtoks[2], "decreasing")) {
            hue_method = .Decreasing;
        } else {
            return CssColor4Error.InvalidColorSpace;
        }
    }

    // 2. Parse stops & normalize percentages per CSS Color 5 §2.2
    const stop1 = parseMixStop(args[1], depth)?;
    const stop2 = parseMixStop(args[2], depth)?;

    let p1: f64 = 50.0;
    let p2: f64 = 50.0;
    if (v1 := stop1.pct) {
        if (v2 := stop2.pct) {
            p1 = v1;
            p2 = v2;
        } else {
            p1 = v1;
            p2 = 100.0 - v1;
        }
    } else if (v2 := stop2.pct) {
        p2 = v2;
        p1 = 100.0 - v2;
    }

    if (p1 < 0.0 || p1 > 100.0 || p2 < 0.0 || p2 > 100.0) {
        return CssColor4Error.InvalidComponent;
    }
    const p_sum = p1 + p2;
    if (p_sum <= 0.0) return CssColor4Error.InvalidComponent;

    let alpha_mult: f64 = 1.0;
    let w1: f64 = p1 / 100.0;
    let w2: f64 = p2 / 100.0;
    if (p_sum < 100.0) {
        alpha_mult = p_sum / 100.0;
        w1 = p1 / p_sum;
        w2 = p2 / p_sum;
    } else if (p_sum > 100.0) {
        w1 = p1 / p_sum;
        w2 = p2 / p_sum;
    }

    // 3. Convert both operands to target space & interpolate with premultiplied alpha
    const col1 = convertColor4Space(stop1.col, space);
    const col2 = convertColor4Space(stop2.col, space);

    let a_interp: f64 = 1.0;
    let a_none = false;
    if (col1.alpha_none && col2.alpha_none) {
        a_interp = 0.0;
        a_none = true;
    } else if (col1.alpha_none) {
        a_interp = col2.alpha;
    } else if (col2.alpha_none) {
        a_interp = col1.alpha;
    } else {
        a_interp = col1.alpha * w1 + col2.alpha * w2;
    }
    const eff_a1 = if (col1.alpha_none) a_interp else col1.alpha;
    const eff_a2 = if (col2.alpha_none) a_interp else col2.alpha;

    let r0 = CompVal{ val: 0.0, is_none: false };
    let r1 = CompVal{ val: 0.0, is_none: false };
    let r2 = CompVal{ val: 0.0, is_none: false };

    if (space == .Hsl || space == .Hwb) {
        r0 = interpHueChan(col1.c0, (col1.none_mask & 1) != 0, col2.c0, (col2.none_mask & 1) != 0, w1, w2, hue_method);
        r1 = interpNonPolarChan(col1.c1, (col1.none_mask & 2) != 0, eff_a1, col2.c1, (col2.none_mask & 2) != 0, eff_a2, w1, w2, a_interp);
        r2 = interpNonPolarChan(col1.c2, (col1.none_mask & 4) != 0, eff_a1, col2.c2, (col2.none_mask & 4) != 0, eff_a2, w1, w2, a_interp);
    } else if (space == .Lch || space == .Oklch) {
        r0 = interpNonPolarChan(col1.c0, (col1.none_mask & 1) != 0, eff_a1, col2.c0, (col2.none_mask & 1) != 0, eff_a2, w1, w2, a_interp);
        r1 = interpNonPolarChan(col1.c1, (col1.none_mask & 2) != 0, eff_a1, col2.c1, (col2.none_mask & 2) != 0, eff_a2, w1, w2, a_interp);
        r2 = interpHueChan(col1.c2, (col1.none_mask & 4) != 0, col2.c2, (col2.none_mask & 4) != 0, w1, w2, hue_method);
    } else {
        r0 = interpNonPolarChan(col1.c0, (col1.none_mask & 1) != 0, eff_a1, col2.c0, (col2.none_mask & 1) != 0, eff_a2, w1, w2, a_interp);
        r1 = interpNonPolarChan(col1.c1, (col1.none_mask & 2) != 0, eff_a1, col2.c1, (col2.none_mask & 2) != 0, eff_a2, w1, w2, a_interp);
        r2 = interpNonPolarChan(col1.c2, (col1.none_mask & 4) != 0, eff_a1, col2.c2, (col2.none_mask & 4) != 0, eff_a2, w1, w2, a_interp);
    }

    const mixed = CssColor4{
        space: space,
        c0: r0.val,
        c1: r1.val,
        c2: r2.val,
        none_mask: makeNoneMask(r0.is_none, r1.is_none, r2.is_none),
        alpha: if (a_none) 0.0 else std.math.clamp(a_interp * alpha_mult, 0.0, 1.0),
        alpha_none: a_none,
        is_legacy_srgb: false,
    };

    // Per CSS Color 5 §2.3, `hsl`/`hwb` interpolation results convert to `srgb` when free of `none`;
    // when carrying any `none` component, keep `hsl`/`hwb` so modern functional syntax preserves `none`.
    if ((space == .Hsl || space == .Hwb) && mixed.none_mask == 0 && !mixed.alpha_none) {
        return convertColor4Space(mixed, .Srgb);
    }
    return mixed;
}

// ============================================================================
// Functional Notation & Relative Color Parser
// ============================================================================

fn parseColorFunc(inner: []const u8, depth: usize): CssColor4! {
    const sl = splitTopSlash(inner);
    if (!sl.valid) return CssColor4Error.InvalidSyntax;

    let toks: [8][]const u8 = ["", "", "", "", "", "", "", ""];
    const n = splitTopWsTokens(sl.main, *toks);
    if (n < 4) return CssColor4Error.InvalidSyntax;

    let env = RelChannelEnv{};
    let sp_idx: usize = 0;

    if (std.ascii.eqlIgnoreCase(toks[0], "from")) {
        if (n != 6) return CssColor4Error.InvalidSyntax;
        const origin = parseColor4Inner(toks[1], depth + 1)?;
        const sp = parseNamedColorSpace(toks[2]) ?? return CssColor4Error.InvalidColorSpace;
        const conv = convertColor4Space(origin, sp);
        const is_xyz = sp == .XyzD50 || sp == .XyzD65;
        env = RelChannelEnv{
            active: true,
            n0: if (is_xyz) "x" else "r",
            n1: if (is_xyz) "y" else "g",
            n2: if (is_xyz) "z" else "b",
            v0: conv.c0,
            v1: conv.c1,
            v2: conv.c2,
            va: conv.alpha,
            m0: (conv.none_mask & 1) != 0,
            m1: (conv.none_mask & 2) != 0,
            m2: (conv.none_mask & 4) != 0,
            ma: conv.alpha_none,
        };
        sp_idx = 2;
    } else if (n != 4) {
        return CssColor4Error.InvalidSyntax;
    }

    const space = parseNamedColorSpace(toks[sp_idx]) ?? return CssColor4Error.InvalidColorSpace;
    const c0 = parseCompExpr(toks[sp_idx + 1], 1.0, env) ?? return CssColor4Error.InvalidComponent;
    const c1 = parseCompExpr(toks[sp_idx + 2], 1.0, env) ?? return CssColor4Error.InvalidComponent;
    const c2 = parseCompExpr(toks[sp_idx + 3], 1.0, env) ?? return CssColor4Error.InvalidComponent;
    const al = if (a_raw := sl.alpha)
        (parseAlphaExpr(a_raw, env) ?? return CssColor4Error.InvalidComponent)
    else if (env.active)
        CompVal{ val: env.va, is_none: env.ma }
    else
        CompVal{ val: 1.0, is_none: false };

    return CssColor4{
        space: space,
        c0: c0.val,
        c1: c1.val,
        c2: c2.val,
        none_mask: makeNoneMask(c0.is_none, c1.is_none, c2.is_none),
        alpha: al.val,
        alpha_none: al.is_none,
        is_legacy_srgb: false,
    };
}

fn parseRgbFunc(inner: []const u8, depth: usize): CssColor4! {
    if (hasTopLevelComma(inner)) {
        let args: [4][]const u8 = ["", "", "", ""];
        const n = splitTopCommas(inner, *args);
        if (n != 3 && n != 4) return CssColor4Error.InvalidSyntax;
        const empty_env = RelChannelEnv{};
        const r = parseCompExpr(args[0], 255.0, empty_env) ?? return CssColor4Error.InvalidComponent;
        const g = parseCompExpr(args[1], 255.0, empty_env) ?? return CssColor4Error.InvalidComponent;
        const b = parseCompExpr(args[2], 255.0, empty_env) ?? return CssColor4Error.InvalidComponent;
        if (r.is_none || g.is_none || b.is_none) return CssColor4Error.InvalidComponent;
        const al = if (n == 4)
            (parseAlphaExpr(args[3], empty_env) ?? return CssColor4Error.InvalidComponent)
        else
            CompVal{ val: 1.0, is_none: false };
        if (al.is_none) return CssColor4Error.InvalidComponent;
        return CssColor4{
            space: .Srgb,
            c0: c4ClampComp(r.val, 0.0, 255.0) / 255.0,
            c1: c4ClampComp(g.val, 0.0, 255.0) / 255.0,
            c2: c4ClampComp(b.val, 0.0, 255.0) / 255.0,
            alpha: al.val,
            is_legacy_srgb: true,
        };
    }

    const sl = splitTopSlash(inner);
    if (!sl.valid) return CssColor4Error.InvalidSyntax;
    let toks: [8][]const u8 = ["", "", "", "", "", "", "", ""];
    const n = splitTopWsTokens(sl.main, *toks);

    let env = RelChannelEnv{};
    let base_idx: usize = 0;
    let is_rel = false;

    if (n == 5 && std.ascii.eqlIgnoreCase(toks[0], "from")) {
        const origin = parseColor4Inner(toks[1], depth + 1)?;
        const conv = convertColor4Space(origin, .Srgb);
        env = RelChannelEnv{
            active: true,
            n0: "r",
            n1: "g",
            n2: "b",
            v0: conv.c0 * 255.0,
            v1: conv.c1 * 255.0,
            v2: conv.c2 * 255.0,
            va: conv.alpha,
            m0: (conv.none_mask & 1) != 0,
            m1: (conv.none_mask & 2) != 0,
            m2: (conv.none_mask & 4) != 0,
            ma: conv.alpha_none,
        };
        base_idx = 2;
        is_rel = true;
    } else if (n != 3) {
        return CssColor4Error.InvalidSyntax;
    }

    const r = parseCompExpr(toks[base_idx], 255.0, env) ?? return CssColor4Error.InvalidComponent;
    const g = parseCompExpr(toks[base_idx + 1], 255.0, env) ?? return CssColor4Error.InvalidComponent;
    const b = parseCompExpr(toks[base_idx + 2], 255.0, env) ?? return CssColor4Error.InvalidComponent;
    const al = if (a_raw := sl.alpha)
        (parseAlphaExpr(a_raw, env) ?? return CssColor4Error.InvalidComponent)
    else if (is_rel)
        CompVal{ val: env.va, is_none: env.ma }
    else
        CompVal{ val: 1.0, is_none: false };

    const has_none = r.is_none || g.is_none || b.is_none || al.is_none;
    return CssColor4{
        space: .Srgb,
        c0: if (is_rel) (r.val / 255.0) else (c4ClampComp(r.val, 0.0, 255.0) / 255.0),
        c1: if (is_rel) (g.val / 255.0) else (c4ClampComp(g.val, 0.0, 255.0) / 255.0),
        c2: if (is_rel) (b.val / 255.0) else (c4ClampComp(b.val, 0.0, 255.0) / 255.0),
        none_mask: makeNoneMask(r.is_none, g.is_none, b.is_none),
        alpha: al.val,
        alpha_none: al.is_none,
        is_legacy_srgb: !is_rel && !has_none,
    };
}

fn parseHslFunc(inner: []const u8, depth: usize): CssColor4! {
    if (hasTopLevelComma(inner)) {
        let args: [4][]const u8 = ["", "", "", ""];
        const n = splitTopCommas(inner, *args);
        if (n != 3 && n != 4) return CssColor4Error.InvalidSyntax;
        const empty_env = RelChannelEnv{};
        const h = parseAngleExpr(args[0], empty_env) ?? return CssColor4Error.InvalidComponent;
        const s = parseCompExpr(args[1], 100.0, empty_env) ?? return CssColor4Error.InvalidComponent;
        const l = parseCompExpr(args[2], 100.0, empty_env) ?? return CssColor4Error.InvalidComponent;
        if (h.is_none || s.is_none || l.is_none) return CssColor4Error.InvalidComponent;
        const al = if (n == 4)
            (parseAlphaExpr(args[3], empty_env) ?? return CssColor4Error.InvalidComponent)
        else
            CompVal{ val: 1.0, is_none: false };
        if (al.is_none) return CssColor4Error.InvalidComponent;
        return CssColor4{
            space: .Hsl,
            c0: c4NormSpecifiedHue(h.val),
            c1: c4ClampComp(s.val, 0.0, 100.0),
            c2: c4ClampComp(l.val, 0.0, 100.0),
            alpha: al.val,
            is_legacy_srgb: true,
        };
    }

    const sl = splitTopSlash(inner);
    if (!sl.valid) return CssColor4Error.InvalidSyntax;
    let toks: [8][]const u8 = ["", "", "", "", "", "", "", ""];
    const n = splitTopWsTokens(sl.main, *toks);

    let env = RelChannelEnv{};
    let base_idx: usize = 0;
    let is_rel = false;

    if (n == 5 && std.ascii.eqlIgnoreCase(toks[0], "from")) {
        const origin = parseColor4Inner(toks[1], depth + 1)?;
        const conv = convertColor4Space(origin, .Hsl);
        env = RelChannelEnv{
            active: true,
            n0: "h",
            n1: "s",
            n2: "l",
            v0: conv.c0,
            v1: conv.c1,
            v2: conv.c2,
            va: conv.alpha,
            m0: (conv.none_mask & 1) != 0,
            m1: (conv.none_mask & 2) != 0,
            m2: (conv.none_mask & 4) != 0,
            ma: conv.alpha_none,
        };
        base_idx = 2;
        is_rel = true;
    } else if (n != 3) {
        return CssColor4Error.InvalidSyntax;
    }

    const h = parseAngleExpr(toks[base_idx], env) ?? return CssColor4Error.InvalidComponent;
    const s = parseCompExpr(toks[base_idx + 1], 100.0, env) ?? return CssColor4Error.InvalidComponent;
    const l = parseCompExpr(toks[base_idx + 2], 100.0, env) ?? return CssColor4Error.InvalidComponent;
    const al = if (a_raw := sl.alpha)
        (parseAlphaExpr(a_raw, env) ?? return CssColor4Error.InvalidComponent)
    else if (is_rel)
        CompVal{ val: env.va, is_none: env.ma }
    else
        CompVal{ val: 1.0, is_none: false };

    const has_none = h.is_none || s.is_none || l.is_none || al.is_none;
    return CssColor4{
        space: .Hsl,
        c0: if (h.is_none) 0.0 else c4NormSpecifiedHue(h.val),
        c1: if (s.is_none) 0.0 else if (is_rel) (if (std.math.isNan(s.val)) 0.0 else @max(0.0, s.val)) else c4ClampComp(s.val, 0.0, 100.0),
        c2: if (l.is_none) 0.0 else if (is_rel) l.val else c4ClampComp(l.val, 0.0, 100.0),
        none_mask: makeNoneMask(h.is_none, s.is_none, l.is_none),
        alpha: al.val,
        alpha_none: al.is_none,
        is_legacy_srgb: !is_rel && !has_none,
    };
}

fn parseHwbFunc(inner: []const u8, depth: usize): CssColor4! {
    if (hasTopLevelComma(inner)) return CssColor4Error.InvalidSyntax;
    const sl = splitTopSlash(inner);
    if (!sl.valid) return CssColor4Error.InvalidSyntax;
    let toks: [8][]const u8 = ["", "", "", "", "", "", "", ""];
    const n = splitTopWsTokens(sl.main, *toks);

    let env = RelChannelEnv{};
    let base_idx: usize = 0;
    let is_rel = false;

    if (n == 5 && std.ascii.eqlIgnoreCase(toks[0], "from")) {
        const origin = parseColor4Inner(toks[1], depth + 1)?;
        const conv = convertColor4Space(origin, .Hwb);
        env = RelChannelEnv{
            active: true,
            n0: "h",
            n1: "w",
            n2: "b",
            v0: conv.c0,
            v1: conv.c1,
            v2: conv.c2,
            va: conv.alpha,
            m0: (conv.none_mask & 1) != 0,
            m1: (conv.none_mask & 2) != 0,
            m2: (conv.none_mask & 4) != 0,
            ma: conv.alpha_none,
        };
        base_idx = 2;
        is_rel = true;
    } else if (n != 3) {
        return CssColor4Error.InvalidSyntax;
    }

    const h = parseAngleExpr(toks[base_idx], env) ?? return CssColor4Error.InvalidComponent;
    const w = parseCompExpr(toks[base_idx + 1], 100.0, env) ?? return CssColor4Error.InvalidComponent;
    const b = parseCompExpr(toks[base_idx + 2], 100.0, env) ?? return CssColor4Error.InvalidComponent;
    const al = if (a_raw := sl.alpha)
        (parseAlphaExpr(a_raw, env) ?? return CssColor4Error.InvalidComponent)
    else if (is_rel)
        CompVal{ val: env.va, is_none: env.ma }
    else
        CompVal{ val: 1.0, is_none: false };

    const has_none = h.is_none || w.is_none || b.is_none || al.is_none;
    return CssColor4{
        space: .Hwb,
        c0: if (h.is_none) 0.0 else c4NormSpecifiedHue(h.val),
        c1: if (w.is_none) 0.0 else w.val,
        c2: if (b.is_none) 0.0 else b.val,
        none_mask: makeNoneMask(h.is_none, w.is_none, b.is_none),
        alpha: al.val,
        alpha_none: al.is_none,
        is_legacy_srgb: !is_rel && !has_none,
    };
}

fn parseLabOrOklabFunc(space: CssColorSpace, inner: []const u8, depth: usize): CssColor4! {
    if (hasTopLevelComma(inner)) return CssColor4Error.InvalidSyntax;
    const sl = splitTopSlash(inner);
    if (!sl.valid) return CssColor4Error.InvalidSyntax;
    let toks: [8][]const u8 = ["", "", "", "", "", "", "", ""];
    const n = splitTopWsTokens(sl.main, *toks);

    const is_ok = space == .Oklab;
    const l_max: f64 = if (is_ok) 1.0 else 100.0;
    const ab_scale: f64 = if (is_ok) 0.4 else 125.0;

    let env = RelChannelEnv{};
    let base_idx: usize = 0;
    let is_rel = false;

    if (n == 5 && std.ascii.eqlIgnoreCase(toks[0], "from")) {
        const origin = parseColor4Inner(toks[1], depth + 1)?;
        const conv = convertColor4Space(origin, space);
        env = RelChannelEnv{
            active: true,
            n0: "l",
            n1: "a",
            n2: "b",
            v0: conv.c0,
            v1: conv.c1,
            v2: conv.c2,
            va: conv.alpha,
            m0: (conv.none_mask & 1) != 0,
            m1: (conv.none_mask & 2) != 0,
            m2: (conv.none_mask & 4) != 0,
            ma: conv.alpha_none,
        };
        base_idx = 2;
        is_rel = true;
    } else if (n != 3) {
        return CssColor4Error.InvalidSyntax;
    }

    const lv = parseCompExpr(toks[base_idx], l_max, env) ?? return CssColor4Error.InvalidComponent;
    const av = parseCompExpr(toks[base_idx + 1], ab_scale, env) ?? return CssColor4Error.InvalidComponent;
    const bv = parseCompExpr(toks[base_idx + 2], ab_scale, env) ?? return CssColor4Error.InvalidComponent;
    const al = if (a_raw := sl.alpha)
        (parseAlphaExpr(a_raw, env) ?? return CssColor4Error.InvalidComponent)
    else if (is_rel)
        CompVal{ val: env.va, is_none: env.ma }
    else
        CompVal{ val: 1.0, is_none: false };

    return CssColor4{
        space: space,
        c0: if (lv.is_none) 0.0 else c4ClampComp(lv.val, 0.0, l_max),
        c1: if (av.is_none) 0.0 else av.val,
        c2: if (bv.is_none) 0.0 else bv.val,
        none_mask: makeNoneMask(lv.is_none, av.is_none, bv.is_none),
        alpha: al.val,
        alpha_none: al.is_none,
        is_legacy_srgb: false,
    };
}

fn parseLchOrOklchFunc(space: CssColorSpace, inner: []const u8, depth: usize): CssColor4! {
    if (hasTopLevelComma(inner)) return CssColor4Error.InvalidSyntax;
    const sl = splitTopSlash(inner);
    if (!sl.valid) return CssColor4Error.InvalidSyntax;
    let toks: [8][]const u8 = ["", "", "", "", "", "", "", ""];
    const n = splitTopWsTokens(sl.main, *toks);

    const is_ok = space == .Oklch;
    const l_max: f64 = if (is_ok) 1.0 else 100.0;
    const c_scale: f64 = if (is_ok) 0.4 else 150.0;

    let env = RelChannelEnv{};
    let base_idx: usize = 0;
    let is_rel = false;

    if (n == 5 && std.ascii.eqlIgnoreCase(toks[0], "from")) {
        const origin = parseColor4Inner(toks[1], depth + 1)?;
        const conv = convertColor4Space(origin, space);
        env = RelChannelEnv{
            active: true,
            n0: "l",
            n1: "c",
            n2: "h",
            v0: conv.c0,
            v1: conv.c1,
            v2: conv.c2,
            va: conv.alpha,
            m0: (conv.none_mask & 1) != 0,
            m1: (conv.none_mask & 2) != 0,
            m2: (conv.none_mask & 4) != 0,
            ma: conv.alpha_none,
        };
        base_idx = 2;
        is_rel = true;
    } else if (n != 3) {
        return CssColor4Error.InvalidSyntax;
    }

    const lv = parseCompExpr(toks[base_idx], l_max, env) ?? return CssColor4Error.InvalidComponent;
    const cv = parseCompExpr(toks[base_idx + 1], c_scale, env) ?? return CssColor4Error.InvalidComponent;
    const hv = parseAngleExpr(toks[base_idx + 2], env) ?? return CssColor4Error.InvalidComponent;
    const al = if (a_raw := sl.alpha)
        (parseAlphaExpr(a_raw, env) ?? return CssColor4Error.InvalidComponent)
    else if (is_rel)
        CompVal{ val: env.va, is_none: env.ma }
    else
        CompVal{ val: 1.0, is_none: false };

    return CssColor4{
        space: space,
        c0: if (lv.is_none) 0.0 else c4ClampComp(lv.val, 0.0, l_max),
        c1: if (cv.is_none) 0.0 else if (std.math.isNan(cv.val)) 0.0 else @max(0.0, cv.val),
        c2: if (hv.is_none) 0.0 else c4NormSpecifiedHue(hv.val),
        none_mask: makeNoneMask(lv.is_none, cv.is_none, hv.is_none),
        alpha: al.val,
        alpha_none: al.is_none,
        is_legacy_srgb: false,
    };
}

fn parseColor4Inner(raw: []const u8, depth: usize): CssColor4! {
    if (depth > MAX_PARSE_DEPTH) return CssColor4Error.MaxDepthExceeded;
    let cbuf: [1024]u8 = undefined;
    const s = c4StripComments(raw, &cbuf) ?? return CssColor4Error.InvalidSyntax;
    if (s.len == 0) return CssColor4Error.InvalidSyntax;

    // 1. Hex colors: #rgb, #rgba, #rrggbb, #rrggbbaa
    if (s[0] == '#') {
        const hex = s[1..];
        if (hex.len == 3) {
            const r = c4HexDigit(hex[0]) ?? return CssColor4Error.InvalidSyntax;
            const g = c4HexDigit(hex[1]) ?? return CssColor4Error.InvalidSyntax;
            const b = c4HexDigit(hex[2]) ?? return CssColor4Error.InvalidSyntax;
            return CssColor4{
                space: .Srgb,
                c0: @as(f64, @floatFromInt((r << 4) | r)) / 255.0,
                c1: @as(f64, @floatFromInt((g << 4) | g)) / 255.0,
                c2: @as(f64, @floatFromInt((b << 4) | b)) / 255.0,
                alpha: 1.0,
                is_legacy_srgb: true,
            };
        }
        if (hex.len == 4) {
            const r = c4HexDigit(hex[0]) ?? return CssColor4Error.InvalidSyntax;
            const g = c4HexDigit(hex[1]) ?? return CssColor4Error.InvalidSyntax;
            const b = c4HexDigit(hex[2]) ?? return CssColor4Error.InvalidSyntax;
            const a = c4HexDigit(hex[3]) ?? return CssColor4Error.InvalidSyntax;
            return CssColor4{
                space: .Srgb,
                c0: @as(f64, @floatFromInt((r << 4) | r)) / 255.0,
                c1: @as(f64, @floatFromInt((g << 4) | g)) / 255.0,
                c2: @as(f64, @floatFromInt((b << 4) | b)) / 255.0,
                alpha: @as(f64, @floatFromInt((a << 4) | a)) / 255.0,
                is_legacy_srgb: true,
            };
        }
        if (hex.len == 6) {
            const r1 = c4HexDigit(hex[0]) ?? return CssColor4Error.InvalidSyntax;
            const r2 = c4HexDigit(hex[1]) ?? return CssColor4Error.InvalidSyntax;
            const g1 = c4HexDigit(hex[2]) ?? return CssColor4Error.InvalidSyntax;
            const g2 = c4HexDigit(hex[3]) ?? return CssColor4Error.InvalidSyntax;
            const b1 = c4HexDigit(hex[4]) ?? return CssColor4Error.InvalidSyntax;
            const b2 = c4HexDigit(hex[5]) ?? return CssColor4Error.InvalidSyntax;
            return CssColor4{
                space: .Srgb,
                c0: @as(f64, @floatFromInt((r1 << 4) | r2)) / 255.0,
                c1: @as(f64, @floatFromInt((g1 << 4) | g2)) / 255.0,
                c2: @as(f64, @floatFromInt((b1 << 4) | b2)) / 255.0,
                alpha: 1.0,
                is_legacy_srgb: true,
            };
        }
        if (hex.len == 8) {
            const r1 = c4HexDigit(hex[0]) ?? return CssColor4Error.InvalidSyntax;
            const r2 = c4HexDigit(hex[1]) ?? return CssColor4Error.InvalidSyntax;
            const g1 = c4HexDigit(hex[2]) ?? return CssColor4Error.InvalidSyntax;
            const g2 = c4HexDigit(hex[3]) ?? return CssColor4Error.InvalidSyntax;
            const b1 = c4HexDigit(hex[4]) ?? return CssColor4Error.InvalidSyntax;
            const b2 = c4HexDigit(hex[5]) ?? return CssColor4Error.InvalidSyntax;
            const a1 = c4HexDigit(hex[6]) ?? return CssColor4Error.InvalidSyntax;
            const a2 = c4HexDigit(hex[7]) ?? return CssColor4Error.InvalidSyntax;
            return CssColor4{
                space: .Srgb,
                c0: @as(f64, @floatFromInt((r1 << 4) | r2)) / 255.0,
                c1: @as(f64, @floatFromInt((g1 << 4) | g2)) / 255.0,
                c2: @as(f64, @floatFromInt((b1 << 4) | b2)) / 255.0,
                alpha: @as(f64, @floatFromInt((a1 << 4) | a2)) / 255.0,
                is_legacy_srgb: true,
            };
        }
        return CssColor4Error.InvalidSyntax;
    }

    // 2. Functional notations
    if (open_paren := std.mem.indexOfScalar(u8, s, '(')) {
        if (s[s.len - 1] != ')') return CssColor4Error.InvalidSyntax;
        const fn_name = std.mem.trim(u8, s[0..open_paren], " \t\r\n");
        const inner = std.mem.trim(u8, s[open_paren + 1 .. s.len - 1], " \t\r\n");
        if (fn_name.len == 0 || inner.len == 0) return CssColor4Error.InvalidFunction;

        if (std.ascii.eqlIgnoreCase(fn_name, "rgb") || std.ascii.eqlIgnoreCase(fn_name, "rgba")) {
            return parseRgbFunc(inner, depth);
        }
        if (std.ascii.eqlIgnoreCase(fn_name, "hsl") || std.ascii.eqlIgnoreCase(fn_name, "hsla")) {
            return parseHslFunc(inner, depth);
        }
        if (std.ascii.eqlIgnoreCase(fn_name, "hwb")) {
            return parseHwbFunc(inner, depth);
        }
        if (std.ascii.eqlIgnoreCase(fn_name, "lab")) {
            return parseLabOrOklabFunc(.Lab, inner, depth);
        }
        if (std.ascii.eqlIgnoreCase(fn_name, "oklab")) {
            return parseLabOrOklabFunc(.Oklab, inner, depth);
        }
        if (std.ascii.eqlIgnoreCase(fn_name, "lch")) {
            return parseLchOrOklchFunc(.Lch, inner, depth);
        }
        if (std.ascii.eqlIgnoreCase(fn_name, "oklch")) {
            return parseLchOrOklchFunc(.Oklch, inner, depth);
        }
        if (std.ascii.eqlIgnoreCase(fn_name, "color")) {
            return parseColorFunc(inner, depth);
        }
        if (std.ascii.eqlIgnoreCase(fn_name, "color-mix")) {
            return parseColorMix(inner, depth);
        }
        if (std.ascii.eqlIgnoreCase(fn_name, "light-dark")) {
            let args: [4][]const u8 = ["", "", "", ""];
            const argc = splitTopCommas(inner, *args);
            if (argc != 2) return CssColor4Error.InvalidFunction;
            let light_c = parseColor4Inner(args[0], depth + 1)?;
            const dark_c = parseColor4Inner(args[1], depth + 1)?;
            light_c.is_light_dark = true;
            light_c.dark_branch = color4ToBranch(dark_c);
            return light_c;
        }
        return CssColor4Error.InvalidFunction;
    }

    // 3. Keywords: `currentColor`, CSS Named Colors (`transparent` included), System Colors
    if (std.ascii.eqlIgnoreCase(s, "currentcolor")) {
        return CssColor4{
            space: .CurrentColor,
            alpha: 1.0,
        };
    }

    if (rgba := lookupNamedColorRgba(s)) {
        const r: u8 = ((rgba >> 24) & 0xFF) as u8;
        const g: u8 = ((rgba >> 16) & 0xFF) as u8;
        const b: u8 = ((rgba >> 8) & 0xFF) as u8;
        const a: u8 = (rgba & 0xFF) as u8;
        return CssColor4{
            space: .Srgb,
            c0: @as(f64, @floatFromInt(r)) / 255.0,
            c1: @as(f64, @floatFromInt(g)) / 255.0,
            c2: @as(f64, @floatFromInt(b)) / 255.0,
            alpha: @as(f64, @floatFromInt(a)) / 255.0,
            is_legacy_srgb: true,
        };
    }

    if (sys_id := lookupSystemColorId(s)) {
        return CssColor4{
            space: .System,
            system_color_id: sys_id,
            alpha: 1.0,
        };
    }

    return CssColor4Error.InvalidSyntax;
}

// ============================================================================
// CSSOM Canonical Serialization (Specified & Computed Values)
// ============================================================================

fn appendC4Num(out: *OwnedBytes, val_in: f64): void! {
    const val = val_in;
    if (std.math.isNan(val)) {
        out.appendSlice("calc(NaN)")?;
        return;
    }
    if (std.math.isPositiveInf(val)) {
        out.appendSlice("calc(infinity)")?;
        return;
    }
    if (std.math.isNegativeInf(val)) {
        out.appendSlice("calc(-infinity)")?;
        return;
    }
    if (@abs(val) < 0.0000005) {
        out.appendByte('0')?;
        return;
    }
    const abs_val = @abs(val);
    // CSSOM 6 significant digits (matching Blink/WPT serialization without scientific notation)
    const decimals: u8 = if (abs_val >= 100000.0) 0
        else if (abs_val >= 10000.0) 1
        else if (abs_val >= 1000.0) 2
        else if (abs_val >= 100.0) 3
        else if (abs_val >= 10.0) 4
        else if (abs_val >= 1.0) 5
        else if (abs_val >= 0.1) 6
        else if (abs_val >= 0.01) 7
        else if (abs_val >= 0.001) 8
        else if (abs_val >= 0.0001) 9
        else 10;
    let buf: [64]u8 = undefined;
    let s: []const u8 = switch (decimals) {
        0 => std.fmt.bufPrint(&buf, "{d:.0}", .{val}) catch "0",
        1 => std.fmt.bufPrint(&buf, "{d:.1}", .{val}) catch "0",
        2 => std.fmt.bufPrint(&buf, "{d:.2}", .{val}) catch "0",
        3 => std.fmt.bufPrint(&buf, "{d:.3}", .{val}) catch "0",
        4 => std.fmt.bufPrint(&buf, "{d:.4}", .{val}) catch "0",
        5 => std.fmt.bufPrint(&buf, "{d:.5}", .{val}) catch "0",
        6 => std.fmt.bufPrint(&buf, "{d:.6}", .{val}) catch "0",
        7 => std.fmt.bufPrint(&buf, "{d:.7}", .{val}) catch "0",
        8 => std.fmt.bufPrint(&buf, "{d:.8}", .{val}) catch "0",
        9 => std.fmt.bufPrint(&buf, "{d:.9}", .{val}) catch "0",
        else => std.fmt.bufPrint(&buf, "{d:.10}", .{val}) catch "0",
    };
    if (std.mem.indexOfScalar(u8, s, '.') != null) {
        while (s.len > 1 && s[s.len - 1] == '0') {
            s = s[0 .. s.len - 1];
        }
        if (s.len > 1 && s[s.len - 1] == '.') {
            s = s[0 .. s.len - 1];
        }
    }
    if (std.mem.eql(u8, s, "-0")) {
        s = "0";
    }
    out.appendSlice(s)?;
}

fn appendC4Comp(out: *OwnedBytes, val: f64, is_none: bool): void! {
    if (is_none) {
        out.appendSlice("none")?;
    } else {
        appendC4Num(out, val)?;
    }
}

fn appendLegacyRgb(out: *OwnedBytes, r: u8, g: u8, b: u8, alpha: f64): void! {
    let buf: [64]u8 = undefined;
    if (alpha >= 1.0 - 0.0000005) {
        const s = std.fmt.bufPrint(&buf, "rgb({d}, {d}, {d})", .{ r, g, b }) catch return CssColor4Error.OutOfMemory;
        out.appendSlice(s)?;
        return;
    }
    if (alpha <= 0.0000005) {
        const s = std.fmt.bufPrint(&buf, "rgba({d}, {d}, {d}, 0)", .{ r, g, b }) catch return CssColor4Error.OutOfMemory;
        out.appendSlice(s)?;
        return;
    }
    const prefix = std.fmt.bufPrint(&buf, "rgba({d}, {d}, {d}, ", .{ r, g, b }) catch return CssColor4Error.OutOfMemory;
    out.appendSlice(prefix)?;
    appendC4Num(out, alpha)?;
    out.appendByte(')')?;
}

fn appendModernFunc3(out: *OwnedBytes, fn_name: []const u8, c: CssColor4): void! {
    out.appendSlice(fn_name)?;
    out.appendByte('(')?;
    appendC4Comp(out, c.c0, (c.none_mask & 1) != 0)?;
    out.appendByte(' ')?;
    appendC4Comp(out, c.c1, (c.none_mask & 2) != 0)?;
    out.appendByte(' ')?;
    appendC4Comp(out, c.c2, (c.none_mask & 4) != 0)?;
    if (c.alpha_none || c.alpha < 1.0 - 0.0000005) {
        out.appendSlice(" / ")?;
        appendC4Comp(out, c.alpha, c.alpha_none)?;
    }
    out.appendByte(')')?;
}

fn appendModernHslHwb(out: *OwnedBytes, c: CssColor4): void! {
    out.appendSlice(if (c.space == .Hsl) "hsl(" else "hwb(")?;
    appendC4Comp(out, c.c0, (c.none_mask & 1) != 0)?;
    out.appendByte(' ')?;
    const c1_none = (c.none_mask & 2) != 0;
    appendC4Comp(out, c.c1, c1_none)?;
    if (!c1_none && std.math.isFinite(c.c1)) {
        out.appendByte('%')?;
    }
    out.appendByte(' ')?;
    const c2_none = (c.none_mask & 4) != 0;
    appendC4Comp(out, c.c2, c2_none)?;
    if (!c2_none && std.math.isFinite(c.c2)) {
        out.appendByte('%')?;
    }
    if (c.alpha_none || c.alpha < 1.0 - 0.0000005) {
        out.appendSlice(" / ")?;
        appendC4Comp(out, c.alpha, c.alpha_none)?;
    }
    out.appendByte(')')?;
}

fn appendColorSpaceFunc(out: *OwnedBytes, c: CssColor4): void! {
    out.appendSlice("color(")?;
    out.appendSlice(c.space.toCssName())?;
    out.appendByte(' ')?;
    appendC4Comp(out, c.c0, (c.none_mask & 1) != 0)?;
    out.appendByte(' ')?;
    appendC4Comp(out, c.c1, (c.none_mask & 2) != 0)?;
    out.appendByte(' ')?;
    appendC4Comp(out, c.c2, (c.none_mask & 4) != 0)?;
    if (c.alpha_none || c.alpha < 1.0 - 0.0000005) {
        out.appendSlice(" / ")?;
        appendC4Comp(out, c.alpha, c.alpha_none)?;
    }
    out.appendByte(')')?;
}

fn appendSerializedSingleColor(out: *OwnedBytes, c_in: CssColor4, is_computed: bool, dark_mode: bool): void! {
    const c = if (is_computed) zeroNonFiniteHueVal(c_in) else c_in;
    if (c.space == .CurrentColor) {
        out.appendSlice("currentcolor")?;
        return;
    }
    if (c.space == .System) {
        if (is_computed) {
            const rgba = systemColorRgbaU8(c.system_color_id, dark_mode);
            appendLegacyRgb(out, rgba[0], rgba[1], rgba[2], 1.0)?;
        } else {
            out.appendSlice(systemColorNameById(c.system_color_id))?;
        }
        return;
    }

    const has_none = c.none_mask != 0 || c.alpha_none;

    if (c.space == .Srgb) {
        if (c.is_legacy_srgb && !has_none &&
            c.c0 >= 0.0 && c.c0 <= 1.0 &&
            c.c1 >= 0.0 && c.c1 <= 1.0 &&
            c.c2 >= 0.0 && c.c2 <= 1.0) {
            appendLegacyRgb(out, c4ClampU8(c.c0 * 255.0), c4ClampU8(c.c1 * 255.0), c4ClampU8(c.c2 * 255.0), c.alpha)?;
            return;
        }
        appendColorSpaceFunc(out, c)?;
        return;
    }

    if (c.space == .Hsl || c.space == .Hwb) {
        if (c.is_legacy_srgb && !has_none) {
            const srgb = convertColor4Space(c, .Srgb);
            appendLegacyRgb(out, c4ClampU8(srgb.c0 * 255.0), c4ClampU8(srgb.c1 * 255.0), c4ClampU8(srgb.c2 * 255.0), c.alpha)?;
            return;
        }
        if (has_none) {
            appendModernHslHwb(out, c)?;
            return;
        }
        const srgb = convertColor4Space(c, .Srgb);
        appendColorSpaceFunc(out, srgb)?;
        return;
    }

    if (c.space == .Lab) {
        appendModernFunc3(out, "lab", c)?;
        return;
    }
    if (c.space == .Lch) {
        appendModernFunc3(out, "lch", c)?;
        return;
    }
    if (c.space == .Oklab) {
        appendModernFunc3(out, "oklab", c)?;
        return;
    }
    if (c.space == .Oklch) {
        appendModernFunc3(out, "oklch", c)?;
        return;
    }

    appendColorSpaceFunc(out, c)?;
}

fn appendSerializedSpecified(out: *OwnedBytes, c: CssColor4): void! {
    if (c.is_light_dark) {
        out.appendSlice("light-dark(")?;
        appendSerializedSingleColor(out, stripLightDark(c), false, false)?;
        out.appendSlice(", ")?;
        appendSerializedSingleColor(out, branchToColor4(c.dark_branch), false, false)?;
        out.appendByte(')')?;
        return;
    }
    appendSerializedSingleColor(out, c, false, false)?;
}

fn appendSerializedComputed(out: *OwnedBytes, c: CssColor4, dark_mode: bool): void! {
    appendSerializedSingleColor(out, c, true, dark_mode)?;
}
