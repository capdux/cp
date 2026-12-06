// Buffered streaming file-reader implementations for Rapidhash V1, V2, and V3.
// 1:1 port of `rapidhash/src/v1/rapid_file.rs`, `v2/rapid_file.rs`, and `v3/rapid_file.rs`.

import {
    rapidMix,
    rapidMum,
    readU32,
    readU32Combined,
    readU64,
} from "./util.cp";
import { RapidSecretsV1, rapidhashV1Finish } from "./v1.cp";
import { RapidSecretsV2, rapidhashV2Finish } from "./v2.cp";
import { RapidSecrets } from "./v3.cp";
import { RapidStreamHasherV3 } from "./stream.cp";

/// In-memory seekable byte reader mirroring `std::io::Read` + `File::metadata().len()`.
pub struct ByteReader {
    pub data: []const u8 = "";
    pub pos: usize = 0;

    pub static fn init(buf: []const u8): ByteReader {
        return ByteReader { data: buf, pos: 0 };
    }

    /// Total length of the underlying byte stream.
    pub fn totalLen(): usize {
        return _.data.len;
    }

    /// Remaining unread bytes.
    pub fn remaining(): usize {
        if (_.pos >= _.data.len) return 0;
        return _.data.len - _.pos;
    }

    /// Read up to `dst.len` bytes into `dst`, returning the number of bytes read.
    pub fn read(*_, dst: []u8): usize {
        const rem = _.remaining();
        const n = if (rem < dst.len) rem else dst.len;
        let i: usize = 0;
        while (i < n) {
            dst[i] = _.data[_.pos + i];
            i += 1;
        }
        _.pos += n;
        return n;
    }

    /// Read exact `dst.len` bytes; returns `false` on unexpected EOF.
    pub fn readExact(*_, dst: []u8): bool {
        if (_.remaining() < dst.len) return false;
        let i: usize = 0;
        while (i < dst.len) {
            dst[i] = _.data[_.pos + i];
            i += 1;
        }
        _.pos += dst.len;
        return true;
    }

    /// Reset cursor to the beginning.
    pub fn rewind(*_) {
        _.pos = 0;
    }
}

/// Incrementally hash a `ByteReader` using Rapidhash V1 with 48-byte chunking.
/// Mirrors `v1::rapid_file::rapidhash_v1_file_inline`.
pub fn rapidhashV1ReaderInline(reader: *ByteReader, secrets: RapidSecretsV1, protected: bool): u64 {
    const total_len = reader.totalLen();
    let seed = secrets.seed ^ @as(u64, total_len);
    let a: u64 = 0;
    let b: u64 = 0;

    if (total_len <= 16) {
        let small: [16]u8 = [0; 16];
        const n = reader.read(small[0..total_len]);
        const data = small[0..n];
        if (data.len >= 8) {
            const plast = data.len - 4;
            a ^= readU32Combined(data, 0, plast);
            b ^= readU32Combined(data, 4, plast - 4);
        } else if (data.len >= 4) {
            const plast = data.len - 4;
            a ^= readU32Combined(data, 0, plast);
            b ^= readU32Combined(data, 0, plast);
        } else if (data.len > 0) {
            a ^= (@as(u64, data[0]) << 56) | (@as(u64, data[data.len >> 1]) << 32) | @as(u64, data[data.len - 1]);
        }
    } else {
        let rem = total_len;
        let last16: [16]u8 = [0; 16];

        if (rem > 48) {
            let see1 = seed;
            let see2 = seed;
            let chunk: [48]u8 = [0; 48];
            while (rem >= 48) {
                * = reader.readExact(chunk[0..48]);
                const slice = chunk[0..48];
                seed = rapidMix(readU64(slice, 0) ^ secrets.secrets[0], readU64(slice, 8) ^ seed, protected);
                see1 = rapidMix(readU64(slice, 16) ^ secrets.secrets[1], readU64(slice, 24) ^ see1, protected);
                see2 = rapidMix(readU64(slice, 32) ^ secrets.secrets[2], readU64(slice, 40) ^ see2, protected);
                let k: usize = 0;
                while (k < 16) {
                    last16[k] = chunk[32 + k];
                    k += 1;
                }
                rem -= 48;
            }
            seed ^= see1 ^ see2;
        }

        let tail_buf: [64]u8 = [0; 64];
        let k: usize = 0;
        while (k < 16) {
            tail_buf[k] = last16[k];
            k += 1;
        }
        const read_n = reader.read(tail_buf[16..16 + rem]);
        const slice = tail_buf[16..16 + read_n];

        if (slice.len > 16) {
            seed = rapidMix(readU64(slice, 0) ^ secrets.secrets[2], readU64(slice, 8) ^ seed ^ secrets.secrets[1], protected);
            if (slice.len > 32) {
                seed = rapidMix(readU64(slice, 16) ^ secrets.secrets[2], readU64(slice, 24) ^ seed, protected);
            }
        }

        const combined = tail_buf[0..16 + read_n];
        a ^= readU64(combined, combined.len - 16);
        b ^= readU64(combined, combined.len - 8);
    }

    a ^= secrets.secrets[1];
    b ^= seed;

    const m = rapidMum(a, b, protected);
    return rapidhashV1Finish(m.lo, m.hi, @as(u64, total_len), secrets.secrets, protected);
}

