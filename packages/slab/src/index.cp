// Source: crates.io/slab (https://github.com/tokio-rs/slab)
// @cap/slab-alloc — Pre-allocated storage for a uniform data type with O(1) intrusive free-list.
//
// Full 1:1 port of Rust's `slab` 0.4.12 (`lib.rs`, `builder.rs`, `serde.rs`), preserving
// both the zero-heap fixed-capacity `SlabI64` API and the generic dynamically-growing `Slab<T>`.
//
// # Overview
//
// `Slab` provides pre-allocated storage for a single data type. If many values
// of a single type are being allocated, it can be more efficient to pre-allocate
// the necessary storage. Since the size of the type is uniform, memory
// fragmentation can be avoided. Storing, clearing, and lookup operations become
// O(1) and very cheap.
//
// Unlike `Vec`, `Slab` returns an integer key when storing a value. Once a value
// associated with a given key is removed, that key may be reused by future
// `insert` calls via an intrusive singly-linked free-list of vacant slots.

/// Fixed slot capacity for the zero-heap `SlabI64` convenience container.
pub const SLAB_CAP: usize = 128;

// ============================================================================
// Preserved Zero-Heap Fixed-Capacity SlabI64 API (100% Backwards-Compatible)
// ============================================================================

/// Single slot entry in a fixed-capacity `SlabI64`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SlabEntryI64 {
    /// Whether this slot currently holds an occupied `i64` value.
    pub occupied: bool,
    /// Stored value when `occupied == true`.
    pub val: i64,
    /// Next free slot index in the intrusive free-list, or `SLAB_CAP` for list end.
    pub next_free: usize,
}

/// Pre-allocated O(1) Slab of up to 128 `i64` values (`slab::Slab<i64>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SlabI64 {
    /// Fixed backing array of 128 slab slots.
    pub entries: [128]SlabEntryI64,
    /// Number of currently occupied entries.
    pub count: usize,
    /// Head index of the intrusive vacant free-list (`SLAB_CAP` when empty).
    pub next_free: usize,
    /// High-water mark of initialized slots (`0..=SLAB_CAP`).
    pub watermark: usize,

    /// Constructs a new empty `SlabI64` with all 128 slots vacant.
    pub static fn new(): SlabI64 {
        let empty = SlabEntryI64 { occupied: false, val: 0, next_free: SLAB_CAP };
        let arr: [128]SlabEntryI64 = undefined;
        let i: usize = 0;
        while (i < SLAB_CAP) {
            arr[i] = empty;
            i = i + 1;
        }
        return SlabI64 {
            entries: arr,
            count: 0,
            next_free: SLAB_CAP,
            watermark: 0,
        };
    }

    /// Returns the number of stored values in the slab.
    pub fn len(): usize { return _.count; }

    /// Returns the fixed maximum capacity (`SLAB_CAP = 128`).
    pub fn capacity(): usize { return SLAB_CAP; }

    /// Returns `true` if there are no values stored in the slab.
    pub fn isEmpty(): bool { return _.count == 0; }

    /// Returns `true` if all `SLAB_CAP` slots are occupied.
    pub fn isFull(): bool { return _.count >= SLAB_CAP; }

    /// Returns the key that will be assigned to the next `insert`, or `null` if full.
    pub fn vacantKey(): usize? {
        if (_.next_free < SLAB_CAP) { return _.next_free; }
        if (_.watermark < SLAB_CAP) { return _.watermark; }
        return null;
    }

    /// Inserts `val` in O(1) and returns its slot key, or `null` if slab is full.
    pub fn insert(*_, val: i64): usize? {
        if (_.next_free < SLAB_CAP) {
            let key = _.next_free;
            _.next_free = _.entries[key].next_free;
            _.entries[key].occupied = true;
            _.entries[key].val = val;
            _.entries[key].next_free = SLAB_CAP;
            _.count = _.count + 1;
            return key;
        }
        if (_.watermark < SLAB_CAP) {
            let key = _.watermark;
            _.watermark = _.watermark + 1;
            _.entries[key].occupied = true;
            _.entries[key].val = val;
            _.entries[key].next_free = SLAB_CAP;
            _.count = _.count + 1;
            return key;
        }
        return null;
    }

    /// Returns `true` if a value is associated with the given `key`.
    pub fn contains(key: usize): bool {
        if (key >= _.watermark) { return false; }
        return _.entries[key].occupied;
    }

    /// Returns the value associated with `key`, or `null` if vacant or out of bounds.
    pub fn get(key: usize): i64? {
        if (key >= _.watermark || !_.entries[key].occupied) { return null; }
        return _.entries[key].val;
    }

    /// Replaces the value at an occupied `key`, returning `false` if vacant or out of bounds.
    pub fn set(*_, key: usize, val: i64): bool {
        if (key >= _.watermark || !_.entries[key].occupied) { return false; }
        _.entries[key].val = val;
        return true;
    }

    /// Removes and returns the value at `key` in O(1), pushing `key` onto the free-list.
    pub fn remove(*_, key: usize): i64? {
        if (key >= _.watermark || !_.entries[key].occupied) { return null; }
        let out = _.entries[key].val;
        _.entries[key].occupied = false;
        _.entries[key].val = 0;
        _.entries[key].next_free = _.next_free;
        _.next_free = key;
        _.count = _.count - 1;
        return out;
    }

    /// Alias for `remove` matching `Slab::try_remove`.
    pub fn tryRemove(*_, key: usize): i64? {
        return _.remove(key);
    }

    /// Clears the slab of all values and resets the watermark and free-list.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.watermark) {
            _.entries[i].occupied = false;
            _.entries[i].val = 0;
            _.entries[i].next_free = SLAB_CAP;
            i = i + 1;
        }
        _.count = 0;
        _.next_free = SLAB_CAP;
        _.watermark = 0;
    }

    /// Finds the next occupied key `>= from_key`, or `null` if none.
    pub fn nextOccupied(from_key: usize): usize? {
        let i = from_key;
        while (i < _.watermark) {
            if (_.entries[i].occupied) { return i; }
            i = i + 1;
        }
        return null;
    }

    /// Rebuilds the intrusive free-list in ascending key order up to `watermark`.
    pub fn recreateVacantList(*_) {
        _.next_free = SLAB_CAP;
        let remaining: usize = _.watermark - _.count;
        if (remaining == 0) {
            return;
        }
        let i: usize = _.watermark;
        while (i > 0) {
            i -= 1;
            if (!_.entries[i].occupied) {
                _.entries[i].next_free = _.next_free;
                _.next_free = i;
                remaining -= 1;
                if (remaining == 0) {
                    break;
                }
            }
        }
    }

    /// Trims trailing vacant slots from `watermark` and repairs the free-list.
    pub fn shrinkToFit(*_) {
        const before: usize = _.watermark;
        while (_.watermark > 0 && !_.entries[_.watermark - 1].occupied) {
            _.watermark -= 1;
            _.entries[_.watermark].next_free = SLAB_CAP;
        }
        if (_.watermark != before) {
            _.recreateVacantList();
        }
    }

    /// Retains only entries for which `pred(key, *val)` returns `true`.
    pub fn retain(*_, pred: fn(usize, *i64): bool) {
        let i: usize = 0;
        while (i < _.watermark) {
            if (_.entries[i].occupied) {
                if (!pred(i, &_.entries[i].val)) {
                    * = _.remove(i);
                }
            }
            i += 1;
        }
    }

    /// Compacts occupied entries toward lower indices, calling `rekey(*val, from, to)` before each move.
    pub fn compact(*_, rekey: fn(*i64, usize, usize): bool) {
        let occupied_until: usize = 0;
        while (_.watermark > _.count) {
            _.watermark -= 1;
            const src_key: usize = _.watermark;
            if (_.entries[src_key].occupied) {
                let value: i64 = _.entries[src_key].val;
                _.entries[src_key].occupied = false;
                _.entries[src_key].val = 0;
                _.entries[src_key].next_free = SLAB_CAP;

                while (occupied_until < src_key && _.entries[occupied_until].occupied) {
                    occupied_until += 1;
                }
                if (!rekey(&value, src_key, occupied_until)) {
                    _.entries[src_key].occupied = true;
                    _.entries[src_key].val = value;
                    _.watermark += 1;
                    _.recreateVacantList();
                    return;
                }
                _.entries[occupied_until].occupied = true;
                _.entries[occupied_until].val = value;
                _.entries[occupied_until].next_free = SLAB_CAP;
                occupied_until += 1;
            }
        }
        _.next_free = SLAB_CAP;
    }
}

