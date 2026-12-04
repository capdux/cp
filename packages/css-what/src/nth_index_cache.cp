// Source: crates.io/selectors (https://github.com/servo/stylo)
// Cache for accelerating `:nth-child`, `:nth-last-child`, `:nth-of-type`,
// `:nth-last-of-type`, and `:nth-child(An+B of S)` selector matching.

/// Maximum number of entries stored in a single fixed-capacity `NthIndexCacheInner`.
pub const NTH_CACHE_CAPACITY: usize = 256;

/// Maximum number of distinct `:nth-child(... of S)` selector-list caches.
pub const NTH_OF_SELECTOR_CACHES_CAPACITY: usize = 32;

/// Opaque representation of an `Element`, for identity comparisons and cache keys.
///
/// Mirrors `selectors::tree::OpaqueElement`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct OpaqueElement {
    /// Non-zero opaque identity value (pointer address or node handle).
    id: usize,

    /// Create an `OpaqueElement` from a non-zero opaque identifier or pointer address.
    pub static fn new(id: usize): OpaqueElement {
        return OpaqueElement{ id: id };
    }

    /// Create an `OpaqueElement` from a raw non-null pointer address.
    pub static fn from_non_null_ptr(addr: usize): OpaqueElement {
        return OpaqueElement{ id: addr };
    }

    /// Return the underlying opaque identifier as `usize`.
    pub fn as_usize(): usize {
        return _.id;
    }

    /// Return true if this `OpaqueElement` represents the same element as `other`.
    pub fn equals(other: OpaqueElement): bool {
        return _.id == other.id;
    }

    /// Compute a fast hash of this opaque element identity for table lookup.
    pub fn hash_u64(): u64 {
        let x: u64 = _.id as u64;
        x = (x ^ (x >> 30)) *% 0xbf58476d1ce4e5b9;
        x = (x ^ (x >> 27)) *% 0x94d049bb133111eb;
        return x ^ (x >> 31);
    }
}

/// Cache key identifying a `:nth-child(... of S)` selector list by its stable
/// address or unique key.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SelectorListCacheKey {
    /// Stable pointer or hash key for the selector list.
    key: usize,

    /// Construct a cache key from a stable address or identifier.
    pub static fn new(key: usize): SelectorListCacheKey {
        return SelectorListCacheKey{ key: key };
    }
}

/// A single slot in the open-addressed `NthIndexCacheInner` table.
@[Copy, Clone, PartialEq, Eq, Debug]
struct NthCacheEntry {
    /// Whether this slot is occupied.
    occupied: bool,
    /// Cached element identity.
    element: OpaqueElement,
    /// 1-based sibling index computed for `element`.
    index: i32,
}

/// Concrete per-pseudo-class cache mapping `OpaqueElement -> i32`.
///
/// Uses a zero-allocation fixed-capacity open-addressed hash table so that
/// `:nth-*` queries execute in O(1) without heap churn.
@[Clone]
pub struct NthIndexCacheInner {
    /// Open-addressed hash table entries.
    entries: [256]NthCacheEntry,
    /// Number of occupied entries.
    len: usize,

    /// Create a new empty `NthIndexCacheInner`.
    pub static fn new(): NthIndexCacheInner {
        return NthIndexCacheInner{
            entries: [NthCacheEntry{
                occupied: false,
                element: OpaqueElement.new(0),
                index: 0,
            }; 256],
            len: 0,
        };
    }

    /// Look up the cached 1-based index for `el`, if present.
    pub fn lookup(el: OpaqueElement): i32? {
        if (_.len == 0) return null;
        const mask: usize = NTH_CACHE_CAPACITY - 1;
        let slot: usize = (el.hash_u64() as usize) & mask;
        let probes: usize = 0;
        while (probes < NTH_CACHE_CAPACITY) {
            const entry = _.entries[slot];
            if (!entry.occupied) {
                return null;
            }
            if (entry.element.id == el.id) {
                return entry.index;
            }
            slot = (slot + 1) & mask;
            probes += 1;
        }
        return null;
    }

    /// Insert or update the cached 1-based index for `element`.
    pub fn insert(*_, element: OpaqueElement, index: i32) {
        const mask: usize = NTH_CACHE_CAPACITY - 1;
        // Evict if table exceeds 75% load factor to keep probe chains short.
        if (_.len >= (NTH_CACHE_CAPACITY * 3) / 4) {
            _.clear();
        }
        let slot: usize = (element.hash_u64() as usize) & mask;
        let probes: usize = 0;
        while (probes < NTH_CACHE_CAPACITY) {
            if (!_.entries[slot].occupied) {
                _.entries[slot] = NthCacheEntry{
                    occupied: true,
                    element: element,
                    index: index,
                };
                _.len += 1;
                return;
            }
            if (_.entries[slot].element.id == element.id) {
                _.entries[slot].index = index;
                return;
            }
            slot = (slot + 1) & mask;
            probes += 1;
        }
    }

    /// Return true if no entries are currently cached.
    pub fn is_empty(): bool {
        return _.len == 0;
    }

    /// Return the number of cached entries.
    pub fn count(): usize {
        return _.len;
    }

    /// Clear all entries from this cache.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < NTH_CACHE_CAPACITY) {
            _.entries[i].occupied = false;
            i += 1;
        }
        _.len = 0;
    }
}

/// Entry binding a `SelectorListCacheKey` to its `NthIndexCacheInner`.
@[Clone]
struct SelectorListCacheBucket {
    /// Whether this bucket is occupied.
    occupied: bool,
    /// Selector-list key.
    key: SelectorListCacheKey,
    /// Cached indices for this selector list.
    cache: NthIndexCacheInner,
}

