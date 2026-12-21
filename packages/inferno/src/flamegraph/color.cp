// packages/inferno/src/flamegraph/color.cp
// Color computation: namehash, FNV deterministic hashing, RGB palette interpolation,
// differential red/blue color_scale, and background gradients,
// mirroring `inferno::flamegraph::color`.

const std = @import("std");
import { XorShift64 } from "./rand.cp";
import {
    Color,
    VDGREY,
    DGREY,
    BasicPalette,
    MultiPalette,
    PaletteKind,
    Palette,
    PALETTE_VARIANTS,
    BackgroundColorKind,
    BackgroundColor,
    SearchColor,
    StrokeColor,
    parseHexColor,
    resolvePalette,
} from "./color_palettes.cp";

export {
    Color,
    VDGREY,
    DGREY,
    BasicPalette,
    MultiPalette,
    PaletteKind,
    Palette,
    PALETTE_VARIANTS,
    BackgroundColorKind,
    BackgroundColor,
    SearchColor,
    StrokeColor,
    parseHexColor,
    resolveJava,
    resolvePerl,
    resolvePython,
    resolveJs,
    resolveWakeup,
    resolveRust,
    resolvePalette,
} from "./color_palettes.cp";

export {
    PaletteLine,
    parseRgbString,
    parsePaletteLine,
    PaletteMap,
} from "./color_palette_map.cp";

pub const YELLOW_GRADIENT_1: []const u8 = "#eeeeee";
pub const YELLOW_GRADIENT_2: []const u8 = "#eeeeb0";
pub const BLUE_GRADIENT_1: []const u8 = "#eeeeee";
pub const BLUE_GRADIENT_2: []const u8 = "#e0e0ff";
pub const GREEN_GRADIENT_1: []const u8 = "#eef2ee";
pub const GREEN_GRADIENT_2: []const u8 = "#e0ffe0";
pub const GRAY_GRADIENT_1: []const u8 = "#f8f8f8";
pub const GRAY_GRADIENT_2: []const u8 = "#e8e8e8";

struct NamehashVariables {
    vector: f32,
    weight: f32,
    max: f32,
    modulo: u8,

    static fn init(): NamehashVariables {
        return NamehashVariables {
            vector: 0.0,
            weight: 1.0,
            max: 1.0,
            modulo: 10,
        };
    }

    fn update(*_, character: u8) {
        const i: f32 = @floatFromInt(character % _.modulo);
        const denom: f32 = @floatFromInt(_.modulo - 1);
        _.vector += (i / denom) * _.weight;
        _.modulo += 1;
        _.max += _.weight;
        _.weight *= 0.70;
    }

    fn result(): f32 {
        return 1.0 - _.vector / _.max;
    }
}

/// Generate a vector hash for `name` (forward or reversed), weighting early characters more heavily.
/// Strips any module prefix up to the first backtick `` ` `` (after the first byte), matching
/// FlameGraph's `$name =~ s/.(.*?)`//`.
pub fn namehash(name: []const u8, reverse: bool): f32 {
    let vars = NamehashVariables.init();
    if (name.len == 0) return vars.result();

    let pos: usize = 0;
    const len = name.len;

    // First byte
    const first_char = if (reverse) name[len - 1] else name[0];
    vars.update(first_char);
    pos = 1;

    let module_name_found = false;
    let take_count: usize = 0;
    while (pos < len && take_count < 2) {
        const ch = if (reverse) name[len - 1 - pos] else name[pos];
        pos += 1;
        take_count += 1;
        if (ch == '`') {
            module_name_found = true;
            break;
        }
        vars.update(ch);
    }

    if (!module_name_found) {
        while (pos < len) {
            const ch = if (reverse) name[len - 1 - pos] else name[pos];
            pos += 1;
            if (ch == '`') {
                module_name_found = true;
                break;
            }
        }
    }

    if (module_name_found) {
        vars = NamehashVariables.init();
        let k: usize = 0;
        while (pos < len && k < 3) {
            const ch = if (reverse) name[len - 1 - pos] else name[pos];
            pos += 1;
            k += 1;
            vars.update(ch);
        }
    }

    return vars.result();
}

fn lerpU8(base: u8, span: f32, x: f32): u8 {
    const delta: u8 = @intFromFloat(span * x);
    return base + delta;
}

/// Interpolate RGB components for a given `Palette`, frame `name`, and 3 normalized floats in `[0, 1)`.
pub fn rgbComponentsForPalette(palette: Palette, name: []const u8, v1: f32, v2: f32, v3: f32): Color {
    const basic = resolvePalette(palette, name);
    if (basic == BasicPalette.Hot) {
        return Color.rgb(lerpU8(205, 50.0, v3), lerpU8(0, 230.0, v1), lerpU8(0, 55.0, v2));
    }
    if (basic == BasicPalette.Mem) {
        return Color.rgb(lerpU8(0, 0.0, v3), lerpU8(190, 50.0, v2), lerpU8(0, 210.0, v1));
    }
    if (basic == BasicPalette.Io) {
        return Color.rgb(lerpU8(80, 60.0, v1), lerpU8(80, 60.0, v1), lerpU8(190, 55.0, v2));
    }
    if (basic == BasicPalette.Red) {
        return Color.rgb(lerpU8(200, 55.0, v1), lerpU8(50, 80.0, v1), lerpU8(50, 80.0, v1));
    }
    if (basic == BasicPalette.Green) {
        return Color.rgb(lerpU8(50, 60.0, v1), lerpU8(200, 55.0, v1), lerpU8(50, 60.0, v1));
    }
    if (basic == BasicPalette.Blue) {
        return Color.rgb(lerpU8(80, 60.0, v1), lerpU8(80, 60.0, v1), lerpU8(205, 50.0, v1));
    }
    if (basic == BasicPalette.Yellow) {
        return Color.rgb(lerpU8(175, 55.0, v1), lerpU8(175, 55.0, v1), lerpU8(50, 20.0, v1));
    }
    if (basic == BasicPalette.Purple) {
        return Color.rgb(lerpU8(190, 65.0, v1), lerpU8(80, 60.0, v1), lerpU8(190, 65.0, v1));
    }
    if (basic == BasicPalette.Aqua) {
        return Color.rgb(lerpU8(50, 60.0, v1), lerpU8(165, 55.0, v1), lerpU8(165, 55.0, v1));
    }
    // BasicPalette.Orange
    return Color.rgb(lerpU8(190, 65.0, v1), lerpU8(90, 65.0, v1), lerpU8(0, 0.0, v1));
}