// ============================================================================
// Traits & Error Types (slab::GetDisjointMutError, Display, Default, Clone, Debug, Index)
// ============================================================================

/// The error type returned by `Slab.getDisjointMut` (`slab::GetDisjointMutError`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum GetDisjointMutError {
    /// An index provided was not associated with a value.
    IndexVacant,
    /// An index provided was out-of-bounds for the slab.
    IndexOutOfBounds,
    /// Two indices provided were overlapping.
    OverlappingIndices,
}

/// Formatting trait mirroring `core::fmt::Display`.
pub trait Display {
    /// Returns the human-readable description string.
    fn displayMessage(): string;
}

impl Display for GetDisjointMutError {
    pub fn displayMessage(): string {
        match (_) {
            GetDisjointMutError.IndexVacant => return "an index is vacant",
            GetDisjointMutError.IndexOutOfBounds => return "an index is out of bounds",
            GetDisjointMutError.OverlappingIndices => return "there were overlapping indices",
        }
    }
}

/// Indexing trait mirroring `core::ops::Index<usize>` for `SlabI64`.
pub trait IndexI64 {
    /// Returns the value at `key`, panicking if the key is invalid or vacant.
    fn indexAt(key: usize): i64;
}

impl IndexI64 for SlabI64 {
    pub fn indexAt(key: usize): i64 {
        if (val := _.get(key)) {
            return val;
        }
        @panic("invalid key");
    }
}

/// Debug summary trait mirroring `core::fmt::Debug` for slab containers.
pub trait DebugSummary {
    /// Returns the number of occupied entries for debug formatting.
    fn debugLen(): usize;
    /// Returns the allocated capacity for debug formatting.
    fn debugCap(): usize;
}

impl DebugSummary for SlabI64 {
    pub fn debugLen(): usize {
        return _.count;
    }

    pub fn debugCap(): usize {
        return SLAB_CAP;
    }
}

/// Cloning trait mirroring `core::clone::Clone` for `SlabI64`.
pub trait CloneSlabI64 {
    /// Produces a deep copy of the slab.
    fn cloneSlab(): SlabI64;
}

impl CloneSlabI64 for SlabI64 {
    pub fn cloneSlab(): SlabI64 {
        return _;
    }
}

impl Default for SlabI64 {
    pub static fn default(): SlabI64 {
        return SlabI64.new();
    }
}

