// Color.js CSS Color 4 & Extended Color String Parser
// Pure CP port of src/parse.js, src/Format.js, src/Type.js, and src/spaces/srgb.js hex/keyword parsers

const std = @import("std");
import { isSpace, isAlpha, isHexDigit, hexVal, eqIgnoreCase, trim } from "cap:ascii";
import {
    RAD_TO_DEG,
    Vec3,
    clamp,
    mapRange,
    noneCoord,
    isNone,
    vec3,
    vec2,
} from "./math_util.cp";
import { lookupKeyword } from "./keywords.cp";
import { SpaceId, getSpaceInfo, findSpaceById } from "./spaces_core.cp";

pub err ParseError {
    EmptyInput,
    InvalidSyntax,
    UnknownColorSpace,
    InvalidCoordCount,
    InvalidNumber,
    InvalidHex,
    UnknownKeyword,
}

pub enum ArgType {
    Number,
    Percentage,
    Angle,
    None,
    Ident,
}

pub struct ParsedArg {
    value: f64;
    unitless: f64;
    kind: ArgType;
    raw: []const u8;
}

pub struct ParsedColor {
    space: SpaceId;
    coords: Vec3;
    alpha: f64;
    commas: bool;
}

/// Parse a CSS angle or percentage or plain number token (including `none`, `NaN`, `calc(NaN)`).
pub fn parseArgumentToken(raw: []const u8): ParsedArg {
    if (raw.len == 0) {
        return ParsedArg{ value: noneCoord(), unitless: 0.0, kind: .Ident, raw: raw };
    }
    if (eqIgnoreCase(raw, "none")) {
        return ParsedArg{ value: noneCoord(), unitless: 0.0, kind: .None, raw: raw };
    }
    if (eqIgnoreCase(raw, "NaN") || eqIgnoreCase(raw, "calc(NaN)")) {
        return ParsedArg{ value: noneCoord(), unitless: 0.0, kind: .Number, raw: raw };
    }

    // Check percentage suffix '%'
    if (raw[raw.len - 1] == '%') {
        if (num := parseFloatStrict(raw[0 .. raw.len - 1])) {
            return ParsedArg{ value: num * 0.01, unitless: num, kind: .Percentage, raw: raw };
        }
    }

    // Check angle suffixes: turn, grad, deg, rad
    if (raw.len > 4 && eqIgnoreCase(raw[raw.len - 4 ..], "turn")) {
        if (num := parseFloatStrict(raw[0 .. raw.len - 4])) {
            return ParsedArg{ value: num * 360.0, unitless: num, kind: .Angle, raw: raw };
        }
    }
    if (raw.len > 4 && eqIgnoreCase(raw[raw.len - 4 ..], "grad")) {
        if (num := parseFloatStrict(raw[0 .. raw.len - 4])) {
            return ParsedArg{ value: num * 0.9, unitless: num, kind: .Angle, raw: raw };
        }
    }
    if (raw.len > 3 && eqIgnoreCase(raw[raw.len - 3 ..], "deg")) {
        if (num := parseFloatStrict(raw[0 .. raw.len - 3])) {
            return ParsedArg{ value: num, unitless: num, kind: .Angle, raw: raw };
        }
    }
    if (raw.len > 3 && eqIgnoreCase(raw[raw.len - 3 ..], "rad")) {
        if (num := parseFloatStrict(raw[0 .. raw.len - 3])) {
            return ParsedArg{ value: num * RAD_TO_DEG, unitless: num, kind: .Angle, raw: raw };
        }
    }

    // Plain number
    if (num := parseFloatStrict(raw)) {
        return ParsedArg{ value: num, unitless: num, kind: .Number, raw: raw };
    }

    return ParsedArg{ value: 0.0, unitless: 0.0, kind: .Ident, raw: raw };
}

fn parseFloatStrict(s: []const u8): f64? {
    if (s.len == 0) return null;
    // Reject leading/trailing spaces or hex prefixes
    if (isSpace(s[0]) || isSpace(s[s.len - 1])) return null;
    if (s.len >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) return null;
    const v = std.fmt.parseFloat(f64, s) catch return null;
    if (std.math.isNan(v) || std.math.isInf(v)) return null;
    return v;
}

