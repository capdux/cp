// packages/inferno/src/flamegraph/color_palettes.cp
// Core color types, palette enums, hex parsing, and semantic multi-palette resolvers
// (java, perl, python, js, wakeup, rust), mirroring `inferno::flamegraph::color::palettes`.

const std = @import("std");
import { isDigit } from "cap:ascii";
import { stripPrefix, trimAscii, splitOnceByte } from "../collapse/common.cp";

/// 24-bit RGB color (mirroring `rgb::RGB8` / `inferno::flamegraph::color::Color`).
pub struct Color {
    pub r: u8,
    pub g: u8,
    pub b: u8,

    pub static fn rgb(r: u8, g: u8, b: u8): Color {
        return Color { r: r, g: g, b: b };
    }

    pub fn eql(other: Color): bool {
        return _.r == other.r && _.g == other.g && _.b == other.b;
    }

    /// Format as `"rgb(r,g,b)"` into `buf`.
    pub fn formatRgb(buf: []u8): []const u8 {
        return std.fmt.bufPrint(buf, "rgb({d},{d},{d})", .{ _.r, _.g, _.b }) catch unreachable;
    }

    /// Format as `"#rrggbb"` into `buf`.
    pub fn formatHex(buf: []u8): []const u8 {
        return std.fmt.bufPrint(buf, "#{x:0>2}{x:0>2}{x:0>2}", .{ _.r, _.g, _.b }) catch unreachable;
    }
}

pub const VDGREY: Color = Color { r: 160, g: 160, b: 160 };
pub const DGREY: Color = Color { r: 200, g: 200, b: 200 };

/// A plain color palette in which the color is not chosen based on function semantics.
pub enum BasicPalette {
    Hot,
    Mem,
    Io,
    Red,
    Green,
    Blue,
    Aqua,
    Yellow,
    Purple,
    Orange,
}

/// A semantic color palette in which different hues signify semantic aspects of function names.
pub enum MultiPalette {
    Java,
    Js,
    Perl,
    Python,
    Rust,
    Wakeup,
}

/// Flame graph color palette (either `Basic` or `Multi`).
pub enum PaletteKind {
    Basic,
    Multi,
}

pub struct Palette {
    pub kind: PaletteKind,
    pub basic: BasicPalette,
    pub multi: MultiPalette,

    pub static fn defaultPalette(): Palette {
        return Palette.fromBasic(BasicPalette.Hot);
    }

    pub static fn fromBasic(b: BasicPalette): Palette {
        return Palette {
            kind: PaletteKind.Basic,
            basic: b,
            multi: MultiPalette.Java,
        };
    }

    pub static fn fromMulti(m: MultiPalette): Palette {
        return Palette {
            kind: PaletteKind.Multi,
            basic: BasicPalette.Hot,
            multi: m,
        };
    }

    pub fn eql(other: Palette): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == PaletteKind.Basic) return _.basic == other.basic;
        return _.multi == other.multi;
    }

    /// Parse a palette name string (matching `FromStr for Palette`).
    pub static fn fromStr(s: []const u8): Palette? {
        if (std.mem.eql(u8, s, "hot")) return Palette.fromBasic(BasicPalette.Hot);
        if (std.mem.eql(u8, s, "mem")) return Palette.fromBasic(BasicPalette.Mem);
        if (std.mem.eql(u8, s, "io")) return Palette.fromBasic(BasicPalette.Io);
        if (std.mem.eql(u8, s, "wakeup")) return Palette.fromMulti(MultiPalette.Wakeup);
        if (std.mem.eql(u8, s, "java")) return Palette.fromMulti(MultiPalette.Java);
        if (std.mem.eql(u8, s, "js")) return Palette.fromMulti(MultiPalette.Js);
        if (std.mem.eql(u8, s, "perl")) return Palette.fromMulti(MultiPalette.Perl);
        if (std.mem.eql(u8, s, "python")) return Palette.fromMulti(MultiPalette.Python);
        if (std.mem.eql(u8, s, "rust")) return Palette.fromMulti(MultiPalette.Rust);
        if (std.mem.eql(u8, s, "red")) return Palette.fromBasic(BasicPalette.Red);
        if (std.mem.eql(u8, s, "green")) return Palette.fromBasic(BasicPalette.Green);
        if (std.mem.eql(u8, s, "blue")) return Palette.fromBasic(BasicPalette.Blue);
        if (std.mem.eql(u8, s, "aqua")) return Palette.fromBasic(BasicPalette.Aqua);
        if (std.mem.eql(u8, s, "yellow")) return Palette.fromBasic(BasicPalette.Yellow);
        if (std.mem.eql(u8, s, "purple")) return Palette.fromBasic(BasicPalette.Purple);
        if (std.mem.eql(u8, s, "orange")) return Palette.fromBasic(BasicPalette.Orange);
        return null;
    }
}