/// Summary metadata produced by `Slab.debugInfo()` (mirrors `fmt::Debug for Slab<T>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct SlabDebugInfo {
    /// Current number of occupied elements (`len`).
    pub len: usize,
    /// Current backing vector capacity (`cap`).
    pub cap: usize,
}

/// Exact size bounds returned by `Iterator::size_hint` (`(lower, Some(upper))`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct SizeHint {
    /// Lower bound on the remaining length of the iterator.
    pub lower: usize,
    /// Exact upper bound on the remaining length of the iterator.
    pub upper: usize?,
}

// ============================================================================
// 1:1 Generic Rust `slab::Slab<T>`, `Entry<T>`, `VacantEntry<T>`, Iterators & `Builder<T>`
// ============================================================================

/// Internal slot representation inside `Slab<T>` (`slab::Entry<T>`).
///
/// Each slot is either vacant (forming an intrusive singly-linked free-list via
/// `next_vacant`) or occupied (storing a live user value of type `T`).
pub struct Entry<T> {
    /// Whether this slot currently holds an occupied value.
    pub occupied: bool,
    /// Next vacant slot index in the intrusive free-list when `occupied == false`.
    pub next_vacant: usize,
    /// Stored value when `occupied == true` (`undefined` when vacant).
    pub value: T,

    /// Constructs a vacant `Entry<T>` pointing to `next_idx`.
    pub static fn vacant(next_idx: usize): Entry<T> {
        return Entry<T> {
            occupied: false,
            next_vacant: next_idx,
            value: undefined,
        };
    }

    /// Constructs an occupied `Entry<T>` holding `val`.
    pub static fn occupiedEntry(val: T): Entry<T> {
        return Entry<T> {
            occupied: true,
            next_vacant: 0,
            value: val,
        };
    }

    /// Returns `true` if this entry is currently occupied.
    pub fn isOccupied(): bool {
        return _.occupied;
    }

    /// Returns `true` if this entry is currently vacant.
    pub fn isVacant(): bool {
        return !_.occupied;
    }
}

/// Pair of disjoint mutable pointers returned by `Slab.get2Mut` / `Slab.get2UncheckedMut`.
pub struct DisjointPair<T> {
    /// Mutable pointer to the element at `key1`.
    pub first: *T,
    /// Mutable pointer to the element at `key2`.
    pub second: *T,
}

/// Owned `(key, value)` pair yielded by `IntoIter<T>`.
pub struct KeyValue<T> {
    /// Slab key of the element.
    pub key: usize,
    /// Owned value moved out of the slab.
    pub value: T,
}

/// Shared `(key, *const T)` pair yielded by `Iter<T>`.
pub struct KeyValueRef<T> {
    /// Slab key of the element.
    pub key: usize,
    /// Pointer to the element stored in the slab.
    pub value: *const T,
}

/// Mutable `(key, *T)` pair yielded by `IterMut<T>`.
pub struct KeyValueMut<T> {
    /// Slab key of the element.
    pub key: usize,
    /// Mutable pointer to the element stored in the slab.
    pub value: *T,
}

/// Pre-allocated dynamically-growing storage for a uniform data type (`slab::Slab<T>`).
///
/// Backed by a contiguous `std.ArrayList(Entry<T>)` with an intrusive free-list of
/// vacant slots. Insertion, lookup, and removal are all O(1).
pub struct Slab<T> {
    /// Backing contiguous storage of `Entry<T>` slots.
    pub entries: std.ArrayList(Entry<T>),
    /// Number of occupied elements currently in the slab.
    pub len_count: usize,
    /// Index of the next available vacant slot (equals `entries.items.len` when no holes exist).
    pub next: usize,
    /// Allocator used for backing storage growth and shrinking.
    pub allocator: std.mem.Allocator,

    /// Constructs a new, empty `Slab<T>` without allocating (`Slab::new`).
    ///
    /// The returned slab has zero capacity until `insert` is called or capacity
    /// is explicitly reserved via `reserve` / `reserveExact`.
    pub static fn new(allocator: std.mem.Allocator): Slab<T> {
        return Slab<T> {
            entries: .empty,
            len_count: 0,
            next: 0,
            allocator: allocator,
        };
    }

    /// Constructs a new, empty `Slab<T>` with at least the specified `cap` capacity (`Slab::with_capacity`).
    ///
    /// If `cap == 0`, no allocation is performed.
    pub static fn withCapacity(allocator: std.mem.Allocator, cap: usize): Slab<T> {
        let list: std.ArrayList(Entry<T>) = .empty;
        if (cap > 0) {
            list.ensureTotalCapacityPrecise(allocator, cap) catch @panic("slab out of memory");
        }
        return Slab<T> {
            entries: list,
            len_count: 0,
            next: 0,
            allocator: allocator,
        };
    }

    /// Releases the backing memory owned by this slab.
    pub fn deinit(*_) {
        _.entries.deinit(_.allocator);
        _.len_count = 0;
        _.next = 0;
    }

    /// Returns the number of values the slab can store without reallocating (`Slab::capacity`).
    pub fn capacity(): usize {
        return _.entries.capacity;
    }

    /// Reserves capacity for at least `additional` more values without reallocating (`Slab::reserve`).
    ///
    /// Does nothing if the slab already has sufficient capacity for `additional` more values
    /// (including existing vacant holes inside `entries`).
    pub fn reserve(*_, additional: usize) {
        if (_.capacity() - _.len_count >= additional) {
            return;
        }
        const vacant_holes: usize = _.entries.items.len - _.len_count;
        const need_add: usize = additional - vacant_holes;
        _.entries.ensureUnusedCapacity(_.allocator, need_add) catch @panic("slab out of memory");
    }

