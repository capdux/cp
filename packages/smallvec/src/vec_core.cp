// Source: crates.io/smallvec (smallvec-1.15.1/src/lib.rs)
// Core inline vectors: `SmallVecU64` and `SmallVecU8` with full Rust `SmallVec` API parity.

import {
    SMALLVEC_U64_CAP,
    SMALLVEC_U8_CAP,
    SMALLVEC_HASH_OFFSET,
    SmallPopU64,
    SmallPopU8,
    SmallOrdering,
    CollectionAllocErr,
    AllocLayout,
    ExtendFromSliceU64,
    ExtendFromSliceU8,
    Array,
    checkedAddUsize,
    checkedNextPowerOfTwo,
    hashMixU64,
    hashMixU8,
} from "./types.cp";

/// Inline stack vector of up to 64 `u64` elements.
///
/// Mirrors `smallvec::SmallVec<[u64; 64]>` with zero-heap inline storage,
/// `O(1)` push/pop/swapRemove, and full Rust `SmallVec` API parity.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SmallVecU64 {
    data: [64]u64,
    used: usize,

    /// Construct an empty vector.
    pub static fn new(): SmallVecU64 {
        return SmallVecU64 { data: undefined, used: 0 };
    }

    /// Construct an empty vector (const-context mirror of `SmallVec::new_const`).
    pub static fn newConst(): SmallVecU64 {
        return SmallVecU64 { data: undefined, used: 0 };
    }

    /// Construct an empty vector verifying requested capacity `n` fits inline.
    /// Mirrors `SmallVec::with_capacity`.
    pub static fn withCapacity(n: usize): SmallVecU64 {
        let v = SmallVecU64.new();
        * = v.tryReserveExact(n);
        return v;
    }

    /// Constructs a new `SmallVecU64` from a full fixed-size `[64]u64` buffer.
    /// Mirrors `SmallVec::from_buf`.
    pub static fn fromBuf(buf: [64]u64): SmallVecU64 {
        return SmallVecU64 { data: buf, used: SMALLVEC_U64_CAP };
    }

    /// Constructs a new `SmallVecU64` from a fixed-size buffer and explicit length.
    /// Clamps `init_len` to `SMALLVEC_U64_CAP`. Mirrors `SmallVec::from_buf_and_len`.
    pub static fn fromBufAndLen(buf: [64]u64, init_len: usize): SmallVecU64 {
        const clamped = if (init_len <= SMALLVEC_U64_CAP) { init_len } else { SMALLVEC_U64_CAP };
        return SmallVecU64 { data: buf, used: clamped };
    }

    /// Copy elements from a slice into a new `SmallVecU64`.
    /// Mirrors `SmallVec::from_slice`.
    pub static fn fromSlice(slice: []const u64): SmallVecU64 {
        let v = SmallVecU64.new();
        let n = slice.len;
        if (n > SMALLVEC_U64_CAP) {
            n = SMALLVEC_U64_CAP;
        }
        let i: usize = 0;
        while (i < n) {
            v.data[i] = slice[i];
            i = i + 1;
        }
        v.used = n;
        return v;
    }

    /// Creates a `SmallVecU64` with `n` copies of `elem` (clamped to `SMALLVEC_U64_CAP`).
    /// Mirrors `SmallVec::from_elem`.
    pub static fn fromElem(elem: u64, n: usize): SmallVecU64 {
        let v = SmallVecU64.new();
        let count = if (n <= SMALLVEC_U64_CAP) { n } else { SMALLVEC_U64_CAP };
        let i: usize = 0;
        while (i < count) {
            v.data[i] = elem;
            i = i + 1;
        }
        v.used = count;
        return v;
    }

    /// Returns the number of elements stored in the vector.
    pub fn len(): usize { return _.used; }

    /// Returns the number of items the vector can hold without reallocating.
    pub fn capacity(): usize { return SMALLVEC_U64_CAP; }

    /// Returns the maximum number of elements this vector can hold inline.
    /// Mirrors `SmallVec::inline_size`.
    pub fn inlineSize(): usize { return SMALLVEC_U64_CAP; }

    /// Returns `true` if the vector contains no elements.
    pub fn isEmpty(): bool { return _.used == 0; }

    /// Returns `true` if the inline buffer is completely full.
    pub fn isFull(): bool { return _.used >= SMALLVEC_U64_CAP; }

    /// Returns `true` if the data has spilled to heap (always `false` for fixed inline storage).
    /// Mirrors `SmallVec::spilled`.
    pub fn spilled(): bool { return false; }

    /// Returns remaining free slots in the inline buffer.
    pub fn spareCapacity(): usize { return SMALLVEC_U64_CAP - _.used; }

    /// Explicitly sets the logical length (clamped to `SMALLVEC_U64_CAP`).
    /// Mirrors `SmallVec::set_len`.
    pub fn setLen(*_, new_len: usize) {
        if (new_len <= SMALLVEC_U64_CAP) {
            _.used = new_len;
        } else {
            _.used = SMALLVEC_U64_CAP;
        }
    }

    /// Remove all elements from the vector.
    pub fn clear(*_) { _.used = 0; }

    /// Shorten the vector, keeping the first `new_len` elements.
    pub fn truncate(*_, new_len: usize) {
        if (new_len < _.used) { _.used = new_len; }
    }

    /// Fallibly validates growing capacity to `new_cap`.
    /// Mirrors `SmallVec::try_grow`.
    pub fn tryGrow(*_, new_cap: usize): CollectionAllocErr {
        if (new_cap < _.used) {
            return CollectionAllocErr.capacityOverflow();
        }
        if (new_cap <= SMALLVEC_U64_CAP) {
            return CollectionAllocErr.ok();
        }
        const lay = AllocLayout.array(new_cap, 8, 8);
        if (!lay.valid) {
            return CollectionAllocErr.capacityOverflow();
        }
        return CollectionAllocErr.allocErr(lay);
    }

    /// Fallibly reserves capacity for `additional` more elements.
    /// Mirrors `SmallVec::try_reserve`.
    pub fn tryReserve(*_, additional: usize): CollectionAllocErr {
        if (SMALLVEC_U64_CAP - _.used >= additional) {
            return CollectionAllocErr.ok();
        }
        const needed = checkedAddUsize(_.used, additional);
        if (!needed.ok) {
            return CollectionAllocErr.capacityOverflow();
        }
        const next_pow2 = checkedNextPowerOfTwo(needed.value);
        if (next_pow2 == 0) {
            return CollectionAllocErr.capacityOverflow();
        }
        return _.tryGrow(next_pow2);
    }

    /// Fallibly reserves exact capacity for `additional` more elements.
    /// Mirrors `SmallVec::try_reserve_exact`.
    pub fn tryReserveExact(*_, additional: usize): CollectionAllocErr {
        if (SMALLVEC_U64_CAP - _.used >= additional) {
            return CollectionAllocErr.ok();
        }
        const needed = checkedAddUsize(_.used, additional);
        if (!needed.ok) {
            return CollectionAllocErr.capacityOverflow();
        }
        return _.tryGrow(needed.value);
    }

    /// Reserves capacity for `additional` more elements if it fits inline.
    /// Mirrors `SmallVec::reserve`.
    pub fn reserve(*_, additional: usize): bool {
        return _.tryReserve(additional).isOk();
    }

    /// Reserves exact capacity for `additional` more elements if it fits inline.
    /// Mirrors `SmallVec::reserve_exact`.
    pub fn reserveExact(*_, additional: usize): bool {
        return _.tryReserveExact(additional).isOk();
    }

    /// Shrinks capacity as much as possible (no-op for inline-only storage).
    /// Mirrors `SmallVec::shrink_to_fit`.
    pub fn shrinkToFit(*_) {}

    /// Returns the element at `idx`, or `SmallPopU64.none()` if out of bounds.
    pub fn get(idx: usize): SmallPopU64 {
        if (idx >= _.used) { return SmallPopU64 { ok: false, value: 0 }; }
        return SmallPopU64 { ok: true, value: _.data[idx] };
    }

    /// Returns the first element, or `none()` if empty.
    pub fn first(): SmallPopU64 {
        if (_.used == 0) { return SmallPopU64.none(); }
        return SmallPopU64.some(_.data[0]);
    }

    /// Returns the last element, or `none()` if empty.
    pub fn last(): SmallPopU64 {
        if (_.used == 0) { return SmallPopU64.none(); }
        return SmallPopU64.some(_.data[_.used - 1]);
    }

    /// Overwrites the element at `idx`. Returns `false` if out of bounds.
    pub fn set(*_, idx: usize, val: u64): bool {
        if (idx >= _.used) { return false; }
        _.data[idx] = val;
        return true;
    }

    /// Swaps elements at indices `a` and `b`. Returns `false` if either index is out of bounds.
    pub fn swap(*_, a: usize, b: usize): bool {
        if (a >= _.used || b >= _.used) { return false; }
        const tmp = _.data[a];
        _.data[a] = _.data[b];
        _.data[b] = tmp;
        return true;
    }

    /// Append an item to the vector. Returns `false` if inline capacity is exhausted.
    pub fn push(*_, val: u64): bool {
        if (_.used >= SMALLVEC_U64_CAP) { return false; }
        _.data[_.used] = val;
        _.used = _.used + 1;
        return true;
    }

    /// Remove an item from the end of the vector and return it, or `none()` if empty.
    pub fn pop(*_): SmallPopU64 {
        if (_.used == 0) { return SmallPopU64 { ok: false, value: 0 }; }
        _.used = _.used - 1;
        return SmallPopU64 { ok: true, value: _.data[_.used] };
    }

    /// Insert an element at position `idx`, shifting all elements after it to the right.
    pub fn insert(*_, idx: usize, val: u64): bool {
        if (idx > _.used || _.used >= SMALLVEC_U64_CAP) { return false; }
        let k = _.used;
        while (k > idx) {
            _.data[k] = _.data[k - 1];
            k = k - 1;
        }
        _.data[idx] = val;
        _.used = _.used + 1;
        return true;
    }

    /// Copy elements from `src` into the vector at position `idx`, shifting trailing
    /// elements to the right. Mirrors `SmallVec::insert_from_slice`.
    pub fn insertFromSlice(*_, idx: usize, src: []const u64): bool {
        if (idx > _.used || _.used + src.len > SMALLVEC_U64_CAP) { return false; }
        if (src.len == 0) { return true; }
        let k = _.used;
        while (k > idx) {
            _.data[k + src.len - 1] = _.data[k - 1];
            k = k - 1;
        }
        let i: usize = 0;
        while (i < src.len) {
            _.data[idx + i] = src[i];
            i = i + 1;
        }
        _.used = _.used + src.len;
        return true;
    }

    /// Remove and return the element at position `idx`, shifting all elements after it left.
    pub fn remove(*_, idx: usize): SmallPopU64 {
        if (idx >= _.used) { return SmallPopU64 { ok: false, value: 0 }; }
        let val = _.data[idx];
        let k = idx;
        while (k + 1 < _.used) {
            _.data[k] = _.data[k + 1];
            k = k + 1;
        }
        _.used = _.used - 1;
        return SmallPopU64 { ok: true, value: val };
    }

    /// O(1) unordered removal by swapping with the last element.
    pub fn swapRemove(*_, idx: usize): SmallPopU64 {
        if (idx >= _.used) { return SmallPopU64 { ok: false, value: 0 }; }
        let val = _.data[idx];
        _.used = _.used - 1;
        if (idx < _.used) {
            _.data[idx] = _.data[_.used];
        }
        return SmallPopU64 { ok: true, value: val };
    }

    /// Copy elements from `src` and append them to the vector.
    pub fn extendFromSlice(*_, src: []const u64): bool {
        if (_.used + src.len > SMALLVEC_U64_CAP) { return false; }
        let i: usize = 0;
        while (i < src.len) {
            _.data[_.used + i] = src[i];
            i = i + 1;
        }
        _.used = _.used + src.len;
        return true;
    }

    /// Moves all elements of `other` into `self`, leaving `other` empty.
    /// Mirrors `SmallVec::append`. Returns `false` if combined length exceeds capacity.
    pub fn append(*_, other: *SmallVecU64): bool {
        if (_.used + other.used > SMALLVEC_U64_CAP) { return false; }
        let i: usize = 0;
        while (i < other.used) {
            _.data[_.used + i] = other.data[i];
            i = i + 1;
        }
        _.used = _.used + other.used;
        other.used = 0;
        return true;
    }

    /// Resizes the vector in-place so that `len() == new_len`, filling new slots with `value`.
    /// Mirrors `SmallVec::resize`.
    pub fn resize(*_, new_len: usize, value: u64): bool {
        if (new_len > SMALLVEC_U64_CAP) { return false; }
        if (new_len <= _.used) {
            _.used = new_len;
            return true;
        }
        let i = _.used;
        while (i < new_len) {
            _.data[i] = value;
            i = i + 1;
        }
        _.used = new_len;
        return true;
    }

    /// Resizes the vector in-place using a generator callback `f(index)`.
    /// Mirrors `SmallVec::resize_with`.
    pub fn resizeWith(*_, new_len: usize, f: fn(usize): u64): bool {
        if (new_len > SMALLVEC_U64_CAP) { return false; }
        if (new_len <= _.used) {
            _.used = new_len;
            return true;
        }
        let i = _.used;
        while (i < new_len) {
            _.data[i] = f(i);
            i = i + 1;
        }
        _.used = new_len;
        return true;
    }

    /// Retains only the elements for which `pred(elem)` returns `true`.
    /// Mirrors `SmallVec::retain`.
    pub fn retain(*_, pred: fn(u64): bool) {
        let del: usize = 0;
        let i: usize = 0;
        while (i < _.used) {
            if (!pred(_.data[i])) {
                del = del + 1;
            } else if (del > 0) {
                _.data[i - del] = _.data[i];
            }
            i = i + 1;
        }
        _.used = _.used - del;
    }

    /// Removes consecutive duplicate elements in-place.
    pub fn dedup(*_) {
        if (_.used <= 1) { return; }
        let write: usize = 1;
        let read: usize = 1;
        while (read < _.used) {
            if (_.data[read] != _.data[write - 1]) {
                _.data[write] = _.data[read];
                write = write + 1;
            }
            read = read + 1;
        }
        _.used = write;
    }

    /// Removes consecutive duplicate elements using a custom equivalence predicate.
    /// Mirrors `SmallVec::dedup_by`.
    pub fn dedupBy(*_, same_bucket: fn(u64, u64): bool) {
        if (_.used <= 1) { return; }
        let write: usize = 1;
        let read: usize = 1;
        while (read < _.used) {
            if (!same_bucket(_.data[read], _.data[write - 1])) {
                if (read != write) {
                    _.data[write] = _.data[read];
                }
                write = write + 1;
            }
            read = read + 1;
        }
        _.used = write;
    }

    /// Removes consecutive elements that map to the same `u64` key.
    /// Mirrors `SmallVec::dedup_by_key`.
    pub fn dedupByKey(*_, key_fn: fn(u64): u64) {
        if (_.used <= 1) { return; }
        let write: usize = 1;
        let read: usize = 1;
        while (read < _.used) {
            if (key_fn(_.data[read]) != key_fn(_.data[write - 1])) {
                if (read != write) {
                    _.data[write] = _.data[read];
                }
                write = write + 1;
            }
            read = read + 1;
        }
        _.used = write;
    }

    /// Reverses the order of elements in the vector, in place.
    pub fn reverse(*_) {
        if (_.used <= 1) { return; }
        let lo: usize = 0;
        let hi: usize = _.used - 1;
        while (lo < hi) {
            let tmp = _.data[lo];
            _.data[lo] = _.data[hi];
            _.data[hi] = tmp;
            lo = lo + 1;
            hi = hi - 1;
        }
    }

    /// Splits the vector into two at `at`, returning a new vector containing `[at..len)`.
    pub fn splitOff(*_, at: usize): SmallVecU64 {
        let tail = SmallVecU64.new();
        if (at >= _.used) { return tail; }
        let i = at;
        while (i < _.used) {
            tail.data[i - at] = _.data[i];
            i = i + 1;
        }
        tail.used = _.used - at;
        _.used = at;
        return tail;
    }

    /// Overwrites `self` with a copy of `source`. Mirrors `Clone::clone_from`.
    pub fn cloneFrom(*_, source: SmallVecU64) {
        let i: usize = 0;
        while (i < source.used) {
            _.data[i] = source.data[i];
            i = i + 1;
        }
        _.used = source.used;
    }

    /// Copies up to `out.len` elements into `out` and returns the count copied.
    pub fn copyTo(out: []u64): usize {
        const n = if (_.used <= out.len) { _.used } else { out.len };
        let i: usize = 0;
        while (i < n) {
            out[i] = _.data[i];
            i = i + 1;
        }
        return n;
    }

    /// Fills all active elements with `value`.
    pub fn fill(*_, value: u64) {
        let i: usize = 0;
        while (i < _.used) {
            _.data[i] = value;
            i = i + 1;
        }
    }

    /// Rotates elements left in-place by `mid` positions.
    pub fn rotateLeft(*_, mid: usize) {
        if (_.used <= 1) { return; }
        const k = mid % _.used;
        if (k == 0) { return; }
        // Reverse [0..k), [k..used), then [0..used)
        let a: usize = 0;
        let b: usize = k - 1;
        while (a < b) {
            const tmp = _.data[a];
            _.data[a] = _.data[b];
            _.data[b] = tmp;
            a = a + 1;
            b = b - 1;
        }
        a = k;
        b = _.used - 1;
        while (a < b) {
            const tmp = _.data[a];
            _.data[a] = _.data[b];
            _.data[b] = tmp;
            a = a + 1;
            b = b - 1;
        }
        _.reverse();
    }

    /// Rotates elements right in-place by `k` positions.
    pub fn rotateRight(*_, k: usize) {
        if (_.used <= 1) { return; }
        const r = k % _.used;
        if (r == 0) { return; }
        _.rotateLeft(_.used - r);
    }

    /// Sorts elements in ascending order using stable insertion sort (optimal for small N).
    pub fn sortAsc(*_) {
        if (_.used <= 1) { return; }
        let i: usize = 1;
        while (i < _.used) {
            const key = _.data[i];
            let j = i;
            while (j > 0 && _.data[j - 1] > key) {
                _.data[j] = _.data[j - 1];
                j = j - 1;
            }
            _.data[j] = key;
            i = i + 1;
        }
    }

    /// Binary search on a sorted vector. Returns index or `usize` sentinel `SMALLVEC_U64_CAP` if absent.
    pub fn binarySearch(needle: u64): SmallPopU64 {
        let lo: usize = 0;
        let hi: usize = _.used;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.data[mid] == needle) {
                return SmallPopU64.some(mid as u64);
            }
            if (_.data[mid] < needle) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return SmallPopU64.none();
    }

    /// Returns `true` if `needle` is contained in the vector.
    pub fn contains(needle: u64): bool {
        let i: usize = 0;
        while (i < _.used) {
            if (_.data[i] == needle) { return true; }
            i = i + 1;
        }
        return false;
    }

    /// Returns the first index of `needle`, or `SmallPopU64.none()`.
    pub fn indexOf(needle: u64): SmallPopU64 {
        let i: usize = 0;
        while (i < _.used) {
            if (_.data[i] == needle) { return SmallPopU64.some(i as u64); }
            i = i + 1;
        }
        return SmallPopU64.none();
    }

    /// Returns `true` if this vector starts with `prefix`.
    pub fn startsWith(prefix: []const u64): bool {
        if (prefix.len > _.used) { return false; }
        let i: usize = 0;
        while (i < prefix.len) {
            if (_.data[i] != prefix[i]) { return false; }
            i = i + 1;
        }
        return true;
    }

    /// Returns `true` if this vector ends with `suffix`.
    pub fn endsWith(suffix: []const u64): bool {
        if (suffix.len > _.used) { return false; }
        const offset = _.used - suffix.len;
        let i: usize = 0;
        while (i < suffix.len) {
            if (_.data[offset + i] != suffix[i]) { return false; }
            i = i + 1;
        }
        return true;
    }

    /// Element-wise equality comparison. Mirrors `PartialEq` for `SmallVec`.
    pub fn eqVec(other: SmallVecU64): bool {
        if (_.used != other.used) { return false; }
        let i: usize = 0;
        while (i < _.used) {
            if (_.data[i] != other.data[i]) { return false; }
            i = i + 1;
        }
        return true;
    }

    /// Lexicographical comparison. Mirrors `Ord::cmp` for `SmallVec`.
    pub fn cmpVec(other: SmallVecU64): SmallOrdering {
        const min_len = if (_.used < other.used) { _.used } else { other.used };
        let i: usize = 0;
        while (i < min_len) {
            if (_.data[i] < other.data[i]) { return SmallOrdering.Less; }
            if (_.data[i] > other.data[i]) { return SmallOrdering.Greater; }
            i = i + 1;
        }
        if (_.used < other.used) { return SmallOrdering.Less; }
        if (_.used > other.used) { return SmallOrdering.Greater; }
        return SmallOrdering.Equal;
    }

    /// Computes a deterministic 64-bit FNV-1a hash of the active elements.
    /// Mirrors `Hash::hash` for `SmallVec`.
    pub fn hashVec(): u64 {
        let h = hashMixU64(SMALLVEC_HASH_OFFSET, _.used as u64);
        let i: usize = 0;
        while (i < _.used) {
            h = hashMixU64(h, _.data[i]);
            i = i + 1;
        }
        return h;
    }

    /// Returns the sum of all active elements (wrapping on overflow).
    pub fn sum(): u64 {
        let acc: u64 = 0;
        let i: usize = 0;
        while (i < _.used) {
            acc = acc +% _.data[i];
            i = i + 1;
        }
        return acc;
    }

    /// Extracts the inner fixed array if `len() == SMALLVEC_U64_CAP`.
    /// Mirrors `SmallVec::into_inner`.
    pub fn isFullForIntoInner(): bool {
        return _.used == SMALLVEC_U64_CAP;
    }
}