/// Parse a hex color string (`#rgb`, `#rgba`, `#rrggbb`, `#rrggbbaa`).
pub fn parseHexColor(s: []const u8): ParsedColor ! ParseError {
    if (s.len < 4 || s[0] != '#') return ParseError.InvalidHex;
    const digits = s[1..];
    if (digits.len != 3 && digits.len != 4 && digits.len != 6 && digits.len != 8) {
        return ParseError.InvalidHex;
    }

    let i: usize = 0;
    while (i < digits.len) : (i += 1) {
        if (!isHexDigit(digits[i])) return ParseError.InvalidHex;
    }

    if (digits.len == 3 || digits.len == 4) {
        const r = hexVal(digits[0]) ?? 0;
        const g = hexVal(digits[1]) ?? 0;
        const b = hexVal(digits[2]) ?? 0;
        const a: f64 = if (digits.len == 4) f64((hexVal(digits[3]) ?? 15) * 17) / 255.0 else 1.0;
        return ParsedColor{
            space: .Srgb,
            coords: vec3(f64(r * 17) / 255.0, f64(g * 17) / 255.0, f64(b * 17) / 255.0),
            alpha: a,
            commas: false,
        };
    }

    const r = ((hexVal(digits[0]) ?? 0) << 4) | (hexVal(digits[1]) ?? 0);
    const g = ((hexVal(digits[2]) ?? 0) << 4) | (hexVal(digits[3]) ?? 0);
    const b = ((hexVal(digits[4]) ?? 0) << 4) | (hexVal(digits[5]) ?? 0);
    let a: f64 = 1.0;
    if (digits.len == 8) {
        const ab = ((hexVal(digits[6]) ?? 15) << 4) | (hexVal(digits[7]) ?? 15);
        a = f64(ab) / 255.0;
    }
    return ParsedColor{
        space: .Srgb,
        coords: vec3(f64(r) / 255.0, f64(g) / 255.0, f64(b) / 255.0),
        alpha: a,
        commas: false,
    };
}

struct FunctionCall {
    name: []const u8;
    args: [8]ParsedArg;
    arg_count: usize;
    has_slash_alpha: bool;
    commas: bool;
}

fn parseFunctionCall(s: []const u8): FunctionCall? {
    // Find opening '(' and require closing ')' at end
    if (s.len < 4 || s[s.len - 1] != ')') return null;
    let lparen: usize = 0;
    while (lparen < s.len && s[lparen] != '(') : (lparen += 1) {
        const ch = s[lparen];
        if (!(isAlpha(ch) || ch == '-' || (ch >= '0' && ch <= '9'))) return null;
    }
    if (lparen == 0 || lparen >= s.len - 1) return null;

    const name = s[0..lparen];
    const body = s[lparen + 1 .. s.len - 1];

    let args: [8]ParsedArg = undefined;
    let count: usize = 0;
    let has_slash = false;
    let commas = false;

    let pos: usize = 0;
    while (pos < body.len) {
        // Skip whitespace and separators
        while (pos < body.len) {
            const ch = body[pos];
            if (isSpace(ch)) {
                pos += 1;
            } else if (ch == ',') {
                commas = true;
                pos += 1;
            } else if (ch == '/') {
                has_slash = true;
                pos += 1;
            } else {
                break;
            }
        }
        if (pos >= body.len) break;

        // Read token (handle calc(NaN) as a single token)
        const start = pos;
        let paren_depth: usize = 0;
        while (pos < body.len) {
            const ch = body[pos];
            if (ch == '(') {
                paren_depth += 1;
                pos += 1;
            } else if (ch == ')') {
                if (paren_depth > 0) paren_depth -= 1;
                pos += 1;
            } else if (paren_depth == 0 && (isSpace(ch) || ch == ',' || ch == '/')) {
                break;
            } else {
                pos += 1;
            }
        }
        const tok = body[start..pos];
        if (tok.len > 0 && count < 8) {
            args[count] = parseArgumentToken(tok);
            count += 1;
        }
    }

    return FunctionCall{
        name: name,
        args: args,
        arg_count: count,
        has_slash_alpha: has_slash,
        commas: commas,
    };
}

