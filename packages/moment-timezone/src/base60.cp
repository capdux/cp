// Base60 packing/unpacking, name normalization, and array conversion utilities
// Ported from moment-timezone.js and moment-timezone-utils.js (v0.6.6)

const std = @import("std");
import { toLowerByte, toUpperByte } from "cap:ascii";

pub const BASE60_ALPHABET: string = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWX";
pub const PACK_EPSILON: f64 = 0.000001;
pub const INF_UNTIL_MS: f64 = std.math.inf(f64);

pub err TzError {
    InvalidBase60,
    InvalidPackedZone,
    MissingName,
    MissingAbbrs,
    MissingUntils,
    MissingOffsets,
    MismatchedArrayLengths,
    ZoneNotFound,
    InvalidDateTime,
    OutOfMemory,
}

/// Convert an ASCII character code from Moment Timezone base60 alphabet to 0..59.
pub fn charCodeToInt(char_code: u8): i32 {
    if (char_code > 96) return @as(i32, char_code) - 87;
    if (char_code > 64) return @as(i32, char_code) - 29;
    return @as(i32, char_code) - 48;
}

/// Decode a base60-encoded signed floating-point number string.
pub fn unpackBase60(input: string): f64 {
    if (input.len == 0) return 0.0;
    let dot_idx: usize = input.len;
    let scan: usize = 0;
    while (scan < input.len) : (scan += 1) {
        if (input[scan] == '.') {
            dot_idx = scan;
            break;
        }
    }
    const whole = input[0 .. dot_idx];
    const fractional: string = if (dot_idx < input.len) input[dot_idx + 1 ..] else "";

    let i: usize = 0;
    let sign: f64 = 1.0;
    if (input[0] == '-') {
        i = 1;
        sign = -1.0;
    }

    let out: f64 = 0.0;
    while (i < whole.len) : (i += 1) {
        out = 60.0 * out + @as(f64, @floatFromInt(charCodeToInt(whole[i])));
    }

    let multiplier: f64 = 1.0;
    let fi: usize = 0;
    while (fi < fractional.len) : (fi += 1) {
        multiplier = multiplier / 60.0;
        out += @as(f64, @floatFromInt(charCodeToInt(fractional[fi]))) * multiplier;
    }
    return out * sign;
}

/// Encode the fractional part of a number in base60 up to `precision` digits.
pub fn packBase60Fraction(allocator: std.mem.Allocator, fraction_in: f64, precision_in: i32): ([]u8)! {
    let buffer = std.ArrayList(u8).empty;
    defer buffer.deinit(allocator);
    let output = std.ArrayList(u8).empty;
    errdefer output.deinit(allocator);

    try buffer.append(allocator, '.');
    let fraction = fraction_in;
    let precision = precision_in;
    while (precision > 0) {
        precision -= 1;
        fraction *= 60.0;
        let current_i = @as(i64, @intFromFloat(@floor(fraction + PACK_EPSILON)));
        if (current_i < 0) current_i = 0;
        if (current_i > 59) current_i = 59;
        try buffer.append(allocator, BASE60_ALPHABET[@as(usize, @intCast(current_i))]);
        fraction -= @as(f64, @floatFromInt(current_i));
        if (current_i != 0) {
            try output.appendSlice(allocator, buffer.items);
            buffer.clearRetainingCapacity();
        }
    }
    return output.toOwnedSlice(allocator);
}

/// Encode a signed floating-point number into Moment Timezone base60 string.
pub fn packBase60(allocator: std.mem.Allocator, number: f64, precision_in: i32): ([]u8)! {
    let clamped_prec = precision_in;
    if (clamped_prec < 0) clamped_prec = 0;
    if (clamped_prec > 10) clamped_prec = 10;

    const absolute = @abs(number);
    const whole_f = @floor(absolute);
    let whole: u64 = @as(u64, @intFromFloat(whole_f));
    const frac_slice = try packBase60Fraction(allocator, absolute - whole_f, clamped_prec);
    defer allocator.free(frac_slice);

    let rev = std.ArrayList(u8).empty;
    defer rev.deinit(allocator);
    while (whole > 0) {
        try rev.append(allocator, BASE60_ALPHABET[@as(usize, @intCast(whole % 60))]);
        whole = whole / 60;
    }

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    if (number < 0.0 && (rev.items.len > 0 || frac_slice.len > 0)) {
        try out.append(allocator, '-');
    }
    let k: usize = rev.items.len;
    while (k > 0) {
        k -= 1;
        try out.append(allocator, rev.items[k]);
    }
    if (frac_slice.len > 0) try out.appendSlice(allocator, frac_slice);
    if (out.items.len == 0) try out.append(allocator, '0');
    return out.toOwnedSlice(allocator);
}

