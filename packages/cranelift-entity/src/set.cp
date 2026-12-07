// Densely numbered entity references as bitset keys.
// Ported 1:1 from `cranelift-entity@0.138.1/src/set.rs`.

const std = @import("std");
import { Keys } from "./keys.cp";

/// Word size in bits for `CompoundBitSet` storage.
const BITSET_WORD_BITS: usize = 64;

/// Iterator over set bit indices in a `CompoundBitSet`, yielding indices in ascending order.
pub struct BitSetIter {
    words: []const u64,
    word_idx: usize,
    cur_word: u64,

    /// Construct a `BitSetIter` over `words`.
    pub static fn init(words: []const u64): BitSetIter {
        const first = if (words.len > 0) words[0] else 0;
        return BitSetIter {
            words: words,
            word_idx: 0,
            cur_word: first,
        };
    }

    /// Return the next set bit index in ascending order, or `null` if exhausted.
    pub fn next(*_): usize? {
        while (_.cur_word == 0) {
            _.word_idx += 1;
            if (_.word_idx >= _.words.len) {
                return null;
            }
            _.cur_word = _.words[_.word_idx];
        }
        const tz: usize = @as(usize, @intCast(@ctz(_.cur_word)));
        _.cur_word = _.cur_word & (_.cur_word - 1);
        return _.word_idx * BITSET_WORD_BITS + tz;
    }
}

/// Dynamic growable bitset backing `EntitySet`.
/// Mirrors the subset of `cranelift_bitset::CompoundBitSet` used by `cranelift-entity`.
pub struct CompoundBitSet {
    words: std.ArrayListUnmanaged(u64),
    max_bit: usize?,
    allocator: std.mem.Allocator,

    /// Create an empty `CompoundBitSet`.
    pub static fn init(allocator: std.mem.Allocator): CompoundBitSet {
        return CompoundBitSet {
            words: std.ArrayListUnmanaged(u64).empty,
            max_bit: null,
            allocator: allocator,
        };
    }

    /// Create an empty `CompoundBitSet` with pre-allocated capacity for `bit_cap` bits.
    pub static fn withCapacity(bit_cap: usize, allocator: std.mem.Allocator): !CompoundBitSet {
        let bs = CompoundBitSet.init(allocator);
        try bs.tryEnsureCapacity(bit_cap);
        return bs;
    }

    /// Release all memory held by this bitset.
    pub fn deinit(*_) {
        _.words.deinit(_.allocator);
    }

    /// Clone this bitset using the same allocator.
    pub fn clone(): !CompoundBitSet {
        let copy = CompoundBitSet.init(_.allocator);
        try copy.words.appendSlice(_.allocator, _.words.items);
        copy.max_bit = _.max_bit;
        return copy;
    }

    /// Ensure the bitset can represent indices `0..bit_cap` without reallocating.
    pub fn tryEnsureCapacity(*_, bit_cap: usize): !void {
        if (bit_cap == 0) {
            return;
        }
        const needed_words = (bit_cap + BITSET_WORD_BITS - 1) / BITSET_WORD_BITS;
        if (_.words.items.len < needed_words) {
            try _.words.ensureTotalCapacity(_.allocator, needed_words);
            while (_.words.items.len < needed_words) {
                _.words.appendAssumeCapacity(0);
            }
        }
    }

    /// Check whether `bit_idx` is set.
    pub fn contains(bit_idx: usize): bool {
        const w = bit_idx / BITSET_WORD_BITS;
        if (w >= _.words.items.len) {
            return false;
        }
        const shift: u6 = @as(u6, @intCast(bit_idx % BITSET_WORD_BITS));
        return ((_.words.items[w] >> shift) & 1) != 0;
    }

    /// Return `true` if no bits are set.
    pub fn isEmpty(): bool {
        return _.max_bit == null;
    }

    /// Return the highest set bit index, or `null` if empty.
    pub fn maxBit(): usize? {
        return _.max_bit;
    }

