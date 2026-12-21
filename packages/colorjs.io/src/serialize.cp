// Color.js CSS Color 4 & Extended Color Serializer
// Pure CP port of src/serialize.js and space-specific serializers (hex, rgb, hsl, hwb, lab, lch, oklab, oklch, color())

const std = @import("std");
import { hexCharLower } from "cap:ascii";
import {
    Vec3,
    clamp,
    isNone,
    skipNone,
    formatNumberBuf,
} from "./math_util.cp";
import { findExactKeyword } from "./keywords.cp";
import { SpaceId, getSpaceInfo } from "./spaces_core.cp";
import { convertCoords, inGamutCoords } from "./convert.cp";
import { GamutMethod, GamutOptions, toGamutCoords } from "./gamut.cp";

pub enum SerializeFormat {
    Default,
    Hex,
    Rgb,
    Rgba,
    Hsl,
    Hsla,
    Hwb,
    Lab,
    Lch,
    Oklab,
    Oklch,
    ColorFunc,
    Keyword,
}

pub enum AlphaMode {
    Auto,
    Always,
    Never,
}

pub struct SerializeOptions {
    format: SerializeFormat = .Default;
    precision: u32 = 5;
    in_gamut: bool = true;
    gamut_method: GamutMethod = .LchChroma;
    commas: bool = false;
    collapse_hex: bool = true;
    alpha_mode: AlphaMode = .Auto;
    alpha_percent: bool = false;
}

struct BufAppend {
    buf: []u8;
    len: usize;

    fn writeStr(*_, s: []const u8) {
        if (_.len >= _.buf.len) return;
        const avail = _.buf.len - _.len;
        const n = if (s.len < avail) s.len else avail;
        @memcpy(_.buf[_.len .. _.len + n], s[0..n]);
        _.len += n;
    }

    fn writeByte(*_, b: u8) {
        if (_.len >= _.buf.len) return;
        _.buf[_.len] = b;
        _.len += 1;
    }

    fn writeNum(*_, val: f64, precision: u32, unit: []const u8) {
        let tmp: [64]u8 = undefined;
        const s = formatNumberBuf(val, precision, unit, &tmp);
        _.writeStr(s);
    }

    fn slice(): []const u8 {
        return _.buf[0.._.len];
    }
}

fn shouldSerializeAlpha(alpha: f64, mode: AlphaMode, format: SerializeFormat): bool {
    switch (mode) {
        .Always => return true,
        .Never => return false,
        .Auto => {
            if (format == .Rgba || format == .Hsla) return true;
            if (isNone(alpha)) return true;
            return alpha < 1.0;
        },
    }
}

fn serializeHexBuf(srgb_in: Vec3, alpha: f64, opts: SerializeOptions, out: *BufAppend) {
    let srgb = srgb_in;
    if (!inGamutCoords(srgb, .Srgb, .Srgb, 0.0)) {
        srgb = toGamutCoords(srgb, .Srgb, GamutOptions{ target_space: .Srgb, method: opts.gamut_method });
    }

    const r: u8 = @intFromFloat(@round(clamp(0.0, skipNone(srgb[0]), 1.0) * 255.0));
    const g: u8 = @intFromFloat(@round(clamp(0.0, skipNone(srgb[1]), 1.0) * 255.0));
    const b: u8 = @intFromFloat(@round(clamp(0.0, skipNone(srgb[2]), 1.0) * 255.0));
    const include_a = shouldSerializeAlpha(alpha, opts.alpha_mode, .Hex);
    const a: u8 = @intFromFloat(@round(clamp(0.0, skipNone(alpha), 1.0) * 255.0));

    const collapsible = opts.collapse_hex &&
        (r % 17 == 0) &&
        (g % 17 == 0) &&
        (b % 17 == 0) &&
        (!include_a || a % 17 == 0);

    out.writeByte('#');
    if (collapsible) {
        out.writeByte(hexCharLower(r / 17));
        out.writeByte(hexCharLower(g / 17));
        out.writeByte(hexCharLower(b / 17));
        if (include_a) out.writeByte(hexCharLower(a / 17));
    } else {
        out.writeByte(hexCharLower(r >> 4));
        out.writeByte(hexCharLower(r & 0x0F));
        out.writeByte(hexCharLower(g >> 4));
        out.writeByte(hexCharLower(g & 0x0F));
        out.writeByte(hexCharLower(b >> 4));
        out.writeByte(hexCharLower(b & 0x0F));
        if (include_a) {
            out.writeByte(hexCharLower(a >> 4));
            out.writeByte(hexCharLower(a & 0x0F));
        }
    }
}

