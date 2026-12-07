// packages/deltae/src/convert.cp — Color space conversions (Lab <-> Lch <-> XYZ) & string parsers

const std = @import("std");
import { LabValue, LchValue, XyzValue, ValueError } from "./color.cp";
import { DEMethod, DE2000, DE1976, DE1994G, DE1994T, DECMC1, DECMC2, toRadians, getHPrime } from "./delta.cp";

// CIE D50 standard constants matching upstream deltae/src/convert.rs
const KAPPA: f32 = 24389.0 / 27.0;
const EPSILON: f32 = 216.0 / 24389.0;
const CBRT_EPSILON: f32 = 0.20689655172413796;
const D50_REF_X: f32 = 0.9642;
const D50_REF_Z: f32 = 0.8251;

/// Error set returned when parsing a `DEMethod` string.
pub err ParseDEMethodError {
    /// CMC method string is missing lightness tolerance `tl`.
    MissingTlValue,
    /// CMC method string is missing chroma tolerance `tc`.
    MissingTcValue,
    /// Tolerance value could not be parsed as `f32`.
    InvalidValue,
    /// Unrecognized Delta E method name.
    Other,
}

/// Human-readable description of a `ParseDEMethodError`.
pub fn parseDEMethodErrorDescription(e: ParseDEMethodError): []const u8 {
    return switch (e) {
        error.MissingTlValue => "CMC missing lightness tolerance",
        error.MissingTcValue => "CMC missing chroma tolerance",
        error.InvalidValue => "invalid value",
        error.Other => "unable to parse DEMethod",
    };
}

fn xyzToLabMap(c: f32): f32 {
    if (c > EPSILON) {
        return std.math.pow(f32, c, 1.0 / 3.0);
    }
    return (KAPPA * c + 16.0) / 116.0;
}

/// Convert `LchValue` to `LabValue`.
pub fn lchToLab(lch: LchValue): LabValue {
    let rad = toRadians(lch.h);
    return LabValue {
        l: lch.l,
        a: lch.c * @cos(rad),
        b: lch.c * @sin(rad),
    };
}

/// Convert `XyzValue` (D50) to `LabValue`.
pub fn xyzToLab(xyz: XyzValue): LabValue {
    let x = xyzToLabMap(xyz.x / D50_REF_X);
    let y = xyzToLabMap(xyz.y);
    let z = xyzToLabMap(xyz.z / D50_REF_Z);
    return LabValue {
        l: (116.0 * y) - 16.0,
        a: 500.0 * (x - y),
        b: 200.0 * (y - z),
    };
}

/// Convert `LabValue` to `LchValue`.
pub fn labToLch(lab: LabValue): LchValue {
    return LchValue {
        l: lab.l,
        c: @sqrt(lab.a * lab.a + lab.b * lab.b),
        h: getHPrime(lab.a, lab.b),
    };
}

/// Convert `XyzValue` (D50) to `LchValue`.
pub fn xyzToLch(xyz: XyzValue): LchValue {
    return labToLch(xyzToLab(xyz));
}

/// Convert `LabValue` to `XyzValue` (D50).
pub fn labToXyz(lab: LabValue): XyzValue {
    let fy = (lab.l + 16.0) / 116.0;
    let fx = (lab.a / 500.0) + fy;
    let fz = fy - (lab.b / 200.0);

    let xr: f32 = if (fx > CBRT_EPSILON) {
        fx * fx * fx
    } else {
        ((fx * 116.0) - 16.0) / KAPPA
    };
    let yr: f32 = if (lab.l > EPSILON * KAPPA) {
        fy * fy * fy
    } else {
        lab.l / KAPPA
    };
    let zr: f32 = if (fz > CBRT_EPSILON) {
        fz * fz * fz
    } else {
        ((fz * 116.0) - 16.0) / KAPPA
    };

    return XyzValue {
        x: xr * D50_REF_X,
        y: yr,
        z: zr * D50_REF_Z,
    };
}

/// Convert `LchValue` to `XyzValue` (D50).
pub fn lchToXyz(lch: LchValue): XyzValue {
    return labToXyz(lchToLab(lch));
}

