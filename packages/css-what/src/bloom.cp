// Source: crates.io/selectors (https://github.com/servo/stylo)
// Counting and non-counting Bloom filters tuned for use as ancestor filters
// for CSS selector matching.

/// Feature flag for debug-mode zeroed-filter checks.
const FEATURE_DEBUG_ASSERTIONS: bool = true;

/// Feature flag for benchmark hash generator utilities.
const FEATURE_BENCH: bool = true;

/// The top 8 bits of the 32-bit hash value are not used by the bloom filter.
/// Consumers may rely on this to pack hashes more efficiently.
pub const BLOOM_HASH_MASK: u32 = 0x00ffffff;

/// Bit width of each bloom filter index (12 bits -> 4096 slots).
pub const KEY_SIZE: usize = 12;

/// Number of slots in the bloom filter (`1 << KEY_SIZE == 4096`).
pub const ARRAY_SIZE: usize = 4096;

/// Mask extracting a single 12-bit slot index (`(1 << 12) - 1 == 4095`).
pub const KEY_MASK: u32 = 4095;

/// Number of bytes in the 1-bit `BloomStorageBool` backing array (`ARRAY_SIZE / 8 == 512`).
pub const BOOL_STORAGE_BYTES: usize = 512;

/// Extract the first 12-bit slot index from a 32-bit hash.
pub fn hash1(hash: u32): u32 {
    return hash & KEY_MASK;
}

/// Extract the second 12-bit slot index from a 32-bit hash.
pub fn hash2(hash: u32): u32 {
    return (hash >> (KEY_SIZE as u5)) & KEY_MASK;
}

/// Fast FxHash-style 32-bit hash for selector identifiers and tag names.
/// Masks the output to the lower 24 bits used by `BloomFilter`.
pub fn bloom_hash_str(s: string): u32 {
    let h: u64 = 0;
    const K: u64 = 0x517cc1b727220a95;
    let i: usize = 0;
    while (i < s.len) {
        h = ((h << 5) | (h >> 59)) ^ (s[i] as u64);
        h = h *% K;
        i += 1;
    }
    const folded: u32 = ((h >> 32) as u32) ^ (h as u32);
    return folded & BLOOM_HASH_MASK;
}

/// Fast FxHash-style 32-bit hash for ASCII-lowercased strings.
pub fn bloom_hash_str_lower(s: string): u32 {
    let h: u64 = 0;
    const K: u64 = 0x517cc1b727220a95;
    let i: usize = 0;
    while (i < s.len) {
        let b = s[i];
        if (b >= 'A' && b <= 'Z') {
            b = b + 32;
        }
        h = ((h << 5) | (h >> 59)) ^ (b as u64);
        h = h *% K;
        i += 1;
    }
    const folded: u32 = ((h >> 32) as u32) ^ (h as u32);
    return folded & BLOOM_HASH_MASK;
}

/// Storage backend trait for `CountingBloomFilter`.
///
/// Mirrors `selectors::bloom::BloomStorage`.
pub trait BloomStorage {
    /// Return true if the counter at `index` is zero.
    fn slot_is_empty(index: usize): bool;

    /// Increment (if `increment == true`) or decrement the counter at `index`.
    fn adjust_slot(*_, index: usize, increment: bool);

    /// Return true if every counter in the storage is zero.
    fn is_zeroed(): bool;

    /// Reset all counters to zero.
    fn clear_all(*_);

    /// Return true if the first slot for `hash` is empty.
    fn first_slot_is_empty(hash: u32): bool {
        return _.slot_is_empty(hash1(hash) as usize);
    }

    /// Return true if the second slot for `hash` is empty.
    fn second_slot_is_empty(hash: u32): bool {
        return _.slot_is_empty(hash2(hash) as usize);
    }

    /// Adjust the first slot for `hash`.
    fn adjust_first_slot(*_, hash: u32, increment: bool) {
        _.adjust_slot(hash1(hash) as usize, increment);
    }

    /// Adjust the second slot for `hash`.
    fn adjust_second_slot(*_, hash: u32, increment: bool) {
        _.adjust_slot(hash2(hash) as usize, increment);
    }
}

/// Storage class for a `CountingBloomFilter` that has 8-bit saturating counters.
///
/// Counters saturate at `0xff` so that deeply nested identical ancestors never
/// wrap around and cause false negatives.
@[Clone]
pub struct BloomStorageU8 {
    /// 4096 8-bit saturating counters.
    counters: [4096]u8,

