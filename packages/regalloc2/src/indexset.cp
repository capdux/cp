// Sparse/dense adaptive bitset for integer index spaces.
// Ported from `crates.io/regalloc2@0.15.4/src/indexset.rs`.

const std = @import("std");
import { ManagedAutoMap } from "cap:col";

pub const SMALL_ELEMS: usize = 12;
pub const BITS_PER_WORD: usize = 64;
const INVALID_WORD_KEY: u32 = 0xffff_ffff;

/// Mode of `AdaptiveMap`.
pub enum AdaptiveMapMode: u8 {
    Small = 0,
    Large = 1,
}

/// A hybrid small-array / hash-map sparse mapping from `u32` word index to `u64` bitmask.
pub struct AdaptiveMap {
    pub mode: AdaptiveMapMode = AdaptiveMapMode.Small;
    pub small_len: u32 = 0;
    pub small_keys: [12]u32 = [
        INVALID_WORD_KEY, INVALID_WORD_KEY, INVALID_WORD_KEY, INVALID_WORD_KEY,
        INVALID_WORD_KEY, INVALID_WORD_KEY, INVALID_WORD_KEY, INVALID_WORD_KEY,
        INVALID_WORD_KEY, INVALID_WORD_KEY, INVALID_WORD_KEY, INVALID_WORD_KEY,
    ];
    pub small_values: [12]u64 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    pub large: ManagedAutoMap<u32, u64> = ManagedAutoMap<u32, u64>.init(std.heap.page_allocator);

    pub static fn init(): AdaptiveMap {
        return AdaptiveMap {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.mode == AdaptiveMapMode.Large) {
            _.large.deinit();
        }
    }