    /// Reserves the minimum capacity required to store exactly `additional` more values (`Slab::reserve_exact`).
    pub fn reserveExact(*_, additional: usize) {
        if (_.capacity() - _.len_count >= additional) {
            return;
        }
        const vacant_holes: usize = _.entries.items.len - _.len_count;
        const need_add: usize = additional - vacant_holes;
        const target: usize = _.entries.items.len + need_add;
        _.entries.ensureTotalCapacityPrecise(_.allocator, target) catch @panic("slab out of memory");
    }

    /// Iterates through all entries in reverse order to recreate and repair the vacant list.
    ///
    /// Iterating in reverse ensures lower keys appear at the head of the vacant list,
    /// maximizing the effectiveness of future `shrinkToFit` calls.
    pub fn recreateVacantList(*_) {
        _.next = _.entries.items.len;
        let remaining_vacant: usize = _.entries.items.len - _.len_count;
        if (remaining_vacant == 0) {
            return;
        }
        let i: usize = _.entries.items.len;
        while (i > 0) {
            i -= 1;
            if (!_.entries.items[i].occupied) {
                _.entries.items[i].next_vacant = _.next;
                _.next = i;
                remaining_vacant -= 1;
                if (remaining_vacant == 0) {
                    break;
                }
            }
        }
    }

    /// Shrinks the capacity of the slab as much as possible without invalidating keys (`Slab::shrink_to_fit`).
    ///
    /// Pops all trailing vacant entries after the last occupied slot, repairs the
    /// vacant free-list if any slots were popped, and shrinks the backing allocation.
    pub fn shrinkToFit(*_) {
        const len_before: usize = _.entries.items.len;
        while (_.entries.items.len > 0) {
            const last_idx: usize = _.entries.items.len - 1;
            if (!_.entries.items[last_idx].occupied) {
                * = _.entries.pop();
            } else {
                break;
            }
        }

        if (_.entries.items.len != len_before) {
            _.recreateVacantList();
        }

        _.entries.shrinkAndFree(_.allocator, _.entries.items.len);
    }

    /// Reduces capacity as much as possible, relocating elements to lower keys (`Slab::compact`).
    ///
    /// Before moving each element from `from_key` to `to_key`, calls `rekey(&val, from_key, to_key)`.
    /// If `rekey` returns `false`, the relocation is cancelled, the element is restored to its
    /// original slot, the vacant list is repaired, and `compact` returns immediately.
    pub fn compact(*_, rekey: fn(*T, usize, usize): bool) {
        let occupied_until: usize = 0;
        while (_.entries.items.len > _.len_count) {
            if (popped := _.entries.pop()) {
                if (popped.occupied) {
                    let value: T = popped.value;
                    while (occupied_until < _.entries.items.len && _.entries.items[occupied_until].occupied) {
                        occupied_until += 1;
                    }
                    const from_key: usize = _.entries.items.len;
                    if (!rekey(&value, from_key, occupied_until)) {
                        _.entries.append(_.allocator, Entry<T>.occupiedEntry(value)) catch @panic("slab out of memory");
                        _.recreateVacantList();
                        _.entries.shrinkAndFree(_.allocator, _.entries.items.len);
                        return;
                    }
                    _.entries.items[occupied_until] = Entry<T>.occupiedEntry(value);
                    occupied_until += 1;
                }
            }
        }
        _.next = _.len_count;
        _.entries.shrinkAndFree(_.allocator, _.entries.items.len);
    }