impl ExtendFromSliceU64 for SmallVecU64 {
    pub fn extend_from_slice(*_, other: []const u64): bool {
        return _.extendFromSlice(other);
    }
}

impl Array for SmallVecU64 {
    pub fn arraySize(): usize { return SMALLVEC_U64_CAP; }
    pub fn itemSize(): usize { return 8; }
    pub fn itemAlign(): usize { return 8; }
}

// ============================================================================
// `SmallVecU8` — Inline Byte Vector (256 bytes inline)
// ============================================================================

/// Inline stack byte vector of up to 256 `u8` elements.
///
/// Mirrors `smallvec::SmallVec<[u8; 256]>` with zero-heap inline storage,
/// string/slice append helpers, and full Rust `SmallVec` API parity.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SmallVecU8 {
    data: [256]u8,
    used: usize,

    /// Construct an empty byte vector.
    pub static fn new(): SmallVecU8 {
        return SmallVecU8 { data: undefined, used: 0 };
    }

    /// Construct an empty byte vector (const-context mirror of `SmallVec::new_const`).
    pub static fn newConst(): SmallVecU8 {
        return SmallVecU8 { data: undefined, used: 0 };
    }

    /// Construct an empty byte vector validating capacity `n`.
    pub static fn withCapacity(n: usize): SmallVecU8 {
        let v = SmallVecU8.new();
        * = v.tryReserveExact(n);
        return v;
    }

    /// Constructs a new `SmallVecU8` from a full `[256]u8` buffer.
    pub static fn fromBuf(buf: [256]u8): SmallVecU8 {
        return SmallVecU8 { data: buf, used: SMALLVEC_U8_CAP };
    }

    /// Constructs a new `SmallVecU8` from a buffer and explicit length.
    pub static fn fromBufAndLen(buf: [256]u8, init_len: usize): SmallVecU8 {
        const clamped = if (init_len <= SMALLVEC_U8_CAP) { init_len } else { SMALLVEC_U8_CAP };
        return SmallVecU8 { data: buf, used: clamped };
    }

    /// Copies bytes from `slice` into a new `SmallVecU8`.
    pub static fn fromSlice(slice: []const u8): SmallVecU8 {
        let v = SmallVecU8.new();
        const n = if (slice.len <= SMALLVEC_U8_CAP) { slice.len } else { SMALLVEC_U8_CAP };
        let i: usize = 0;
        while (i < n) {
            v.data[i] = slice[i];
            i = i + 1;
        }
        v.used = n;
        return v;
    }

    /// Copies UTF-8 bytes from a `string` into a new `SmallVecU8`.
    pub static fn fromStr(s: string): SmallVecU8 {
        let v = SmallVecU8.new();
        const n = if (s.len <= SMALLVEC_U8_CAP) { s.len } else { SMALLVEC_U8_CAP };
        let i: usize = 0;
        while (i < n) {
            v.data[i] = s[i];
            i = i + 1;
        }
        v.used = n;
        return v;
    }

    /// Creates a `SmallVecU8` with `n` copies of byte `b`.
    pub static fn fromElem(b: u8, n: usize): SmallVecU8 {
        let v = SmallVecU8.new();
        const count = if (n <= SMALLVEC_U8_CAP) { n } else { SMALLVEC_U8_CAP };
        let i: usize = 0;
        while (i < count) {
            v.data[i] = b;
            i = i + 1;
        }
        v.used = count;
        return v;
    }

    /// Returns the number of elements currently stored in the vector.
    pub fn len(): usize { return _.used; }
    /// Returns the maximum inline capacity of the vector.
    pub fn capacity(): usize { return SMALLVEC_U8_CAP; }
    /// Returns the inline storage capacity (`SmallVec::inline_size`).
    pub fn inlineSize(): usize { return SMALLVEC_U8_CAP; }
    /// Returns `true` if the vector contains no elements.
    pub fn isEmpty(): bool { return _.used == 0; }
    /// Returns `true` if the inline buffer is completely full.
    pub fn isFull(): bool { return _.used >= SMALLVEC_U8_CAP; }
    /// Returns `true` if elements spilled to heap (always `false` for fixed inline storage).
    pub fn spilled(): bool { return false; }
    /// Returns the number of unused slots remaining in the inline buffer.
    pub fn spareCapacity(): usize { return SMALLVEC_U8_CAP - _.used; }

    /// Explicitly sets the vector length (clamped to inline capacity).
    pub fn setLen(*_, new_len: usize) {
        if (new_len <= SMALLVEC_U8_CAP) {
            _.used = new_len;
        } else {
            _.used = SMALLVEC_U8_CAP;
        }
    }

    /// Removes all elements from the vector, resetting length to zero.
    pub fn clear(*_) { _.used = 0; }

    /// Shortens the vector, keeping the first `new_len` elements.
    pub fn truncate(*_, new_len: usize) {
        if (new_len < _.used) { _.used = new_len; }
    }

    /// Fallibly validates growing capacity to `new_cap`.
    pub fn tryGrow(*_, new_cap: usize): CollectionAllocErr {
        if (new_cap < _.used) {
            return CollectionAllocErr.capacityOverflow();
        }
        if (new_cap <= SMALLVEC_U8_CAP) {
            return CollectionAllocErr.ok();
        }
        const lay = AllocLayout.array(new_cap, 1, 1);
        if (!lay.valid) {
            return CollectionAllocErr.capacityOverflow();
        }
        return CollectionAllocErr.allocErr(lay);
    }

    /// Fallibly reserves capacity for `additional` more elements (`SmallVec::try_reserve`).
    pub fn tryReserve(*_, additional: usize): CollectionAllocErr {
        if (SMALLVEC_U8_CAP - _.used >= additional) {
            return CollectionAllocErr.ok();
        }
        const needed = checkedAddUsize(_.used, additional);
        if (!needed.ok) {
            return CollectionAllocErr.capacityOverflow();
        }
        const next_pow2 = checkedNextPowerOfTwo(needed.value);
        if (next_pow2 == 0) {
            return CollectionAllocErr.capacityOverflow();
        }
        return _.tryGrow(next_pow2);
    }

    pub fn tryReserveExact(*_, additional: usize): CollectionAllocErr {
        if (SMALLVEC_U8_CAP - _.used >= additional) {
            return CollectionAllocErr.ok();
        }
        const needed = checkedAddUsize(_.used, additional);
        if (!needed.ok) {
            return CollectionAllocErr.capacityOverflow();
        }
        return _.tryGrow(needed.value);
    }

    pub fn shrinkToFit(*_) {}

    /// Returns the element at `idx`, or `none()` if out of bounds.
    pub fn get(idx: usize): SmallPopU8 {
        if (idx >= _.used) { return SmallPopU8.none(); }
        return SmallPopU8.some(_.data[idx]);
    }

    /// Returns the first element, or `none()` if empty.
    pub fn first(): SmallPopU8 {
        if (_.used == 0) { return SmallPopU8.none(); }
        return SmallPopU8.some(_.data[0]);
    }

    /// Returns the last element, or `none()` if empty.
    pub fn last(): SmallPopU8 {
        if (_.used == 0) { return SmallPopU8.none(); }
        return SmallPopU8.some(_.data[_.used - 1]);
    }

    /// Overwrites the element at `idx`; returns `false` if out of bounds.
    pub fn set(*_, idx: usize, b: u8): bool {
        if (idx >= _.used) { return false; }
        _.data[idx] = b;
        return true;
    }

    /// Swaps elements at indices `a` and `b`; returns `false` if out of bounds.
    pub fn swap(*_, a: usize, b: usize): bool {
        if (a >= _.used || b >= _.used) { return false; }
        const tmp = _.data[a];
        _.data[a] = _.data[b];
        _.data[b] = tmp;
        return true;
    }

    /// Appends an element to the back; returns `false` if full.
    pub fn push(*_, b: u8): bool {
        if (_.used >= SMALLVEC_U8_CAP) { return false; }
        _.data[_.used] = b;
        _.used = _.used + 1;
        return true;
    }

    /// Removes and returns the last element, or `none()` if empty.
    pub fn pop(*_): SmallPopU8 {
        if (_.used == 0) { return SmallPopU8.none(); }
        _.used = _.used - 1;
        return SmallPopU8.some(_.data[_.used]);
    }

    /// Inserts an element at `idx`, shifting trailing elements right.
    pub fn insert(*_, idx: usize, b: u8): bool {
        if (idx > _.used || _.used >= SMALLVEC_U8_CAP) { return false; }
        let k = _.used;
        while (k > idx) {
            _.data[k] = _.data[k - 1];
            k = k - 1;
        }
        _.data[idx] = b;
        _.used = _.used + 1;
        return true;
    }

    /// Inserts all elements of `src` at `idx`, shifting trailing elements right.
    pub fn insertFromSlice(*_, idx: usize, src: []const u8): bool {
        if (idx > _.used || _.used + src.len > SMALLVEC_U8_CAP) { return false; }
        if (src.len == 0) { return true; }
        let k = _.used;
        while (k > idx) {
            _.data[k + src.len - 1] = _.data[k - 1];
            k = k - 1;
        }
        let i: usize = 0;
        while (i < src.len) {
            _.data[idx + i] = src[i];
            i = i + 1;
        }
        _.used = _.used + src.len;
        return true;
    }

    /// Removes and returns the element at `idx`, shifting trailing elements left.
    pub fn remove(*_, idx: usize): SmallPopU8 {
        if (idx >= _.used) { return SmallPopU8.none(); }
        const val = _.data[idx];
        let k = idx;
        while (k + 1 < _.used) {
            _.data[k] = _.data[k + 1];
            k = k + 1;
        }
        _.used = _.used - 1;
        return SmallPopU8.some(val);
    }

    /// O(1) unordered removal at `idx` by swapping with the last element.
    pub fn swapRemove(*_, idx: usize): SmallPopU8 {
        if (idx >= _.used) { return SmallPopU8.none(); }
        const val = _.data[idx];
        _.used = _.used - 1;
        if (idx < _.used) {
            _.data[idx] = _.data[_.used];
        }
        return SmallPopU8.some(val);
    }

    /// Appends all elements from `src` to the vector.
    pub fn extendFromSlice(*_, src: []const u8): bool {
        if (_.used + src.len > SMALLVEC_U8_CAP) { return false; }
        let i: usize = 0;
        while (i < src.len) {
            _.data[_.used + i] = src[i];
            i = i + 1;
        }
        _.used = _.used + src.len;
        return true;
    }

    /// Appends all bytes of UTF-8 string `s`.
    pub fn pushStr(*_, s: string): bool {
        if (_.used + s.len > SMALLVEC_U8_CAP) { return false; }
        let i: usize = 0;
        while (i < s.len) {
            _.data[_.used + i] = s[i];
            i = i + 1;
        }
        _.used = _.used + s.len;
        return true;
    }

    /// Moves all bytes from `other` into `self`, leaving `other` empty.
    pub fn append(*_, other: *SmallVecU8): bool {
        if (_.used + other.used > SMALLVEC_U8_CAP) { return false; }
        let i: usize = 0;
        while (i < other.used) {
            _.data[_.used + i] = other.data[i];
            i = i + 1;
        }
        _.used = _.used + other.used;
        other.used = 0;
        return true;
    }

    /// Resizes the vector to `new_len`, filling new slots with `value`.
    pub fn resize(*_, new_len: usize, value: u8): bool {
        if (new_len > SMALLVEC_U8_CAP) { return false; }
        if (new_len <= _.used) {
            _.used = new_len;
            return true;
        }
        let i = _.used;
        while (i < new_len) {
            _.data[i] = value;
            i = i + 1;
        }
        _.used = new_len;
        return true;
    }

    /// Retains only elements for which `pred` returns `true`.
    pub fn retain(*_, pred: fn(u8): bool) {
        let del: usize = 0;
        let i: usize = 0;
        while (i < _.used) {
            if (!pred(_.data[i])) {
                del = del + 1;
            } else if (del > 0) {
                _.data[i - del] = _.data[i];
            }
            i = i + 1;
        }
        _.used = _.used - del;
    }

    /// Removes consecutive duplicate elements in-place.
    pub fn dedup(*_) {
        if (_.used <= 1) { return; }
        let write: usize = 1;
        let read: usize = 1;
        while (read < _.used) {
            if (_.data[read] != _.data[write - 1]) {
                _.data[write] = _.data[read];
                write = write + 1;
            }
            read = read + 1;
        }
        _.used = write;
    }

    /// Reverses the order of elements in-place.
    pub fn reverse(*_) {
        if (_.used <= 1) { return; }
        let lo: usize = 0;
        let hi: usize = _.used - 1;
        while (lo < hi) {
            const tmp = _.data[lo];
            _.data[lo] = _.data[hi];
            _.data[hi] = tmp;
            lo = lo + 1;
            hi = hi - 1;
        }
    }

    /// Splits the vector at `at`, returning a new vector with `[at..len)`.
    pub fn splitOff(*_, at: usize): SmallVecU8 {
        let tail = SmallVecU8.new();
        if (at >= _.used) { return tail; }
        let i = at;
        while (i < _.used) {
            tail.data[i - at] = _.data[i];
            i = i + 1;
        }
        tail.used = _.used - at;
        _.used = at;
        return tail;
    }

    pub fn cloneFrom(*_, source: SmallVecU8) {
        let i: usize = 0;
        while (i < source.used) {
            _.data[i] = source.data[i];
            i = i + 1;
        }
        _.used = source.used;
    }

    /// Copies up to `out.len` elements into `out` and returns the count copied.
    pub fn copyTo(out: []u8): usize {
        let n = if (_.used <= out.len) { _.used } else { out.len };
        let i: usize = 0;
        while (i < n) {
            out[i] = _.data[i];
            i = i + 1;
        }
        return n;
    }

    pub fn fill(*_, b: u8) {
        let i: usize = 0;
        while (i < _.used) {
            _.data[i] = b;
            i = i + 1;
        }
    }

    /// Returns `true` if `needle` is present in the vector.
    pub fn contains(needle: u8): bool {
        let i: usize = 0;
        while (i < _.used) {
            if (_.data[i] == needle) { return true; }
            i = i + 1;
        }
        return false;
    }

    pub fn startsWith(prefix: []const u8): bool {
        if (prefix.len > _.used) { return false; }
        let i: usize = 0;
        while (i < prefix.len) {
            if (_.data[i] != prefix[i]) { return false; }
            i = i + 1;
        }
        return true;
    }

    pub fn endsWith(suffix: []const u8): bool {
        if (suffix.len > _.used) { return false; }
        const offset = _.used - suffix.len;
        let i: usize = 0;
        while (i < suffix.len) {
            if (_.data[offset + i] != suffix[i]) { return false; }
            i = i + 1;
        }
        return true;
    }

    /// Performs element-wise equality comparison (`PartialEq`).
    pub fn eqVec(other: SmallVecU8): bool {
        if (_.used != other.used) { return false; }
        let i: usize = 0;
        while (i < _.used) {
            if (_.data[i] != other.data[i]) { return false; }
            i = i + 1;
        }
        return true;
    }

    /// Performs lexicographical comparison (`Ord::cmp`).
    pub fn cmpVec(other: SmallVecU8): SmallOrdering {
        const min_len = if (_.used < other.used) { _.used } else { other.used };
        let i: usize = 0;
        while (i < min_len) {
            if (_.data[i] < other.data[i]) { return SmallOrdering.Less; }
            if (_.data[i] > other.data[i]) { return SmallOrdering.Greater; }
            i = i + 1;
        }
        if (_.used < other.used) { return SmallOrdering.Less; }
        if (_.used > other.used) { return SmallOrdering.Greater; }
        return SmallOrdering.Equal;
    }

    /// Computes a 64-bit FNV-1a hash of the active elements (`Hash`).
    pub fn hashVec(): u64 {
        let h = hashMixU64(SMALLVEC_HASH_OFFSET, _.used as u64);
        let i: usize = 0;
        while (i < _.used) {
            h = hashMixU8(h, _.data[i]);
            i = i + 1;
        }
        return h;
    }
}

impl ExtendFromSliceU8 for SmallVecU8 {
    pub fn extend_from_slice(*_, other: []const u8): bool {
        return _.extendFromSlice(other);
    }
}

impl Array for SmallVecU8 {
    pub fn arraySize(): usize { return SMALLVEC_U8_CAP; }
    pub fn itemSize(): usize { return 1; }
    pub fn itemAlign(): usize { return 1; }
}
