// Source: crates.io/base-x@0.3.0 (https://github.com/OrKoN/base-x-rs, MIT) | Upstream LOC: 476 -> CP LOC: 454 (95.4%)
// Encode and decode any base alphabet. Ported 1:1 from Rust `base-x` 0.3.0 to pure CP.
const std = @import("std");

/// Error returned when decoding an input string or validating a base-x alphabet fails.
pub error BaseXError {
    DecodeError,
    AlphabetTooShort,
    DuplicateAlphabetChar,
    NonAsciiAlphabet,
    InvalidUtf8,
}

/// Error value type mirroring Rust `base_x::DecodeError`.
pub struct DecodeError {
    pub static fn message(): []const u8 {
        return "Failed to decode the given data";
    }

    pub fn display(allocator: std.mem.Allocator): ![]u8 {
        return allocator.dupe(u8, DecodeError.message());
    }
}

/// Check whether all bytes in a slice are 7-bit ASCII (< 0x80).
pub fn isAscii(bytes: []const u8): bool {
    for (b of bytes) {
        if (b >= 0x80) {
            return false;
        }
    }
    return true;
}

/// Check that every byte value in `alphabet` is unique.
pub fn validateUniqueBytes(alphabet: []const u8): !void {
    let seen: [256]bool = [false; 256];
    for (b of alphabet) {
        const idx = @as(usize, @intCast(b));
        if (seen[idx]) {
            return BaseXError.DuplicateAlphabetChar;
        }
        seen[idx] = true;
    }
}

/// Check that every Unicode codepoint (`u21`) in `alphabet` is unique.
pub fn validateUniqueChars(alphabet: []const u21): !void {
    for (i of 0..alphabet.len) {
        for (j of (i + 1)..alphabet.len) {
            if (alphabet[i] == alphabet[j]) {
                return BaseXError.DuplicateAlphabetChar;
            }
        }
    }
}

/// Decode a UTF-8 byte slice into an owned slice of Unicode scalar values (`u21`).
fn utf8ToCodepoints(allocator: std.mem.Allocator, s: []const u8): ![]u21 {
    let list = std.ArrayList(u21).empty;
    errdefer list.deinit(allocator);
    let i: usize = 0;
    while (i < s.len) {
        const seq_len = std.unicode.utf8ByteSequenceLength(s[i]) catch return BaseXError.InvalidUtf8;
        if (i + seq_len > s.len) {
            return BaseXError.InvalidUtf8;
        }
        const cp = std.unicode.utf8Decode(s[i..(i + seq_len)]) catch return BaseXError.InvalidUtf8;
        try list.append(allocator, cp);
        i += seq_len;
    }
    return list.toOwnedSlice(allocator);
}

/// Encode a slice of Unicode codepoints (`u21`) in reverse order into a UTF-8 string.
fn codepointsRevToUtf8(allocator: std.mem.Allocator, cps: []const u21): ![]u8 {
    let list = std.ArrayList(u8).empty;
    errdefer list.deinit(allocator);
    let i: usize = cps.len;
    while (i > 0) {
        i -= 1;
        let buf: [4]u8 = [0; 4];
        const n = std.unicode.utf8Encode(cps[i], &buf) catch return BaseXError.InvalidUtf8;
        try list.appendSlice(allocator, buf[0..n]);
    }
    return list.toOwnedSlice(allocator);
}

/// Arbitrary-precision unsigned integer represented as big-endian `u32` chunks.
pub struct BigUint {
    pub chunks: std.ArrayList(u32),
    pub allocator: std.mem.Allocator,

    pub static fn withCapacity(allocator: std.mem.Allocator, capacity: usize): !BigUint {
        let chunks = std.ArrayList(u32).empty;
        errdefer chunks.deinit(allocator);
        if (capacity > 0) {
            try chunks.ensureTotalCapacity(allocator, capacity);
        }
        try chunks.append(allocator, 0);
        return BigUint {
            chunks: chunks,
            allocator: allocator,
        };
    }