/// Coerce parsed coordinate arguments into canonical internal coordinate units for `space`.
fn coerceSpaceCoords(
    space: SpaceId,
    fn_name: []const u8,
    raw_args: [3]ParsedArg,
    is_color_fn: bool,
): Vec3 ! ParseError {
    const info = getSpaceInfo(space);
    let out: Vec3 = [0.0, 0.0, 0.0];

    let i: usize = 0;
    while (i < 3) : (i += 1) {
        const arg = raw_args[i];
        if (arg.kind == .None) {
            out[i] = noneCoord();
            continue;
        }
        if (arg.kind == .Ident) {
            return ParseError.InvalidNumber;
        }

        const cm = info.coords[i];

        // Special case: rgb() / rgba() uses 0..255 for plain numbers, 0..1 for percentages
        if (!is_color_fn && (eqIgnoreCase(fn_name, "rgb") || eqIgnoreCase(fn_name, "rgba"))) {
            if (arg.kind == .Percentage) {
                out[i] = arg.value; // already * 0.01 -> [0..1]
            } else {
                out[i] = arg.value / 255.0;
            }
            continue;
        }

        // Special case: hsl() / hsla() / hwb()
        if (!is_color_fn && (eqIgnoreCase(fn_name, "hsl") || eqIgnoreCase(fn_name, "hsla") || eqIgnoreCase(fn_name, "hwb"))) {
            if (i == 0) {
                out[i] = arg.value; // degrees
            } else if (arg.kind == .Percentage) {
                out[i] = arg.unitless; // 0..100
            } else {
                out[i] = arg.value;
            }
            continue;
        }

        // Special case: lab() / lab-d65() / lch()
        if (!is_color_fn && (eqIgnoreCase(fn_name, "lab") || eqIgnoreCase(fn_name, "lab-d65"))) {
            if (i == 0) {
                out[i] = if (arg.kind == .Percentage) arg.unitless else arg.value;
            } else {
                out[i] = if (arg.kind == .Percentage) arg.value * 125.0 else arg.value;
            }
            continue;
        }
        if (!is_color_fn && eqIgnoreCase(fn_name, "lch")) {
            if (i == 0) {
                out[i] = if (arg.kind == .Percentage) arg.unitless else arg.value;
            } else if (i == 1) {
                out[i] = if (arg.kind == .Percentage) arg.value * 150.0 else arg.value;
            } else {
                out[i] = arg.value;
            }
            continue;
        }

        // Special case: oklab() / oklch()
        if (!is_color_fn && eqIgnoreCase(fn_name, "oklab")) {
            if (i == 0) {
                out[i] = arg.value; // % is already *0.01 -> 0..1
            } else {
                out[i] = if (arg.kind == .Percentage) arg.value * 0.4 else arg.value;
            }
            continue;
        }
        if (!is_color_fn && eqIgnoreCase(fn_name, "oklch")) {
            if (i == 0) {
                out[i] = arg.value;
            } else if (i == 1) {
                out[i] = if (arg.kind == .Percentage) arg.value * 0.4 else arg.value;
            } else {
                out[i] = arg.value;
            }
            continue;
        }

        // Special case: jzazbz() / jzczhz() / ictcp()
        if (!is_color_fn && eqIgnoreCase(fn_name, "jzazbz")) {
            if (i == 0) {
                out[i] = arg.value;
            } else {
                out[i] = if (arg.kind == .Percentage) arg.value * 0.21 else arg.value;
            }
            continue;
        }
        if (!is_color_fn && eqIgnoreCase(fn_name, "jzczhz")) {
            if (i == 0) {
                out[i] = arg.value;
            } else if (i == 1) {
                out[i] = if (arg.kind == .Percentage) arg.value * 0.26 else arg.value;
            } else {
                out[i] = arg.value;
            }
            continue;
        }
        if (!is_color_fn && eqIgnoreCase(fn_name, "ictcp")) {
            if (i == 0) {
                out[i] = arg.value;
            } else {
                out[i] = if (arg.kind == .Percentage) arg.value * 0.5 else arg.value;
            }
            continue;
        }

        // Generic `color(<space> c1 c2 c3)` coercion
        if (cm.is_angle) {
            out[i] = arg.value;
        } else if (arg.kind == .Percentage) {
            const lo = cm.effMin();
            const hi = cm.effMax();
            if (lo < 0.0 && hi > 0.0 && @abs(lo + hi) < 1e-9) {
                // Symmetric bipolar range vec2(-M, +M): 100% -> +M, -100% -> -M
                out[i] = arg.value * hi;
            } else {
                out[i] = mapRange(0.0, 1.0, lo, hi, arg.value);
            }
        } else {
            out[i] = arg.value;
        }
    }

    return out;
}