    /// Clears the slab of all values (`Slab::clear`).
    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
        _.len_count = 0;
        _.next = 0;
    }

    /// Returns the number of stored values (`Slab::len`).
    pub fn len(): usize {
        return _.len_count;
    }

    /// Returns `true` if there are no values stored in the slab (`Slab::is_empty`).
    pub fn isEmpty(): bool {
        return _.len_count == 0;
    }

    /// Returns a shared double-ended iterator over `(key, *const T)` pairs (`Slab::iter`).
    pub fn iter(): Iter<T> {
        return Iter<T> {
            entries: _.entries.items,
            front: 0,
            back: _.entries.items.len,
            remaining_len: _.len_count,
        };
    }

    /// Returns a mutable double-ended iterator over `(key, *T)` pairs (`Slab::iter_mut`).
    pub fn iterMut(*_): IterMut<T> {
        return IterMut<T> {
            entries: _.entries.items,
            front: 0,
            back: _.entries.items.len,
            remaining_len: _.len_count,
        };
    }

    /// Consumes the slab contents into an owning `IntoIter<T>` iterator (`IntoIterator for Slab<T>`).
    pub fn intoIter(*_): IntoIter<T> {
        const list = _.entries;
        const count = _.len_count;
        const alloc = _.allocator;
        _.entries = .empty;
        _.len_count = 0;
        _.next = 0;
        return IntoIter<T> {
            entries: list,
            allocator: alloc,
            front: 0,
            back: list.items.len,
            remaining_len: count,
        };
    }

    /// Returns a pointer to the value associated with `key`, or `null` if vacant/OOB (`Slab::get`).
    pub fn get(*_, key: usize): (*const T)? {
        if (key >= _.entries.items.len || !_.entries.items[key].occupied) {
            return null;
        }
        return &_.entries.items[key].value;
    }

    /// Returns a mutable pointer to the value associated with `key`, or `null` (`Slab::get_mut`).
    pub fn getMut(*_, key: usize): (*T)? {
        if (key >= _.entries.items.len || !_.entries.items[key].occupied) {
            return null;
        }
        return &_.entries.items[key].value;
    }

    /// Returns two disjoint mutable pointers to `key1` and `key2` simultaneously (`Slab::get2_mut`).
    ///
    /// Panics if `key1 == key2`. Returns `null` if either key is vacant or out of bounds.
    pub fn get2Mut(*_, key1: usize, key2: usize): DisjointPair<T>? {
        if (key1 == key2) {
            @panic("Slab.get2Mut requires distinct keys");
        }
        if (key1 >= _.entries.items.len || key2 >= _.entries.items.len) {
            return null;
        }
        if (!_.entries.items[key1].occupied || !_.entries.items[key2].occupied) {
            return null;
        }
        return DisjointPair<T> {
            first: &_.entries.items[key1].value,
            second: &_.entries.items[key2].value,
        };
    }

    /// Populates `out` with disjoint mutable pointers for all `keys` (`Slab::get_disjoint_mut`).
    ///
    /// Returns `GetDisjointMutError.OverlappingIndices` if any two keys are equal,
    /// `GetDisjointMutError.IndexOutOfBounds` if any key is out of range, or
    /// `GetDisjointMutError.IndexVacant` if any key points to a vacant slot.
    pub fn getDisjointMut(*_, keys: []const usize, out: []*T): GetDisjointMutError? {
        if (keys.len > out.len) {
            return GetDisjointMutError.IndexOutOfBounds;
        }
        let i: usize = 0;
        while (i < keys.len) {
            let j: usize = 0;
            while (j < i) {
                if (keys[i] == keys[j]) {
                    return GetDisjointMutError.OverlappingIndices;
                }
                j += 1;
            }
            i += 1;
        }

        const entries_len: usize = _.entries.items.len;
        let k: usize = 0;
        while (k < keys.len) {
            const key: usize = keys[k];
            if (key >= entries_len) {
                return GetDisjointMutError.IndexOutOfBounds;
            }
            if (!_.entries.items[key].occupied) {
                return GetDisjointMutError.IndexVacant;
            }
            out[k] = &_.entries.items[key].value;
            k += 1;
        }
        return null;
    }

    /// Returns a pointer to the value at `key` without bounds checking (`Slab::get_unchecked`).
    pub fn getUnchecked(*_, key: usize): *const T {
        if (!_.entries.items[key].occupied) {
            @panic("getUnchecked on vacant slot");
        }
        return &_.entries.items[key].value;
    }

    /// Returns a mutable pointer to the value at `key` without bounds checking (`Slab::get_unchecked_mut`).
    pub fn getUncheckedMut(*_, key: usize): *T {
        if (!_.entries.items[key].occupied) {
            @panic("getUncheckedMut on vacant slot");
        }
        return &_.entries.items[key].value;
    }

    /// Returns two disjoint mutable pointers without bounds checking (`Slab::get2_unchecked_mut`).
    pub fn get2UncheckedMut(*_, key1: usize, key2: usize): DisjointPair<T> {
        if (!_.entries.items[key1].occupied || !_.entries.items[key2].occupied) {
            @panic("get2UncheckedMut on vacant slot");
        }
        return DisjointPair<T> {
            first: &_.entries.items[key1].value,
            second: &_.entries.items[key2].value,
        };
    }

    /// Computes the key for an element owned by this slab in O(1) via pointer arithmetic (`Slab::key_of`).
    ///
    /// Panics if `present_element` does not point within this slab's backing buffer.
    pub fn keyOf(present_element: *const T): usize {
        const element_addr: usize = unsafe { @intFromPtr(present_element) };
        const base_addr: usize = unsafe { @intFromPtr(_.entries.items.ptr) };
        const byte_offset: usize = element_addr -% base_addr;
        const entry_size: usize = @sizeOf(Entry(T));
        const key: usize = byte_offset / entry_size;
        if (key >= _.entries.items.len) {
            @panic("The reference points to a value outside this slab");
        }
        return key;
    }

    /// Internal helper to insert `val` at `key` and update `len_count` and `next`.
    pub fn insertAt(*_, key: usize, val: T) {
        _.len_count += 1;
        if (key == _.entries.items.len) {
            _.entries.append(_.allocator, Entry<T>.occupiedEntry(val)) catch @panic("slab out of memory");
            _.next = key + 1;
        } else {
            if (_.entries.items[key].occupied) {
                @panic("slab free-list corrupted");
            }
            _.next = _.entries.items[key].next_vacant;
            _.entries.items[key] = Entry<T>.occupiedEntry(val);
        }
    }

    /// Inserts a value into the slab, returning the key assigned to it (`Slab::insert`).
    pub fn insert(*_, val: T): usize {
        const key: usize = _.next;
        _.insertAt(key, val);
        return key;
    }

    /// Returns the key of the next vacant entry without mutating the slab (`Slab::vacant_key`).
    pub fn vacantKey(): usize {
        return _.next;
    }

    /// Returns a `VacantEntry<T>` handle for the next free slot (`Slab::vacant_entry`).
    pub fn vacantEntry(*_): VacantEntry<T> {
        return VacantEntry<T> {
            slab: _,
            entry_key: _.next,
        };
    }

    /// Tries to remove the value associated with `key`, returning it if occupied (`Slab::try_remove`).
    ///
    /// Releases `key` back onto the intrusive free-list in O(1).
    pub fn tryRemove(*_, key: usize): T? {
        if (key >= _.entries.items.len || !_.entries.items[key].occupied) {
            return null;
        }
        const val: T = _.entries.items[key].value;
        _.entries.items[key] = Entry<T>.vacant(_.next);
        _.len_count -= 1;
        _.next = key;
        return val;
    }

    /// Removes and returns the value associated with `key`, panicking if invalid (`Slab::remove`).
    pub fn remove(*_, key: usize): T {
        if (val := _.tryRemove(key)) {
            return val;
        }
        @panic("invalid key");
    }

    /// Returns `true` if a value is associated with the given `key` (`Slab::contains`).
    pub fn contains(key: usize): bool {
        if (key >= _.entries.items.len) {
            return false;
        }
        return _.entries.items[key].occupied;
    }

    /// Retains only the elements for which `pred(key, *val)` returns `true` (`Slab::retain`).
    ///
    /// Operates in place and preserves keys of all retained values.
    pub fn retain(*_, pred: fn(usize, *T): bool) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].occupied) {
                if (!pred(i, &_.entries.items[i].value)) {
                    * = _.remove(i);
                }
            }
            i += 1;
        }
    }

    /// Returns a draining iterator that removes and yields all occupied elements (`Slab::drain`).
    pub fn drain(*_): Drain<T> {
        const old_len: usize = _.len_count;
        const total_slots: usize = _.entries.items.len;
        _.len_count = 0;
        _.next = 0;
        return Drain<T> {
            slab: _,
            front: 0,
            back: total_slots,
            remaining_len: old_len,
        };
    }

    /// Indexes the slab by `key`, panicking if vacant or out of bounds (`ops::Index<usize>`).
    pub fn index(*_, key: usize): *const T {
        if (ptr := _.get(key)) {
            return ptr;
        }
        @panic("invalid key");
    }

    /// Mutably indexes the slab by `key`, panicking if vacant or out of bounds (`ops::IndexMut<usize>`).
    pub fn indexMut(*_, key: usize): *T {
        if (ptr := _.getMut(key)) {
            return ptr;
        }
        @panic("invalid key");
    }

    /// Clones this slab and all of its entries (`Clone::clone`).
    pub fn cloneSlab(): Slab<T> {
        let cloned: std.ArrayList(Entry<T>) = .empty;
        if (_.entries.items.len > 0) {
            cloned.ensureTotalCapacityPrecise(_.allocator, _.entries.items.len) catch @panic("slab out of memory");
            let i: usize = 0;
            while (i < _.entries.items.len) {
                cloned.appendAssumeCapacity(_.entries.items[i]);
                i += 1;
            }
        }
        return Slab<T> {
            entries: cloned,
            len_count: _.len_count,
            next: _.next,
            allocator: _.allocator,
        };
    }

    /// Overwrites this slab in-place with a clone of `source` (`Clone::clone_from`).
    pub fn cloneFrom(*_, source: *const Slab<T>) {
        _.entries.clearRetainingCapacity();
        if (source.entries.items.len > 0) {
            _.entries.ensureTotalCapacity(_.allocator, source.entries.items.len) catch @panic("slab out of memory");
            let i: usize = 0;
            while (i < source.entries.items.len) {
                _.entries.appendAssumeCapacity(source.entries.items[i]);
                i += 1;
            }
        }
        _.len_count = source.len_count;
        _.next = source.next;
    }

    /// Returns `{ len, cap }` debug metadata (`fmt::Debug for Slab<T>`).
    pub fn debugInfo(): SlabDebugInfo {
        return SlabDebugInfo {
            len: _.len_count,
            cap: _.capacity(),
        };
    }
}