    pub static fn fromChunks(allocator: std.mem.Allocator, src: []const u32): !BigUint {
        let chunks = std.ArrayList(u32).empty;
        errdefer chunks.deinit(allocator);
        try chunks.appendSlice(allocator, src);
        return BigUint {
            chunks: chunks,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.chunks.deinit(_.allocator);
    }

    /// Divide self by `divider` in place and return the remainder.
    pub fn divMod(*_, divider: u32): u32 {
        let carry: u64 = 0;
        const div64 = @as(u64, divider);
        let items = _.chunks.items;
        for (i of 0..items.len) {
            carry = (carry << 32) | @as(u64, items[i]);
            items[i] = @as(u32, @intCast(carry / div64));
            carry = carry % div64;
        }
        if (_.chunks.items.len > 0 && _.chunks.items[0] == 0) {
            * = _.chunks.orderedRemove(0);
        }
        return @as(u32, @intCast(carry));
    }

    /// Multiply self by `multiplicator` and add `addition` in a single pass.
    pub fn mulAdd(*_, multiplicator: u32, addition: u32): !void {
        let carry: u64 = 0;
        const mult64 = @as(u64, multiplicator);
        const add64 = @as(u64, addition);
        let items = _.chunks.items;
        if (items.len > 0) {
            let idx: usize = items.len - 1;
            carry = @as(u64, items[idx]) * mult64 + add64;
            items[idx] = @as(u32, @truncate(carry));
            carry = carry >> 32;
            while (idx > 0) {
                idx -= 1;
                carry += @as(u64, items[idx]) * mult64;
                items[idx] = @as(u32, @truncate(carry));
                carry = carry >> 32;
            }
        }
        if (carry > 0) {
            try _.chunks.insert(_.allocator, 0, @as(u32, @truncate(carry)));
        }
    }

    /// Check if all chunks are zero.
    pub fn isZero(): bool {
        for (c of _.chunks.items) {
            if (c != 0) {
                return false;
            }
        }
        return true;
    }

    /// Convert to a big-endian byte slice, stripping leading zero bytes.
    pub fn toBytesBe(allocator: std.mem.Allocator): ![]u8 {
        let skip: usize = 0;
        for (chunk of _.chunks.items) {
            if (chunk != 0) {
                skip += @as(usize, @intCast(@clz(chunk))) / 8;
                break;
            }
            skip += 4;
        }
        const total_bytes = _.chunks.items.len * 4;
        if (skip >= total_bytes) {
            return allocator.alloc(u8, 0);
        }
        let out = try allocator.alloc(u8, total_bytes - skip);
        let out_idx: usize = 0;
        let byte_pos: usize = 0;
        for (c of _.chunks.items) {
            const chunk_bytes: [4]u8 = [
                @as(u8, @truncate(c >> 24)),
                @as(u8, @truncate(c >> 16)),
                @as(u8, @truncate(c >> 8)),
                @as(u8, @truncate(c)),
            ];
            for (k of 0..4) {
                if (byte_pos >= skip) {
                    out[out_idx] = chunk_bytes[k];
                    out_idx += 1;
                }
                byte_pos += 1;
            }
        }
        return out;
    }

    /// Construct a `BigUint` from an arbitrary big-endian byte slice.
    pub static fn fromBytesBe(allocator: std.mem.Allocator, bytes: []const u8): !BigUint {
        const modulo = bytes.len % 4;
        const chunk_len = bytes.len / 4 + (if (modulo > 0) @as(usize, 1) else @as(usize, 0));
        let chunks = std.ArrayList(u32).empty;
        errdefer chunks.deinit(allocator);
        try chunks.ensureTotalCapacity(allocator, chunk_len);
        let pos: usize = 0;
        if (modulo > 0) {
            let first: u32 = 0;
            for (k of 0..modulo) {
                * = k;
                first = (first << 8) | @as(u32, bytes[pos]);
                pos += 1;
            }
            try chunks.append(allocator, first);
        }
        while (pos < bytes.len) {
            const val: u32 = (@as(u32, bytes[pos]) << 24)
                | (@as(u32, bytes[pos + 1]) << 16)
                | (@as(u32, bytes[pos + 2]) << 8)
                | @as(u32, bytes[pos + 3]);
            try chunks.append(allocator, val);
            pos += 4;
        }
        return BigUint {
            chunks: chunks,
            allocator: allocator,
        };
    }
}

fn powU32(base: u32, exp: u32): u32 {
    let result: u32 = 1;
    for (i of 0..exp) {
        * = i;
        result *= base;
    }
    return result;
}

/// Core generic encoder returning digits in reverse order for both `u8` and `u21` alphabets.
fn encodeRawGeneric(comptime T: type, allocator: std.mem.Allocator, alpha: []const T, input: []const u8): ![]T {
    if (input.len == 0) {
        return allocator.alloc(T, 0);
    }
    const base = @as(u32, @intCast(alpha.len));
    if (base < 2) {
        return BaseXError.AlphabetTooShort;
    }

    let big = try BigUint.fromBytesBe(allocator, input);
    defer big.deinit();

    let out = std.ArrayList(T).empty;
    errdefer out.deinit(allocator);
    try out.ensureTotalCapacity(allocator, input.len);

    const bits: u32 = 32 - @as(u32, @intCast(@clz(base)));
    const big_pow: u32 = 32 / bits;
    const big_base: u32 = powU32(base, big_pow);

    while (true) {
        let big_rem = big.divMod(big_base);
        if (big.isZero()) {
            while (true) {
                try out.append(allocator, alpha[@as(usize, @intCast(big_rem % base))]);
                big_rem /= base;
                if (big_rem == 0) {
                    break;
                }
            }
            break;
        }
        for (p of 0..big_pow) {
            * = p;
            try out.append(allocator, alpha[@as(usize, @intCast(big_rem % base))]);
            big_rem /= base;
        }
    }

    let leader_idx: usize = 0;
    while (leader_idx + 1 < input.len && input[leader_idx] == 0) {
        try out.append(allocator, alpha[0]);
        leader_idx += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Core encoder for ASCII byte alphabets (returns digits in reverse order).
pub fn encodeRawBytes(allocator: std.mem.Allocator, alpha: []const u8, input: []const u8): ![]u8 {
    return encodeRawGeneric(u8, allocator, alpha, input);
}

/// Core encoder for Unicode codepoint alphabets (returns codepoints in reverse order).
pub fn encodeRawChars(allocator: std.mem.Allocator, alpha: []const u21, input: []const u8): ![]u21 {
    return encodeRawGeneric(u21, allocator, alpha, input);
}

fn finalizeDecoded(allocator: std.mem.Allocator, big: *BigUint, leaders: usize): ![]u8 {
    const raw_bytes = try big.toBytesBe(allocator);
    defer allocator.free(raw_bytes);
    let result = try allocator.alloc(u8, leaders + raw_bytes.len);
    @memset(result[0..leaders], 0);
    @memcpy(result[leaders..], raw_bytes);
    return result;
}

/// Fast ASCII byte decoder using a 256-entry lookup table.
pub struct U8Decoder {
    pub alphabet: []const u8,
    pub lookup: [256]u8,

    pub static fn new(alphabet: []const u8): U8Decoder {
        let lookup: [256]u8 = [0xFF; 256];
        for (i of 0..alphabet.len) {
            lookup[@as(usize, @intCast(alphabet[i]))] = @as(u8, @intCast(i));
        }
        return U8Decoder {
            alphabet: alphabet,
            lookup: lookup,
        };
    }

    pub fn carry(c: u8): u32? {
        const idx = _.lookup[@as(usize, @intCast(c))];
        if (idx == 0xFF) {
            return null;
        }
        return @as(u32, idx);
    }

    pub fn decode(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
        if (input.len == 0) {
            return allocator.alloc(u8, 0);
        }
        const base = @as(u32, @intCast(_.alphabet.len));
        if (base == 0) {
            return BaseXError.DecodeError;
        }

        let big = try BigUint.withCapacity(allocator, 4);
        defer big.deinit();
        for (ch of input) {
            if (c_val := _.carry(ch)) {
                try big.mulAdd(base, c_val);
            } else {
                return BaseXError.DecodeError;
            }
        }
        let leaders: usize = 0;
        while (leaders < input.len && input[leaders] == _.alphabet[0]) {
            leaders += 1;
        }
        return finalizeDecoded(allocator, &big, leaders);
    }
}

/// Unicode codepoint decoder for non-ASCII alphabets.
pub struct CharDecoder {
    pub alphabet: []const u21,

    pub static fn new(alphabet: []const u21): CharDecoder {
        return CharDecoder { alphabet: alphabet };
    }

    pub fn carry(c: u21): u32? {
        for (i of 0.._.alphabet.len) {
            if (_.alphabet[i] == c) {
                return @as(u32, @intCast(i));
            }
        }
        return null;
    }

    pub fn decode(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
        if (input.len == 0) {
            return allocator.alloc(u8, 0);
        }
        const base = @as(u32, @intCast(_.alphabet.len));
        if (base == 0) {
            return BaseXError.DecodeError;
        }

        const input_cps = try utf8ToCodepoints(allocator, input);
        defer allocator.free(input_cps);
        let big = try BigUint.withCapacity(allocator, 4);
        defer big.deinit();
        for (cp of input_cps) {
            if (c_val := _.carry(cp)) {
                try big.mulAdd(base, c_val);
            } else {
                return BaseXError.DecodeError;
            }
        }
        let leaders: usize = 0;
        while (leaders < input_cps.len && input_cps[leaders] == _.alphabet[0]) {
            leaders += 1;
        }
        return finalizeDecoded(allocator, &big, leaders);
    }
}

/// Encode an input byte slice using an ASCII byte alphabet.
pub fn encodeBytes(allocator: std.mem.Allocator, alphabet: []const u8, input: []const u8): ![]u8 {
    if (!isAscii(alphabet)) {
        return BaseXError.NonAsciiAlphabet;
    }
    try validateUniqueBytes(alphabet);
    let out = try encodeRawBytes(allocator, alphabet, input);
    std.mem.reverse(u8, out);
    return out;
}

/// Decode an input string using an ASCII byte alphabet.
pub fn decodeBytes(allocator: std.mem.Allocator, alphabet: []const u8, input: []const u8): ![]u8 {
    if (!isAscii(alphabet)) {
        return BaseXError.DecodeError;
    }
    try validateUniqueBytes(alphabet);
    return U8Decoder.new(alphabet).decode(allocator, input);
}

/// Encode an input byte slice using a UTF-8 string alphabet (ASCII or Unicode).
pub fn encode(allocator: std.mem.Allocator, alphabet: []const u8, input: []const u8): ![]u8 {
    if (isAscii(alphabet)) {
        try validateUniqueBytes(alphabet);
        let out = try encodeRawBytes(allocator, alphabet, input);
        std.mem.reverse(u8, out);
        return out;
    }
    const alpha_cps = try utf8ToCodepoints(allocator, alphabet);
    defer allocator.free(alpha_cps);
    try validateUniqueChars(alpha_cps);
    const raw_cps = try encodeRawChars(allocator, alpha_cps, input);
    defer allocator.free(raw_cps);
    return codepointsRevToUtf8(allocator, raw_cps);
}

/// Decode an input UTF-8 string using a UTF-8 string alphabet (ASCII or Unicode).
pub fn decode(allocator: std.mem.Allocator, alphabet: []const u8, input: []const u8): ![]u8 {
    if (isAscii(alphabet)) {
        try validateUniqueBytes(alphabet);
        return U8Decoder.new(alphabet).decode(allocator, input);
    }
    const alpha_cps = try utf8ToCodepoints(allocator, alphabet);
    defer allocator.free(alpha_cps);
    try validateUniqueChars(alpha_cps);
    return CharDecoder.new(alpha_cps).decode(allocator, input);
}
