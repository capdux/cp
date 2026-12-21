// Source: npm/pvutils@2.0.0 (https://github.com/PeculiarVentures/pvutils, MIT) | Upstream LOC: 258 -> CP LOC: 304 (117.8%)
// PKI/ASN.1 byte, hex, base64, UTC date, two's complement and buffer utilities.

const std = @import("std");
import { hexCharUpper } from "cap:ascii";
import { bytesEq } from "cap:bin";
import { Base64Variant, encodeAlloc, decodeAlloc } from "cap:base64";

pub struct ParamEntry {
    key: []const u8,
    value: []const u8,
}

pub struct BufferCheckState {
    err_msg: []const u8 = "",
}

/// Convert local timestamp (ms) + timezone offset (minutes) to UTC timestamp (ms).
pub fn getUTCDate(timestamp_ms: i64, tz_offset_minutes: i32): i64 {
    return timestamp_ms + (tz_offset_minutes as i64) * 60000;
}

/// Retrieve named parameter value or fall back to default_value.
pub fn getParametersValue(params: []const ParamEntry, name: []const u8, default_value: []const u8): []const u8 {
    for (i of 0..params.len) {
        if (bytesEq(params[i].key, name)) {
            return params[i].value;
        }
    }
    return default_value;
}

/// Format a byte buffer slice into uppercase hex codes, optionally space-separated.
pub fn bufferToHexCodes(
    alloc: std.mem.Allocator,
    input: []const u8,
    offset: usize,
    length: usize?,
    insert_space: bool,
): ![]u8 {
    if (offset >= input.len) return try unsafe { alloc.alloc(u8, 0) };
    const avail = input.len - offset;
    const slice_len = if (l := length) @min(l, avail) else avail;
    if (slice_len == 0) return try unsafe { alloc.alloc(u8, 0) };

    const out_len = if (insert_space) slice_len * 3 - 1 else slice_len * 2;
    let out = try unsafe { alloc.alloc(u8, out_len) };
    let pos: usize = 0;
    for (i of 0..slice_len) {
        const b = input[offset + i];
        out[pos] = hexCharUpper(b >> 4);
        out[pos + 1] = hexCharUpper(b & 0x0F);
        pos += 2;
        if (insert_space && i + 1 < slice_len) {
            out[pos] = ' ';
            pos += 1;
        }
    }
    return out;
}

/// Validate input buffer slice parameters, recording diagnostic error message on failure.
pub fn checkBufferParams(
    state: *BufferCheckState,
    input: []const u8,
    input_offset: isize,
    input_length: isize,
): bool {
    if (input.len == 0) {
        state.err_msg = "Wrong parameter: inputBuffer has zero length";
        return false;
    }
    if (input_offset < 0) {
        state.err_msg = "Wrong parameter: inputOffset less than zero";
        return false;
    }
    if (input_length < 0) {
        state.err_msg = "Wrong parameter: inputLength less than zero";
        return false;
    }
    const total: isize = input.len as isize;
    if (total - input_offset - input_length < 0) {
        state.err_msg = "End of input reached before message was fully decoded (inconsistent offset and length values)";
        return false;
    }
    state.err_msg = "";
    return true;
}

/// Convert a big-endian byte sequence in base `2^input_base` to an unsigned integer.
pub fn utilFromBase(input: []const u8, input_base: u6): u64 {
    if (input.len == 0) return 0;
    if (input.len == 1) return input[0] as u64;
    let result: u64 = 0;
    for (i of 0..input.len) {
        result = (result << input_base) + (input[i] as u64);
    }
    return result;
}