/// Compute the RGB color for a frame `name` using `hash`, `deterministic` (FNV-1a), or PRNG.
pub fn colorForFrame(
    palette: Palette,
    hash: bool,
    deterministic: bool,
    name: []const u8,
    rng: *XorShift64,
): Color {
    let v1: f32 = 0.0;
    let v2: f32 = 0.0;
    let v3: f32 = 0.0;

    if (hash) {
        const nh = namehash(name, false);
        const rnh = namehash(name, true);
        v1 = nh;
        v2 = rnh;
        v3 = rnh;
    } else if (deterministic) {
        let h: u64 = 0xcbf29ce484222325;
        for (byte of name) {
            h ^= (byte as u64);
            h = h *% 0x100000001b3;
        }
        const max_u64_f64: f64 = 18446744073709551615.0;
        v1 = (@as(f64, @floatFromInt(h)) / max_u64_f64) as f32;
        h = h *% 0x100000001b3;
        v2 = (@as(f64, @floatFromInt(h)) / max_u64_f64) as f32;
        h = h *% 0x100000001b3;
        v3 = (@as(f64, @floatFromInt(h)) / max_u64_f64) as f32;
    } else {
        v1 = rng.nextF32();
        v2 = rng.nextF32();
        v3 = rng.nextF32();
    }

    return rgbComponentsForPalette(palette, name, v1, v2, v3);
}

/// Compute red/blue differential color for a signed `value` relative to `max`.
pub fn colorScale(value: isize, max: usize): Color {
    if (value == 0) {
        return Color.rgb(250, 250, 250);
    }
    const max_i: isize = if (max == 0) 1 else (max as isize);
    if (value > 0) {
        const diff = if (value > max_i) 0 else (max_i - value);
        const c: u8 = 100 + (@divTrunc(150 * diff, max_i) as u8);
        return Color.rgb(255, c, c);
    }
    const sum = if (-value > max_i) 0 else (max_i + value);
    const c: u8 = 100 + (@divTrunc(150 * sum, max_i) as u8);
    return Color.rgb(c, c, 255);
}

/// Default background gradient for a given palette.
pub fn defaultBgColorFor(palette: Palette): BackgroundColor {
    if (palette.kind == PaletteKind.Basic) {
        if (palette.basic == BasicPalette.Mem) return BackgroundColor.green();
        if (palette.basic == BasicPalette.Io) return BackgroundColor.blue();
        if (palette.basic == BasicPalette.Hot) return BackgroundColor.yellow();
        return BackgroundColor.grey();
    }
    if (palette.multi == MultiPalette.Wakeup) return BackgroundColor.blue();
    return BackgroundColor.yellow();
}

pub struct BgGradient {
    pub color1: []u8,
    pub color2: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.color1); }
        unsafe { alloc.free(_.color2); }
    }
}

/// Resolve the two gradient stop strings (`#rrggbb`) for a flame graph background.
pub fn bgcolorFor(
    alloc: std.mem.Allocator,
    bgcolor_opt: BackgroundColor?,
    palette: Palette,
): BgGradient! {
    const bg = bgcolor_opt ?? defaultBgColorFor(palette);
    if (bg.kind == BackgroundColorKind.Yellow) {
        return BgGradient {
            color1: try unsafe { alloc.dupe(u8, YELLOW_GRADIENT_1) },
            color2: try unsafe { alloc.dupe(u8, YELLOW_GRADIENT_2) },
        };
    }
    if (bg.kind == BackgroundColorKind.Blue) {
        return BgGradient {
            color1: try unsafe { alloc.dupe(u8, BLUE_GRADIENT_1) },
            color2: try unsafe { alloc.dupe(u8, BLUE_GRADIENT_2) },
        };
    }
    if (bg.kind == BackgroundColorKind.Green) {
        return BgGradient {
            color1: try unsafe { alloc.dupe(u8, GREEN_GRADIENT_1) },
            color2: try unsafe { alloc.dupe(u8, GREEN_GRADIENT_2) },
        };
    }
    if (bg.kind == BackgroundColorKind.Grey) {
        return BgGradient {
            color1: try unsafe { alloc.dupe(u8, GRAY_GRADIENT_1) },
            color2: try unsafe { alloc.dupe(u8, GRAY_GRADIENT_2) },
        };
    }
    let hex_buf: [16]u8 = undefined;
    const hex = bg.flat.formatHex(&hex_buf);
    return BgGradient {
        color1: try unsafe { alloc.dupe(u8, hex) },
        color2: try unsafe { alloc.dupe(u8, hex) },
    };
}