    /// Clear all bits in the set without freeing capacity.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.words.items.len) {
            _.words.items[i] = 0;
            i += 1;
        }
        _.max_bit = null;
    }

    /// Recompute `max_bit` scanning downward from `start_word`.
    fn recomputeMax(*_, start_word: usize) {
        if (_.words.items.len == 0) {
            _.max_bit = null;
            return;
        }
        let w = if (start_word < _.words.items.len) start_word else _.words.items.len - 1;
        while (true) {
            const word = _.words.items[w];
            if (word != 0) {
                const lz: usize = @as(usize, @intCast(@clz(word)));
                const highest_in_word = (BITSET_WORD_BITS - 1) - lz;
                _.max_bit = w * BITSET_WORD_BITS + highest_in_word;
                return;
            }
            if (w == 0) {
                _.max_bit = null;
                return;
            }
            w -= 1;
        }
    }

    /// Insert `bit_idx` into the bitset. Returns `true` if it was newly inserted.
    pub fn insert(*_, bit_idx: usize): !bool {
        try _.tryEnsureCapacity(bit_idx + 1);
        const w = bit_idx / BITSET_WORD_BITS;
        const shift: u6 = @as(u6, @intCast(bit_idx % BITSET_WORD_BITS));
        const mask: u64 = @as(u64, 1) << shift;
        const was_present = (_.words.items[w] & mask) != 0;
        _.words.items[w] = _.words.items[w] | mask;
        if (cur_max := _.max_bit) {
            if (bit_idx > cur_max) {
                _.max_bit = bit_idx;
            }
        } else {
            _.max_bit = bit_idx;
        }
        return !was_present;
    }

    /// Remove `bit_idx` from the bitset. Returns `true` if it was previously present.
    pub fn remove(*_, bit_idx: usize): bool {
        const w = bit_idx / BITSET_WORD_BITS;
        if (w >= _.words.items.len) {
            return false;
        }
        const shift: u6 = @as(u6, @intCast(bit_idx % BITSET_WORD_BITS));
        const mask: u64 = @as(u64, 1) << shift;
        const was_present = (_.words.items[w] & mask) != 0;
        if (!was_present) {
            return false;
        }
        _.words.items[w] = _.words.items[w] & (~mask);
        if (cur_max := _.max_bit) {
            if (bit_idx == cur_max) {
                _.recomputeMax(w);
            }
        }
        return true;
    }

    /// Remove and return the highest set bit index, or `null` if empty.
    pub fn pop(*_): usize? {
        if (m := _.max_bit) {
            * = _.remove(m);
            return m;
        }
        return null;
    }

    /// Iterate over all set bit indices in ascending order.
    pub fn iter(): BitSetIter {
        return BitSetIter.init(_.words.items);
    }

    /// Semantic equality between two `CompoundBitSet` instances.
    pub fn eql(other: *const CompoundBitSet): bool {
        if (_.max_bit == null and other.max_bit == null) {
            return true;
        }
        if (_.max_bit == null or other.max_bit == null) {
            return false;
        }
        if (_.max_bit.? != other.max_bit.?) {
            return false;
        }
        const max_word = _.max_bit.? / BITSET_WORD_BITS;
        let w: usize = 0;
        while (w <= max_word) {
            if (_.words.items[w] != other.words.items[w]) {
                return false;
            }
            w += 1;
        }
        return true;
    }
}

/// An iterator over the entity elements in an `EntitySet(K)`.
/// Mirrors Rust `cranelift_entity::SetIter<'a, K>`.
pub fn SetIter(comptime K: type): type {
    return struct {
        const Self = @This();

        inner: BitSetIter,

        /// Construct a `SetIter` wrapping a `BitSetIter`.
        pub static fn init(inner_iter: BitSetIter): Self {
            return Self { inner: inner_iter };
        }

        /// Return the next entity in ascending index order, or `null` if exhausted.
        pub fn next(*_): K? {
            if (idx := _.inner.next()) {
                return K.new(idx);
            }
            return null;
        }
    };
}

