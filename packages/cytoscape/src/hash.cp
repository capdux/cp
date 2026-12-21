// Cytoscape hashing utilities: FNV-1a, djb2, Murmur3, integer/sequence hashing, and fast integer hash table
// Ported from cytoscape/src/util/hash.mjs
const std = @import("std");

pub const FNV1A_32_OFFSET: u32 = 2166136261;
pub const FNV1A_32_PRIME: u32 = 16777619;
pub const FNV1A_64_OFFSET: u64 = 14695981039346656037;
pub const FNV1A_64_PRIME: u64 = 1099511628211;

/// SDBM/djb2-style integer combiner matching Cytoscape's util/hash.mjs `hashInt(num, seed)`.
pub fn hashInt(num: u32, seed: u32): u32 {
    return (seed *% 65599) +% num;
}

/// Cytoscape `hashIterableInts` — hashes a slice of u32 integers with initial seed 0.
pub fn hashIntsArray(ints: []const u32): u32 {
    let h: u32 = 0;
    for (n of ints) {
        h = hashInt(n, h);
    }
    return h;
}

/// Cytoscape `hashIterableInts` with custom seed.
pub fn hashIntsWithSeed(ints: []const u32, seed: u32): u32 {
    let h: u32 = seed;
    for (n of ints) {
        h = hashInt(n, h);
    }
    return h;
}

/// Hash a slice of signed 32-bit integers.
pub fn hashI32Array(ints: []const i32): u32 {
    let h: u32 = 0;
    for (n of ints) {
        h = hashInt(@bitCast(n), h);
    }
    return h;
}

/// Hash a 64-bit float via its IEEE-754 bit pattern.
pub fn hashF64(val: f64, seed: u32): u32 {
    const bits: u64 = @bitCast(val);
    const lo: u32 = @truncate(bits);
    const hi: u32 = @truncate(bits >> 32);
    return hashInt(hi, hashInt(lo, seed));
}

/// Cytoscape `hashString(str, seed)` — SDBM hash over UTF-8 bytes.
pub fn hashString(s: []const u8, seed: u32): u32 {
    let h: u32 = seed;
    for (ch of s) {
        h = hashInt(@as(u32, ch), h);
    }
    return h;
}

/// FNV-1a 32-bit hash over byte slice.
pub fn fnv1a32(data: []const u8): u32 {
    let h: u32 = FNV1A_32_OFFSET;
    for (b of data) {
        h ^= @as(u32, b);
        h *%= FNV1A_32_PRIME;
    }
    return h;
}

/// FNV-1a 32-bit incremental update.
pub fn fnv1a32Update(seed: u32, data: []const u8): u32 {
    let h: u32 = seed;
    for (b of data) {
        h ^= @as(u32, b);
        h *%= FNV1A_32_PRIME;
    }
    return h;
}

/// FNV-1a 64-bit hash over byte slice.
pub fn fnv1a64(data: []const u8): u64 {
    let h: u64 = FNV1A_64_OFFSET;
    for (b of data) {
        h ^= @as(u64, b);
        h *%= FNV1A_64_PRIME;
    }
    return h;
}

/// FNV-1a 64-bit incremental update.
pub fn fnv1a64Update(seed: u64, data: []const u8): u64 {
    let h: u64 = seed;
    for (b of data) {
        h ^= @as(u64, b);
        h *%= FNV1A_64_PRIME;
    }
    return h;
}

/// DJB2 32-bit hash.
pub fn djb2(data: []const u8): u32 {
    let h: u32 = 5381;
    for (b of data) {
        h = ((h << 5) +% h) +% @as(u32, b);
    }
    return h;
}

/// MurmurHash3 32-bit finalizer (fmix32).
pub fn fmix32(kIn: u32): u32 {
    let k = kIn;
    k ^= k >> 16;
    k *%= 0x85ebca6b;
    k ^= k >> 13;
    k *%= 0xc2b2ae35;
    k ^= k >> 16;
    return k;
}

