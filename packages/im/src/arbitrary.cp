// packages/im/src/arbitrary.cp
// Deterministic arbitrary/proptest/quickcheck generators for `im` persistent collections.
// Ported from `im/src/arbitrary.rs`, `im/src/proptest.rs`, and `im/src/quickcheck.rs`.
const std = @import("std");
import { ImError } from "./config.cp";
import { Xoshiro256Plus } from "./vector/sort.cp";
import { Vector } from "./vector/mod.cp";
import { ImHashMap } from "./hash/map.cp";
import { ImHashSet } from "./hash/set.cp";
import { OrdMap } from "./ord/map.cp";
import { OrdSet } from "./ord/set.cp";

/// Error set for arbitrary generation from raw byte buffers.
pub error ArbitraryError {
    NotEnoughData,
    OutOfMemory,
}

/// Cursor over an unstructured byte slice mirroring `arbitrary::Unstructured`.
pub struct ImUnstructured {
    pub bytes: []const u8,
    pub offset: usize,

    pub static fn new(bytes: []const u8): ImUnstructured {
        return ImUnstructured {
            bytes: bytes,
            offset: 0,
        };
    }

    pub fn remaining(): usize {
        return _.bytes.len - _.offset;
    }

    pub fn isEmpty(): bool {
        return _.offset >= _.bytes.len;
    }

    pub fn takeU8(*_): !u8 {
        if (_.offset >= _.bytes.len) return ArbitraryError.NotEnoughData;
        const b = _.bytes[_.offset];
        _.offset += 1;
        return b;
    }

    pub fn takeI32(*_): !i32 {
        if (_.offset + 4 > _.bytes.len) return ArbitraryError.NotEnoughData;
        const b0: u32 = _.bytes[_.offset];
        const b1: u32 = _.bytes[_.offset + 1];
        const b2: u32 = _.bytes[_.offset + 2];
        const b3: u32 = _.bytes[_.offset + 3];
        _.offset += 4;
        const raw: u32 = b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
        return @as(i32, @bitCast(raw));
    }

    pub fn takeU64(*_): !u64 {
        if (_.offset + 8 > _.bytes.len) return ArbitraryError.NotEnoughData;
        let acc: u64 = 0;
        let i: usize = 0;
        while (i < 8) {
            acc |= (@as(u64, _.bytes[_.offset + i]) << @as(u6, @intCast(i * 8)));
            i += 1;
        }
        _.offset += 8;
        return acc;
    }

    pub fn intInRange(*_, min: usize, max: usize): !usize {
        if (max <= min) return min;
        const raw = try _.takeU8();
        return min + (@as(usize, raw) % (max - min + 1));
    }
}

/// Property-testing generator helpers for `Vector<A>`, `ImHashMap<K, V>`, `ImHashSet<A>`,
/// `OrdMap<K, V>`, and `OrdSet<A>`.
pub struct ArbitraryVector<A> {
    /// Generate a `Vector<A>` from `ImUnstructured` up to `max_len` items.
    pub static fn fromUnstructured(
        allocator: std.mem.Allocator,
        u: *ImUnstructured,
        max_len: usize,
        gen_fn: fn(*ImUnstructured): ArbitraryError!A,
    ): !Vector<A> {
        let out = Vector<A>.withAllocator(allocator);
        errdefer out.deinit();
        if (u.isEmpty() || max_len == 0) return out;
        const target_len = u.intInRange(0, max_len) catch 0;
        let i: usize = 0;
        while (i < target_len && !u.isEmpty()) {
            const val = gen_fn(u) catch break;
            try out.pushBack(val);
            i += 1;
        }
        return out;
    }

    /// Generate a deterministic pseudo-random `Vector<A>` of length in `[min_len, max_len]`.
    pub static fn seeded(
        allocator: std.mem.Allocator,
        seed: u64,
        min_len: usize,
        max_len: usize,
        gen_fn: fn(*Xoshiro256Plus): A,
    ): !Vector<A> {
        let rng = Xoshiro256Plus.seedFromU64(seed);
        const count = if (max_len > min_len) rng.genRange(min_len, max_len + 1) else min_len;
        let out = Vector<A>.withAllocator(allocator);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < count) {
            try out.pushBack(gen_fn(&rng));
            i += 1;
        }
        return out;
    }
}

/// Property-testing generator helpers for `ImHashMap<K, V>`.
pub struct ArbitraryHashMap<K, V> {
    pub static fn seeded(
        allocator: std.mem.Allocator,
        seed: u64,
        count: usize,
        gen_k: fn(*Xoshiro256Plus): K,
        gen_v: fn(*Xoshiro256Plus): V,
    ): !ImHashMap<K, V> {
        let rng = Xoshiro256Plus.seedFromU64(seed);
        let out = ImHashMap<K, V>.withAllocator(allocator);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < count) {
            const k = gen_k(&rng);
            const v = gen_v(&rng);
            * = try out.insert(k, v);
            i += 1;
        }
        return out;
    }
}

/// Property-testing generator helpers for `ImHashSet<A>`.
pub struct ArbitraryHashSet<A> {
    pub static fn seeded(
        allocator: std.mem.Allocator,
        seed: u64,
        count: usize,
        gen_fn: fn(*Xoshiro256Plus): A,
    ): !ImHashSet<A> {
        let rng = Xoshiro256Plus.seedFromU64(seed);
        let out = ImHashSet<A>.withAllocator(allocator);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < count) {
            * = try out.insert(gen_fn(&rng));
            i += 1;
        }
        return out;
    }
}

/// Property-testing generator helpers for `OrdMap<K, V>`.
pub struct ArbitraryOrdMap<K, V> {
    pub static fn seeded(
        allocator: std.mem.Allocator,
        seed: u64,
        count: usize,
        gen_k: fn(*Xoshiro256Plus): K,
        gen_v: fn(*Xoshiro256Plus): V,
    ): !OrdMap<K, V> {
        let rng = Xoshiro256Plus.seedFromU64(seed);
        let out = OrdMap<K, V>.withAllocator(allocator);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < count) {
            const k = gen_k(&rng);
            const v = gen_v(&rng);
            * = try out.insert(k, v);
            i += 1;
        }
        return out;
    }
}

/// Property-testing generator helpers for `OrdSet<A>`.
pub struct ArbitraryOrdSet<A> {
    pub static fn seeded(
        allocator: std.mem.Allocator,
        seed: u64,
        count: usize,
        gen_fn: fn(*Xoshiro256Plus): A,
    ): !OrdSet<A> {
        let rng = Xoshiro256Plus.seedFromU64(seed);
        let out = OrdSet<A>.withAllocator(allocator);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < count) {
            * = try out.insert(gen_fn(&rng));
            i += 1;
        }
        return out;
    }
}