    pub fn clear(*_) {
        if (_.mode == AdaptiveMapMode.Large) {
            _.large.clearRetainingCapacity();
        } else {
            _.small_len = 0;
            let i: usize = 0;
            while (i < SMALL_ELEMS) : (i += 1) {
                _.small_keys[i] = INVALID_WORD_KEY;
                _.small_values[i] = 0;
            }
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !AdaptiveMap {
        let out = AdaptiveMap {
            mode: _.mode,
            small_len: _.small_len,
            small_keys: _.small_keys,
            small_values: _.small_values,
            large: ManagedAutoMap<u32, u64>.init(alloc),
        };
        if (_.mode == AdaptiveMapMode.Large) {
            let slot: usize = 0;
            const nslots = _.large.slotCount();
            while (slot < nslots) : (slot += 1) {
                if (_.large.isOccupied(slot)) {
                    try out.large.put(_.large.keyAt(slot), _.large.valueAt(slot));
                }
            }
        }
        return out;
    }

    pub fn assignFrom(*_, alloc: std.mem.Allocator, other: *const AdaptiveMap): !void {
        if (_.mode == AdaptiveMapMode.Large) {
            _.large.deinit();
        }
        _.mode = other.mode;
        _.small_len = other.small_len;
        _.small_keys = other.small_keys;
        _.small_values = other.small_values;
        if (other.mode == AdaptiveMapMode.Large) {
            _.large = ManagedAutoMap<u32, u64>.init(alloc);
            let slot: usize = 0;
            const nslots = other.large.slotCount();
            while (slot < nslots) : (slot += 1) {
                if (other.large.isOccupied(slot)) {
                    try _.large.put(other.large.keyAt(slot), other.large.valueAt(slot));
                }
            }
        }
    }

    fn expandToLarge(*_, alloc: std.mem.Allocator): !void {
        _.large.deinit();
        _.large = ManagedAutoMap<u32, u64>.init(alloc);
        let i: usize = 0;
        const n: usize = @as(usize, _.small_len);
        while (i < n) : (i += 1) {
            if (_.small_values[i] != 0) {
                try _.large.put(_.small_keys[i], _.small_values[i]);
            }
        }
        _.mode = AdaptiveMapMode.Large;
        _.small_len = 0;
    }

    pub fn getOrInsert(*_, alloc: std.mem.Allocator, key: u32): !*u64 {
        if (_.mode == AdaptiveMapMode.Small) {
            const n: usize = @as(usize, _.small_len);
            let i: usize = 0;
            while (i < n) : (i += 1) {
                if (_.small_keys[i] == key) {
                    return &_.small_values[i];
                }
            }
            if (n < SMALL_ELEMS) {
                _.small_keys[n] = key;
                _.small_values[n] = 0;
                _.small_len += 1;
                return &_.small_values[n];
            }
            // Reuse a zeroed slot if present to remain in small mode.
            i = 0;
            while (i < SMALL_ELEMS) : (i += 1) {
                if (_.small_values[i] == 0) {
                    _.small_keys[i] = key;
                    return &_.small_values[i];
                }
            }
            try _.expandToLarge(alloc);
        }
        if (_.large.capacity() == 0) {
            _.large.alloc = alloc;
        }
        if (p := _.large.getPtr(key)) {
            return p;
        }
        try _.large.put(key, 0);
        return _.large.getPtr(key).?;
    }

    pub fn getMut(*_, key: u32): (*u64)? {
        if (_.mode == AdaptiveMapMode.Small) {
            const n: usize = @as(usize, _.small_len);
            let i: usize = 0;
            while (i < n) : (i += 1) {
                if (_.small_keys[i] == key) {
                    return &_.small_values[i];
                }
            }
            return null;
        }
        return _.large.getPtr(key);
    }

    pub fn get(key: u32): u64? {
        if (_.mode == AdaptiveMapMode.Small) {
            const n: usize = @as(usize, _.small_len);
            let i: usize = 0;
            while (i < n) : (i += 1) {
                if (_.small_keys[i] == key) {
                    return _.small_values[i];
                }
            }
            return null;
        }
        return _.large.get(key);
    }

    pub fn isEmpty(): bool {
        if (_.mode == AdaptiveMapMode.Small) {
            const n: usize = @as(usize, _.small_len);
            let i: usize = 0;
            while (i < n) : (i += 1) {
                if (_.small_values[i] != 0) {
                    return false;
                }
            }
            return true;
        }
        let slot: usize = 0;
        const nslots = _.large.slotCount();
        while (slot < nslots) : (slot += 1) {
            if (_.large.isOccupied(slot) and _.large.valueAt(slot) != 0) {
                return false;
            }
        }
        return true;
    }

    pub fn isSmall(): bool {
        return _.mode == AdaptiveMapMode.Small;
    }
}

/// Entry yielded by `AdaptiveMapWordIter`.
pub struct WordEntry {
    pub word_idx: u32 = 0;
    pub bits: u64 = 0;
}

/// Iterator over `(word_idx, bits)` entries in an `AdaptiveMap`.
pub struct AdaptiveMapWordIter {
    pub map: *const AdaptiveMap;
    pub small_pos: usize = 0;
    pub large_slot: usize = 0;
    pub is_large: bool = false;

    pub static fn init(map: *const AdaptiveMap): AdaptiveMapWordIter {
        return AdaptiveMapWordIter {
            map: map,
            small_pos: 0,
            large_slot: 0,
            is_large: map.mode == AdaptiveMapMode.Large,
        };
    }

    pub fn next(*_): WordEntry? {
        if (_.is_large) {
            const nslots = _.map.large.slotCount();
            while (_.large_slot < nslots) {
                const s = _.large_slot;
                _.large_slot += 1;
                if (_.map.large.isOccupied(s)) {
                    return WordEntry {
                        word_idx: _.map.large.keyAt(s),
                        bits: _.map.large.valueAt(s),
                    };
                }
            }
            return null;
        }
        const n: usize = @as(usize, _.map.small_len);
        if (_.small_pos >= n) {
            return null;
        }
        const idx = _.small_pos;
        _.small_pos += 1;
        return WordEntry {
            word_idx: _.map.small_keys[idx],
            bits: _.map.small_values[idx],
        };
    }
}

/// Iterator over set bit indices within a single `u64` word.
pub struct SetBitsIter {
    pub word: u64 = 0;

    pub static fn init(word: u64): SetBitsIter {
        return SetBitsIter { word: word };
    }

    pub fn next(*_): usize? {
        if (_.word == 0) {
            return null;
        }
        const bit_idx: usize = @ctz(_.word);
        _.word &= _.word - 1;
        return bit_idx;
    }
}

/// Iterator over all set indices in an `IndexSet`.
pub struct IndexSetIter {
    pub word_iter: AdaptiveMapWordIter;
    pub cur_word_idx: usize = 0;
    pub cur_bits: SetBitsIter = SetBitsIter { word: 0 };

    pub static fn init(set: *const IndexSet): IndexSetIter {
        return IndexSetIter {
            word_iter: AdaptiveMapWordIter.init(&set.elems),
            cur_word_idx: 0,
            cur_bits: SetBitsIter.init(0),
        };
    }

    pub fn next(*_): usize? {
        while (true) {
            if (bit := _.cur_bits.next()) {
                return _.cur_word_idx * BITS_PER_WORD + bit;
            }
            if (entry := _.word_iter.next()) {
                if (entry.bits == 0) {
                    continue;
                }
                _.cur_word_idx = @as(usize, entry.word_idx);
                _.cur_bits = SetBitsIter.init(entry.bits);
            } else {
                return null;
            }
        }
    }
}

/// Conceptually infinite-length bitset of `usize` indices supporting fast union and iteration.
pub struct IndexSet {
    pub elems: AdaptiveMap = AdaptiveMap.init();

    pub static fn init(): IndexSet {
        return IndexSet { elems: AdaptiveMap.init() };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.elems.deinit(alloc);
    }

    pub fn clear(*_) {
        _.elems.clear();
    }

    pub fn clone(alloc: std.mem.Allocator): !IndexSet {
        return IndexSet { elems: try _.elems.clone(alloc) };
    }

    pub fn assign(*_, alloc: std.mem.Allocator, other: *const IndexSet): !void {
        try _.elems.assignFrom(alloc, &other.elems);
    }

    pub fn set(*_, alloc: std.mem.Allocator, idx: usize, val: bool): !void {
        const word_index: u32 = @intCast(idx / BITS_PER_WORD);
        const bit: u6 = @intCast(idx % BITS_PER_WORD);
        if (val) {
            let w = try _.elems.getOrInsert(alloc, word_index);
            w.* |= (@as(u64, 1) << bit);
        } else {
            if (w := _.elems.getMut(word_index)) {
                w.* &= ~(@as(u64, 1) << bit);
            }
        }
    }

    pub fn get(idx: usize): bool {
        const word_index: u32 = @intCast(idx / BITS_PER_WORD);
        const bit: u6 = @intCast(idx % BITS_PER_WORD);
        if (w := _.elems.get(word_index)) {
            return (w & (@as(u64, 1) << bit)) != 0;
        }
        return false;
    }

    /// Union `other` into `self`. Returns `true` if any bit changed from 0 to 1.
    pub fn unionWith(*_, alloc: std.mem.Allocator, other: *const IndexSet): !bool {
        let changed: u64 = 0;
        let it = AdaptiveMapWordIter.init(&other.elems);
        while (entry := it.next()) {
            if (entry.bits == 0) {
                continue;
            }
            let self_word = try _.elems.getOrInsert(alloc, entry.word_idx);
            changed |= entry.bits & ~self_word.*;
            self_word.* |= entry.bits;
        }
        return changed != 0;
    }

    /// Count total number of set bits in this set.
    pub fn count(): usize {
        let total: usize = 0;
        let it = AdaptiveMapWordIter.init(&_.elems);
        while (entry := it.next()) {
            total += @popCount(entry.bits);
        }
        return total;
    }

    pub fn iter(*_): IndexSetIter {
        return IndexSetIter.init(_);
    }

    pub fn isSmall(): bool {
        return _.elems.isSmall();
    }

    pub fn isEmpty(): bool {
        return _.elems.isEmpty();
    }
}
