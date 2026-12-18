// Configuration builder and NonZeroUsize for CLruCache (mirrors `src/config.rs`).

const std = @import("std");
import { zeroWeightFn } from "./weight.cp";

/// An integer known not to equal zero (mirrors `std::num::NonZeroUsize`).
pub struct NonZeroUsize {
    pub value: usize,

    /// Minimum non-zero value (`1`).
    pub const MIN: NonZeroUsize = NonZeroUsize { value: 1 };
    /// Maximum non-zero value (`std.math.maxInt(usize)`).
    pub const MAX: NonZeroUsize = NonZeroUsize { value: std.math.maxInt(usize) };

    /// Creates a `NonZeroUsize` if `n != 0`, otherwise returns `null`.
    pub static fn new(n: usize): NonZeroUsize? {
        if (n == 0) {
            return null;
        }
        return NonZeroUsize { value: n };
    }

    /// Creates a `NonZeroUsize` assuming `n != 0`, panicking in debug/runtime if `n == 0`.
    pub static fn newUnchecked(n: usize): NonZeroUsize {
        if (n == 0) {
            std.debug.panic("NonZeroUsize cannot be zero", .{});
        }
        return NonZeroUsize { value: n };
    }

    /// Returns the contained value as a primitive `usize`.
    pub fn get(): usize {
        return _.value;
    }

    /// Returns true if two `NonZeroUsize` values are equal.
    pub fn eql(other: NonZeroUsize): bool {
        return _.value == other.value;
    }
}

/// A configuration structure used to create an LRU cache (`CLruCacheConfig`).
pub struct CLruCacheConfig<K, V> {
    pub capacity: NonZeroUsize,
    pub reserve: usize?,
    pub weight_fn: fn (*const K, *const V): usize,
    pub is_zero_weight: bool,
    pub hash_fn: (fn (*const K): u64)?,
    pub eql_fn: (fn (*const K, *const K): bool)?,

    /// Creates a new configuration that will create an LRU cache
    /// that will hold at most `cap` elements and default parameters.
    pub static fn new(cap: NonZeroUsize): CLruCacheConfig<K, V> {
        return CLruCacheConfig<K, V> {
            capacity: cap,
            reserve: null,
            weight_fn: ZeroWeightScale(K, V).weight,
            is_zero_weight: true,
            hash_fn: null,
            eql_fn: null,
        };
    }

    /// Configure a custom key hasher and equality predicate (`with_hasher`).
    pub fn withHasher(
        h_fn: fn (*const K): u64,
        e_fn: fn (*const K, *const K): bool,
    ): CLruCacheConfig<K, V> {
        return CLruCacheConfig<K, V> {
            capacity: _.capacity,
            reserve: _.reserve,
            weight_fn: _.weight_fn,
            is_zero_weight: _.is_zero_weight,
            hash_fn: h_fn,
            eql_fn: e_fn,
        };
    }

    /// Configure the amount of pre-allocated memory in order to hold at least `res` elements
    /// without reallocating (`with_memory`).
    pub fn withMemory(res: usize): CLruCacheConfig<K, V> {
        return CLruCacheConfig<K, V> {
            capacity: _.capacity,
            reserve: res,
            weight_fn: _.weight_fn,
            is_zero_weight: _.is_zero_weight,
            hash_fn: _.hash_fn,
            eql_fn: _.eql_fn,
        };
    }

    /// Configure the provided weight scale callback (`with_scale`).
    pub fn withScale(w_fn: fn (*const K, *const V): usize): CLruCacheConfig<K, V> {
        return CLruCacheConfig<K, V> {
            capacity: _.capacity,
            reserve: _.reserve,
            weight_fn: w_fn,
            is_zero_weight: false,
            hash_fn: _.hash_fn,
            eql_fn: _.eql_fn,
        };
    }
}
