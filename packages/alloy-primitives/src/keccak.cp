// Keccak-256 hashing, EIP-191 message hashing, and Keccak cache
// Ported from alloy-primitives/src/utils/mod.rs & utils/keccak_cache.rs
const std = @import("std");
import { AlloyErr } from "./errors.cp";

// The Keccak-256 hash of the empty byte slice "":
// 0xc5d2460186f7233c927e7db2dcc703c0e500b653ca82273b7bfad8045d85a470
pub const KECCAK256_EMPTY_BYTES: [32]u8 = [
    0xc5, 0xd2, 0x46, 0x01, 0x86, 0xf7, 0x23, 0x3c,
    0x92, 0x7e, 0x7d, 0xb2, 0xdc, 0xc7, 0x03, 0xc0,
    0xe5, 0x00, 0xb6, 0x53, 0xca, 0x82, 0x27, 0x3b,
    0x7b, 0xfa, 0xd8, 0x04, 0x5d, 0x85, 0xa4, 0x70,
];

// EIP-191 personal_sign prefix
pub const EIP191_PREFIX: string = "\x19Ethereum Signed Message:\n";

// Streaming Keccak-256 hasher (Ethereum original Keccak with 0x01 domain separator)
pub struct Keccak256 {
    pub hasher: std.crypto.hash.sha3.Keccak256;

    pub static fn init(): Keccak256 {
        return Keccak256{
            hasher: std.crypto.hash.sha3.Keccak256.init(.{}),
        };
    }

    pub fn update(*_, data: []const u8) {
        _.hasher.update(data);
    }

    pub fn updateByte(*_, b: u8) {
        const arr: [1]u8 = [b];
        _.hasher.update(&arr);
    }

    pub fn updateU64Be(*_, v: u64) {
        let buf: [8]u8 = [0; 8];
        std.mem.writeInt(u64, &buf, v, .big);
        _.hasher.update(&buf);
    }

    pub fn updateU32Be(*_, v: u32) {
        let buf: [4]u8 = [0; 4];
        std.mem.writeInt(u32, &buf, v, .big);
        _.hasher.update(&buf);
    }

    pub fn finalize(*_): [32]u8 {
        let out: [32]u8 = [0; 32];
        _.hasher.final(&out);
        return out;
    }

    pub fn finalizeInto(*_, out: *[32]u8) {
        _.hasher.final(out);
    }

    pub fn clone(): Keccak256 {
        return Keccak256{ hasher: _.hasher };
    }

    pub fn finalizeClone(): [32]u8 {
        let copy = _.hasher;
        let out: [32]u8 = [0; 32];
        copy.final(&out);
        return out;
    }
}

pub fn keccak256Raw(data: []const u8): [32]u8 {
    if (data.len == 0) {
        return KECCAK256_EMPTY_BYTES;
    }
    let out: [32]u8 = [0; 32];
    std.crypto.hash.sha3.Keccak256.hash(data, &out, .{});
    return out;
}

pub fn keccak256UncachedRaw(data: []const u8): [32]u8 {
    let out: [32]u8 = [0; 32];
    std.crypto.hash.sha3.Keccak256.hash(data, &out, .{});
    return out;
}

pub fn keccak256ConcatRaw(a: []const u8, b: []const u8): [32]u8 {
    let h = Keccak256.init();
    h.update(a);
    h.update(b);
    return h.finalize();
}

pub fn keccak256Concat3Raw(a: []const u8, b: []const u8, c: []const u8): [32]u8 {
    let h = Keccak256.init();
    h.update(a);
    h.update(b);
    h.update(c);
    return h.finalize();
}

// Compute 4-byte Ethereum ABI function selector: keccak256(sig)[0..4]
pub fn selectorRaw(signature: string): [4]u8 {
    const digest = keccak256Raw(signature);
    return [digest[0], digest[1], digest[2], digest[3]];
}

// Compute EIP-191 personal message hash:
// keccak256("\x19Ethereum Signed Message:\n" || len(msg).to_string() || msg)
pub fn eip191HashMessageRaw(message: []const u8): [32]u8 {
    let h = Keccak256.init();
    h.update(EIP191_PREFIX);
    let len_buf: [24]u8 = [0; 24];
    const len_str = formatUsizeDecimal(message.len, &len_buf);
    h.update(len_str);
    h.update(message);
    return h.finalize();
}