    /// Create a zero-initialized 8-bit counter storage.
    pub static fn default_storage(): BloomStorageU8 {
        return BloomStorageU8{ counters: [0; 4096] };
    }

    /// Return the first slot index for `hash`.
    pub static fn first_slot_index(hash: u32): usize {
        return hash1(hash) as usize;
    }

    /// Return the second slot index for `hash`.
    pub static fn second_slot_index(hash: u32): usize {
        return hash2(hash) as usize;
    }

    /// Adjust a single 8-bit counter slot with saturation at `0xff`.
    pub fn adjust_slot_u8(*_, index: usize, increment: bool) {
        const slot = _.counters[index];
        if (slot != 0xff) {
            if (increment) {
                _.counters[index] = slot + 1;
            } else if (slot > 0) {
                _.counters[index] = slot - 1;
            }
        }
    }

    /// Return true if the slot at `index` is zero.
    pub fn slot_is_empty_u8(index: usize): bool {
        return _.counters[index] == 0;
    }

    /// Return true if all 4096 counters are zero.
    pub fn is_zeroed_u8(): bool {
        let i: usize = 0;
        while (i < ARRAY_SIZE) {
            if (_.counters[i] != 0) return false;
            i += 1;
        }
        return true;
    }

    /// Zero all 4096 counters.
    pub fn clear_u8(*_) {
        let i: usize = 0;
        while (i < ARRAY_SIZE) {
            _.counters[i] = 0;
            i += 1;
        }
    }

    /// Count how many slots currently have a non-zero counter.
    pub fn slots_used(): usize {
        let used: usize = 0;
        let i: usize = 0;
        while (i < ARRAY_SIZE) {
            if (_.counters[i] != 0) {
                used += 1;
            }
            i += 1;
        }
        return used;
    }
}

impl BloomStorage for BloomStorageU8 {
    fn slot_is_empty(index: usize): bool {
        return _.slot_is_empty_u8(index);
    }

    fn adjust_slot(*_, index: usize, increment: bool) {
        _.adjust_slot_u8(index, increment);
    }

    fn is_zeroed(): bool {
        return _.is_zeroed_u8();
    }

    fn clear_all(*_) {
        _.clear_u8();
    }
}

/// Storage class for a non-counting `BloomFilter` with 1-bit flags.
///
/// Decrementing a 1-bit slot is a no-op (only insertion sets bits).
@[Clone]
pub struct BloomStorageBool {
    /// 512 bytes holding 4096 1-bit slots.
    counters: [512]u8,

    /// Create a zero-initialized 1-bit storage.
    pub static fn default_storage(): BloomStorageBool {
        return BloomStorageBool{ counters: [0; 512] };
    }

    /// Set the bit at `index` when `increment` is true.
    pub fn adjust_slot_bool(*_, index: usize, increment: bool) {
        const bit: u8 = (1 as u8) << ((index % 8) as u3);
        const byte_idx = index / 8;
        if (increment) {
            _.counters[byte_idx] = _.counters[byte_idx] | bit;
        }
    }

    /// Return true if the bit at `index` is unset.
    pub fn slot_is_empty_bool(index: usize): bool {
        const bit: u8 = (1 as u8) << ((index % 8) as u3);
        return (_.counters[index / 8] & bit) == 0;
    }

    /// Return true if all 512 bytes are zero.
    pub fn is_zeroed_bool(): bool {
        let i: usize = 0;
        while (i < BOOL_STORAGE_BYTES) {
            if (_.counters[i] != 0) return false;
            i += 1;
        }
        return true;
    }

    /// Clear all 512 bytes to zero.
    pub fn clear_bool(*_) {
        let i: usize = 0;
        while (i < BOOL_STORAGE_BYTES) {
            _.counters[i] = 0;
            i += 1;
        }
    }

    /// Count how many bits are currently set.
    pub fn slots_used(): usize {
        let used: usize = 0;
        let i: usize = 0;
        while (i < ARRAY_SIZE) {
            if (!_.slot_is_empty_bool(i)) {
                used += 1;
            }
            i += 1;
        }
        return used;
    }
}

impl BloomStorage for BloomStorageBool {
    fn slot_is_empty(index: usize): bool {
        return _.slot_is_empty_bool(index);
    }

    fn adjust_slot(*_, index: usize, increment: bool) {
        _.adjust_slot_bool(index, increment);
    }

    fn is_zeroed(): bool {
        return _.is_zeroed_bool();
    }

    fn clear_all(*_) {
        _.clear_bool();
    }
}