pub const PALETTE_VARIANTS: [16][]const u8 = [
    "aqua", "blue", "green", "hot", "io", "java", "js", "mem",
    "orange", "perl", "python", "purple", "red", "rust", "wakeup", "yellow",
];

/// Background color gradient or flat RGB color.
pub enum BackgroundColorKind {
    Yellow,
    Blue,
    Green,
    Grey,
    Flat,
}

pub struct BackgroundColor {
    pub kind: BackgroundColorKind,
    pub flat: Color,

    pub static fn yellow(): BackgroundColor {
        return BackgroundColor { kind: BackgroundColorKind.Yellow, flat: Color.rgb(0, 0, 0) };
    }
    pub static fn blue(): BackgroundColor {
        return BackgroundColor { kind: BackgroundColorKind.Blue, flat: Color.rgb(0, 0, 0) };
    }
    pub static fn green(): BackgroundColor {
        return BackgroundColor { kind: BackgroundColorKind.Green, flat: Color.rgb(0, 0, 0) };
    }
    pub static fn grey(): BackgroundColor {
        return BackgroundColor { kind: BackgroundColorKind.Grey, flat: Color.rgb(0, 0, 0) };
    }
    pub static fn flatColor(c: Color): BackgroundColor {
        return BackgroundColor { kind: BackgroundColorKind.Flat, flat: c };
    }

    pub static fn fromStr(s: []const u8): BackgroundColor? {
        if (std.mem.eql(u8, s, "yellow")) return BackgroundColor.yellow();
        if (std.mem.eql(u8, s, "blue")) return BackgroundColor.blue();
        if (std.mem.eql(u8, s, "green")) return BackgroundColor.green();
        if (std.mem.eql(u8, s, "grey")) return BackgroundColor.grey();
        if (c := parseHexColor(s)) return BackgroundColor.flatColor(c);
        return null;
    }
}

/// Search highlight color (`default` is `rgb(230,0,230)`).
pub struct SearchColor {
    pub color: Color,

    pub static fn defaultColor(): SearchColor {
        return SearchColor { color: Color.rgb(230, 0, 230) };
    }

    pub static fn fromStr(s: []const u8): SearchColor? {
        const c = parseHexColor(s) ?? return null;
        return SearchColor { color: c };
    }

    pub fn formatRgb(buf: []u8): []const u8 {
        return _.color.formatRgb(buf);
    }
}

/// Frame stroke color (`None` by default).
pub struct StrokeColor {
    pub has_color: bool,
    pub color: Color,

    pub static fn none(): StrokeColor {
        return StrokeColor { has_color: false, color: Color.rgb(0, 0, 0) };
    }

    pub static fn fromColor(c: Color): StrokeColor {
        return StrokeColor { has_color: true, color: c };
    }

    pub static fn fromStr(s: []const u8): StrokeColor? {
        if (std.mem.eql(u8, s, "none")) return StrokeColor.none();
        const c = parseHexColor(s) ?? return null;
        return StrokeColor.fromColor(c);
    }
}

