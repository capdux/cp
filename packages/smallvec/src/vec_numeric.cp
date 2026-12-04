// Source: crates.io/smallvec (smallvec-1.15.1/src/lib.rs)
// Specialized inline numeric vectors: `SmallVecU32`, `SmallVecI64`, `SmallVecI32`, `SmallVecF64`.

import {
    SMALLVEC_U32_CAP,
    SMALLVEC_I64_CAP,
    SMALLVEC_I32_CAP,
    SMALLVEC_F64_CAP,
    SMALLVEC_HASH_OFFSET,
    SmallPopU32,
    SmallPopI64,
    SmallPopI32,
    SmallPopF64,
    SmallOrdering,
    CollectionAllocErr,
    AllocLayout,
    Array,
    checkedAddUsize,
    checkedNextPowerOfTwo,
    hashMixU64,
    hashMixU32,
} from "./types.cp";

// ============================================================================
// `SmallVecU32` — Inline Vector of up to 64 `u32` elements
// ============================================================================

/// Inline stack vector of up to 64 `u32` elements.
///
/// Mirrors `smallvec::SmallVec<[u32; 64]>` for compact index lists, glyph IDs,
/// and Unicode scalar buffers.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SmallVecU32 {
    data: [64]u32,
    used: usize,

    /// Construct an empty `SmallVecU32`.
    pub static fn new(): SmallVecU32 {
        return SmallVecU32 { data: undefined, used: 0 };
    }

    /// Construct an empty vector (const-context mirror of `SmallVec::new_const`).
    pub static fn newConst(): SmallVecU32 {
        return SmallVecU32 { data: undefined, used: 0 };
    }

    /// Construct from a full `[64]u32` array buffer.
    pub static fn fromBuf(buf: [64]u32): SmallVecU32 {
        return SmallVecU32 { data: buf, used: SMALLVEC_U32_CAP };
    }

    /// Construct from a buffer and explicit length (clamped to `SMALLVEC_U32_CAP`).
    pub static fn fromBufAndLen(buf: [64]u32, init_len: usize): SmallVecU32 {
        const clamped = if (init_len <= SMALLVEC_U32_CAP) { init_len } else { SMALLVEC_U32_CAP };
        return SmallVecU32 { data: buf, used: clamped };
    }

    /// Copy elements from a `u32` slice into a new `SmallVecU32`.
    pub static fn fromSlice(slice: []const u32): SmallVecU32 {
        let v = SmallVecU32.new();
        const n = if (slice.len <= SMALLVEC_U32_CAP) { slice.len } else { SMALLVEC_U32_CAP };
        let i: usize = 0;
        while (i < n) {
            v.data[i] = slice[i];
            i = i + 1;
        }
        v.used = n;
        return v;
    }

    /// Creates a `SmallVecU32` filled with `n` copies of `elem`.
    pub static fn fromElem(elem: u32, n: usize): SmallVecU32 {
        let v = SmallVecU32.new();
        const count = if (n <= SMALLVEC_U32_CAP) { n } else { SMALLVEC_U32_CAP };
        let i: usize = 0;
        while (i < count) {
            v.data[i] = elem;
            i = i + 1;
        }
        v.used = count;
        return v;
    }

    /// Returns the number of elements currently stored in the vector.
    pub fn len(): usize { return _.used; }
    /// Returns the maximum inline capacity of the vector.
    pub fn capacity(): usize { return SMALLVEC_U32_CAP; }
    /// Returns the inline storage capacity (`SmallVec::inline_size`).
    pub fn inlineSize(): usize { return SMALLVEC_U32_CAP; }
    /// Returns `true` if the vector contains no elements.
    pub fn isEmpty(): bool { return _.used == 0; }
    /// Returns `true` if the inline buffer is completely full.
    pub fn isFull(): bool { return _.used >= SMALLVEC_U32_CAP; }
    /// Returns `true` if elements spilled to heap (always `false` for fixed inline storage).
    pub fn spilled(): bool { return false; }
    /// Returns the number of unused slots remaining in the inline buffer.
    pub fn spareCapacity(): usize { return SMALLVEC_U32_CAP - _.used; }
    /// Removes all elements from the vector, resetting length to zero.
    pub fn clear(*_) { _.used = 0; }

    /// Explicitly sets the vector length (clamped to inline capacity).
    pub fn setLen(*_, new_len: usize) {
        _.used = if (new_len <= SMALLVEC_U32_CAP) { new_len } else { SMALLVEC_U32_CAP };
    }

    /// Shortens the vector, keeping the first `new_len` elements.
    pub fn truncate(*_, new_len: usize) {
        if (new_len < _.used) { _.used = new_len; }
    }

    /// Fallibly validates growing capacity to `new_cap` (`SmallVec::try_grow`).
    pub fn tryGrow(*_, new_cap: usize): CollectionAllocErr {
        if (new_cap < _.used) { return CollectionAllocErr.capacityOverflow(); }
        if (new_cap <= SMALLVEC_U32_CAP) { return CollectionAllocErr.ok(); }
        const lay = AllocLayout.array(new_cap, 4, 4);
        if (!lay.valid) { return CollectionAllocErr.capacityOverflow(); }
        return CollectionAllocErr.allocErr(lay);
    }

    /// Fallibly reserves capacity for `additional` more elements (`SmallVec::try_reserve`).
    pub fn tryReserve(*_, additional: usize): CollectionAllocErr {
        if (SMALLVEC_U32_CAP - _.used >= additional) { return CollectionAllocErr.ok(); }
        const needed = checkedAddUsize(_.used, additional);
        if (!needed.ok) { return CollectionAllocErr.capacityOverflow(); }
        const pow2 = checkedNextPowerOfTwo(needed.value);
        if (pow2 == 0) { return CollectionAllocErr.capacityOverflow(); }
        return _.tryGrow(pow2);
    }

    /// Returns the element at `idx`, or `none()` if out of bounds.
    pub fn get(idx: usize): SmallPopU32 {
        if (idx >= _.used) { return SmallPopU32.none(); }
        return SmallPopU32.some(_.data[idx]);
    }

    /// Returns the first element, or `none()` if empty.
    pub fn first(): SmallPopU32 {
        if (_.used == 0) { return SmallPopU32.none(); }
        return SmallPopU32.some(_.data[0]);
    }

    /// Returns the last element, or `none()` if empty.
    pub fn last(): SmallPopU32 {
        if (_.used == 0) { return SmallPopU32.none(); }
        return SmallPopU32.some(_.data[_.used - 1]);
    }

    /// Overwrites the element at `idx`; returns `false` if out of bounds.
    pub fn set(*_, idx: usize, val: u32): bool {
        if (idx >= _.used) { return false; }
        _.data[idx] = val;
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
    pub fn push(*_, val: u32): bool {
        if (_.used >= SMALLVEC_U32_CAP) { return false; }
        _.data[_.used] = val;
        _.used = _.used + 1;
        return true;
    }

    /// Removes and returns the last element, or `none()` if empty.
    pub fn pop(*_): SmallPopU32 {
        if (_.used == 0) { return SmallPopU32.none(); }
        _.used = _.used - 1;
        return SmallPopU32.some(_.data[_.used]);
    }

    /// Inserts an element at `idx`, shifting trailing elements right.
    pub fn insert(*_, idx: usize, val: u32): bool {
        if (idx > _.used || _.used >= SMALLVEC_U32_CAP) { return false; }
        let k = _.used;
        while (k > idx) {
            _.data[k] = _.data[k - 1];
            k = k - 1;
        }
        _.data[idx] = val;
        _.used = _.used + 1;
        return true;
    }

    /// Inserts all elements of `src` at `idx`, shifting trailing elements right.
    pub fn insertFromSlice(*_, idx: usize, src: []const u32): bool {
        if (idx > _.used || _.used + src.len > SMALLVEC_U32_CAP) { return false; }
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
    pub fn remove(*_, idx: usize): SmallPopU32 {
        if (idx >= _.used) { return SmallPopU32.none(); }
        const val = _.data[idx];
        let k = idx;
        while (k + 1 < _.used) {
            _.data[k] = _.data[k + 1];
            k = k + 1;
        }
        _.used = _.used - 1;
        return SmallPopU32.some(val);
    }

    /// O(1) unordered removal at `idx` by swapping with the last element.
    pub fn swapRemove(*_, idx: usize): SmallPopU32 {
        if (idx >= _.used) { return SmallPopU32.none(); }
        const val = _.data[idx];
        _.used = _.used - 1;
        if (idx < _.used) {
            _.data[idx] = _.data[_.used];
        }
        return SmallPopU32.some(val);
    }

    /// Appends all elements from `src` to the vector.
    pub fn extendFromSlice(*_, src: []const u32): bool {
        if (_.used + src.len > SMALLVEC_U32_CAP) { return false; }
        let i: usize = 0;
        while (i < src.len) {
            _.data[_.used + i] = src[i];
            i = i + 1;
        }
        _.used = _.used + src.len;
        return true;
    }

    /// Moves all elements of `other` into `self`, leaving `other` empty.
    pub fn append(*_, other: *SmallVecU32): bool {
        if (_.used + other.used > SMALLVEC_U32_CAP) { return false; }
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
    pub fn resize(*_, new_len: usize, value: u32): bool {
        if (new_len > SMALLVEC_U32_CAP) { return false; }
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
    pub fn retain(*_, pred: fn(u32): bool) {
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
    pub fn splitOff(*_, at: usize): SmallVecU32 {
        let tail = SmallVecU32.new();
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

    /// Copies up to `out.len` elements into `out` and returns the count copied.
    pub fn copyTo(out: []u32): usize {
        const n = if (_.used <= out.len) { _.used } else { out.len };
        let i: usize = 0;
        while (i < n) {
            out[i] = _.data[i];
            i = i + 1;
        }
        return n;
    }

    /// Returns `true` if `needle` is present in the vector.
    pub fn contains(needle: u32): bool {
        let i: usize = 0;
        while (i < _.used) {
            if (_.data[i] == needle) { return true; }
            i = i + 1;
        }
        return false;
    }

    /// Performs element-wise equality comparison (`PartialEq`).
    pub fn eqVec(other: SmallVecU32): bool {
        if (_.used != other.used) { return false; }
        let i: usize = 0;
        while (i < _.used) {
            if (_.data[i] != other.data[i]) { return false; }
            i = i + 1;
        }
        return true;
    }

    /// Performs lexicographical comparison (`Ord::cmp`).
    pub fn cmpVec(other: SmallVecU32): SmallOrdering {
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
            h = hashMixU32(h, _.data[i]);
            i = i + 1;
        }
        return h;
    }
}

impl Array for SmallVecU32 {
    pub fn arraySize(): usize { return SMALLVEC_U32_CAP; }
    pub fn itemSize(): usize { return 4; }
    pub fn itemAlign(): usize { return 4; }
}

// ============================================================================
// `SmallVecI64` — Inline Vector of up to 64 `i64` elements
// ============================================================================

/// Inline stack vector of up to 64 signed `i64` elements.
///
/// Mirrors `smallvec::SmallVec<[i64; 64]>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SmallVecI64 {
    data: [64]i64,
    used: usize,

    /// Constructs a new, empty inline vector.
    pub static fn new(): SmallVecI64 {
        return SmallVecI64 { data: undefined, used: 0 };
    }

    /// Copies elements from `slice` into a new inline vector (clamped to capacity).
    pub static fn fromSlice(slice: []const i64): SmallVecI64 {
        let v = SmallVecI64.new();
        const n = if (slice.len <= SMALLVEC_I64_CAP) { slice.len } else { SMALLVEC_I64_CAP };
        let i: usize = 0;
        while (i < n) {
            v.data[i] = slice[i];
            i = i + 1;
        }
        v.used = n;
        return v;
    }

    /// Creates an inline vector filled with `n` copies of `elem`.
    pub static fn fromElem(elem: i64, n: usize): SmallVecI64 {
        let v = SmallVecI64.new();
        const count = if (n <= SMALLVEC_I64_CAP) { n } else { SMALLVEC_I64_CAP };
        let i: usize = 0;
        while (i < count) {
            v.data[i] = elem;
            i = i + 1;
        }
        v.used = count;
        return v;
    }

    /// Returns the number of elements currently stored in the vector.
    pub fn len(): usize { return _.used; }
    /// Returns the maximum inline capacity of the vector.
    pub fn capacity(): usize { return SMALLVEC_I64_CAP; }
    /// Returns the inline storage capacity (`SmallVec::inline_size`).
    pub fn inlineSize(): usize { return SMALLVEC_I64_CAP; }
    /// Returns `true` if the vector contains no elements.
    pub fn isEmpty(): bool { return _.used == 0; }
    /// Returns `true` if the inline buffer is completely full.
    pub fn isFull(): bool { return _.used >= SMALLVEC_I64_CAP; }
    /// Returns `true` if elements spilled to heap (always `false` for fixed inline storage).
    pub fn spilled(): bool { return false; }
    /// Removes all elements from the vector, resetting length to zero.
    pub fn clear(*_) { _.used = 0; }

    /// Explicitly sets the vector length (clamped to inline capacity).
    pub fn setLen(*_, new_len: usize) {
        _.used = if (new_len <= SMALLVEC_I64_CAP) { new_len } else { SMALLVEC_I64_CAP };
    }

    /// Shortens the vector, keeping the first `new_len` elements.
    pub fn truncate(*_, new_len: usize) {
        if (new_len < _.used) { _.used = new_len; }
    }

    /// Returns the element at `idx`, or `none()` if out of bounds.
    pub fn get(idx: usize): SmallPopI64 {
        if (idx >= _.used) { return SmallPopI64.none(); }
        return SmallPopI64.some(_.data[idx]);
    }

    /// Overwrites the element at `idx`; returns `false` if out of bounds.
    pub fn set(*_, idx: usize, val: i64): bool {
        if (idx >= _.used) { return false; }
        _.data[idx] = val;
        return true;
    }

    /// Appends an element to the back; returns `false` if full.
    pub fn push(*_, val: i64): bool {
        if (_.used >= SMALLVEC_I64_CAP) { return false; }
        _.data[_.used] = val;
        _.used = _.used + 1;
        return true;
    }

    /// Removes and returns the last element, or `none()` if empty.
    pub fn pop(*_): SmallPopI64 {
        if (_.used == 0) { return SmallPopI64.none(); }
        _.used = _.used - 1;
        return SmallPopI64.some(_.data[_.used]);
    }

    /// Inserts an element at `idx`, shifting trailing elements right.
    pub fn insert(*_, idx: usize, val: i64): bool {
        if (idx > _.used || _.used >= SMALLVEC_I64_CAP) { return false; }
        let k = _.used;
        while (k > idx) {
            _.data[k] = _.data[k - 1];
            k = k - 1;
        }
        _.data[idx] = val;
        _.used = _.used + 1;
        return true;
    }

    /// Removes and returns the element at `idx`, shifting trailing elements left.
    pub fn remove(*_, idx: usize): SmallPopI64 {
        if (idx >= _.used) { return SmallPopI64.none(); }
        const val = _.data[idx];
        let k = idx;
        while (k + 1 < _.used) {
            _.data[k] = _.data[k + 1];
            k = k + 1;
        }
        _.used = _.used - 1;
        return SmallPopI64.some(val);
    }

    /// O(1) unordered removal at `idx` by swapping with the last element.
    pub fn swapRemove(*_, idx: usize): SmallPopI64 {
        if (idx >= _.used) { return SmallPopI64.none(); }
        const val = _.data[idx];
        _.used = _.used - 1;
        if (idx < _.used) {
            _.data[idx] = _.data[_.used];
        }
        return SmallPopI64.some(val);
    }

    /// Appends all elements from `src` to the vector.
    pub fn extendFromSlice(*_, src: []const i64): bool {
        if (_.used + src.len > SMALLVEC_I64_CAP) { return false; }
        let i: usize = 0;
        while (i < src.len) {
            _.data[_.used + i] = src[i];
            i = i + 1;
        }
        _.used = _.used + src.len;
        return true;
    }

    /// Moves all elements of `other` into `self`, leaving `other` empty.
    pub fn append(*_, other: *SmallVecI64): bool {
        if (_.used + other.used > SMALLVEC_I64_CAP) { return false; }
        let i: usize = 0;
        while (i < other.used) {
            _.data[_.used + i] = other.data[i];
            i = i + 1;
        }
        _.used = _.used + other.used;
        other.used = 0;
        return true;
    }

    /// Retains only elements for which `pred` returns `true`.
    pub fn retain(*_, pred: fn(i64): bool) {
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

    /// Returns `true` if `needle` is present in the vector.
    pub fn contains(needle: i64): bool {
        let i: usize = 0;
        while (i < _.used) {
            if (_.data[i] == needle) { return true; }
            i = i + 1;
        }
        return false;
    }

    /// Performs element-wise equality comparison (`PartialEq`).
    pub fn eqVec(other: SmallVecI64): bool {
        if (_.used != other.used) { return false; }
        let i: usize = 0;
        while (i < _.used) {
            if (_.data[i] != other.data[i]) { return false; }
            i = i + 1;
        }
        return true;
    }

    /// Performs lexicographical comparison (`Ord::cmp`).
    pub fn cmpVec(other: SmallVecI64): SmallOrdering {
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
}

impl Array for SmallVecI64 {
    pub fn arraySize(): usize { return SMALLVEC_I64_CAP; }
    pub fn itemSize(): usize { return 8; }
    pub fn itemAlign(): usize { return 8; }
}

// ============================================================================
// `SmallVecI32` — Inline Vector of up to 64 `i32` elements
// ============================================================================

/// Inline stack vector of up to 64 signed `i32` elements.
///
/// Mirrors `smallvec::SmallVec<[i32; 64]>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SmallVecI32 {
    data: [64]i32,
    used: usize,

    /// Constructs a new, empty inline vector.
    pub static fn new(): SmallVecI32 {
        return SmallVecI32 { data: undefined, used: 0 };
    }

    /// Copies elements from `slice` into a new inline vector (clamped to capacity).
    pub static fn fromSlice(slice: []const i32): SmallVecI32 {
        let v = SmallVecI32.new();
        const n = if (slice.len <= SMALLVEC_I32_CAP) { slice.len } else { SMALLVEC_I32_CAP };
        let i: usize = 0;
        while (i < n) {
            v.data[i] = slice[i];
            i = i + 1;
        }
        v.used = n;
        return v;
    }

    /// Creates an inline vector filled with `n` copies of `elem`.
    pub static fn fromElem(elem: i32, n: usize): SmallVecI32 {
        let v = SmallVecI32.new();
        const count = if (n <= SMALLVEC_I32_CAP) { n } else { SMALLVEC_I32_CAP };
        let i: usize = 0;
        while (i < count) {
            v.data[i] = elem;
            i = i + 1;
        }
        v.used = count;
        return v;
    }

    /// Returns the number of elements currently stored in the vector.
    pub fn len(): usize { return _.used; }
    /// Returns the maximum inline capacity of the vector.
    pub fn capacity(): usize { return SMALLVEC_I32_CAP; }
    /// Returns `true` if the vector contains no elements.
    pub fn isEmpty(): bool { return _.used == 0; }
    /// Returns `true` if the inline buffer is completely full.
    pub fn isFull(): bool { return _.used >= SMALLVEC_I32_CAP; }
    /// Removes all elements from the vector, resetting length to zero.
    pub fn clear(*_) { _.used = 0; }

    /// Shortens the vector, keeping the first `new_len` elements.
    pub fn truncate(*_, new_len: usize) {
        if (new_len < _.used) { _.used = new_len; }
    }

    /// Returns the element at `idx`, or `none()` if out of bounds.
    pub fn get(idx: usize): SmallPopI32 {
        if (idx >= _.used) { return SmallPopI32.none(); }
        return SmallPopI32.some(_.data[idx]);
    }

    /// Overwrites the element at `idx`; returns `false` if out of bounds.
    pub fn set(*_, idx: usize, val: i32): bool {
        if (idx >= _.used) { return false; }
        _.data[idx] = val;
        return true;
    }

    /// Appends an element to the back; returns `false` if full.
    pub fn push(*_, val: i32): bool {
        if (_.used >= SMALLVEC_I32_CAP) { return false; }
        _.data[_.used] = val;
        _.used = _.used + 1;
        return true;
    }

    /// Removes and returns the last element, or `none()` if empty.
    pub fn pop(*_): SmallPopI32 {
        if (_.used == 0) { return SmallPopI32.none(); }
        _.used = _.used - 1;
        return SmallPopI32.some(_.data[_.used]);
    }

    /// Removes and returns the element at `idx`, shifting trailing elements left.
    pub fn remove(*_, idx: usize): SmallPopI32 {
        if (idx >= _.used) { return SmallPopI32.none(); }
        const val = _.data[idx];
        let k = idx;
        while (k + 1 < _.used) {
            _.data[k] = _.data[k + 1];
            k = k + 1;
        }
        _.used = _.used - 1;
        return SmallPopI32.some(val);
    }

    /// O(1) unordered removal at `idx` by swapping with the last element.
    pub fn swapRemove(*_, idx: usize): SmallPopI32 {
        if (idx >= _.used) { return SmallPopI32.none(); }
        const val = _.data[idx];
        _.used = _.used - 1;
        if (idx < _.used) {
            _.data[idx] = _.data[_.used];
        }
        return SmallPopI32.some(val);
    }

    /// Appends all elements from `src` to the vector.
    pub fn extendFromSlice(*_, src: []const i32): bool {
        if (_.used + src.len > SMALLVEC_I32_CAP) { return false; }
        let i: usize = 0;
        while (i < src.len) {
            _.data[_.used + i] = src[i];
            i = i + 1;
        }
        _.used = _.used + src.len;
        return true;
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

    /// Performs element-wise equality comparison (`PartialEq`).
    pub fn eqVec(other: SmallVecI32): bool {
        if (_.used != other.used) { return false; }
        let i: usize = 0;
        while (i < _.used) {
            if (_.data[i] != other.data[i]) { return false; }
            i = i + 1;
        }
        return true;
    }
}

impl Array for SmallVecI32 {
    pub fn arraySize(): usize { return SMALLVEC_I32_CAP; }
    pub fn itemSize(): usize { return 4; }
    pub fn itemAlign(): usize { return 4; }
}

// ============================================================================
// `SmallVecF64` — Inline Vector of up to 64 `f64` elements
// ============================================================================

/// Inline stack vector of up to 64 `f64` floating-point elements.
///
/// Mirrors `smallvec::SmallVec<[f64; 64]>`.
@[Copy, Clone, PartialEq, Debug]
pub struct SmallVecF64 {
    data: [64]f64,
    used: usize,

    /// Constructs a new, empty inline vector.
    pub static fn new(): SmallVecF64 {
        return SmallVecF64 { data: undefined, used: 0 };
    }

    /// Copies elements from `slice` into a new inline vector (clamped to capacity).
    pub static fn fromSlice(slice: []const f64): SmallVecF64 {
        let v = SmallVecF64.new();
        const n = if (slice.len <= SMALLVEC_F64_CAP) { slice.len } else { SMALLVEC_F64_CAP };
        let i: usize = 0;
        while (i < n) {
            v.data[i] = slice[i];
            i = i + 1;
        }
        v.used = n;
        return v;
    }

    /// Creates an inline vector filled with `n` copies of `elem`.
    pub static fn fromElem(elem: f64, n: usize): SmallVecF64 {
        let v = SmallVecF64.new();
        const count = if (n <= SMALLVEC_F64_CAP) { n } else { SMALLVEC_F64_CAP };
        let i: usize = 0;
        while (i < count) {
            v.data[i] = elem;
            i = i + 1;
        }
        v.used = count;
        return v;
    }

    /// Returns the number of elements currently stored in the vector.
    pub fn len(): usize { return _.used; }
    /// Returns the maximum inline capacity of the vector.
    pub fn capacity(): usize { return SMALLVEC_F64_CAP; }
    /// Returns `true` if the vector contains no elements.
    pub fn isEmpty(): bool { return _.used == 0; }
    /// Returns `true` if the inline buffer is completely full.
    pub fn isFull(): bool { return _.used >= SMALLVEC_F64_CAP; }
    /// Removes all elements from the vector, resetting length to zero.
    pub fn clear(*_) { _.used = 0; }

    /// Shortens the vector, keeping the first `new_len` elements.
    pub fn truncate(*_, new_len: usize) {
        if (new_len < _.used) { _.used = new_len; }
    }

    /// Returns the element at `idx`, or `none()` if out of bounds.
    pub fn get(idx: usize): SmallPopF64 {
        if (idx >= _.used) { return SmallPopF64.none(); }
        return SmallPopF64.some(_.data[idx]);
    }

    /// Overwrites the element at `idx`; returns `false` if out of bounds.
    pub fn set(*_, idx: usize, val: f64): bool {
        if (idx >= _.used) { return false; }
        _.data[idx] = val;
        return true;
    }

    /// Appends an element to the back; returns `false` if full.
    pub fn push(*_, val: f64): bool {
        if (_.used >= SMALLVEC_F64_CAP) { return false; }
        _.data[_.used] = val;
        _.used = _.used + 1;
        return true;
    }

    /// Removes and returns the last element, or `none()` if empty.
    pub fn pop(*_): SmallPopF64 {
        if (_.used == 0) { return SmallPopF64.none(); }
        _.used = _.used - 1;
        return SmallPopF64.some(_.data[_.used]);
    }

    /// Removes and returns the element at `idx`, shifting trailing elements left.
    pub fn remove(*_, idx: usize): SmallPopF64 {
        if (idx >= _.used) { return SmallPopF64.none(); }
        const val = _.data[idx];
        let k = idx;
        while (k + 1 < _.used) {
            _.data[k] = _.data[k + 1];
            k = k + 1;
        }
        _.used = _.used - 1;
        return SmallPopF64.some(val);
    }

    /// O(1) unordered removal at `idx` by swapping with the last element.
    pub fn swapRemove(*_, idx: usize): SmallPopF64 {
        if (idx >= _.used) { return SmallPopF64.none(); }
        const val = _.data[idx];
        _.used = _.used - 1;
        if (idx < _.used) {
            _.data[idx] = _.data[_.used];
        }
        return SmallPopF64.some(val);
    }

    /// Appends all elements from `src` to the vector.
    pub fn extendFromSlice(*_, src: []const f64): bool {
        if (_.used + src.len > SMALLVEC_F64_CAP) { return false; }
        let i: usize = 0;
        while (i < src.len) {
            _.data[_.used + i] = src[i];
            i = i + 1;
        }
        _.used = _.used + src.len;
        return true;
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

    /// Computes the sum of all active elements.
    pub fn sum(): f64 {
        let acc: f64 = 0.0;
        let i: usize = 0;
        while (i < _.used) {
            acc = acc + _.data[i];
            i = i + 1;
        }
        return acc;
    }

    /// Performs element-wise equality comparison (`PartialEq`).
    pub fn eqVec(other: SmallVecF64): bool {
        if (_.used != other.used) { return false; }
        let i: usize = 0;
        while (i < _.used) {
            if (_.data[i] != other.data[i]) { return false; }
            i = i + 1;
        }
        return true;
    }
}

impl Array for SmallVecF64 {
    pub fn arraySize(): usize { return SMALLVEC_F64_CAP; }
    pub fn itemSize(): usize { return 8; }
    pub fn itemAlign(): usize { return 8; }
}