/// Parse 3 comma-separated `f32` values (ignoring surrounding whitespace and empty trailing commas).
pub fn parseThreeFloats(s: []const u8): ValueError![3]f32 {
    let out: [3]f32 = [0.0, 0.0, 0.0];
    let count: usize = 0;
    let start: usize = 0;

    for (i of 0..(s.len + 1)) {
        if (i == s.len || s[i] == ',') {
            let raw = s[start..i];
            start = i + 1;
            if (raw.len == 0) continue;
            let trimmed = std.mem.trim(u8, raw, " \t\r\n");
            if (trimmed.len == 0) continue;
            if (count >= 3) return error.BadFormat;
            let val = std.fmt.parseFloat(f32, trimmed) catch return error.BadFormat;
            out[count] = val;
            count += 1;
        }
    }

    if (count != 3) return error.BadFormat;
    return out;
}

fn asciiLowerTrimmed(s: []const u8, buf: []u8): []const u8 {
    let trimmed = std.mem.trim(u8, s, " \t\r\n");
    let n = if (trimmed.len < buf.len) trimmed.len else buf.len;
    for (i of 0..n) {
        let ch = trimmed[i];
        buf[i] = if (ch >= 'A' && ch <= 'Z') ch + 32 else ch;
    }
    return buf[0..n];
}

fn stripParens(s: []const u8): []const u8 {
    return std.mem.trim(u8, s, "() \t\r\n");
}

/// Parse a `DEMethod` from its string name (case-insensitive), matching upstream `FromStr for DEMethod`.
/// Supports `"de2000"`, `"de00"`, `"2000"`, `"00"`, `"de1976"`, `"de76"`, `"1976"`, `"76"`,
/// `"de1994"`, `"de94"`, `"1994"`, `"94"`, `"de1994g"`, `"de94g"`, `"1994g"`, `"94g"`,
/// `"de1994t"`, `"de94t"`, `"1994t"`, `"94t"`, `"decmc"`, `"decmc1"`, `"cmc1"`, `"cmc"`,
/// `"decmc2"`, `"cmc2"`, and custom `"cmc(l:c)"` / `"cmc2:1"` / `"decmc(1.5:2.5)"`.
pub fn parseDEMethod(s: []const u8): ParseDEMethodError!DEMethod {
    let buf: [64]u8 = undefined;
    let m = asciiLowerTrimmed(s, &buf);

    if (std.mem.eql(u8, m, "de2000") || std.mem.eql(u8, m, "de00")
        || std.mem.eql(u8, m, "2000") || std.mem.eql(u8, m, "00"))
    {
        return DE2000;
    }
    if (std.mem.eql(u8, m, "de1976") || std.mem.eql(u8, m, "de76")
        || std.mem.eql(u8, m, "1976") || std.mem.eql(u8, m, "76"))
    {
        return DE1976;
    }
    if (std.mem.eql(u8, m, "de1994") || std.mem.eql(u8, m, "de94")
        || std.mem.eql(u8, m, "1994") || std.mem.eql(u8, m, "94")
        || std.mem.eql(u8, m, "de1994g") || std.mem.eql(u8, m, "de94g")
        || std.mem.eql(u8, m, "1994g") || std.mem.eql(u8, m, "94g"))
    {
        return DE1994G;
    }
    if (std.mem.eql(u8, m, "de1994t") || std.mem.eql(u8, m, "de94t")
        || std.mem.eql(u8, m, "1994t") || std.mem.eql(u8, m, "94t"))
    {
        return DE1994T;
    }
    if (std.mem.eql(u8, m, "decmc") || std.mem.eql(u8, m, "decmc1")
        || std.mem.eql(u8, m, "cmc1") || std.mem.eql(u8, m, "cmc"))
    {
        return DECMC1;
    }
    if (std.mem.eql(u8, m, "decmc2") || std.mem.eql(u8, m, "cmc2")) {
        return DECMC2;
    }

    if (idx := std.mem.indexOf(u8, m, "cmc")) {
        let rest = m[(idx + 3)..];
        let colon_pos = std.mem.indexOfScalar(u8, rest, ':') orelse return error.MissingTcValue;
        let tl_str = stripParens(rest[0..colon_pos]);
        let tc_str = stripParens(rest[(colon_pos + 1)..]);
        if (tl_str.len == 0) return error.MissingTlValue;
        if (tc_str.len == 0) return error.MissingTcValue;
        let tl = std.fmt.parseFloat(f32, tl_str) catch return error.InvalidValue;
        let tc = std.fmt.parseFloat(f32, tc_str) catch return error.InvalidValue;
        return DEMethod.deCmc(tl, tc);
    }

    return error.Other;
}