/// MurmurHash3 64-bit finalizer (fmix64).
pub fn fmix64(kIn: u64): u64 {
    let k = kIn;
    k ^= k >> 33;
    k *%= 0xff51afd7ed558ccd;
    k ^= k >> 33;
    k *%= 0xc4ceb9fe1a85ec53;
    k ^= k >> 33;
    return k;
}

/// MurmurHash3 x86 32-bit hash.
pub fn murmur3_32(data: []const u8, seed: u32): u32 {
    const c1: u32 = 0xcc9e2d51;
    const c2: u32 = 0x1b873593;
    let h1: u32 = seed;
    const nblocks = data.len / 4;
    let i: usize = 0;
    while (i < nblocks) {
        const off = i * 4;
        let k1: u32 = @as(u32, data[off])
            | (@as(u32, data[off + 1]) << 8)
            | (@as(u32, data[off + 2]) << 16)
            | (@as(u32, data[off + 3]) << 24);
        k1 *%= c1;
        k1 = std.math.rotl(u32, k1, 15);
        k1 *%= c2;

        h1 ^= k1;
        h1 = std.math.rotl(u32, h1, 13);
        h1 = h1 *% 5 +% 0xe6546b64;
        i += 1;
    }

    const tailOff = nblocks * 4;
    const rem = data.len & 3;
    let k1: u32 = 0;
    if (rem >= 3) k1 ^= @as(u32, data[tailOff + 2]) << 16;
    if (rem >= 2) k1 ^= @as(u32, data[tailOff + 1]) << 8;
    if (rem >= 1) {
        k1 ^= @as(u32, data[tailOff]);
        k1 *%= c1;
        k1 = std.math.rotl(u32, k1, 15);
        k1 *%= c2;
        h1 ^= k1;
    }

    h1 ^= @as(u32, @truncate(data.len));
    return fmix32(h1);
}

/// Combine two 64-bit hashes (Boost-style hash_combine).
pub fn combineHash64(a: u64, b: u64): u64 {
    return a ^ (b +% 0x9e3779b97f4a7c15 +% (a << 6) +% (a >> 2));
}

/// Combine two 32-bit hashes.
pub fn combineHash32(a: u32, b: u32): u32 {
    return a ^ (b +% 0x9e3779b9 +% (a << 6) +% (a >> 2));
}

/// Hash a pair of node indices symmetrically (undirected edge hash).
pub fn hashUndirectedPair(a: usize, b: usize): u64 {
    const lo: u64 = @as(u64, @intCast(if (a < b) a else b));
    const hi: u64 = @as(u64, @intCast(if (a < b) b else a));
    return fmix64(combineHash64(lo, hi));
}

/// Hash a directed pair of node indices (source -> target).
pub fn hashDirectedPair(src: usize, tgt: usize): u64 {
    return fmix64(combineHash64(@as(u64, @intCast(src)), @as(u64, @intCast(tgt))));
}

/// Hash a 2D spatial grid cell coordinate (cx, cy).
pub fn hashGridCell(cx: i32, cy: i32): u64 {
    const ux: u64 = @as(u64, @as(u32, @bitCast(cx)));
    const uy: u64 = @as(u64, @as(u32, @bitCast(cy)));
    return fmix64((ux << 32) | uy);
}

/// Open-addressed hash set of `usize` indices with O(1) lookup, used for fast collection set operations.
pub struct UsizeHashSet {
    pub keys: []usize = &.{},
    pub states: []u8 = &.{}, // 0 = empty, 1 = occupied, 2 = tombstone
    pub count: usize = 0,
    pub used: usize = 0,

    pub static fn init(): UsizeHashSet {
        return UsizeHashSet{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.keys.len > 0) unsafe { allocator.free(_.keys); }
        if (_.states.len > 0) unsafe { allocator.free(_.states); }
        _.keys = &.{};
        _.states = &.{};
        _.count = 0;
        _.used = 0;
    }