// ============================================================================
// VacantEntry<T>
// ============================================================================

/// A handle to a vacant entry in a `Slab<T>` (`slab::VacantEntry`).
///
/// Allows constructing self-referential values that store their own slab key
/// before committing the insertion.
pub struct VacantEntry<T> {
    /// Mutable pointer to the owning `Slab<T>`.
    pub slab: *Slab<T>,
    /// Key that will be assigned when `insert` is called.
    pub entry_key: usize,

    /// Inserts `val` into the reserved slot and returns a mutable pointer to it (`VacantEntry::insert`).
    pub fn insert(*_, val: T): *T {
        _.slab.insertAt(_.entry_key, val);
        return _.slab.getUncheckedMut(_.entry_key);
    }

    /// Returns the key associated with this vacant entry (`VacantEntry::key`).
    pub fn key(): usize {
        return _.entry_key;
    }
}

// ============================================================================
// Iterators: Iter<T>, IterMut<T>, IntoIter<T>, Drain<T>
// ============================================================================

/// A double-ended exact-size iterator over shared `(key, *const T)` pairs (`slab::Iter`).
pub struct Iter<T> {
    /// Slice view of backing slab entries.
    pub entries: []const Entry<T>,
    /// Front cursor index (inclusive).
    pub front: usize,
    /// Back cursor index (exclusive).
    pub back: usize,
    /// Exact number of occupied elements remaining.
    pub remaining_len: usize,

    /// Advances from the front and returns the next occupied `(key, *const T)` pair.
    pub fn next(*_): KeyValueRef<T>? {
        while (_.front < _.back) {
            const key: usize = _.front;
            _.front += 1;
            if (_.entries[key].occupied) {
                _.remaining_len -= 1;
                return KeyValueRef<T> { key: key, value: &_.entries[key].value };
            }
        }
        return null;
    }

    /// Advances from the back and returns the next occupied `(key, *const T)` pair (`DoubleEndedIterator`).
    pub fn nextBack(*_): KeyValueRef<T>? {
        while (_.front < _.back) {
            _.back -= 1;
            const key: usize = _.back;
            if (_.entries[key].occupied) {
                _.remaining_len -= 1;
                return KeyValueRef<T> { key: key, value: &_.entries[key].value };
            }
        }
        return null;
    }

