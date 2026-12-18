// Weight scale abstraction for weighted LRU eviction (mirrors `src/weight.rs`).

/// Trait used to retrieve the weight of a key-value pair.
pub trait WeightScale<K, V> {
    /// Returns the weight of a key-value pair.
    fn weightOf(key: *const K, value: *const V): usize;
}

/// Default zero-weight function returning `0` for all key-value pairs.
pub fn zeroWeightFn<K, V>(_key: *const K, _value: *const V): usize {
    return 0;
}

/// A scale that always returns `0` (`ZeroWeightScale`).
pub struct ZeroWeightScale<K, V> {
    pub _dummy: u8,

    /// Creates a new `ZeroWeightScale`.
    pub static fn default(): ZeroWeightScale<K, V> {
        return ZeroWeightScale<K, V> { _dummy: 0 };
    }

    pub static fn weight(_key: *const K, _value: *const V): usize {
        return 0;
    }

    /// Always returns `0`.
    pub fn weightOf(_key: *const K, _value: *const V): usize {
        return 0;
    }
}

/// A scale backed by a user-supplied weight function pointer.
pub struct FnWeightScale<K, V> {
    pub weight_fn: fn (*const K, *const V): usize,

    /// Creates a new `FnWeightScale` wrapping `f`.
    pub static fn new(f: fn (*const K, *const V): usize): FnWeightScale<K, V> {
        return FnWeightScale<K, V> { weight_fn: f };
    }

    /// Returns the weight of `(key, value)` using the wrapped callback.
    pub fn weightOf(key: *const K, value: *const V): usize {
        return _.weight_fn(key, value);
    }
}