// Compute EIP-191 structured data hash:
// keccak256("\x19\x01" || domain_separator || struct_hash)
pub fn eip712HashStructRaw(domain_separator: [32]u8, struct_hash: [32]u8): [32]u8 {
    let h = Keccak256.init();
    const prefix: [2]u8 = [0x19, 0x01];
    h.update(&prefix);
    h.update(&domain_separator);
    h.update(&struct_hash);
    return h.finalize();
}

// Compute EIP-191 data with intended validator (version 0x00):
// keccak256("\x19\x00" || validator_address || data)
pub fn eip191ValidatorHashRaw(validator: [20]u8, data: []const u8): [32]u8 {
    let h = Keccak256.init();
    const prefix: [2]u8 = [0x19, 0x00];
    h.update(&prefix);
    h.update(&validator);
    h.update(data);
    return h.finalize();
}

fn formatUsizeDecimal(val: usize, buf: *[24]u8): []const u8 {
    if (val == 0) {
        buf[23] = '0';
        return buf[23..24];
    }
    let tmp = val;
    let pos: usize = 24;
    while (tmp > 0) {
        pos -= 1;
        buf[pos] = ('0' as u8) + ((tmp % 10) as u8);
        tmp /= 10;
    }
    return buf[pos..24];
}

// Direct-mapped Keccak-256 cache for repeated short inputs (matching utils/keccak_cache.rs)
pub const KECCAK_CACHE_MAX_KEY_LEN: usize = 128;

pub struct KeccakCacheEntry {
    pub occupied: bool = false;
    pub key_hash: u64 = 0;
    pub key_len: usize = 0;
    pub key: [KECCAK_CACHE_MAX_KEY_LEN]u8 = [0; KECCAK_CACHE_MAX_KEY_LEN];
    pub digest: [32]u8 = [0; 32];
}

pub struct KeccakCacheStats {
    pub hits: u64 = 0;
    pub misses: u64 = 0;
    pub bypassed: u64 = 0;
    pub capacity: usize = 0;

    pub fn hitRate(): f64 {
        const total = _.hits + _.misses;
        if (total == 0) {
            return 0.0;
        }
        return (_.hits as f64) / (total as f64);
    }
}

pub struct KeccakCache {
    pub alloc: std.mem.Allocator;
    pub entries: []KeccakCacheEntry;
    pub mask: usize;
    pub hits: u64 = 0;
    pub misses: u64 = 0;
    pub bypassed: u64 = 0;

    pub static fn init(alloc: std.mem.Allocator, capacity_pow2: usize): !KeccakCache {
        let cap: usize = 64;
        while (cap < capacity_pow2 && cap < (1 << 20)) {
            cap <<= 1;
        }
        let entries = unsafe { alloc.alloc(KeccakCacheEntry, cap) }?;
        let i: usize = 0;
        while (i < cap) {
            entries[i] = KeccakCacheEntry{};
            i += 1;
        }
        return KeccakCache{
            alloc: alloc,
            entries: entries,
            mask: cap - 1,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.entries); }
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.entries.len) {
            _.entries[i].occupied = false;
            i += 1;
        }
        _.hits = 0;
        _.misses = 0;
        _.bypassed = 0;
    }

    pub fn hash(*_, data: []const u8): [32]u8 {
        if (data.len == 0) {
            _.hits += 1;
            return KECCAK256_EMPTY_BYTES;
        }
        if (data.len > KECCAK_CACHE_MAX_KEY_LEN) {
            _.bypassed += 1;
            return keccak256Raw(data);
        }
        const kh = fnv1a64(data);
        const slot = (kh as usize) & _.mask;
        const entry = *_.entries[slot];
        if (entry.occupied && entry.key_hash == kh && entry.key_len == data.len) {
            if (std.mem.eql(u8, entry.key[0..data.len], data)) {
                _.hits += 1;
                return entry.digest;
            }
        }
        _.misses += 1;
        const digest = keccak256Raw(data);
        entry.occupied = true;
        entry.key_hash = kh;
        entry.key_len = data.len;
        @memcpy(entry.key[0..data.len], data);
        entry.digest = digest;
        return digest;
    }

    pub fn stats(): KeccakCacheStats {
        return KeccakCacheStats{
            hits: _.hits,
            misses: _.misses,
            bypassed: _.bypassed,
            capacity: _.entries.len,
        };
    }
}

pub fn fnv1a64(data: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    let i: usize = 0;
    while (i < data.len) {
        h ^= (data[i] as u64);
        h = h *% 0x100000001b3;
        i += 1;
    }
    return h;
}