/// A set of `K` for densely indexed entity references.
///
/// The `EntitySet` data structure uses the dense index space to implement a set with a bitvector.
/// Like `SecondaryMap`, an `EntitySet` is used to associate secondary membership information with
/// entities.
///
/// Mirrors Rust `cranelift_entity::EntitySet<K>`.
pub fn EntitySet(comptime K: type): type {
    return struct {
        const Self = @This();

        bitset: CompoundBitSet,

        /// Create a new empty `EntitySet` using `std.heap.page_allocator`.
        pub static fn new(): Self {
            return Self.init(std.heap.page_allocator);
        }

        /// Create a new empty `EntitySet` backed by `allocator`.
        pub static fn init(allocator: std.mem.Allocator): Self {
            return Self {
                bitset: CompoundBitSet.init(allocator),
            };
        }

        /// Create a new empty `EntitySet` with pre-allocated capacity for `cap` entities.
        pub static fn withCapacity(cap: usize, allocator: std.mem.Allocator): !Self {
            return Self {
                bitset: try CompoundBitSet.withCapacity(cap, allocator),
            };
        }

        /// Fallible version of `withCapacity`.
        pub static fn tryWithCapacity(cap: usize, allocator: std.mem.Allocator): !Self {
            return Self.withCapacity(cap, allocator);
        }

        /// Release all memory held by this `EntitySet`.
        pub fn deinit(*_) {
            _.bitset.deinit();
        }

        /// Deep-clone this `EntitySet` using the same allocator.
        pub fn clone(): !Self {
            return Self {
                bitset: try _.bitset.clone(),
            };
        }

        /// Ensure that the set has enough capacity to hold `cap` total elements.
        pub fn ensureCapacity(*_, cap: usize): !void {
            try _.bitset.tryEnsureCapacity(cap);
        }

        /// Fallible version of `ensureCapacity`.
        pub fn tryEnsureCapacity(*_, cap: usize): !void {
            try _.bitset.tryEnsureCapacity(cap);
        }

        /// Check if `k` is contained in this set.
        pub fn contains(k: K): bool {
            return _.bitset.contains(k.index());
        }

        /// Is this set completely empty?
        pub fn isEmpty(): bool {
            return _.bitset.isEmpty();
        }

        /// Remove all entries from this set without freeing capacity.
        pub fn clear(*_) {
            _.bitset.clear();
        }

        /// Iterate over all keys `0..=max` up to the maximum key in this set.
        /// Yields intermediate keys even if they are not contained within the set.
        pub fn keys(): Keys(K) {
            if (m := _.bitset.maxBit()) {
                return Keys(K).withLen(m + 1);
            }
            return Keys(K).withLen(0);
        }

        /// Iterate over the entity elements present in this set in ascending order.
        pub fn iter(): SetIter(K) {
            return SetIter(K).init(_.bitset.iter());
        }

        /// Insert `k` into this set.
        /// Returns `true` if `k` was newly added, or `false` if already present.
        pub fn insert(*_, k: K): !bool {
            return _.bitset.insert(k.index());
        }

        /// Insert all entities from `src` into this set.
        pub fn extendSlice(*_, src: []const K): !void {
            let i: usize = 0;
            while (i < src.len) {
                * = try _.insert(src[i]);
                i += 1;
            }
        }

        /// Remove `k` from this set. Returns `true` if `k` was previously present.
        pub fn remove(*_, k: K): bool {
            return _.bitset.remove(k.index());
        }

        /// Remove and return the highest-index entity from the set if it exists.
        pub fn pop(*_): K? {
            if (idx := _.bitset.pop()) {
                return K.new(idx);
            }
            return null;
        }

        /// Compare two `EntitySet`s for set equality.
        pub fn eql(other: *const Self): bool {
            return _.bitset.eql(&other.bitset);
        }
    };
}
