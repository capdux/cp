// SipHash-2-4 64-bit keyed PRF (`bitcoin_hashes::siphash24`).
// Used in Bitcoin BIP-152 (compact block short transaction IDs) and
// BIP-158 (Golomb-Rice coded compact block filters).

const std = @import("std");
import { HashError, encodeHexLower, encodeHexUpper, decodeHexOptionalPrefix } from "./hex_codec.cp";
import { cmpBytes } from "./cmp.cp";

pub const SIPHASH24_LEN: usize = 8;

fn rotl64(x: u64, n: u6): u64 {
    return std.math.rotl(u64, x, n);
}

fn readLe64(buf: []const u8, off: usize): u64 {
    return @as(u64, buf[off])
        | (@as(u64, buf[off + 1]) << 8)
        | (@as(u64, buf[off + 2]) << 16)
        | (@as(u64, buf[off + 3]) << 24)
        | (@as(u64, buf[off + 4]) << 32)
        | (@as(u64, buf[off + 5]) << 40)
        | (@as(u64, buf[off + 6]) << 48)
        | (@as(u64, buf[off + 7]) << 56);
}

fn writeLe64(dst: []u8, v: u64) {
    dst[0] = @intCast(v & 0xff);
    dst[1] = @intCast((v >> 8) & 0xff);
    dst[2] = @intCast((v >> 16) & 0xff);
    dst[3] = @intCast((v >> 24) & 0xff);
    dst[4] = @intCast((v >> 32) & 0xff);
    dst[5] = @intCast((v >> 40) & 0xff);
    dst[6] = @intCast((v >> 48) & 0xff);
    dst[7] = @intCast((v >> 56) & 0xff);
}

/// Streaming SipHash-2-4 engine (`bitcoin_hashes::siphash24::HashEngine`).
pub struct SipHash24Engine {
    v0: u64,
    v1: u64,
    v2: u64,
    v3: u64,
    buf: [8]u8,
    buf_len: usize,
    total_len: u64,

    /// Initializes SipHash-2-4 with 128-bit key `(k0, k1)`.
    pub static fn withKeys(k0: u64, k1: u64): SipHash24Engine {
        return SipHash24Engine{
            .v0 = 0x736f6d6570736575 ^ k0,
            .v1 = 0x646f72616e646f6d ^ k1,
            .v2 = 0x6c7967656e657261 ^ k0,
            .v3 = 0x7465646279746573 ^ k1,
            .buf = [0, 0, 0, 0, 0, 0, 0, 0],
            .buf_len = 0,
            .total_len = 0,
        };
    }

    /// Initializes SipHash-2-4 with a 16-byte little-endian key slice.
    pub static fn withKeyBytes(key: [16]u8): SipHash24Engine {
        return SipHash24Engine.withKeys(readLe64(&key, 0), readLe64(&key, 8));
    }

    /// Initializes SipHash-2-4 with zero keys `(0, 0)`.
    pub static fn init(): SipHash24Engine {
        return SipHash24Engine.withKeys(0, 0);
    }

    fn sipRound(*_) {
        _.v0 +%= _.v1;
        _.v1 = rotl64(_.v1, 13);
        _.v1 ^= _.v0;
        _.v0 = rotl64(_.v0, 32);

        _.v2 +%= _.v3;
        _.v3 = rotl64(_.v3, 16);
        _.v3 ^= _.v2;

        _.v0 +%= _.v3;
        _.v3 = rotl64(_.v3, 21);
        _.v3 ^= _.v0;

        _.v2 +%= _.v1;
        _.v1 = rotl64(_.v1, 17);
        _.v1 ^= _.v2;
        _.v2 = rotl64(_.v2, 32);
    }

    fn compressWord(*_, m: u64) {
        _.v3 ^= m;
        _.sipRound();
        _.sipRound();
        _.v0 ^= m;
    }