fn writeAlphaPart(alpha: f64, opts: SerializeOptions, commas: bool, out: *BufAppend) {
    if (commas) {
        out.writeStr(", ");
    } else {
        out.writeStr(" / ");
    }
    if (opts.alpha_percent && !isNone(alpha)) {
        out.writeNum(alpha * 100.0, opts.precision, "%");
    } else {
        out.writeNum(alpha, opts.precision, "");
    }
}

fn targetSpaceForFormat(src_space: SpaceId, fmt: SerializeFormat): SpaceId {
    switch (fmt) {
        .Default, .ColorFunc => return src_space,
        .Hex, .Rgb, .Rgba, .Keyword => return .Srgb,
        .Hsl, .Hsla => return .Hsl,
        .Hwb => return .Hwb,
        .Lab => return .Lab,
        .Lch => return .Lch,
        .Oklab => return .Oklab,
        .Oklch => return .Oklch,
    }
}

/// Serialize a color `(space, coords, alpha)` into a caller-provided stack buffer.
pub fn serializeColorBuf(
    space: SpaceId,
    coords_in: Vec3,
    alpha: f64,
    opts: SerializeOptions,
    buf: []u8,
): []const u8 {
    let out = BufAppend{ buf: buf, len: 0 };

    // Determine effective format
    let fmt = opts.format;
    if (fmt == .Default) {
        switch (space) {
            .Srgb => fmt = .Rgb,
            .Hsl => fmt = .Hsl,
            .Hwb => fmt = .Hwb,
            .Lab => fmt = .Lab,
            .Lch => fmt = .Lch,
            .Oklab => fmt = .Oklab,
            .Oklch => fmt = .Oklch,
            else => fmt = .ColorFunc,
        }
    }

    const dst_space = targetSpaceForFormat(space, fmt);
    let coords = if (dst_space == space) coords_in else convertCoords(coords_in, space, dst_space);

    if (opts.in_gamut && !inGamutCoords(coords, dst_space, dst_space, 0.0)) {
        coords = toGamutCoords(coords, dst_space, GamutOptions{
            target_space: dst_space,
            method: opts.gamut_method,
        });
    }

    // Hex format
    if (fmt == .Hex) {
        serializeHexBuf(coords, alpha, opts, *out);
        return out.slice();
    }

    // Keyword format (falls back to hex if no exact match)
    if (fmt == .Keyword) {
        if (!isNone(alpha) && alpha == 0.0) {
            out.writeStr("transparent");
            return out.slice();
        }
        if (isNone(alpha) || alpha >= 1.0) {
            if (kw := findExactKeyword(coords)) {
                out.writeStr(kw);
                return out.slice();
            }
        }
        serializeHexBuf(coords, alpha, opts, *out);
        return out.slice();
    }

    const use_commas = opts.commas || fmt == .Rgba || fmt == .Hsla;
    const sep = if (use_commas) ", " else " ";
    const include_a = shouldSerializeAlpha(alpha, opts.alpha_mode, fmt);

    switch (fmt) {
        .Rgb, .Rgba => {
            out.writeStr(if (fmt == .Rgba) "rgba(" else "rgb(");
            if (use_commas) {
                out.writeNum(if (isNone(coords[0])) coords[0] else coords[0] * 255.0, opts.precision, "");
                out.writeStr(sep);
                out.writeNum(if (isNone(coords[1])) coords[1] else coords[1] * 255.0, opts.precision, "");
                out.writeStr(sep);
                out.writeNum(if (isNone(coords[2])) coords[2] else coords[2] * 255.0, opts.precision, "");
            } else {
                out.writeNum(if (isNone(coords[0])) coords[0] else coords[0] * 100.0, opts.precision, "%");
                out.writeStr(sep);
                out.writeNum(if (isNone(coords[1])) coords[1] else coords[1] * 100.0, opts.precision, "%");
                out.writeStr(sep);
                out.writeNum(if (isNone(coords[2])) coords[2] else coords[2] * 100.0, opts.precision, "%");
            }
            if (include_a) writeAlphaPart(alpha, opts, use_commas, *out);
            out.writeByte(')');
        },
        .Hsl, .Hsla => {
            out.writeStr(if (fmt == .Hsla) "hsla(" else "hsl(");
            out.writeNum(coords[0], opts.precision, "");
            out.writeStr(sep);
            out.writeNum(coords[1], opts.precision, "%");
            out.writeStr(sep);
            out.writeNum(coords[2], opts.precision, "%");
            if (include_a) writeAlphaPart(alpha, opts, use_commas, *out);
            out.writeByte(')');
        },
        .Hwb => {
            out.writeStr("hwb(");
            out.writeNum(coords[0], opts.precision, "");
            out.writeStr(" ");
            out.writeNum(coords[1], opts.precision, "%");
            out.writeStr(" ");
            out.writeNum(coords[2], opts.precision, "%");
            if (include_a) writeAlphaPart(alpha, opts, false, *out);
            out.writeByte(')');
        },
        .Lab => {
            out.writeStr("lab(");
            out.writeNum(coords[0], opts.precision, "%");
            out.writeStr(" ");
            out.writeNum(coords[1], opts.precision, "");
            out.writeStr(" ");
            out.writeNum(coords[2], opts.precision, "");
            if (include_a) writeAlphaPart(alpha, opts, false, *out);
            out.writeByte(')');
        },
        .Lch => {
            out.writeStr("lch(");
            out.writeNum(coords[0], opts.precision, "%");
            out.writeStr(" ");
            out.writeNum(coords[1], opts.precision, "");
            out.writeStr(" ");
            out.writeNum(coords[2], opts.precision, "");
            if (include_a) writeAlphaPart(alpha, opts, false, *out);
            out.writeByte(')');
        },
        .Oklab => {
            out.writeStr("oklab(");
            out.writeNum(if (isNone(coords[0])) coords[0] else coords[0] * 100.0, opts.precision, "%");
            out.writeStr(" ");
            out.writeNum(coords[1], opts.precision, "");
            out.writeStr(" ");
            out.writeNum(coords[2], opts.precision, "");
            if (include_a) writeAlphaPart(alpha, opts, false, *out);
            out.writeByte(')');
        },
        .Oklch => {
            out.writeStr("oklch(");
            out.writeNum(if (isNone(coords[0])) coords[0] else coords[0] * 100.0, opts.precision, "%");
            out.writeStr(" ");
            out.writeNum(coords[1], opts.precision, "");
            out.writeStr(" ");
            out.writeNum(coords[2], opts.precision, "");
            if (include_a) writeAlphaPart(alpha, opts, false, *out);
            out.writeByte(')');
        },
        else => {
            const info = getSpaceInfo(dst_space);
            out.writeStr("color(");
            out.writeStr(info.css_id);
            out.writeByte(' ');
            out.writeNum(coords[0], opts.precision, "");
            out.writeByte(' ');
            out.writeNum(coords[1], opts.precision, "");
            out.writeByte(' ');
            out.writeNum(coords[2], opts.precision, "");
            if (include_a) writeAlphaPart(alpha, opts, false, *out);
            out.writeByte(')');
        },
    }

    return out.slice();
}

/// Heap-allocating convenience wrapper for `serializeColorBuf`.
pub fn serializeColor(
    space: SpaceId,
    coords: Vec3,
    alpha: f64,
    opts: SerializeOptions,
    allocator: std.mem.Allocator,
): ([]u8)! {
    let tmp: [256]u8 = undefined;
    const s = serializeColorBuf(space, coords, alpha, opts, &tmp);
    return try unsafe { allocator.dupe(u8, s) };
}