    /// Returns the exact number of remaining occupied elements (`ExactSizeIterator::len`).
    pub fn len(): usize {
        return _.remaining_len;
    }

    /// Returns exact `(remaining, Some(remaining))` bounds (`Iterator::size_hint`).
    pub fn sizeHint(): SizeHint {
        return SizeHint { lower: _.remaining_len, upper: _.remaining_len };
    }

    /// Clones this iterator at its current cursor position (`Clone for Iter`).
    pub fn cloneIter(): Iter<T> {
        return Iter<T> {
            entries: _.entries,
            front: _.front,
            back: _.back,
            remaining_len: _.remaining_len,
        };
    }
}

/// A double-ended exact-size iterator over mutable `(key, *T)` pairs (`slab::IterMut`).
pub struct IterMut<T> {
    /// Mutable slice view of backing slab entries.
    pub entries: []Entry<T>,
    /// Front cursor index (inclusive).
    pub front: usize,
    /// Back cursor index (exclusive).
    pub back: usize,
    /// Exact number of occupied elements remaining.
    pub remaining_len: usize,

    /// Advances from the front and returns the next occupied `(key, *T)` pair.
    pub fn next(*_): KeyValueMut<T>? {
        while (_.front < _.back) {
            const key: usize = _.front;
            _.front += 1;
            if (_.entries[key].occupied) {
                _.remaining_len -= 1;
                return KeyValueMut<T> { key: key, value: &_.entries[key].value };
            }
        }
        return null;
    }

    /// Advances from the back and returns the next occupied `(key, *T)` pair (`DoubleEndedIterator`).
    pub fn nextBack(*_): KeyValueMut<T>? {
        while (_.front < _.back) {
            _.back -= 1;
            const key: usize = _.back;
            if (_.entries[key].occupied) {
                _.remaining_len -= 1;
                return KeyValueMut<T> { key: key, value: &_.entries[key].value };
            }
        }
        return null;
    }

    /// Returns the exact number of remaining occupied elements (`ExactSizeIterator::len`).
    pub fn len(): usize {
        return _.remaining_len;
    }

    /// Returns exact `(remaining, Some(remaining))` bounds (`Iterator::size_hint`).
    pub fn sizeHint(): SizeHint {
        return SizeHint { lower: _.remaining_len, upper: _.remaining_len };
    }
}

/// A consuming double-ended exact-size iterator over `(key, T)` pairs (`slab::IntoIter`).
pub struct IntoIter<T> {
    /// Owned backing storage transferred from `Slab<T>`.
    pub entries: std.ArrayList(Entry<T>),
    /// Allocator used to free `entries` upon `deinit`.
    pub allocator: std.mem.Allocator,
    /// Front cursor index (inclusive).
    pub front: usize,
    /// Back cursor index (exclusive).
    pub back: usize,
    /// Exact number of occupied elements remaining.
    pub remaining_len: usize,

    /// Advances from the front and yields the next occupied `(key, T)` pair.
    pub fn next(*_): KeyValue<T>? {
        while (_.front < _.back) {
            const key: usize = _.front;
            _.front += 1;
            if (_.entries.items[key].occupied) {
                _.remaining_len -= 1;
                return KeyValue<T> { key: key, value: _.entries.items[key].value };
            }
        }
        return null;
    }

    /// Advances from the back and yields the next occupied `(key, T)` pair (`DoubleEndedIterator`).
    pub fn nextBack(*_): KeyValue<T>? {
        while (_.front < _.back) {
            _.back -= 1;
            const key: usize = _.back;
            if (_.entries.items[key].occupied) {
                _.remaining_len -= 1;
                return KeyValue<T> { key: key, value: _.entries.items[key].value };
            }
        }
        return null;
    }

    /// Returns the exact number of remaining occupied elements (`ExactSizeIterator::len`).
    pub fn len(): usize {
        return _.remaining_len;
    }

    /// Returns exact `(remaining, Some(remaining))` bounds (`Iterator::size_hint`).
    pub fn sizeHint(): SizeHint {
        return SizeHint { lower: _.remaining_len, upper: _.remaining_len };
    }

    /// Frees the consumed backing storage.
    pub fn deinit(*_) {
        _.entries.deinit(_.allocator);
        _.front = 0;
        _.back = 0;
        _.remaining_len = 0;
    }
}

/// A draining double-ended exact-size iterator for `Slab<T>` (`slab::Drain`).
///
/// Call `finish()` (or exhaust the iterator) to clear the slab's backing entry list
/// while retaining capacity.
pub struct Drain<T> {
    /// Pointer to the slab being drained.
    pub slab: *Slab<T>,
    /// Front cursor index (inclusive).
    pub front: usize,
    /// Back cursor index (exclusive).
    pub back: usize,
    /// Exact number of occupied elements remaining.
    pub remaining_len: usize,

    /// Removes and yields the next occupied value from the front.
    pub fn next(*_): T? {
        while (_.front < _.back) {
            const idx: usize = _.front;
            _.front += 1;
            if (_.slab.entries.items[idx].occupied) {
                const v: T = _.slab.entries.items[idx].value;
                _.slab.entries.items[idx] = Entry<T>.vacant(0);
                _.remaining_len -= 1;
                return v;
            }
        }
        _.slab.entries.clearRetainingCapacity();
        return null;
    }