    pub fn input(*_, data: []const u8) {
        if (data.len == 0) return;
        _.total_len += @as(u64, data.len);
        let pos: usize = 0;

        if (_.buf_len > 0) {
            const need = 8 - _.buf_len;
            const take = if (data.len < need) data.len else need;
            @memcpy(_.buf[_.buf_len .. _.buf_len + take], data[0..take]);
            _.buf_len += take;
            pos += take;
            if (_.buf_len == 8) {
                _.compressWord(readLe64(&_.buf, 0));
                _.buf_len = 0;
            }
        }

        while (pos + 8 <= data.len) {
            _.compressWord(readLe64(data, pos));
            pos += 8;
        }

        const rem = data.len - pos;
        if (rem > 0) {
            @memcpy(_.buf[0..rem], data[pos..data.len]);
            _.buf_len = rem;
        }
    }

    pub fn inputByte(*_, b: u8) {
        const arr: [1]u8 = [b];
        _.input(&arr);
    }

    pub fn nBytesHashed(): u64 {
        return _.total_len;
    }

    /// Finalizes the SipHash-2-4 digest without mutating this engine.
    pub fn finalize(): SipHash24 {
        let st = SipHash24Engine { v0: _.v0, v1: _.v1, v2: _.v2, v3: _.v3, buf: _.buf, buf_len: _.buf_len, total_len: _.total_len };
        let b: u64 = (@as(u64, st.total_len & 0xff)) << 56;
        for (i of 0..st.buf_len) {
            const shift: u6 = @intCast(i * 8);
            b |= (@as(u64, st.buf[i])) << shift;
        }
        st.compressWord(b);
        st.v2 ^= 0xff;
        st.sipRound();
        st.sipRound();
        st.sipRound();
        st.sipRound();
        const out_u64 = st.v0 ^ st.v1 ^ st.v2 ^ st.v3;
        return SipHash24.fromU64(out_u64);
    }
}

/// 64-bit SipHash-2-4 digest (`bitcoin_hashes::siphash24::Hash`).
pub struct SipHash24 {
    pub bytes: [SIPHASH24_LEN]u8,

    pub const LEN: usize = SIPHASH24_LEN;
    pub const DISPLAY_BACKWARD: bool = false;

    pub static fn hashWithKeys(k0: u64, k1: u64, data: []const u8): SipHash24 {
        let eng = SipHash24Engine.withKeys(k0, k1);
        eng.input(data);
        return eng.finalize();
    }

    pub static fn hash(data: []const u8): SipHash24 {
        return SipHash24.hashWithKeys(0, 0, data);
    }

    pub static fn fromU64(v: u64): SipHash24 {
        let out: [SIPHASH24_LEN]u8 = undefined;
        writeLe64(&out, v);
        return SipHash24{ .bytes = out };
    }

    pub static fn fromByteArray(bytes: [SIPHASH24_LEN]u8): SipHash24 {
        return SipHash24{ .bytes = bytes };
    }

    pub static fn fromSlice(slice: []const u8): HashError!SipHash24 {
        if (slice.len != SIPHASH24_LEN) return HashError.InvalidLength;
        let out: [SIPHASH24_LEN]u8 = undefined;
        @memcpy(&out, slice);
        return SipHash24{ .bytes = out };
    }

    pub static fn fromHex(hex: []const u8): HashError!SipHash24 {
        let out: [SIPHASH24_LEN]u8 = undefined;
        try decodeHexOptionalPrefix(hex, &out, false);
        return SipHash24{ .bytes = out };
    }

    pub fn asU64(): u64 {
        const res = readLe64(&_.bytes, 0);
        return res;
    }

    pub fn toByteArray(): [SIPHASH24_LEN]u8 {
        return _.bytes;
    }

    pub fn asSlice(*_): []const u8 {
        return &_.bytes;
    }

    pub fn toHex(): [16]u8 {
        let out: [16]u8 = undefined;
        * = encodeHexLower(&_.bytes, &out) catch unreachable;
        return out;
    }

    pub fn toUpperHex(): [16]u8 {
        let out: [16]u8 = undefined;
        * = encodeHexUpper(&_.bytes, &out) catch unreachable;
        return out;
    }

    pub fn eql(other: SipHash24): bool {
        return _.asU64() == other.asU64();
    }

    pub fn cmp(other: SipHash24): std.math.Order {
        const res = cmpBytes(&_.bytes, &other.bytes);
        return res;
    }
}