/// Convert an integer into a big-endian byte array in base `2^base` with optional reserved length.
pub fn utilToBase(alloc: std.mem.Allocator, value: u64, base: u6, reserved: isize): ![]u8 {
    let internal_value = value;
    const step: u64 = (1 as u64) << base;
    let biggest: u64 = step;
    for (i of 1..8) {
        if (value < biggest) {
            let result_len: usize = 0;
            if (reserved < 0) {
                result_len = @intCast(i);
            } else {
                const res_u: usize = reserved as usize;
                if (res_u < i) return try unsafe { alloc.alloc(u8, 0) };
                result_len = res_u;
            }
            let ret = try unsafe { alloc.alloc(u8, result_len) };
            @memset(ret, 0);
            let j: usize = @intCast(i);
            while (j > 0) {
                j -= 1;
                const shift: u6 = (j * (base as usize)) as u6;
                const basis: u64 = (1 as u64) << shift;
                const digit = internal_value / basis;
                ret[result_len - j - 1] = digit as u8;
                internal_value -= digit * basis;
            }
            return ret;
        }
        if (biggest > std.math.maxInt(u64) / step) break;
        biggest *= step;
    }
    return try unsafe { alloc.alloc(u8, 0) };
}

/// Concatenate multiple byte buffers into a single newly allocated buffer.
pub fn utilConcatBuf(alloc: std.mem.Allocator, buffers: []const []const u8): ![]u8 {
    let total: usize = 0;
    for (i of 0..buffers.len) total += buffers[i].len;
    let out = try unsafe { alloc.alloc(u8, total) };
    let pos: usize = 0;
    for (i of 0..buffers.len) {
        const b = buffers[i];
        @memcpy(out[pos .. pos + b.len], b);
        pos += b.len;
    }
    return out;
}

/// Concatenate multiple byte views (alias of utilConcatBuf for Uint8Array views).
pub fn utilConcatView(alloc: std.mem.Allocator, views: []const []const u8): ![]u8 {
    return try utilConcatBuf(alloc, views);
}

/// Decode a big-endian two's complement ASN.1 integer buffer into a signed i64.
pub fn utilDecodeTC(
    alloc: std.mem.Allocator,
    value_hex: []const u8,
    warnings: *std.ArrayList([]const u8),
): !i64 {
    if (value_hex.len == 0) return 0;
    if (value_hex.len >= 2) {
        const cond1 = value_hex[0] == 0xFF && (value_hex[1] & 0x80) != 0;
        const cond2 = value_hex[0] == 0x00 && (value_hex[1] & 0x80) == 0;
        if (cond1 || cond2) {
            try warnings.append(alloc, "Needlessly long format");
        }
    }
    let big_buf = try unsafe { alloc.alloc(u8, value_hex.len) };
    defer { unsafe { alloc.free(big_buf); } }
    @memset(big_buf, 0);
    big_buf[0] = value_hex[0] & 0x80;
    const big_val: i64 = utilFromBase(big_buf, 8) as i64;

    let small_buf = try unsafe { alloc.dupe(u8, value_hex) };
    defer { unsafe { alloc.free(small_buf); } }
    small_buf[0] &= 0x7F;
    const small_val: i64 = utilFromBase(small_buf, 8) as i64;
    return small_val - big_val;
}

/// Encode a signed integer into minimal big-endian two's complement ASN.1 bytes.
pub fn utilEncodeTC(alloc: std.mem.Allocator, value: i64): ![]u8 {
    const mod_val: u64 = if (value < 0) (@as(u64, @intCast(-value))) else (@as(u64, @intCast(value)));
    let big_int: u64 = 128;
    for (i of 1..8) {
        if (mod_val <= big_int) {
            if (value < 0) {
                let ret = try utilToBase(alloc, big_int - mod_val, 8, i as isize);
                if (ret.len > 0) ret[0] |= 0x80;
                return ret;
            }
            const ret = try utilToBase(alloc, mod_val, 8, i as isize);
            if (ret.len > 0 && (ret[0] & 0x80) != 0) {
                let padded = try unsafe { alloc.alloc(u8, ret.len + 1) };
                padded[0] = 0;
                @memcpy(padded[1..], ret);
                unsafe { alloc.free(ret); }
                return padded;
            }
            return ret;
        }
        big_int *= 256;
    }
    return try unsafe { alloc.alloc(u8, 0) };
}

