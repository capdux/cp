// Source: crates.io/impl-serde@0.5.0 (https://github.com/paritytech/parity-common, MIT OR Apache-2.0) | Upstream LOC: 408 -> CP LOC: 361 (88.5%)
// 0x-prefixed hex serialization & deserialization for fixed-width uints, byte slices, and fixed hashes.

const std = @import("std");

const HEX_CHARS: []const u8 = "0123456789abcdef";

pub const FromHexError = error{
    MissingPrefix,
    InvalidHex,
    InvalidLength,
    Overflow,
    OutOfMemory,
};

pub const ExpectedLen = enum {
    exact,
    between,
};

pub struct LengthSpec {
    pub kind: ExpectedLen,
    pub min_len: usize,
    pub max_len: usize,

    pub static fn exact(n: usize): LengthSpec {
        return LengthSpec{ .kind = .exact, .min_len = n, .max_len = n };
    }

    pub static fn between(min_len: usize, max_len: usize): LengthSpec {
        return LengthSpec{ .kind = .between, .min_len = min_len, .max_len = max_len };
    }

    pub fn matches(actual: usize): bool {
        return switch (_.kind) {
            .exact => actual == _.min_len,
            .between => actual >= _.min_len and actual <= _.max_len,
        };
    }
}

pub struct HexDecodeErrorDetail {
    pub character: u8,
    pub index: usize,
}

/// Serialize given bytes to a `0x`-prefixed lowercase hex string.
/// When `skip_leading_zero` is true, leading zero nibbles are omitted (returning `"0x0"` for all-zero/empty).
pub fn toHex(allocator: std.mem.Allocator, bytes: []const u8, skip_leading_zero: bool): ![]u8 {
    let slice = bytes;
    if (skip_leading_zero) {
        let non_zero: usize = 0;
        while (non_zero < slice.len and slice[non_zero] == 0) {
            non_zero += 1;
        }
        slice = slice[non_zero..];
        if (slice.len == 0) {
            return unsafe { allocator.dupe(u8, "0x0") };
        }
    } else if (slice.len == 0) {
        return unsafe { allocator.dupe(u8, "0x") };
    }

    const cap = (slice.len + 1) * 2;
    let buf = try unsafe { allocator.alloc(u8, cap) };
    errdefer { unsafe { allocator.free(buf); } }
    const written_len = toHexRaw(buf, slice, skip_leading_zero).len;
    if (written_len == buf.len) return buf;
    const exact = try unsafe { allocator.dupe(u8, buf[0..written_len]) };
    unsafe { allocator.free(buf); }
    return exact;
}

/// Write `0x`-prefixed hex into caller-provided buffer `v` (`v.len > 1 + bytes.len * 2`).
pub fn toHexRaw(v: []u8, bytes: []const u8, skip_leading_zero: bool): []const u8 {
    std.debug.assert(v.len > 1 + bytes.len * 2);
    v[0] = '0';
    v[1] = 'x';
    if (bytes.len == 0) {
        if (skip_leading_zero) {
            v[2] = '0';
            return v[0..3];
        }
        return v[0..2];
    }

    let idx: usize = 2;
    const first_nibble: u8 = bytes[0] >> 4;
    if (first_nibble != 0 or !skip_leading_zero) {
        v[idx] = HEX_CHARS[first_nibble];
        idx += 1;
    }
    v[idx] = HEX_CHARS[bytes[0] & 0x0f];
    idx += 1;

    let i: usize = 1;
    while (i < bytes.len) {
        const b = bytes[i];
        v[idx] = HEX_CHARS[b >> 4];
        v[idx + 1] = HEX_CHARS[b & 0x0f];
        idx += 2;
        i += 1;
    }
    return v[0..idx];
}

fn hexDigitValue(byte: u8): u8? {
    if (byte >= '0' and byte <= '9') return byte - '0';
    if (byte >= 'a' and byte <= 'f') return byte - 'a' + 10;
    if (byte >= 'A' and byte <= 'F') return byte - 'A' + 10;
    return null;
}

fn isHexWhitespace(byte: u8): bool {
    return byte == ' ' or byte == '\r' or byte == '\n' or byte == '\t';
}

