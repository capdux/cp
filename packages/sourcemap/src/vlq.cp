// Base64-VLQ encoder/decoder for SourceMap v3 mappings and rangeMappings.
const std = @import("std");
import { SourceMapError } from "./errors.cp";

const B64_ENCODE: []const u8 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

const B64_INVALID: u8 = 0xFF;

fn makeDecodeTable(): [256]u8 {
    let tbl: [256]u8 = [B64_INVALID; 256];
    for (i of 0..64) {
        tbl[@as(usize, B64_ENCODE[i])] = @as(u8, @intCast(i));
    }
    return tbl;
}

const B64_DECODE: [256]u8 = makeDecodeTable();

/// Decodes a single Base64 character into its 6-bit value (`0..63`), or `error.InvalidBase64`.
pub fn decodeBase64Digit(b: u8): u8! {
    const v = B64_DECODE[@as(usize, b)];
    if (v == B64_INVALID) return error.InvalidBase64;
    return v;
}

/// Encodes a single signed 64-bit integer as Base64-VLQ and appends it to `out`.
pub fn encodeVlq(allocator: std.mem.Allocator, out: *std.ArrayList(u8), num: i64)! {
    let unsigned_val: u64 = if (num < 0)
        (@as(u64, @intCast(-num)) << 1) | 1
    else
        @as(u64, @intCast(num)) << 1;

    while (true) {
        let digit: u8 = @as(u8, @intCast(unsigned_val & 0x1F));
        unsigned_val >>= 5;
        if (unsigned_val > 0) {
            digit |= 0x20; // continuation bit
        }
        try out.append(allocator, B64_ENCODE[@as(usize, digit)]);
        if (unsigned_val == 0) break;
    }
}

/// Encodes a slice of signed VLQ fields into `out`.
pub fn encodeVlqSegment(allocator: std.mem.Allocator, out: *std.ArrayList(u8), values: []const i64)! {
    for (i of 0..values.len) {
        try encodeVlq(allocator, out, values[i]);
    }
}

/// Decodes a single VLQ segment (e.g. `"AAAA"` or `"AACKA"`) into `dst`, clearing `dst` first.
/// Returns the number of decoded values, or `error.VlqNoValues` / `error.VlqLeftover` / `error.VlqOverflow`.
pub fn parseVlqSegmentInto(
    allocator: std.mem.Allocator,
    segment: []const u8,
    dst: *std.ArrayList(i64),
): usize! {
    dst.clearRetainingCapacity();
    let cur: i64 = 0;
    let shift: u6 = 0;
    let continuation = false;

    for (i of 0..segment.len) {
        const digit = try decodeBase64Digit(segment[i]);
        continuation = (digit & 0x20) != 0;
        const low: i64 = @as(i64, digit & 0x1F);

        if (shift >= 60) return error.VlqOverflow;
        cur += low << shift;
        if (continuation) {
            shift += 5;
        } else {
            const is_neg = (cur & 1) != 0;
            const mag = cur >> 1;
            const signed_val: i64 = if (is_neg) -mag else mag;
            try dst.append(allocator, signed_val);
            cur = 0;
            shift = 0;
        }
    }

    if (continuation or cur != 0 or shift != 0) {
        return error.VlqLeftover;
    }
    if (dst.items.len == 0) {
        return error.VlqNoValues;
    }
    return dst.items.len;
}

/// Decodes a single VLQ segment into a newly allocated `[]i64`.
pub fn parseVlqSegment(allocator: std.mem.Allocator, segment: []const u8): ([]i64)! {
    let list = std.ArrayList(i64).empty;
    errdefer list.deinit(allocator);
    * = try parseVlqSegmentInto(allocator, segment, &list);
    return list.toOwnedSlice(allocator);
}

/// Decodes an unsigned VLQ stream (used by SourceMap v3 `rangeMappings` indices).
pub fn parseUnsignedVlqList(allocator: std.mem.Allocator, input: []const u8): ([]u32)! {
    let out = std.ArrayList(u32).empty;
    errdefer out.deinit(allocator);
    if (input.len == 0) return out.toOwnedSlice(allocator);

    let cur: u64 = 0;
    let shift: u6 = 0;
    let continuation = false;
    for (i of 0..input.len) {
        const digit = try decodeBase64Digit(input[i]);
        continuation = (digit & 0x20) != 0;
        const low: u64 = @as(u64, digit & 0x1F);
        if (shift >= 60) return error.VlqOverflow;
        cur |= low << shift;
        if (continuation) {
            shift += 5;
        } else {
            if (cur > std.math.maxInt(u32)) return error.VlqOverflow;
            try out.append(allocator, @as(u32, @intCast(cur)));
            cur = 0;
            shift = 0;
        }
    }
    if (continuation or cur != 0 or shift != 0) return error.VlqLeftover;
    return out.toOwnedSlice(allocator);
}

/// Encodes a slice of unsigned 32-bit integers as unsigned Base64-VLQ.
pub fn encodeUnsignedVlqList(allocator: std.mem.Allocator, out: *std.ArrayList(u8), values: []const u32)! {
    for (i of 0..values.len) {
        let v: u64 = @as(u64, values[i]);
        while (true) {
            let digit: u8 = @as(u8, @intCast(v & 0x1F));
            v >>= 5;
            if (v > 0) digit |= 0x20;
            try out.append(allocator, B64_ENCODE[@as(usize, digit)]);
            if (v == 0) break;
        }
    }
}