    pub fn clear(*_) {
        if (_.states.len > 0) {
            @memset(_.states, 0);
        }
        _.count = 0;
        _.used = 0;
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn grow(*_, allocator: std.mem.Allocator, newCapIn: usize): !void {
        let cap: usize = 16;
        while (cap < newCapIn) cap *= 2;
        let newKeys = try unsafe { allocator.alloc(usize, cap) };
        errdefer { unsafe { allocator.free(newKeys); } }
        let newStates = try unsafe { allocator.alloc(u8, cap) };
        @memset(newStates, 0);

        const mask = cap - 1;
        let i: usize = 0;
        while (i < _.states.len) {
            if (_.states[i] == 1) {
                const k = _.keys[i];
                let idx = @as(usize, @truncate(fmix64(@as(u64, @intCast(k))))) & mask;
                while (newStates[idx] == 1) {
                    idx = (idx + 1) & mask;
                }
                newKeys[idx] = k;
                newStates[idx] = 1;
            }
            i += 1;
        }

        if (_.keys.len > 0) unsafe { allocator.free(_.keys); }
        if (_.states.len > 0) unsafe { allocator.free(_.states); }
        _.keys = newKeys;
        _.states = newStates;
        _.used = _.count;
    }

    pub fn contains(key: usize): bool {
        if (_.count == 0 || _.states.len == 0) return false;
        const mask = _.states.len - 1;
        let idx = @as(usize, @truncate(fmix64(@as(u64, @intCast(key))))) & mask;
        let probes: usize = 0;
        while (probes < _.states.len) {
            const st = _.states[idx];
            if (st == 0) return false;
            if (st == 1 && _.keys[idx] == key) return true;
            idx = (idx + 1) & mask;
            probes += 1;
        }
        return false;
    }

    pub fn insert(*_, allocator: std.mem.Allocator, key: usize): !bool {
        if (_.states.len == 0 || (_.used + 1) * 10 >= _.states.len * 7) {
            const nextCap = if (_.states.len == 0) @as(usize, 16) else _.states.len * 2;
            try _.grow(allocator, nextCap);
        }
        const mask = _.states.len - 1;
        let idx = @as(usize, @truncate(fmix64(@as(u64, @intCast(key))))) & mask;
        let firstTombstone: usize? = null;
        while (true) {
            const st = _.states[idx];
            if (st == 0) {
                const dst = firstTombstone orelse idx;
                if (firstTombstone == null) _.used += 1;
                _.keys[dst] = key;
                _.states[dst] = 1;
                _.count += 1;
                return true;
            } else if (st == 1) {
                if (_.keys[idx] == key) return false;
            } else if (firstTombstone == null) {
                firstTombstone = idx;
            }
            idx = (idx + 1) & mask;
        }
    }

    pub fn remove(*_, key: usize): bool {
        if (_.count == 0 || _.states.len == 0) return false;
        const mask = _.states.len - 1;
        let idx = @as(usize, @truncate(fmix64(@as(u64, @intCast(key))))) & mask;
        let probes: usize = 0;
        while (probes < _.states.len) {
            const st = _.states[idx];
            if (st == 0) return false;
            if (st == 1 && _.keys[idx] == key) {
                _.states[idx] = 2;
                _.count -= 1;
                return true;
            }
            idx = (idx + 1) & mask;
            probes += 1;
        }
        return false;
    }
}

/// Fast string-to-usize open-addressed hash map for element ID lookup (`getElementById`).
pub struct StringIndexMap {
    pub keys: [][]const u8 = &.{},
    pub vals: []usize = &.{},
    pub hashes: []u64 = &.{},
    pub states: []u8 = &.{},
    pub count: usize = 0,
    pub used: usize = 0,

    pub static fn init(): StringIndexMap {
        return StringIndexMap{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.keys.len > 0) unsafe { allocator.free(_.keys); }
        if (_.vals.len > 0) unsafe { allocator.free(_.vals); }
        if (_.hashes.len > 0) unsafe { allocator.free(_.hashes); }
        if (_.states.len > 0) unsafe { allocator.free(_.states); }
        _.keys = &.{};
        _.vals = &.{};
        _.hashes = &.{};
        _.states = &.{};
        _.count = 0;
        _.used = 0;
    }

    pub fn clear(*_) {
        if (_.states.len > 0) @memset(_.states, 0);
        _.count = 0;
        _.used = 0;
    }