fn hexDigitValue(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

/// Parses a `#RRGGBB` hex color string, returning `null` if invalid.
pub fn parseHexColor(s: []const u8): Color? {
    if (s.len != 7 || s[0] != '#') return null;
    const r_hi = hexDigitValue(s[1]) ?? return null;
    const r_lo = hexDigitValue(s[2]) ?? return null;
    const g_hi = hexDigitValue(s[3]) ?? return null;
    const g_lo = hexDigitValue(s[4]) ?? return null;
    const b_hi = hexDigitValue(s[5]) ?? return null;
    const b_lo = hexDigitValue(s[6]) ?? return null;
    return Color {
        r: (r_hi << 4) | r_lo,
        g: (g_hi << 4) | g_lo,
        b: (b_hi << 4) | b_lo,
    };
}

// =========================================================================
// Semantic Multi-Palette Resolvers
// =========================================================================

/// Resolve a frame name under the `java` semantic palette.
pub fn resolveJava(name: []const u8): BasicPalette {
    if (name.len >= 4 && name[name.len - 1] == ']') {
        if (ai := std.mem.lastIndexOf(u8, name, "_[")) {
            if (name.len - ai == 4) {
                const tag = name[ai + 2];
                if (tag == 'k') return BasicPalette.Orange;
                if (tag == 'i') return BasicPalette.Aqua;
                if (tag == 'j') return BasicPalette.Green;
            }
        }
    }

    const java_prefix = stripPrefix(name, "L") ?? name;

    if (std.mem.indexOf(u8, name, "::") != null
        || std.mem.startsWith(u8, name, "-[")
        || std.mem.startsWith(u8, name, "+["))
    {
        return BasicPalette.Yellow;
    }

    const starts_upper = java_prefix.len > 0 && java_prefix[0] >= 'A' && java_prefix[0] <= 'Z';
    if (std.mem.indexOfScalar(u8, java_prefix, '/') != null
        || (std.mem.indexOfScalar(u8, java_prefix, '.') != null
            && !(java_prefix.len > 0 && java_prefix[0] == '['))
        || starts_upper)
    {
        return BasicPalette.Green;
    }

    return BasicPalette.Red;
}

/// Resolve a frame name under the `perl` semantic palette.
pub fn resolvePerl(name: []const u8): BasicPalette {
    if (std.mem.endsWith(u8, name, "_[k]")) {
        return BasicPalette.Orange;
    } else if (std.mem.indexOf(u8, name, "Perl") != null || std.mem.indexOf(u8, name, ".pl") != null) {
        return BasicPalette.Green;
    } else if (std.mem.indexOf(u8, name, "::") != null) {
        return BasicPalette.Yellow;
    }
    return BasicPalette.Red;
}

fn isPythonVersionDir(part: []const u8): bool {
    const ver = stripPrefix(part, "python") ?? stripPrefix(part, "Python") ?? return false;
    for (c of ver) {
        if (!(isDigit(c) || c == '.')) return false;
    }
    return true;
}

/// Resolve a frame name under the `python` semantic palette.
pub fn resolvePython(name: []const u8): BasicPalette {
    let it1 = std.mem.splitAny(u8, name, "/\\");
    while (part := it1.next()) {
        if (std.mem.eql(u8, part, "site-packages")) {
            return BasicPalette.Aqua;
        }
    }

    if (std.mem.startsWith(u8, name, "<built-in")
        || std.mem.startsWith(u8, name, "<method")
        || std.mem.startsWith(u8, name, "<frozen"))
    {
        return BasicPalette.Yellow;
    }

    let it2 = std.mem.splitAny(u8, name, "/\\");
    while (part := it2.next()) {
        if (isPythonVersionDir(part)) {
            return BasicPalette.Yellow;
        }
    }

    return BasicPalette.Red;
}

/// Resolve a frame name under the `js` semantic palette.
pub fn resolveJs(name: []const u8): BasicPalette {
    if (name.len > 0 && trimAscii(name).len == 0) {
        return BasicPalette.Green;
    } else if (std.mem.endsWith(u8, name, "_[k]")) {
        return BasicPalette.Orange;
    } else if (std.mem.endsWith(u8, name, "_[j]")) {
        if (std.mem.indexOfScalar(u8, name, '/') != null) {
            return BasicPalette.Green;
        }
        return BasicPalette.Aqua;
    } else if (std.mem.indexOf(u8, name, "::") != null) {
        return BasicPalette.Yellow;
    } else if (std.mem.indexOfScalar(u8, name, ':') != null) {
        return BasicPalette.Aqua;
    } else if (ai := std.mem.indexOfScalar(u8, name, '/')) {
        const tail = name[ai..];
        if (std.mem.indexOf(u8, tail, "node_modules/") != null) {
            return BasicPalette.Purple;
        } else if (std.mem.indexOf(u8, tail, ".js") != null) {
            return BasicPalette.Green;
        }
    }
    return BasicPalette.Red;
}

/// Resolve a frame name under the `wakeup` palette (always Aqua).
pub fn resolveWakeup(_name: []const u8): BasicPalette {
    return BasicPalette.Aqua;
}

/// Resolve a frame name under the `rust` semantic palette.
pub fn resolveRust(name_in: []const u8): BasicPalette {
    let name = name_in;
    if (sp := splitOnceByte(name_in, '`')) {
        name = sp.right;
    }
    if (std.mem.startsWith(u8, name, "core::")
        || std.mem.startsWith(u8, name, "std::")
        || std.mem.startsWith(u8, name, "alloc::")
        || (std.mem.startsWith(u8, name, "<core::")
            && !std.mem.startsWith(u8, name, "<core::future::from_generator::GenFuture<T>"))
        || std.mem.startsWith(u8, name, "<std::")
        || std.mem.startsWith(u8, name, "<alloc::"))
    {
        return BasicPalette.Orange;
    } else if (std.mem.indexOf(u8, name, "::") != null) {
        return BasicPalette.Aqua;
    }
    return BasicPalette.Yellow;
}

/// Resolve any `Palette` to its concrete `BasicPalette` for a given frame `name`.
pub fn resolvePalette(palette: Palette, name: []const u8): BasicPalette {
    if (palette.kind == PaletteKind.Basic) {
        return palette.basic;
    }
    if (palette.multi == MultiPalette.Java) return resolveJava(name);
    if (palette.multi == MultiPalette.Perl) return resolvePerl(name);
    if (palette.multi == MultiPalette.Python) return resolvePython(name);
    if (palette.multi == MultiPalette.Js) return resolveJs(name);
    if (palette.multi == MultiPalette.Wakeup) return resolveWakeup(name);
    return resolveRust(name);
}
