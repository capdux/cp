// Copyright Magic Len / byte-unit authors
// SPDX-License-Identifier: MIT
// Full Rust-compatible Display/Debug formatting & alignment for byte-unit@5.2.6

const std = @import("std");
import { FormatOptions } from "./common.cp";
import { Unit } from "./unit.cp";
import { Byte, AdjustedByte } from "./byte.cp";
import { Bit, AdjustedBit } from "./bit.cp";
import { Byte64, AdjustedByte64 } from "./byte64.cp";
import { Bit64, AdjustedBit64 } from "./bit64.cp";

/// Text alignment matching Rust `core::fmt::Alignment`.
pub enum Alignment {
    Left,
    Right,
    Center,
}

/// Full display formatting specification mirroring Rust `fmt::Formatter` options.
pub struct DisplaySpec {
    /// Alternate form (`#` flag): formats `Byte`/`Bit` with recoverable unit.
    pub alternate: bool,
    /// Optional decimal precision (`.N`).
    pub precision: usize?,
    /// Optional minimum field width.
    pub width: usize?,
    /// Padding alignment when `width` exceeds formatted length.
    pub alignment: Alignment,
    /// Fill byte used for width padding (default `' '`).
    pub fill: u8,
    /// Include space between number and unit (default `true`).
    pub space_before_unit: bool,

    pub static fn default(): DisplaySpec {
        return DisplaySpec {
            alternate: false,
            precision: null,
            width: null,
            alignment: Alignment.Right,
            fill: ' ',
            space_before_unit: true,
        };
    }

    pub static fn alternateSpec(precision: usize?): DisplaySpec {
        return DisplaySpec {
            alternate: true,
            precision: precision,
            width: null,
            alignment: Alignment.Right,
            fill: ' ',
            space_before_unit: true,
        };
    }

    pub static fn compact(precision: usize?): DisplaySpec {
        return DisplaySpec {
            alternate: true,
            precision: precision,
            width: null,
            alignment: Alignment.Right,
            fill: ' ',
            space_before_unit: false,
        };
    }

    pub fn toFormatOptions(): FormatOptions {
        return FormatOptions {
            alternate: _.alternate,
            precision: _.precision,
            space_before_unit: _.space_before_unit,
        };
    }
}

/// Pads `content` into `out` according to `spec.width`, `spec.alignment`, and `spec.fill`, returning written byte length.
pub fn padToBufLen(out: []u8, content: []const u8, spec: DisplaySpec): usize {
    const target_width = spec.width ?? content.len;
    if (content.len >= target_width) {
        if (content.len > out.len) return 0;
        @memcpy(out[0..content.len], content);
        return content.len;
    }
    if (target_width > out.len) return 0;

    const pad_total = target_width - content.len;
    let left_pad: usize = 0;
    let right_pad: usize = 0;
    switch (spec.alignment) {
        .Left => {
            left_pad = 0;
            right_pad = pad_total;
        },
        .Right => {
            left_pad = pad_total;
            right_pad = 0;
        },
        .Center => {
            left_pad = pad_total / 2;
            right_pad = pad_total - left_pad;
        },
    }

    for (i of 0..left_pad) {
        out[i] = spec.fill;
    }
    @memcpy(out[left_pad..(left_pad + content.len)], content);
    for (i of 0..right_pad) {
        out[left_pad + content.len + i] = spec.fill;
    }
    return target_width;
}

/// Pads `content` into `out` according to `spec.width`, `spec.alignment`, and `spec.fill`.
pub fn padToBuf(out: []u8, content: []const u8, spec: DisplaySpec): []const u8 {
    const n = padToBufLen(out, content, spec);
    return out[0..n];
}

/// Formats a `Byte` using full `DisplaySpec` (including width, alignment, and fill).
pub fn formatByte(buf: []u8, b: Byte, spec: DisplaySpec): []const u8 {
    let raw_buf: [128]u8 = undefined;
    const raw = b.formatWithOptions(&raw_buf, spec.toFormatOptions());
    const n = padToBufLen(buf, raw, spec);
    return buf[0..n];
}