/// Decode a `0x`-prefixed or raw hex string into an allocated byte slice.
pub fn fromHex(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let stripped = false;
    let body = input;
    if (body.len >= 2 and body[0] == '0' and (body[1] == 'x' or body[1] == 'X')) {
        body = body[2..];
        stripped = true;
    }
    * = stripped;
    let out = try unsafe { allocator.alloc(u8, (body.len + 1) / 2) };
    errdefer { unsafe { allocator.free(out); } }
    const written = try fromHexRaw(body, out);
    if (written == out.len) return out;
    const resized = try unsafe { allocator.dupe(u8, out[0..written]) };
    unsafe { allocator.free(out); }
    return resized;
}

/// Decode a prefix-stripped hex string into `out`, returning the number of bytes written.
pub fn fromHexRaw(v: []const u8, out: []u8): !usize {
    let hex_count: usize = 0;
    let i: usize = 0;
    while (i < v.len) {
        if (!isHexWhitespace(v[i])) hex_count += 1;
        i += 1;
    }
    let modulus: usize = hex_count % 2;
    let buf: u8 = 0;
    let pos: usize = 0;
    let idx: usize = 0;
    while (idx < v.len) {
        const b = v[idx];
        if (isHexWhitespace(b)) {
            idx += 1;
            continue;
        }
        const nib = hexDigitValue(b) orelse return FromHexError.InvalidHex;
        buf = (buf << 4) | nib;
        modulus += 1;
        if (modulus == 2) {
            if (pos >= out.len) return FromHexError.InvalidLength;
            modulus = 0;
            out[pos] = buf;
            buf = 0;
            pos += 1;
        }
        idx += 1;
    }
    return pos;
}

/// Serialize a slice of bytes into a `0x`-prefixed hex string without stripping leading zeros.
pub fn serializeRaw(allocator: std.mem.Allocator, bytes: []const u8): ![]u8 {
    return toHex(allocator, bytes, false);
}

/// Serialize big-endian uint bytes into a compact `0x`-prefixed hex string stripping leading zeros.
pub fn serializeUint(allocator: std.mem.Allocator, bytes: []const u8): ![]u8 {
    return toHex(allocator, bytes, true);
}

/// Deserialize a `0x`-prefixed hex string enforcing an exact or bounded byte length.
pub fn deserializeCheckLen(
    allocator: std.mem.Allocator,
    input: []const u8,
    spec: LengthSpec,
    require_prefix: bool,
): ![]u8 {
    let body = input;
    if (body.len >= 2 and body[0] == '0' and (body[1] == 'x' or body[1] == 'X')) {
        body = body[2..];
    } else if (require_prefix) {
        return FromHexError.MissingPrefix;
    }
    const decoded = try fromHex(allocator, body);
    errdefer { unsafe { allocator.free(decoded); } }
    if (!spec.matches(decoded.len)) {
        return FromHexError.InvalidLength;
    }
    return decoded;
}

/// Deserialize into a fixed-size `[N]u8` array with optional leading zero padding for uints.
pub fn deserializeFixed(comptime N: usize, input: []const u8, allow_short_uint: bool): ![N]u8 {
    let body = input;
    if (body.len >= 2 and body[0] == '0' and (body[1] == 'x' or body[1] == 'X')) {
        body = body[2..];
    } else {
        return FromHexError.MissingPrefix;
    }
    let tmp: [N]u8 = undefined;
    @memset(&tmp, 0);
    const n = try fromHexRaw(body, &tmp);
    if (n == N) return tmp;
    if (!allow_short_uint or n > N) return FromHexError.InvalidLength;
    let out: [N]u8 = undefined;
    @memset(&out, 0);
    const offset = N - n;
    @memcpy(out[offset..N], tmp[0..n]);
    return out;
}

/// Comptime serde helper for fixed-width little-endian `limbs`-word unsigned integers (mirrors `impl_uint_serde!`).
pub fn UintSerde(comptime limbs: usize): type {
    return struct {
        pub const BYTE_LEN: usize = limbs * 8;
        pub const Words = [limbs]u64;

        pub static fn toBigEndianBytes(words: Words): [BYTE_LEN]u8 {
            let out: [BYTE_LEN]u8 = undefined;
            let i: usize = 0;
            while (i < limbs) {
                const w = words[limbs - 1 - i];
                std.mem.writeInt(u64, out[i * 8 ..][0..8], w, .big);
                i += 1;
            }
            return out;
        }

        pub static fn fromBigEndianBytes(bytes: [BYTE_LEN]u8): Words {
            let words: Words = undefined;
            let i: usize = 0;
            while (i < limbs) {
                words[limbs - 1 - i] = std.mem.readInt(u64, bytes[i * 8 ..][0..8], .big);
                i += 1;
            }
            return words;
        }

        pub static fn serializeHex(allocator: std.mem.Allocator, words: Words): ![]u8 {
            const be = toBigEndianBytes(words);
            return serializeUint(allocator, &be);
        }

        pub static fn deserializeHex(input: []const u8): !Words {
            const be = try deserializeFixed(BYTE_LEN, input, true);
            return fromBigEndianBytes(be);
        }
    };
}