    pub fn grow(*_, allocator: std.mem.Allocator, newCapIn: usize): !void {
        let cap: usize = 16;
        while (cap < newCapIn) cap *= 2;
        let newKeys = try unsafe { allocator.alloc([]const u8, cap) };
        errdefer { unsafe { allocator.free(newKeys); } }
        let newVals = try unsafe { allocator.alloc(usize, cap) };
        errdefer { unsafe { allocator.free(newVals); } }
        let newHashes = try unsafe { allocator.alloc(u64, cap) };
        errdefer { unsafe { allocator.free(newHashes); } }
        let newStates = try unsafe { allocator.alloc(u8, cap) };
        @memset(newStates, 0);

        const mask = cap - 1;
        let i: usize = 0;
        while (i < _.states.len) {
            if (_.states[i] == 1) {
                const h = _.hashes[i];
                let idx = @as(usize, @truncate(h)) & mask;
                while (newStates[idx] == 1) {
                    idx = (idx + 1) & mask;
                }
                newKeys[idx] = _.keys[i];
                newVals[idx] = _.vals[i];
                newHashes[idx] = h;
                newStates[idx] = 1;
            }
            i += 1;
        }

        if (_.keys.len > 0) unsafe { allocator.free(_.keys); }
        if (_.vals.len > 0) unsafe { allocator.free(_.vals); }
        if (_.hashes.len > 0) unsafe { allocator.free(_.hashes); }
        if (_.states.len > 0) unsafe { allocator.free(_.states); }
        _.keys = newKeys;
        _.vals = newVals;
        _.hashes = newHashes;
        _.states = newStates;
        _.used = _.count;
    }

    pub fn get(key: []const u8): usize? {
        if (_.count == 0 || _.states.len == 0) return null;
        const h = fnv1a64(key);
        const mask = _.states.len - 1;
        let idx = @as(usize, @truncate(h)) & mask;
        let probes: usize = 0;
        while (probes < _.states.len) {
            const st = _.states[idx];
            if (st == 0) return null;
            if (st == 1 && _.hashes[idx] == h && std.mem.eql(u8, _.keys[idx], key)) {
                return _.vals[idx];
            }
            idx = (idx + 1) & mask;
            probes += 1;
        }
        return null;
    }

    pub fn put(*_, allocator: std.mem.Allocator, key: []const u8, val: usize): !void {
        if (_.states.len == 0 || (_.used + 1) * 10 >= _.states.len * 7) {
            const nextCap = if (_.states.len == 0) @as(usize, 16) else _.states.len * 2;
            try _.grow(allocator, nextCap);
        }
        const h = fnv1a64(key);
        const mask = _.states.len - 1;
        let idx = @as(usize, @truncate(h)) & mask;
        let firstTombstone: usize? = null;
        while (true) {
            const st = _.states[idx];
            if (st == 0) {
                const dst = firstTombstone orelse idx;
                if (firstTombstone == null) _.used += 1;
                _.keys[dst] = key;
                _.vals[dst] = val;
                _.hashes[dst] = h;
                _.states[dst] = 1;
                _.count += 1;
                return;
            } else if (st == 1) {
                if (_.hashes[idx] == h && std.mem.eql(u8, _.keys[idx], key)) {
                    _.vals[idx] = val;
                    return;
                }
            } else if (firstTombstone == null) {
                firstTombstone = idx;
            }
            idx = (idx + 1) & mask;
        }
    }

    pub fn remove(*_, key: []const u8): bool {
        if (_.count == 0 || _.states.len == 0) return false;
        const h = fnv1a64(key);
        const mask = _.states.len - 1;
        let idx = @as(usize, @truncate(h)) & mask;
        let probes: usize = 0;
        while (probes < _.states.len) {
            const st = _.states[idx];
            if (st == 0) return false;
            if (st == 1 && _.hashes[idx] == h && std.mem.eql(u8, _.keys[idx], key)) {
                _.states[idx] = 2;
                _.count -= 1;
                return true;
            }
            idx = (idx + 1) & mask;
            probes += 1;
        }
        return false;
    }
}