/// Formats an `AdjustedByte` using full `DisplaySpec`.
pub fn formatAdjustedByte(buf: []u8, ab: AdjustedByte, spec: DisplaySpec): []const u8 {
    let raw_buf: [128]u8 = undefined;
    const raw = ab.formatWithOptions(&raw_buf, spec.toFormatOptions());
    const n = padToBufLen(buf, raw, spec);
    return buf[0..n];
}

/// Formats a `Bit` using full `DisplaySpec`.
pub fn formatBit(buf: []u8, b: Bit, spec: DisplaySpec): []const u8 {
    let raw_buf: [128]u8 = undefined;
    const raw = b.formatWithOptions(&raw_buf, spec.toFormatOptions());
    const n = padToBufLen(buf, raw, spec);
    return buf[0..n];
}

/// Formats an `AdjustedBit` using full `DisplaySpec`.
pub fn formatAdjustedBit(buf: []u8, ab: AdjustedBit, spec: DisplaySpec): []const u8 {
    let raw_buf: [128]u8 = undefined;
    const raw = ab.formatWithOptions(&raw_buf, spec.toFormatOptions());
    const n = padToBufLen(buf, raw, spec);
    return buf[0..n];
}

/// Formats a `Byte64` using full `DisplaySpec`.
pub fn formatByte64(buf: []u8, b: Byte64, spec: DisplaySpec): []const u8 {
    let raw_buf: [128]u8 = undefined;
    const raw = b.formatWithOptions(&raw_buf, spec.toFormatOptions());
    const n = padToBufLen(buf, raw, spec);
    return buf[0..n];
}

/// Formats an `AdjustedByte64` using full `DisplaySpec`.
pub fn formatAdjustedByte64(buf: []u8, ab: AdjustedByte64, spec: DisplaySpec): []const u8 {
    let raw_buf: [128]u8 = undefined;
    const raw = ab.formatWithOptions(&raw_buf, spec.toFormatOptions());
    const n = padToBufLen(buf, raw, spec);
    return buf[0..n];
}

/// Formats a `Bit64` using full `DisplaySpec`.
pub fn formatBit64(buf: []u8, b: Bit64, spec: DisplaySpec): []const u8 {
    let raw_buf: [128]u8 = undefined;
    const raw = b.formatWithOptions(&raw_buf, spec.toFormatOptions());
    const n = padToBufLen(buf, raw, spec);
    return buf[0..n];
}

/// Formats an `AdjustedBit64` using full `DisplaySpec`.
pub fn formatAdjustedBit64(buf: []u8, ab: AdjustedBit64, spec: DisplaySpec): []const u8 {
    let raw_buf: [128]u8 = undefined;
    const raw = ab.formatWithOptions(&raw_buf, spec.toFormatOptions());
    const n = padToBufLen(buf, raw, spec);
    return buf[0..n];
}

/// Formats a `Unit` using full `DisplaySpec`.
pub fn formatUnit(buf: []u8, u: Unit, spec: DisplaySpec): []const u8 {
    const n = padToBufLen(buf, u.asStr(), spec);
    return buf[0..n];
}

/// Allocates and returns a formatted `Byte` string.
pub fn allocFormatByte(allocator: std.mem.Allocator, b: Byte, spec: DisplaySpec): ![]u8 {
    let buf: [256]u8 = undefined;
    return try unsafe { allocator.dupe(u8, formatByte(&buf, b, spec)) };
}

/// Allocates and returns a formatted `AdjustedByte` string.
pub fn allocFormatAdjustedByte(allocator: std.mem.Allocator, ab: AdjustedByte, spec: DisplaySpec): ![]u8 {
    let buf: [256]u8 = undefined;
    return try unsafe { allocator.dupe(u8, formatAdjustedByte(&buf, ab, spec)) };
}

/// Allocates and returns a formatted `Bit` string.
pub fn allocFormatBit(allocator: std.mem.Allocator, b: Bit, spec: DisplaySpec): ![]u8 {
    let buf: [256]u8 = undefined;
    return try unsafe { allocator.dupe(u8, formatBit(&buf, b, spec)) };
}

/// Allocates and returns a formatted `AdjustedBit` string.
pub fn allocFormatAdjustedBit(allocator: std.mem.Allocator, ab: AdjustedBit, spec: DisplaySpec): ![]u8 {
    let buf: [256]u8 = undefined;
    return try unsafe { allocator.dupe(u8, formatAdjustedBit(&buf, ab, spec)) };
}