/// Comptime serde helper for fixed-size `len`-byte hashes (mirrors `impl_fixed_hash_serde!`).
pub fn FixedHashSerde(comptime len: usize): type {
    return struct {
        pub const BYTE_LEN: usize = len;
        pub const Bytes = [len]u8;

        pub static fn serializeHex(allocator: std.mem.Allocator, hash: Bytes): ![]u8 {
            return serializeRaw(allocator, &hash);
        }

        pub static fn deserializeHex(input: []const u8): !Bytes {
            return deserializeFixed(len, input, false);
        }

        pub static fn isZero(hash: Bytes): bool {
            let i: usize = 0;
            while (i < len) {
                if (hash[i] != 0) return false;
                i += 1;
            }
            return true;
        }
    };
}

/// Format a `u64` directly as compact `0x`-prefixed hex string.
pub fn u64ToHex(allocator: std.mem.Allocator, value: u64): ![]u8 {
    let be: [8]u8 = undefined;
    std.mem.writeInt(u64, &be, value, .big);
    return serializeUint(allocator, &be);
}

/// Parse a `0x`-prefixed hex string into a `u64`.
pub fn hexToU64(input: []const u8): !u64 {
    const be = try deserializeFixed(8, input, true);
    return std.mem.readInt(u64, &be, .big);
}

/// Validate whether `input` is a syntactically valid hex string (optionally requiring `0x` prefix).
pub fn isValidHex(input: []const u8, require_prefix: bool): bool {
    let body = input;
    if (body.len >= 2 and body[0] == '0' and (body[1] == 'x' or body[1] == 'X')) {
        body = body[2..];
    } else if (require_prefix) {
        return false;
    }
    let i: usize = 0;
    while (i < body.len) {
        if (!isHexWhitespace(body[i]) and hexDigitValue(body[i]) == null) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Strip an optional `0x` or `0X` prefix from a hex string.
pub fn stripHexPrefix(input: []const u8): []const u8 {
    if (input.len >= 2 and input[0] == '0' and (input[1] == 'x' or input[1] == 'X')) {
        return input[2..];
    }
    return input;
}

/// Format a `u128` directly as a compact `0x`-prefixed hex string.
pub fn u128ToHex(allocator: std.mem.Allocator, value: u128): ![]u8 {
    let be: [16]u8 = undefined;
    std.mem.writeInt(u128, &be, value, .big);
    return serializeUint(allocator, &be);
}

/// Parse a `0x`-prefixed hex string into a `u128`.
pub fn hexToU128(input: []const u8): !u128 {
    const be = try deserializeFixed(16, input, true);
    return std.mem.readInt(u128, &be, .big);
}

/// Deserialize a `0x`-prefixed hex string directly into a caller-supplied destination slice,
/// enforcing `spec` and returning the number of decoded bytes written.
pub fn deserializeCheckLenInto(
    input: []const u8,
    dst: []u8,
    spec: LengthSpec,
    require_prefix: bool,
): !usize {
    let body = input;
    if (body.len >= 2 and body[0] == '0' and (body[1] == 'x' or body[1] == 'X')) {
        body = body[2..];
    } else if (require_prefix) {
        return FromHexError.MissingPrefix;
    }
    const written = try fromHexRaw(body, dst);
    if (!spec.matches(written)) {
        return FromHexError.InvalidLength;
    }
    return written;
}

/// Serialize a fixed-size byte slice into a caller-provided stack buffer (returns slice of `buf`).
pub fn serializeRawInto(buf: []u8, bytes: []const u8): ![]const u8 {
    if (buf.len <= 1 + bytes.len * 2) return FromHexError.InvalidLength;
    return toHexRaw(buf, bytes, false);
}