/// Parse any CSS Color 4 or Color.js string into a `ParsedColor`.
pub fn parseColor(input: []const u8): ParsedColor ! ParseError {
    const s = trim(input);
    if (s.len == 0) return ParseError.EmptyInput;

    // 1. Hex notation
    if (s[0] == '#') {
        return try parseHexColor(s);
    }

    // 2. Functional notation: rgb(...), hsl(...), lab(...), oklch(...), color(display-p3 ...), etc.
    if (fc := parseFunctionCall(s)) {
        let space: SpaceId = .Srgb;
        let coord_start: usize = 0;
        let is_color_fn = false;

        if (eqIgnoreCase(fc.name, "color")) {
            is_color_fn = true;
            if (fc.arg_count < 4) return ParseError.InvalidCoordCount;
            if (sp := findSpaceById(fc.args[0].raw)) {
                space = sp;
            } else {
                return ParseError.UnknownColorSpace;
            }
            coord_start = 1;
        } else if (eqIgnoreCase(fc.name, "rgb") || eqIgnoreCase(fc.name, "rgba")) {
            space = .Srgb;
        } else if (eqIgnoreCase(fc.name, "hsl") || eqIgnoreCase(fc.name, "hsla")) {
            space = .Hsl;
        } else if (eqIgnoreCase(fc.name, "hwb")) {
            space = .Hwb;
        } else if (eqIgnoreCase(fc.name, "lab")) {
            space = .Lab;
        } else if (eqIgnoreCase(fc.name, "lab-d65")) {
            space = .LabD65;
        } else if (eqIgnoreCase(fc.name, "lch")) {
            space = .Lch;
        } else if (eqIgnoreCase(fc.name, "oklab")) {
            space = .Oklab;
        } else if (eqIgnoreCase(fc.name, "oklch")) {
            space = .Oklch;
        } else if (eqIgnoreCase(fc.name, "jzazbz")) {
            space = .Jzazbz;
        } else if (eqIgnoreCase(fc.name, "jzczhz")) {
            space = .Jzczhz;
        } else if (eqIgnoreCase(fc.name, "ictcp")) {
            space = .Ictcp;
        } else {
            return ParseError.UnknownColorSpace;
        }

        const remaining = fc.arg_count - coord_start;
        if (remaining != 3 && remaining != 4) {
            return ParseError.InvalidCoordCount;
        }

        const c_args: [3]ParsedArg = [
            fc.args[coord_start],
            fc.args[coord_start + 1],
            fc.args[coord_start + 2],
        ];
        const coords = try coerceSpaceCoords(space, fc.name, c_args, is_color_fn);

        let alpha: f64 = 1.0;
        if (remaining == 4) {
            const a_arg = fc.args[coord_start + 3];
            if (a_arg.kind == .None) {
                alpha = noneCoord();
            } else if (a_arg.kind == .Ident) {
                return ParseError.InvalidNumber;
            } else {
                alpha = clamp(0.0, a_arg.value, 1.0);
            }
        }

        return ParsedColor{
            space: space,
            coords: coords,
            alpha: alpha,
            commas: fc.commas,
        };
    }

    // 3. CSS Named Color keyword (case-insensitive)
    if (kw := lookupKeyword(s)) {
        return ParsedColor{
            space: .Srgb,
            coords: kw.coords,
            alpha: kw.alpha,
            commas: false,
        };
    }

    return ParseError.InvalidSyntax;
}

/// Non-throwing wrapper returning `ParsedColor?` (matches Color.js `tryColor`).
pub fn tryParseColor(input: []const u8): ParsedColor? {
    return parseColor(input) catch null;
}
