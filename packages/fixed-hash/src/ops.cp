// packages/fixed-hash/src/ops.cp — Ordering, ByteOrder, errors, hex helpers, deterministic RNG, and Unstructured feeder

const std = @import("std");
const builtin = @import("builtin");

/// Error set returned when parsing or constructing a `FixedHash`.
pub err FixedHashError {
    InvalidSliceLength,
    InvalidHexLength,
    InvalidHexCharacter,
    BufferTooSmall,
    NotEnoughData,
    OutOfMemory,
}

/// Three-way lexicographical ordering result.
pub enum Ordering {
    Less,
    Equal,
    Greater,
}

/// Endianness selector for `toLowU64` / `fromLowU64`.
pub enum ByteOrder {
    BigEndian,
    LittleEndian,
    NativeEndian,
}

/// Returns true if the host CPU is big-endian.
pub fn isHostBigEndian(): bool {
    return builtin.cpu.arch.endian() == .big;
}

/// Decode a single ASCII hex nibble into `0..15`, or null if invalid.
pub fn hexNibble(c: u8): u8? {
    if (c >= '0' and c <= '9') return c - '0';
    if (c >= 'a' and c <= 'f') return c - 'a' + 10;
    if (c >= 'A' and c <= 'F') return c - 'A' + 10;
    return null;
}

/// Parse an exact-length hex string (with optional `0x` or `0X` prefix) into `dst`.
pub fn parseHexInto(input: string, dst: []u8): FixedHashError!void {
    let s: string = input;
    if (s.len >= 2 and s[0] == '0' and (s[1] == 'x' or s[1] == 'X')) {
        s = s[2..];
    }
    if (s.len != dst.len * 2) {
        return FixedHashError.InvalidHexLength;
    }
    for (i of 0..dst.len) {
        const hi = hexNibble(s[i * 2]) orelse return FixedHashError.InvalidHexCharacter;
        const lo = hexNibble(s[i * 2 + 1]) orelse return FixedHashError.InvalidHexCharacter;
        dst[i] = (hi << 4) | lo;
    }
}

/// Read an 8-byte buffer into a `u64` according to `order`.
pub fn readU64WithOrder(buf: [8]u8, order: ByteOrder): u64 {
    const eff_big = switch (order) {
        ByteOrder.BigEndian => true,
        ByteOrder.LittleEndian => false,
        ByteOrder.NativeEndian => isHostBigEndian(),
    };
    if (eff_big) {
        return std.mem.readInt(u64, &buf, .big);
    }
    return std.mem.readInt(u64, &buf, .little);
}

/// Write a `u64` into an 8-byte buffer according to `order`.
pub fn writeU64WithOrder(val: u64, order: ByteOrder): [8]u8 {
    let buf: [8]u8 = [0; 8];
    const eff_big = switch (order) {
        ByteOrder.BigEndian => true,
        ByteOrder.LittleEndian => false,
        ByteOrder.NativeEndian => isHostBigEndian(),
    };
    if (eff_big) {
        std.mem.writeInt(u64, &buf, val, .big);
    } else {
        std.mem.writeInt(u64, &buf, val, .little);
    }
    return buf;
}

/// Compare two equal-length byte slices lexicographically in big-endian byte order.
pub fn compareBytes(a: []const u8, b: []const u8): Ordering {
    const n = if (a.len < b.len) a.len else b.len;
    for (i of 0..n) {
        if (a[i] < b[i]) return Ordering.Less;
        if (a[i] > b[i]) return Ordering.Greater;
    }
    if (a.len < b.len) return Ordering.Less;
    if (a.len > b.len) return Ordering.Greater;
    return Ordering.Equal;
}

/// Compute a 64-bit FNV-1a hash over a byte slice.
pub fn fnv1a64(bytes: []const u8): u64 {
    let h: u64 = 14695981039346656037;
    for (b of bytes) {
        h ^= b;
        h *%= 1099511628211;
    }
    return h;
}

/// Count total 1-bits across a byte slice.
pub fn popCountBytes(bytes: []const u8): usize {
    let total: usize = 0;
    for (b of bytes) {
        total += @popCount(b);
    }
    return total;
}

/// Count leading zero bits across a big-endian byte slice.
pub fn leadingZeroBits(bytes: []const u8): usize {
    let total: usize = 0;
    for (b of bytes) {
        if (b == 0) {
            total += 8;
        } else {
            total += @clz(b);
            break;
        }
    }
    return total;
}

/// Count trailing zero bits across a big-endian byte slice.
pub fn trailingZeroBits(bytes: []const u8): usize {
    let total: usize = 0;
    let i: usize = bytes.len;
    while (i > 0) {
        i -= 1;
        const b = bytes[i];
        if (b == 0) {
            total += 8;
        } else {
            total += @ctz(b);
            break;
        }
    }
    return total;
}

/// Compute the number of shared leading bits between two byte slices.
pub fn commonPrefixBits(a: []const u8, b: []const u8): usize {
    const n = if (a.len < b.len) a.len else b.len;
    let bits: usize = 0;
    for (i of 0..n) {
        const diff = a[i] ^ b[i];
        if (diff == 0) {
            bits += 8;
        } else {
            bits += @clz(diff);
            break;
        }
    }
    return bits;
}

/// Lightweight deterministic XorShift64 PRNG for `randomUsing` / `randomizeUsing`.
pub struct HashRng {
    pub state: u64;

    pub static fn seed(s: u64): HashRng {
        return HashRng { state: if (s == 0) 0x9E3779B97F4A7C15 else s };
    }

    pub fn nextU64(*_): u64 {
        let x = _.state;
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        _.state = x;
        return x;
    }

    pub fn nextU8(*_): u8 {
        return @truncate(_.nextU64());
    }

    pub fn fillBytes(*_, dst: []u8) {
        let i: usize = 0;
        while (i < dst.len) {
            const word = _.nextU64();
            let shift: u6 = 0;
            for (_b of 0..8) {
                if (i >= dst.len) break;
                dst[i] = @truncate(word >> shift);
                i += 1;
                shift +%= 8;
            }
        }
    }
}

/// Unstructured byte feeder mirroring `arbitrary::Unstructured` for fuzzing/property tests.
pub struct Unstructured {
    data: []const u8;
    pos: usize = 0;

    pub static fn init(src: []const u8): Unstructured {
        return Unstructured { data: src, pos: 0 };
    }

    pub fn remaining(): usize {
        return if (_.pos <= _.data.len) _.data.len - _.pos else 0;
    }

    pub fn fillBuffer(*_, dst: []u8): FixedHashError!void {
        if (_.remaining() < dst.len) {
            return FixedHashError.NotEnoughData;
        }
        @memcpy(dst, _.data[_.pos .. _.pos + dst.len]);
        _.pos += dst.len;
    }
}