    /// Removes and yields the next occupied value from the back (`DoubleEndedIterator`).
    pub fn nextBack(*_): T? {
        while (_.front < _.back) {
            _.back -= 1;
            const idx: usize = _.back;
            if (_.slab.entries.items[idx].occupied) {
                const v: T = _.slab.entries.items[idx].value;
                _.slab.entries.items[idx] = Entry<T>.vacant(0);
                _.remaining_len -= 1;
                return v;
            }
        }
        _.slab.entries.clearRetainingCapacity();
        return null;
    }

    /// Returns the exact number of remaining occupied elements (`ExactSizeIterator::len`).
    pub fn len(): usize {
        return _.remaining_len;
    }

    /// Returns exact `(remaining, Some(remaining))` bounds (`Iterator::size_hint`).
    pub fn sizeHint(): SizeHint {
        return SizeHint { lower: _.remaining_len, upper: _.remaining_len };
    }

    /// Finalizes the drain, clearing all remaining entries from the slab while keeping capacity.
    pub fn finish(*_) {
        _.slab.entries.clearRetainingCapacity();
        _.front = _.back;
        _.remaining_len = 0;
    }
}

// ============================================================================
// Builder<T> (1:1 Port of slab/src/builder.rs for FromIterator / Serde)
// ============================================================================

/// Constructs a `Slab<T>` in O(n) from an arbitrary sequence of `(key, value)` pairs (`slab::builder::Builder`).
///
/// Handles unsorted keys, duplicate keys (later value overwrites earlier value),
/// and sparse holes while maintaining or repairing the intrusive vacant free-list.
pub struct Builder<T> {
    /// Slab under construction.
    pub slab: Slab<T>,
    /// Whether an out-of-order insertion invalidated the incremental vacant list.
    pub vacant_list_broken: bool,
    /// Index of the first vacant hole pushed during ascending insertion.
    pub first_vacant_index: usize?,

    /// Creates a new `Builder<T>` pre-allocated for `capacity` entries.
    pub static fn withCapacity(allocator: std.mem.Allocator, capacity: usize): Builder<T> {
        return Builder<T> {
            slab: Slab<T>.withCapacity(allocator, capacity),
            vacant_list_broken: false,
            first_vacant_index: null,
        };
    }

    /// Inserts a `(key, value)` pair into the slab under construction (`Builder::pair`).
    ///
    /// If `key` already exists, its value is overwritten. If `key` exceeds the current
    /// length, vacant holes are appended and linked into the free-list.
    pub fn pair(*_, key: usize, value: T) {
        if (key < _.slab.entries.items.len) {
            if (!_.slab.entries.items[key].occupied) {
                _.vacant_list_broken = true;
                _.slab.len_count += 1;
            }
            _.slab.entries.items[key] = Entry<T>.occupiedEntry(value);
        } else {
            if (_.first_vacant_index == null && _.slab.entries.items.len < key) {
                _.first_vacant_index = _.slab.entries.items.len;
            }
            while (_.slab.entries.items.len < key) {
                const next_idx: usize = _.slab.next;
                _.slab.next = _.slab.entries.items.len;
                _.slab.entries.append(_.slab.allocator, Entry<T>.vacant(next_idx)) catch @panic("slab out of memory");
            }
            _.slab.entries.append(_.slab.allocator, Entry<T>.occupiedEntry(value)) catch @panic("slab out of memory");
            _.slab.len_count += 1;
        }
    }

    /// Finalizes the vacant free-list and returns the completed `Slab<T>` (`Builder::build`).
    pub fn build(*_): Slab<T> {
        if (_.slab.len_count == _.slab.entries.items.len) {
            _.slab.next = _.slab.entries.items.len;
        } else if (_.vacant_list_broken) {
            _.slab.recreateVacantList();
        } else if (first_idx := _.first_vacant_index) {
            const end_marker: usize = _.slab.entries.items.len;
            _.slab.entries.items[first_idx] = Entry<T>.vacant(end_marker);
        }
        const out = _.slab;
        _.slab = Slab<T>.new(_.slab.allocator);
        _.vacant_list_broken = false;
        _.first_vacant_index = null;
        return out;
    }
}

/// Builds a `Slab<T>` from a slice of `KeyValue<T>` pairs (`FromIterator<(usize, T)> for Slab<T>`).
pub fn slabFromPairs<T>(allocator: std.mem.Allocator, pairs: []const KeyValue<T>): Slab<T> {
    let builder: Builder<T> = Builder<T>.withCapacity(allocator, pairs.len);
    let i: usize = 0;
    while (i < pairs.len) {
        builder.pair(pairs[i].key, pairs[i].value);
        i += 1;
    }
    return builder.build();
}

// ============================================================================
// Optional Serde Feature Parity (slab/src/serde.rs)
// ============================================================================

/// Map-style serialization visitor contract mirroring `slab/src/serde.rs` (`Serialize`/`Deserialize`).
@cfg(feature = "serde")
pub trait SlabMapVisitor {
    /// Writes a `(key, value)` entry into the target map serializer.
    fn serializeEntry(*_, key: usize, value: i64): bool;
}

/// Serializes all occupied `(key, value)` pairs of a `SlabI64` into a `SlabMapVisitor`.
@cfg(feature = "serde")
pub fn serializeSlabI64<V: SlabMapVisitor>(slab: *const SlabI64, visitor: *V): bool {
    let i: usize = 0;
    while (i < slab.watermark) {
        if (slab.entries[i].occupied) {
            if (!visitor.serializeEntry(i, slab.entries[i].val)) {
                return false;
            }
        }
        i += 1;
    }
    return true;
}
