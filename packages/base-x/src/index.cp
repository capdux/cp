// Source: crates.io/base-x@0.3.0 (https://github.com/OrKoN/base-x-rs, MIT) | Upstream LOC: 476 -> CP LOC: 622 (130.7%)
//
// Encode and decode any base alphabet.
//
// Ported 1:1 from Rust `base-x` 0.3.0 to pure CP.
const std = @import("std");

/// Error returned when decoding an input string with a base-x alphabet fails,
/// or when validating an alphabet fails.
pub error BaseXError {
    /// Failed to decode the given data (invalid character or non-ASCII byte alphabet).
    DecodeError,
    /// Alphabet must have at least 2 characters.
    AlphabetTooShort,
    /// Alphabet must not contain duplicate characters.
    DuplicateAlphabetChar,
    /// Byte alphabet must contain only ASCII bytes.
    NonAsciiAlphabet,
    /// Invalid UTF-8 encountered when decoding a Unicode alphabet or input.
    InvalidUtf8,
}

/// Error value type mirroring Rust `base_x::DecodeError`.
pub struct DecodeError {
    /// Human-readable message for display formatting.
    pub static fn message(): []const u8 {
        return "Failed to decode the given data";
    }

    /// Format this error into an allocated string.
    pub fn display(allocator: std.mem.Allocator): ![]u8 {
        return allocator.dupe(u8, DecodeError.message());
    }
}

