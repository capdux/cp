// Variable-length integer decoding mirroring `crates.io/gix-features@0.50.0/src/decode.rs`.
// Reuses `gix-utils` (`leb64FromSlice`, `Leb64Result`, `Leb64ErrorKind`).

const std = @import("std");
import { Leb64ErrorKind, Leb64Result, leb64FromSlice } from "gix-utils";

export { Leb64ErrorKind, Leb64Result, leb64FromSlice } from "gix-utils";

/// Lightweight byte-slice reader cursor for incremental decoding.
pub struct ByteCursor {
    pub data: []const u8,
    pub pos: usize,

    pub static fn new(data: []const u8): ByteCursor {
        return ByteCursor { data: data, pos: 0 };
    }

    pub fn remaining(): usize {
        if (_.pos >= _.data.len) return 0;
        return _.data.len - _.pos;
    }

    pub fn isEof(): bool {
        return _.pos >= _.data.len;
    }

    pub fn readByte(*_): u8? {
        if (_.pos >= _.data.len) return null;
        const b = _.data[_.pos];
        _.pos += 1;
        return b;
    }

    pub fn readExact(*_, dst: []u8): bool {
        if (_.pos + dst.len > _.data.len) return false;
        @memcpy(dst, _.data[_.pos..(_.pos + dst.len)]);
        _.pos += dst.len;
        return true;
    }

    pub fn peekSlice(): []const u8 {
        if (_.pos >= _.data.len) return "";
        return _.data[_.pos..];
    }

    pub fn reset(*_) {
        _.pos = 0;
    }
}

/// Decode a Git offset-encoding LEB64 integer from a `ByteCursor`, advancing `cursor.pos`.
/// Mirrors `gix_features::decode::leb64_from_read`.
pub fn leb64FromRead(cursor: *ByteCursor): Leb64Result {
    const first_opt = cursor.readByte();
    if (first_opt == null) {
        return Leb64Result { value: 0, bytes_read: 0, err: Leb64ErrorKind.UnexpectedEof };
    }
    let c: u8 = first_opt.?;
    let i: usize = 1;
    let value: u64 = @as(u64, c & 0x7F);

    while ((c & 0x80) != 0) {
        const next_opt = cursor.readByte();
        if (next_opt == null) {
            return Leb64Result { value: 0, bytes_read: i, err: Leb64ErrorKind.UnexpectedEof };
        }
        c = next_opt.?;
        i += 1;
        if (value == std.math.maxInt(u64)) {
            return Leb64Result { value: 0, bytes_read: i, err: Leb64ErrorKind.Overflow };
        }
        const inc = value + 1;
        if (inc > (std.math.maxInt(u64) >> 7)) {
            return Leb64Result { value: 0, bytes_read: i, err: Leb64ErrorKind.Overflow };
        }
        const shifted = inc << 7;
        const low: u64 = @as(u64, c & 0x7F);
        if (shifted > std.math.maxInt(u64) - low) {
            return Leb64Result { value: 0, bytes_read: i, err: Leb64ErrorKind.Overflow };
        }
        value = shifted + low;
    }
    return Leb64Result { value: value, bytes_read: i, err: Leb64ErrorKind.None };
}

/// Encode a `u64` using Git's offset LEB64 format into `out` (inverse of `leb64FromRead`).
pub fn leb64Encode(out: *[10]u8, value_in: u64): usize {
    let tmp: [10]u8 = undefined;
    let n: usize = 0;
    let v = value_in;
    tmp[n] = @as(u8, @intCast(v & 0x7F));
    n += 1;
    v >>= 7;
    while (v > 0) {
        v -= 1;
        tmp[n] = @as(u8, @intCast((v & 0x7F) | 0x80));
        n += 1;
        v >>= 7;
    }
    let i: usize = 0;
    while (i < n) {
        out[i] = tmp[n - 1 - i];
        i += 1;
    }
    return n;
}