/// Incrementally hash a `ByteReader` using Rapidhash V1 with default secrets.
pub fn rapidhashV1Reader(reader: *ByteReader): u64 {
    return rapidhashV1ReaderInline(reader, RapidSecretsV1.defaultSecrets(), false);
}

/// Incrementally hash a `ByteReader` using Rapidhash V2 (minor 0, 1, or 2) with 112/48-byte chunking.
/// Mirrors `v2::rapid_file::rapidhash_v2_file_inline`.
pub fn rapidhashV2ReaderInline(
    reader: *ByteReader,
    secrets: RapidSecretsV2,
    minor: u8,
    protected: bool,
): u64 {
    const total_len = reader.totalLen();
    let seed = secrets.seed ^ @as(u64, total_len);
    let a: u64 = 0;
    let b: u64 = 0;

    if (total_len <= 16) {
        let small: [16]u8 = [0; 16];
        const n = reader.read(small[0..total_len]);
        const data = small[0..n];
        if (data.len >= 4) {
            if (data.len >= 8) {
                const plast = data.len - 8;
                a ^= readU64(data, 0);
                b ^= readU64(data, plast);
            } else {
                const plast = data.len - 4;
                a ^= @as(u64, readU32(data, 0));
                b ^= @as(u64, readU32(data, plast));
            }
        } else if (data.len > 0) {
            if (minor < 2) {
                a ^= (@as(u64, data[0]) << 56) | (@as(u64, data[data.len >> 1]) << 32) | @as(u64, data[data.len - 1]);
            } else {
                a ^= (@as(u64, data[0]) << 56) | @as(u64, data[data.len - 1]);
                b ^= @as(u64, data[data.len >> 1]);
            }
        }
    } else if ((minor == 0 && total_len <= 56) || (minor > 0 && total_len <= 64)) {
        let med: [64]u8 = [0; 64];
        const n = reader.read(med[0..total_len]);
        const slice = med[0..n];
        seed = rapidMix(readU64(slice, 0) ^ secrets.secrets[0], readU64(slice, 8) ^ seed, protected);
        if (slice.len > 32) {
            seed = rapidMix(readU64(slice, 16) ^ secrets.secrets[1], readU64(slice, 24) ^ seed, protected);
            if (slice.len > 48) {
                const idx: usize = if (minor < 2) 0 else 1;
                seed = rapidMix(readU64(slice, 32) ^ secrets.secrets[idx], readU64(slice, 40) ^ seed, protected);
            }
        }
        a ^= readU64(slice, slice.len - 16);
        b ^= readU64(slice, slice.len - 8);
    } else {
        let rem = total_len;
        let see1 = seed;
        let see2 = seed;
        let see3 = seed;
        let see4 = seed;
        let see5 = seed;
        let see6 = seed;
        let last16: [16]u8 = [0; 16];

        let chunk112: [112]u8 = [0; 112];
        while (rem >= 112) {
            * = reader.readExact(chunk112[0..112]);
            const s = chunk112[0..112];
            seed = rapidMix(readU64(s, 0) ^ secrets.secrets[0], readU64(s, 8) ^ seed, protected);
            see1 = rapidMix(readU64(s, 16) ^ secrets.secrets[1], readU64(s, 24) ^ see1, protected);
            see2 = rapidMix(readU64(s, 32) ^ secrets.secrets[2], readU64(s, 40) ^ see2, protected);
            see3 = rapidMix(readU64(s, 48) ^ secrets.secrets[3], readU64(s, 56) ^ see3, protected);
            see4 = rapidMix(readU64(s, 64) ^ secrets.secrets[4], readU64(s, 72) ^ see4, protected);
            see5 = rapidMix(readU64(s, 80) ^ secrets.secrets[5], readU64(s, 88) ^ see5, protected);
            see6 = rapidMix(readU64(s, 96) ^ secrets.secrets[6], readU64(s, 104) ^ see6, protected);
            let k: usize = 0;
            while (k < 16) {
                last16[k] = chunk112[96 + k];
                k += 1;
            }
            rem -= 112;
        }

        let chunk48: [48]u8 = [0; 48];
        while (rem >= 48) {
            * = reader.readExact(chunk48[0..48]);
            const s = chunk48[0..48];
            seed = rapidMix(readU64(s, 0) ^ secrets.secrets[0], readU64(s, 8) ^ seed, protected);
            see1 = rapidMix(readU64(s, 16) ^ secrets.secrets[1], readU64(s, 24) ^ see1, protected);
            see2 = rapidMix(readU64(s, 32) ^ secrets.secrets[2], readU64(s, 40) ^ see2, protected);
            let k: usize = 0;
            while (k < 16) {
                last16[k] = chunk48[32 + k];
                k += 1;
            }
            rem -= 48;
        }

        see3 ^= see4;
        see5 ^= see6;
        seed ^= see1;
        see3 ^= see2;
        seed ^= see5;
        seed ^= see3;

        let tail_buf: [64]u8 = [0; 64];
        let k: usize = 0;
        while (k < 16) {
            tail_buf[k] = last16[k];
            k += 1;
        }
        const read_n = reader.read(tail_buf[16..16 + rem]);
        const slice = tail_buf[16..16 + read_n];

        if (slice.len > 16) {
            seed = rapidMix(readU64(slice, 0) ^ secrets.secrets[2], readU64(slice, 8) ^ seed, protected);
            if (slice.len > 32) {
                seed = rapidMix(readU64(slice, 16) ^ secrets.secrets[2], readU64(slice, 24) ^ seed, protected);
            }
        }

        const combined = tail_buf[0..16 + read_n];
        a ^= readU64(combined, combined.len - 16);
        b ^= readU64(combined, combined.len - 8);
    }

    a ^= secrets.secrets[1];
    b ^= seed;

    const m = rapidMum(a, b, protected);
    return rapidhashV2Finish(m.lo, m.hi, @as(u64, total_len), secrets.secrets, protected);
}

/// Incrementally hash a `ByteReader` using Rapidhash V2.2 with default secrets.
pub fn rapidhashV2_2Reader(reader: *ByteReader): u64 {
    return rapidhashV2ReaderInline(reader, RapidSecretsV2.defaultSecrets(), 2, false);
}

/// Incrementally hash a `ByteReader` using Rapidhash V3 via `RapidStreamHasherV3`.
/// Mirrors `v3::rapid_file::rapidhash_v3_file_inline`.
pub fn rapidhashV3ReaderInline(reader: *ByteReader, secrets: RapidSecrets, protected: bool): u64 {
    let hasher = RapidStreamHasherV3.initWithOptions(secrets, true, protected);
    let buf: [256]u8 = [0; 256];
    while (reader.remaining() > 0) {
        const n = reader.read(buf[0..256]);
        if (n == 0) break;
        hasher.write(buf[0..n]);
    }
    return hasher.finish();
}

/// Incrementally hash a `ByteReader` using Rapidhash V3 with default secrets.
pub fn rapidhashV3Reader(reader: *ByteReader): u64 {
    return rapidhashV3ReaderInline(reader, RapidSecrets.defaultSecrets(), false);
}