/// Decode space-separated base60 numbers into an owned f64 slice.
pub fn decodeBase60SpaceList(allocator: std.mem.Allocator, text: string): ([]f64)! {
    let out = std.ArrayList(f64).empty;
    errdefer out.deinit(allocator);
    if (text.len == 0) return out.toOwnedSlice(allocator);
    let start: usize = 0;
    let i: usize = 0;
    while (i <= text.len) : (i += 1) {
        if (i == text.len || text[i] == ' ') {
            try out.append(allocator, unpackBase60(text[start .. i]));
            start = i + 1;
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Convert cumulative minute deltas to millisecond epoch timestamps, ending with +Inf.
pub fn intToUntil(allocator: std.mem.Allocator, deltas: []const f64, length: usize): ([]f64)! {
    let out = try allocator.alloc(f64, length);
    if (length == 0) return out;
    let prev: f64 = 0.0;
    let i: usize = 0;
    while (i < length) : (i += 1) {
        if (i == length - 1) {
            out[i] = INF_UNTIL_MS;
        } else {
            const delta_min: f64 = if (i < deltas.len) deltas[i] else 0.0;
            const next_val = @round(prev + delta_min * 60000.0);
            out[i] = next_val;
            prev = next_val;
        }
    }
    return out;
}

/// Normalize a timezone name to lowercase with '/' replaced by '_'.
pub fn normalizeName(allocator: std.mem.Allocator, name: string): ([]u8)! {
    let out = try allocator.alloc(u8, name.len);
    let i: usize = 0;
    while (i < name.len) : (i += 1) {
        out[i] = if (name[i] == '/') '_' else toLowerByte(name[i]);
    }
    return out;
}

/// Convert an ASCII string to uppercase (ISO 3166 country codes).
pub fn toUpperCopy(allocator: std.mem.Allocator, text: string): ([]u8)! {
    let out = try allocator.alloc(u8, text.len);
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        out[i] = toUpperByte(text[i]);
    }
    return out;
}

/// Parse an integer or scientific-notation population field (e.g. "21e6").
pub fn parsePopulation(text: string): i64 {
    if (text.len == 0) return 0;
    const parsed = std.fmt.parseFloat(f64, text) catch return 0;
    if (!std.math.isFinite(parsed)) return 0;
    return @as(i64, @intFromFloat(parsed));
}

/// Pack a population count using moment-timezone compact scientific notation.
pub fn packPopulation(allocator: std.mem.Allocator, number: i64): ([]u8)! {
    if (number <= 0) return try allocator.dupe(u8, "");
    if (number < 1000) return try std.fmt.allocPrint(allocator, "{d}", .{ number });
    let digits_buf: [32]u8 = undefined;
    const digits = std.fmt.bufPrint(&digits_buf, "{d}", .{ number }) catch return try allocator.dupe(u8, "");
    if (digits.len <= 2) return try allocator.dupe(u8, digits);
    const exponent = digits.len - 2;
    let divisor: f64 = 1.0;
    let e: usize = 0;
    while (e < exponent) : (e += 1) divisor *= 10.0;
    const precision = @as(i64, @intFromFloat(@round(@as(f64, @floatFromInt(number)) / divisor)));
    return try std.fmt.allocPrint(allocator, "{d}e{d}", .{ precision, exponent });
}

/// Extract only ASCII uppercase letters A-Z from a string.
pub fn extractUpperLetters(allocator: std.mem.Allocator, text: string): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    for (c of text) {
        if (c >= 'A' && c <= 'Z') try out.append(allocator, c);
    }
    return out.toOwnedSlice(allocator);
}