/// Compare two byte buffers for exact equality.
pub fn isEqualBuffer(a: []const u8, b: []const u8): bool {
    return bytesEq(a, b);
}

/// Left-pad an unsigned decimal integer with leading '0' characters to `full_length`.
pub fn padNumber(alloc: std.mem.Allocator, input_number: u64, full_length: usize): ![]u8 {
    const s = try std.fmt.allocPrint(alloc, "{d}", .{input_number});
    defer { unsafe { alloc.free(s); } }
    if (full_length < s.len) return try unsafe { alloc.alloc(u8, 0) };
    let out = try unsafe { alloc.alloc(u8, full_length) };
    const pad_len = full_length - s.len;
    @memset(out[0..pad_len], '0');
    @memcpy(out[pad_len..], s);
    return out;
}

/// Encode bytes to Base64 or Base64Url with optional padding and leading-zero stripping.
pub fn toBase64(
    alloc: std.mem.Allocator,
    input: []const u8,
    use_url_template: bool,
    skip_padding: bool,
    skip_leading_zeros: bool,
): ![]u8 {
    let slice = input;
    if (skip_leading_zeros) {
        let non_zero: usize = 0;
        for (i of 0..input.len) {
            if (input[i] != 0) {
                non_zero = i;
                break;
            }
        }
        slice = input[non_zero..];
    }
    const variant: Base64Variant = if (use_url_template)
        (if (skip_padding) .UrlSafeNoPad else .UrlSafe)
    else
        (if (skip_padding) .StandardNoPad else .Standard);
    return try encodeAlloc(alloc, slice, variant);
}

/// Decode Base64 or Base64Url string to bytes with optional trailing-zero trimming.
pub fn fromBase64(
    alloc: std.mem.Allocator,
    input: []const u8,
    use_url_template: bool,
    cut_tail_zeros: bool,
): ![]u8 {
    const has_pad = input.len > 0 && input[input.len - 1] == '=';
    const variant: Base64Variant = if (use_url_template)
        (if (has_pad) .UrlSafe else .UrlSafeNoPad)
    else
        (if (has_pad) .Standard else .StandardNoPad);
    const decoded = try decodeAlloc(alloc, input, variant);
    if (!cut_tail_zeros) return decoded;
    defer { unsafe { alloc.free(decoded); } }
    let end: usize = decoded.len;
    while (end > 0 && decoded[end - 1] == 0) end -= 1;
    return try unsafe { alloc.dupe(u8, decoded[0..end]) };
}

/// Copy byte buffer into a string slice (1:1 byte-preserving).
pub fn arrayBufferToString(alloc: std.mem.Allocator, buffer: []const u8): ![]u8 {
    return try unsafe { alloc.dupe(u8, buffer) };
}

/// Copy string slice into a byte buffer (1:1 byte-preserving).
pub fn stringToArrayBuffer(alloc: std.mem.Allocator, str: []const u8): ![]u8 {
    return try unsafe { alloc.dupe(u8, str) };
}

/// Compute nearest exponent k such that 2^k approximates `length`.
pub fn nearestPowerOf2(length: usize): usize {
    if (length <= 1) return 0;
    const base = @log(length as f64) / @log(2.0);
    return @intFromFloat(@round(base));
}

/// Remove entries whose keys appear in `props`.
pub fn clearProps(entries: *std.ArrayList(ParamEntry), props: []const []const u8) {
    let i: usize = 0;
    while (i < entries.items.len) {
        let matched = false;
        for (p of 0..props.len) {
            if (bytesEq(entries.items[i].key, props[p])) {
                matched = true;
                break;
            }
        }
        if (matched) {
            * = entries.orderedRemove(i);
        } else {
            i += 1;
        }
    }
}