/// Collection of per-selector-list caches for `:nth-child(An+B of S)` and
/// `:nth-last-child(An+B of S)`.
@[Clone]
pub struct NthIndexOfSelectorsCaches {
    /// Fixed pool of per-selector-list caches.
    buckets: [32]SelectorListCacheBucket,
    /// Number of active buckets.
    len: usize,

    /// Create an empty `NthIndexOfSelectorsCaches`.
    pub static fn new(): NthIndexOfSelectorsCaches {
        return NthIndexOfSelectorsCaches{
            buckets: [SelectorListCacheBucket{
                occupied: false,
                key: SelectorListCacheKey.new(0),
                cache: NthIndexCacheInner.new(),
            }; 32],
            len: 0,
        };
    }

    /// Look up or allocate the bucket index for `key`.
    pub fn lookup_or_insert_slot(*_, key: SelectorListCacheKey): usize {
        let i: usize = 0;
        while (i < _.len) {
            if (_.buckets[i].occupied && _.buckets[i].key.key == key.key) {
                return i;
            }
            i += 1;
        }
        if (_.len < NTH_OF_SELECTOR_CACHES_CAPACITY) {
            const idx = _.len;
            _.buckets[idx].occupied = true;
            _.buckets[idx].key = key;
            _.buckets[idx].cache.clear();
            _.len += 1;
            return idx;
        }
        // Evict slot 0 when full.
        _.buckets[0].occupied = true;
        _.buckets[0].key = key;
        _.buckets[0].cache.clear();
        return 0;
    }

    /// Look up a cached element index for the given selector list key.
    pub fn lookup_element(key: SelectorListCacheKey, el: OpaqueElement): i32? {
        let i: usize = 0;
        while (i < _.len) {
            if (_.buckets[i].occupied && _.buckets[i].key.key == key.key) {
                return _.buckets[i].cache.lookup(el);
            }
            i += 1;
        }
        return null;
    }

    /// Insert a cached element index for the given selector list key.
    pub fn insert_element(*_, key: SelectorListCacheKey, el: OpaqueElement, index: i32) {
        const slot = _.lookup_or_insert_slot(key);
        _.buckets[slot].cache.insert(el, index);
    }

    /// Clear all per-selector-list caches.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.len) {
            _.buckets[i].occupied = false;
            _.buckets[i].cache.clear();
            i += 1;
        }
        _.len = 0;
    }
}

/// A cache to speed up matching of `:nth-child`, `:nth-last-child`,
/// `:nth-of-type`, and `:nth-last-of-type` selectors.
///
/// Mirrors `selectors::nth_index_cache::NthIndexCache`.
@[Clone]
pub struct NthIndexCache {
    /// Cache for `:nth-child`.
    nth: NthIndexCacheInner,
    /// Caches for `:nth-child(... of S)`.
    nth_of_selectors: NthIndexOfSelectorsCaches,
    /// Cache for `:nth-last-child`.
    nth_last: NthIndexCacheInner,
    /// Caches for `:nth-last-child(... of S)`.
    nth_last_of_selectors: NthIndexOfSelectorsCaches,
    /// Cache for `:nth-of-type`.
    nth_of_type: NthIndexCacheInner,
    /// Cache for `:nth-last-of-type`.
    nth_last_of_type: NthIndexCacheInner,

    /// Create a new empty `NthIndexCache`.
    pub static fn new(): NthIndexCache {
        return NthIndexCache{
            nth: NthIndexCacheInner.new(),
            nth_of_selectors: NthIndexOfSelectorsCaches.new(),
            nth_last: NthIndexCacheInner.new(),
            nth_last_of_selectors: NthIndexOfSelectorsCaches.new(),
            nth_of_type: NthIndexCacheInner.new(),
            nth_last_of_type: NthIndexCacheInner.new(),
        };
    }

    /// Look up a cached 1-based sibling index for `el`.
    pub fn lookup(is_of_type: bool,
        is_from_end: bool,
        selector_list_key: usize,
        el: OpaqueElement,
    ): i32? {
        if (is_of_type) {
            if (is_from_end) {
                return _.nth_last_of_type.lookup(el);
            }
            return _.nth_of_type.lookup(el);
        }
        if (selector_list_key != 0) {
            const key = SelectorListCacheKey.new(selector_list_key);
            if (is_from_end) {
                return _.nth_last_of_selectors.lookup_element(key, el);
            }
            return _.nth_of_selectors.lookup_element(key, el);
        }
        if (is_from_end) {
            return _.nth_last.lookup(el);
        }
        return _.nth.lookup(el);
    }

    /// Insert a cached 1-based sibling index for `el`.
    pub fn insert(
        *_,
        is_of_type: bool,
        is_from_end: bool,
        selector_list_key: usize,
        el: OpaqueElement,
        index: i32,
    ) {
        if (is_of_type) {
            if (is_from_end) {
                _.nth_last_of_type.insert(el, index);
            } else {
                _.nth_of_type.insert(el, index);
            }
            return;
        }
        if (selector_list_key != 0) {
            const key = SelectorListCacheKey.new(selector_list_key);
            if (is_from_end) {
                _.nth_last_of_selectors.insert_element(key, el, index);
            } else {
                _.nth_of_selectors.insert_element(key, el, index);
            }
            return;
        }
        if (is_from_end) {
            _.nth_last.insert(el, index);
        } else {
            _.nth.insert(el, index);
        }
    }

    /// Clear all sub-caches.
    pub fn clear(*_) {
        _.nth.clear();
        _.nth_of_selectors.clear();
        _.nth_last.clear();
        _.nth_last_of_selectors.clear();
        _.nth_of_type.clear();
        _.nth_last_of_type.clear();
    }
}