/// A counting Bloom filter with 8-bit saturating counters, tuned for fast
/// ancestor rejection during CSS selector matching.
///
/// Uses `ARRAY_SIZE = 4096` slots and `k = 2` hash functions (`hash1`, `hash2`)
/// extracted from the lower 24 bits of a 32-bit hash. For typical DOM depths
/// (a few hundred keys), `KeySize = 12` yields false positive rates around 0.25–4%.
@[Clone]
pub struct BloomFilter {
    /// Backing 8-bit saturating counter storage.
    storage: BloomStorageU8,

    /// Create a new empty `BloomFilter`.
    pub static fn new(): BloomFilter {
        return BloomFilter{ storage: BloomStorageU8.default_storage() };
    }

    /// Reset all counters in this bloom filter to zero.
    pub fn clear(*_) {
        _.storage.clear_u8();
    }

    /// Slow linear accessor to verify the bloom filter is completely zeroed.
    @cfg(FEATURE_DEBUG_ASSERTIONS)
    pub fn is_zeroed(): bool {
        return _.storage.is_zeroed_u8();
    }

    /// Insert an item with a particular 32-bit hash into the bloom filter.
    pub fn insert_hash(*_, hash: u32) {
        _.storage.adjust_slot_u8(hash1(hash) as usize, true);
        _.storage.adjust_slot_u8(hash2(hash) as usize, true);
    }

    /// Remove an item with a particular 32-bit hash from the bloom filter.
    pub fn remove_hash(*_, hash: u32) {
        _.storage.adjust_slot_u8(hash1(hash) as usize, false);
        _.storage.adjust_slot_u8(hash2(hash) as usize, false);
    }

    /// Check whether the filter might contain an item with the given hash.
    ///
    /// May return `true` for absent items (false positives), but will never
    /// return `false` for items currently inserted in the filter.
    pub fn might_contain_hash(hash: u32): bool {
        return !_.storage.slot_is_empty_u8(hash1(hash) as usize)
            && !_.storage.slot_is_empty_u8(hash2(hash) as usize);
    }

    /// Insert a string by computing its FxHash.
    pub fn insert_str(*_, s: string) {
        _.insert_hash(bloom_hash_str(s));
    }

    /// Remove a string by computing its FxHash.
    pub fn remove_str(*_, s: string) {
        _.remove_hash(bloom_hash_str(s));
    }

    /// Check whether a string might be contained in the filter.
    pub fn might_contain_str(s: string): bool {
        return _.might_contain_hash(bloom_hash_str(s));
    }

    /// Return the number of non-zero counter slots (for diagnostics/debugging).
    pub fn slots_used(): usize {
        return _.storage.slots_used();
    }
}

/// Non-counting 1-bit Bloom filter (used for `:has()` relative selector filtering
/// where entries are only inserted and cleared, never individually removed).
@[Clone]
pub struct NonCountingBloomFilter {
    /// Backing 1-bit storage.
    storage: BloomStorageBool,

    /// Create a new empty `NonCountingBloomFilter`.
    pub static fn new(): NonCountingBloomFilter {
        return NonCountingBloomFilter{ storage: BloomStorageBool.default_storage() };
    }

    /// Clear all bits in this filter.
    pub fn clear(*_) {
        _.storage.clear_bool();
    }

    /// Return true if all bits are zero.
    pub fn is_zeroed(): bool {
        return _.storage.is_zeroed_bool();
    }

    /// Insert a 32-bit hash into the filter.
    pub fn insert_hash(*_, hash: u32) {
        _.storage.adjust_slot_bool(hash1(hash) as usize, true);
        _.storage.adjust_slot_bool(hash2(hash) as usize, true);
    }

    /// Check whether the filter might contain `hash`.
    pub fn might_contain_hash(hash: u32): bool {
        return !_.storage.slot_is_empty_bool(hash1(hash) as usize)
            && !_.storage.slot_is_empty_bool(hash2(hash) as usize);
    }

    /// Return the number of set bits.
    pub fn slots_used(): usize {
        return _.storage.slots_used();
    }
}

/// Deterministic hash generator used in Bloom filter benchmarks to stride across
/// cache lines cleanly.
@cfg(FEATURE_BENCH)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BenchHashGenerator {
    /// Current state word.
    state: u32,

    /// Create a new `BenchHashGenerator` starting at 0.
    pub static fn new(): BenchHashGenerator {
        return BenchHashGenerator{ state: 0 };
    }

    /// Advance the generator and return the next synthetic hash value.
    pub fn next(*_): u32 {
        _.state = _.state +% (65 + (65 << 12));
        return _.state;
    }
}