/// Helper to check whether all bytes in a slice are 7-bit ASCII (< 0x80).
pub fn isAscii(bytes: []const u8): bool {
    let i: usize = 0;
    while (i < bytes.len) {
        if (bytes[i] >= 0x80) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Check that every byte value in `alphabet` is unique.
pub fn validateUniqueBytes(alphabet: []const u8): !void {
    let seen: [256]bool = [false; 256];
    let i: usize = 0;
    while (i < alphabet.len) {
        const b = @as(usize, @intCast(alphabet[i]));
        if (seen[b]) {
            return BaseXError.DuplicateAlphabetChar;
        }
        seen[b] = true;
        i += 1;
    }
}

/// Check that every Unicode codepoint (`u21`) in `alphabet` is unique.
pub fn validateUniqueChars(alphabet: []const u21): !void {
    // For small alphabets a simple O(n^2) scan avoids allocation.
    let i: usize = 0;
    while (i < alphabet.len) {
        let j: usize = i + 1;
        while (j < alphabet.len) {
            if (alphabet[i] == alphabet[j]) {
                return BaseXError.DuplicateAlphabetChar;
            }
            j += 1;
        }
        i += 1;
    }
}

/// Decode a UTF-8 byte slice into an owned slice of Unicode scalar values (`u21`).
fn utf8ToCodepoints(allocator: std.mem.Allocator, s: []const u8): ![]u21 {
    let list = std.ArrayList(u21).empty;
    errdefer list.deinit(allocator);
    let i: usize = 0;
    while (i < s.len) {
        const seq_len = std.unicode.utf8ByteSequenceLength(s[i]) catch {
            return BaseXError.InvalidUtf8;
        };
        if (i + seq_len > s.len) {
            return BaseXError.InvalidUtf8;
        }
        const cp = std.unicode.utf8Decode(s[i..(i + seq_len)]) catch {
            return BaseXError.InvalidUtf8;
        };
        try list.append(allocator, cp);
        i += seq_len;
    }
    return list.toOwnedSlice(allocator);
}

/// Encode a slice of Unicode codepoints (`u21`) in reverse order into a newly allocated UTF-8 string.
fn codepointsRevToUtf8(allocator: std.mem.Allocator, cps: []const u21): ![]u8 {
    let list = std.ArrayList(u8).empty;
    errdefer list.deinit(allocator);
    let i: usize = cps.len;
    while (i > 0) {
        i -= 1;
        let buf: [4]u8 = [0; 4];
        const n = std.unicode.utf8Encode(cps[i], &buf) catch {
            return BaseXError.InvalidUtf8;
        };
        try list.appendSlice(allocator, buf[0..n]);
    }
    return list.toOwnedSlice(allocator);
}

/// A naive implementation of a BigUint abstracting all math out to a vector of `u32` chunks.
///
/// Operations supported:
/// - Be instantiated from an arbitrary big-endian byte slice (`fromBytesBe`).
/// - Be converted to a vector of big-endian bytes (`intoBytesBe`).
/// - Do a division by `u32`, mutating self and returning the remainder (`divMod`).
/// - Do a multiplication with addition in one pass (`mulAdd`).
/// - Check if it is zero (`isZero`).
pub struct BigUint {
    pub chunks: std.ArrayList(u32),
    pub allocator: std.mem.Allocator,

    /// Create a new `BigUint` initialized to zero with the given initial chunk capacity.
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

    /// Create a `BigUint` from a slice of `u32` big-endian chunks.
    pub static fn fromChunks(allocator: std.mem.Allocator, src: []const u32): !BigUint {
        let chunks = std.ArrayList(u32).empty;
        errdefer chunks.deinit(allocator);
        try chunks.appendSlice(allocator, src);
        return BigUint {
            chunks: chunks,
            allocator: allocator,
        };
    }

    /// Release the underlying chunk buffer.
    pub fn deinit(*_) {
        _.chunks.deinit(_.allocator);
    }

    /// Divide self by `divider`, mutating self in place and returning the remainder.
    pub fn divMod(*_, divider: u32): u32 {
        let carry: u64 = 0;
        const div64 = @as(u64, divider);
        let items = _.chunks.items;
        let i: usize = 0;
        while (i < items.len) {
            carry = (carry << 32) | @as(u64, items[i]);
            items[i] = @as(u32, @intCast(carry / div64));
            carry = carry % div64;
            i += 1;
        }

        if (_.chunks.items.len > 0 && _.chunks.items[0] == 0) {
            * = _.chunks.orderedRemove(0);
        }

        return @as(u32, @intCast(carry));
    }

    /// Perform a multiplication followed by addition.
    ///
    /// This is the reverse of `divMod` in the sense that when supplied the remainder
    /// for addition and the same base for multiplication as division, the result is
    /// the original `BigUint`.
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

    /// Check if self is zero.
    pub fn isZero(): bool {
        let i: usize = 0;
        while (i < _.chunks.items.len) {
            if (_.chunks.items[i] != 0) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Convert this `BigUint` into a newly allocated big-endian byte slice,
    /// stripping leading zero bytes.
    pub fn toBytesBe(allocator: std.mem.Allocator): ![]u8 {
        let skip: usize = 0;
        let i: usize = 0;
        while (i < _.chunks.items.len) {
            const chunk = _.chunks.items[i];
            if (chunk != 0) {
                skip += @as(usize, @intCast(@clz(chunk))) / 8;
                break;
            }
            skip += 4;
            i += 1;
        }

        const total_bytes = _.chunks.items.len * 4;
        if (skip >= total_bytes) {
            return allocator.alloc(u8, 0);
        }
        const out_len = total_bytes - skip;
        let out = try allocator.alloc(u8, out_len);
        let out_idx: usize = 0;
        let byte_pos: usize = 0;
        let c_idx: usize = 0;
        while (c_idx < _.chunks.items.len) {
            const c = _.chunks.items[c_idx];
            const b0 = @as(u8, @truncate(c >> 24));
            const b1 = @as(u8, @truncate(c >> 16));
            const b2 = @as(u8, @truncate(c >> 8));
            const b3 = @as(u8, @truncate(c));
            const chunk_bytes: [4]u8 = [b0, b1, b2, b3];
            let k: usize = 0;
            while (k < 4) {
                if (byte_pos >= skip) {
                    out[out_idx] = chunk_bytes[k];
                    out_idx += 1;
                }
                byte_pos += 1;
                k += 1;
            }
            c_idx += 1;
        }
        return out;
    }

    /// Construct a `BigUint` from an arbitrary big-endian byte slice.
    pub static fn fromBytesBe(allocator: std.mem.Allocator, bytes: []const u8): !BigUint {
        const modulo = bytes.len % 4;
        const extra: usize = if (modulo > 0) 1 else 0;
        const chunk_len = bytes.len / 4 + extra;

        let chunks = std.ArrayList(u32).empty;
        errdefer chunks.deinit(allocator);
        try chunks.ensureTotalCapacity(allocator, chunk_len);

        let pos: usize = 0;
        if (modulo > 0) {
            let first: u32 = 0;
            let k: usize = 0;
            while (k < modulo) {
                first = (first << 8) | @as(u32, bytes[pos]);
                pos += 1;
                k += 1;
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

/// Compute `base^exp` for small `u32` base and exponent.
fn powU32(base: u32, exp: u32): u32 {
    let result: u32 = 1;
    let i: u32 = 0;
    while (i < exp) {
        result *= base;
        i += 1;
    }
    return result;
}

/// Core generic-style encoder for byte alphabets (returns digits in reverse order).
pub fn encodeRawBytes(allocator: std.mem.Allocator, alpha: []const u8, input: []const u8): ![]u8 {
    if (input.len == 0) {
        return allocator.alloc(u8, 0);
    }

    const base = @as(u32, @intCast(alpha.len));
    if (base < 2) {
        return BaseXError.AlphabetTooShort;
    }

    let big = try BigUint.fromBytesBe(allocator, input);
    defer big.deinit();

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try out.ensureTotalCapacity(allocator, input.len);

    // Find the highest power of `base` that fits in `u32`
    const bits: u32 = 32 - @as(u32, @intCast(@clz(base)));
    const big_pow: u32 = 32 / bits;
    const big_base: u32 = powU32(base, big_pow);

    while (true) {
        // Instead of dividing by `base`, we divide by `big_base`,
        // giving us a bigger remainder that we can further subdivide
        // by the original `base`.
        let big_rem = big.divMod(big_base);

        if (big.isZero()) {
            while (true) {
                const result = big_rem / base;
                const remainder = big_rem % base;
                try out.append(allocator, alpha[@as(usize, @intCast(remainder))]);
                big_rem = result;
                if (big_rem == 0) {
                    break;
                }
            }
            break;
        } else {
            let p: u32 = 0;
            while (p < big_pow) {
                const result = big_rem / base;
                const remainder = big_rem % base;
                try out.append(allocator, alpha[@as(usize, @intCast(remainder))]);
                big_rem = result;
                p += 1;
            }
        }
    }

    // Append leading zero symbols
    let leader_idx: usize = 0;
    while (leader_idx + 1 < input.len && input[leader_idx] == 0) {
        try out.append(allocator, alpha[0]);
        leader_idx += 1;
    }

    return out.toOwnedSlice(allocator);
}

/// Core encoder for Unicode codepoint alphabets (returns codepoints in reverse order).
pub fn encodeRawChars(allocator: std.mem.Allocator, alpha: []const u21, input: []const u8): ![]u21 {
    if (input.len == 0) {
        return allocator.alloc(u21, 0);
    }

    const base = @as(u32, @intCast(alpha.len));
    if (base < 2) {
        return BaseXError.AlphabetTooShort;
    }

    let big = try BigUint.fromBytesBe(allocator, input);
    defer big.deinit();

    let out = std.ArrayList(u21).empty;
    errdefer out.deinit(allocator);
    try out.ensureTotalCapacity(allocator, input.len);

    const bits: u32 = 32 - @as(u32, @intCast(@clz(base)));
    const big_pow: u32 = 32 / bits;
    const big_base: u32 = powU32(base, big_pow);

    while (true) {
        let big_rem = big.divMod(big_base);

        if (big.isZero()) {
            while (true) {
                const result = big_rem / base;
                const remainder = big_rem % base;
                try out.append(allocator, alpha[@as(usize, @intCast(remainder))]);
                big_rem = result;
                if (big_rem == 0) {
                    break;
                }
            }
            break;
        } else {
            let p: u32 = 0;
            while (p < big_pow) {
                const result = big_rem / base;
                const remainder = big_rem % base;
                try out.append(allocator, alpha[@as(usize, @intCast(remainder))]);
                big_rem = result;
                p += 1;
            }
        }
    }

    let leader_idx: usize = 0;
    while (leader_idx + 1 < input.len && input[leader_idx] == 0) {
        try out.append(allocator, alpha[0]);
        leader_idx += 1;
    }

    return out.toOwnedSlice(allocator);
}

/// Fast ASCII byte decoder using a 256-entry lookup table.
pub struct U8Decoder {
    pub alphabet: []const u8,
    pub lookup: [256]u8,

    /// Construct a new `U8Decoder` from an ASCII byte alphabet.
    pub static fn new(alphabet: []const u8): U8Decoder {
        const INVALID_INDEX: u8 = 0xFF;
        let lookup: [256]u8 = [INVALID_INDEX; 256];
        let i: usize = 0;
        while (i < alphabet.len) {
            lookup[@as(usize, @intCast(alphabet[i]))] = @as(u8, @intCast(i));
            i += 1;
        }
        return U8Decoder {
            alphabet: alphabet,
            lookup: lookup,
        };
    }

    /// Look up the digit value for byte `c`, or return `null` if not in the alphabet.
    pub fn carry(c: u8): u32? {
        const idx = _.lookup[@as(usize, @intCast(c))];
        if (idx == 0xFF) {
            return null;
        }
        return @as(u32, idx);
    }

    /// Decode `input` into a newly allocated byte vector using this ASCII alphabet.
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

        let i: usize = 0;
        while (i < input.len) {
            if (c_val := _.carry(input[i])) {
                try big.mulAdd(base, c_val);
            } else {
                return BaseXError.DecodeError;
            }
            i += 1;
        }

        const raw_bytes = try big.toBytesBe(allocator);
        defer allocator.free(raw_bytes);

        const leader = _.alphabet[0];
        let leaders: usize = 0;
        while (leaders < input.len && input[leaders] == leader) {
            leaders += 1;
        }

        let result = try allocator.alloc(u8, leaders + raw_bytes.len);
        let k: usize = 0;
        while (k < leaders) {
            result[k] = 0;
            k += 1;
        }
        @memcpy(result[leaders..], raw_bytes);
        return result;
    }
}

/// Unicode codepoint decoder for non-ASCII alphabets.
pub struct CharDecoder {
    pub alphabet: []const u21,

    /// Construct a new `CharDecoder` from a slice of Unicode scalar values.
    pub static fn new(alphabet: []const u21): CharDecoder {
        return CharDecoder { alphabet: alphabet };
    }

    /// Look up the digit value for codepoint `c`, or return `null` if not in the alphabet.
    pub fn carry(c: u21): u32? {
        let i: usize = 0;
        while (i < _.alphabet.len) {
            if (_.alphabet[i] == c) {
                return @as(u32, @intCast(i));
            }
            i += 1;
        }
        return null;
    }

    /// Decode UTF-8 `input` into a newly allocated byte vector using this Unicode alphabet.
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

        let i: usize = 0;
        while (i < input_cps.len) {
            if (c_val := _.carry(input_cps[i])) {
                try big.mulAdd(base, c_val);
            } else {
                return BaseXError.DecodeError;
            }
            i += 1;
        }

        const raw_bytes = try big.toBytesBe(allocator);
        defer allocator.free(raw_bytes);

        const leader = _.alphabet[0];
        let leaders: usize = 0;
        while (leaders < input_cps.len && input_cps[leaders] == leader) {
            leaders += 1;
        }

        let result = try allocator.alloc(u8, leaders + raw_bytes.len);
        let k: usize = 0;
        while (k < leaders) {
            result[k] = 0;
            k += 1;
        }
        @memcpy(result[leaders..], raw_bytes);
        return result;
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
    const dec_inst = U8Decoder.new(alphabet);
    return dec_inst.decode(allocator, input);
}

/// Encode an input byte slice using a UTF-8 string alphabet (supports both ASCII and Unicode alphabets).
pub fn encode(allocator: std.mem.Allocator, alphabet: []const u8, input: []const u8): ![]u8 {
    if (isAscii(alphabet)) {
        try validateUniqueBytes(alphabet);
        let out = try encodeRawBytes(allocator, alphabet, input);
        std.mem.reverse(u8, out);
        return out;
    } else {
        const alpha_cps = try utf8ToCodepoints(allocator, alphabet);
        defer allocator.free(alpha_cps);
        try validateUniqueChars(alpha_cps);
        const raw_cps = try encodeRawChars(allocator, alpha_cps, input);
        defer allocator.free(raw_cps);
        return codepointsRevToUtf8(allocator, raw_cps);
    }
}

/// Decode an input UTF-8 string using a UTF-8 string alphabet (supports both ASCII and Unicode alphabets).
pub fn decode(allocator: std.mem.Allocator, alphabet: []const u8, input: []const u8): ![]u8 {
    if (isAscii(alphabet)) {
        try validateUniqueBytes(alphabet);
        const dec_inst = U8Decoder.new(alphabet);
        return dec_inst.decode(allocator, input);
    } else {
        const alpha_cps = try utf8ToCodepoints(allocator, alphabet);
        defer allocator.free(alpha_cps);
        try validateUniqueChars(alpha_cps);
        const dec_inst = CharDecoder.new(alpha_cps);
        return dec_inst.decode(allocator, input);
    }
}
