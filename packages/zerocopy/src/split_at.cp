// Source: crates.io/zerocopy (https://github.com/google/zerocopy)
// `SplitAt` trait and slice/DST splitting operations.
// Mirrors `zerocopy/src/split_at.rs`.

import { DstLayout } from "./layout.cp";
import { SplitLayout } from "./layout_ext.cp";
import { Ptr, PtrSplit } from "./pointer_ptr.cp";

const FEATURE_ALLOC: bool = true;
const FEATURE_STD: bool = true;

/// Types whose trailing slice can be split at an element index (`zerocopy::SplitAt`).
///
/// Mirrors `pub unsafe trait SplitAt: KnownLayout<PointerMetadata = usize>`.
/// Implemented by `[T]` and structs with a trailing `[T]` field.
pub trait SplitAt {
    /// Returns the total number of elements in the trailing slice.
    fn trailingElemCount(): usize;

    /// Returns the byte size of each trailing slice element.
    fn trailingElemSize(): usize;

    /// Returns `true` if splitting at element index `mid` is in bounds.
    fn canSplitAtElem(mid: usize): bool;
}

/// Result of splitting a read-only slice or DST at element index `mid`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SplitSliceResult {
    /// Leading prefix bytes (fixed header + `mid` elements).
    pub left_bytes: []const u8,
    /// Trailing suffix bytes (`total - mid` elements).
    pub right_bytes: []const u8,
    /// Number of elements in the left half.
    pub left_elems: usize,
    /// Number of elements in the right half.
    pub right_elems: usize,
}

/// Result of splitting a mutable slice or DST at element index `mid`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SplitSliceMutResult {
    /// Leading mutable prefix bytes (fixed header + `mid` elements).
    pub left_bytes: []u8,
    /// Trailing mutable suffix bytes (`total - mid` elements).
    pub right_bytes: []u8,
    /// Number of elements in the left half.
    pub left_elems: usize,
    /// Number of elements in the right half.
    pub right_elems: usize,
}

/// Read-only slice DST view implementing `SplitAt`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SplitDstView {
    pub bytes: []const u8,
    pub layout: DstLayout,
    pub elems: usize,

    /// Constructs a `SplitDstView` for a bare slice `[T]` of `elem_size` bytes per element.
    pub static fn forSlice(bytes: []const u8, elem_size: usize, align_bytes: usize): SplitDstView {
        const count = if (elem_size == 0) 0 else (bytes.len / elem_size);
        return SplitDstView {
            bytes: bytes,
            layout: DstLayout.forSlice(elem_size, align_bytes),
            elems: count,
        };
    }

    /// Constructs a `SplitDstView` for a slice DST with a fixed prefix header of `prefix_len` bytes.
    pub static fn forDst(
        bytes: []const u8,
        prefix_len: usize,
        elem_size: usize,
        align_bytes: usize,
    ): SplitDstView? {
        if (bytes.len < prefix_len) { return null; }
        const tail_bytes = bytes.len - prefix_len;
        const count = if (elem_size == 0) 0 else (tail_bytes / elem_size);
        return SplitDstView {
            bytes: bytes,
            layout: DstLayout.forSliceDst(prefix_len, elem_size, align_bytes),
            elems: count,
        };
    }

    /// Splits this view at element index `mid` (`SplitAt::split_at`).
    pub fn splitAt(mid: usize): SplitSliceResult? {
        const sl_opt = SplitLayout.compute(_.layout, _.elems, mid);
        if (sl := sl_opt) {
            if (sl.right_offset > _.bytes.len) { return null; }
            return SplitSliceResult {
                left_bytes: _.bytes[0..sl.left_bytes],
                right_bytes: _.bytes[sl.right_offset.._.bytes.len],
                left_elems: sl.left_elems,
                right_elems: sl.right_elems,
            };
        }
        return null;
    }

    /// Splits this view via `split_at_unchecked`-style fast path (still bounds-checked in CP).
    pub fn splitAtChecked(mid: usize): SplitSliceResult? {
        return _.splitAt(mid);
    }

    /// Splits off the first element, returning `(first_elem_bytes, rest_view)`.
    pub fn splitFirst(): SplitSliceResult? {
        if (_.elems == 0) { return null; }
        return _.splitAt(1);
    }

    /// Splits off the last element, returning `(leading_bytes, last_elem_bytes)`.
    pub fn splitLast(): SplitSliceResult? {
        if (_.elems == 0) { return null; }
        return _.splitAt(_.elems - 1);
    }

    /// Returns the fixed prefix header bytes (empty for bare slices).
    pub fn prefixHeader(): []const u8 {
        const off = _.layout.size_info.slice_dst.offset;
        if (off > _.bytes.len) { return _.bytes; }
        return _.bytes[0..off];
    }

    /// Returns the raw trailing slice bytes after the fixed prefix header.
    pub fn trailingBytes(): []const u8 {
        const off = _.layout.size_info.slice_dst.offset;
        if (off > _.bytes.len) {
            const empty: []const u8 = [];
            return empty;
        }
        return _.bytes[off.._.bytes.len];
    }
}

impl SplitAt for SplitDstView {
    fn trailingElemCount(): usize { return _.elems; }
    fn trailingElemSize(): usize { return _.layout.size_info.slice_dst.elem_size; }
    fn canSplitAtElem(mid: usize): bool { return mid <= _.elems; }
}

/// Mutable slice DST view implementing `SplitAt`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SplitDstViewMut {
    pub bytes: []u8,
    pub layout: DstLayout,
    pub elems: usize,

    /// Constructs a mutable `SplitDstViewMut` for a bare slice `[T]`.
    pub static fn forSlice(bytes: []u8, elem_size: usize, align_bytes: usize): SplitDstViewMut {
        const count = if (elem_size == 0) 0 else (bytes.len / elem_size);
        return SplitDstViewMut {
            bytes: bytes,
            layout: DstLayout.forSlice(elem_size, align_bytes),
            elems: count,
        };
    }

    /// Constructs a mutable `SplitDstViewMut` for a slice DST with a fixed prefix header.
    pub static fn forDst(
        bytes: []u8,
        prefix_len: usize,
        elem_size: usize,
        align_bytes: usize,
    ): SplitDstViewMut? {
        if (bytes.len < prefix_len) { return null; }
        const tail_bytes = bytes.len - prefix_len;
        const count = if (elem_size == 0) 0 else (tail_bytes / elem_size);
        return SplitDstViewMut {
            bytes: bytes,
            layout: DstLayout.forSliceDst(prefix_len, elem_size, align_bytes),
            elems: count,
        };
    }

    /// Splits this mutable view at element index `mid` (`SplitAt::split_at_mut`).
    pub fn splitAtMut(mid: usize): SplitSliceMutResult? {
        const sl_opt = SplitLayout.compute(_.layout, _.elems, mid);
        if (sl := sl_opt) {
            if (sl.right_offset > _.bytes.len) { return null; }
            return SplitSliceMutResult {
                left_bytes: _.bytes[0..sl.left_bytes],
                right_bytes: _.bytes[sl.right_offset.._.bytes.len],
                left_elems: sl.left_elems,
                right_elems: sl.right_elems,
            };
        }
        return null;
    }

    /// Reborrows this mutable view as an immutable `SplitDstView`.
    pub fn asConst(): SplitDstView {
        return SplitDstView {
            bytes: _.bytes,
            layout: _.layout,
            elems: _.elems,
        };
    }
}

impl SplitAt for SplitDstViewMut {
    fn trailingElemCount(): usize { return _.elems; }
    fn trailingElemSize(): usize { return _.layout.size_info.slice_dst.elem_size; }
    fn canSplitAtElem(mid: usize): bool { return mid <= _.elems; }
}

/// Splits a `Ptr` representing a slice DST at element index `mid` (`Ptr::split_at_elem`).
pub fn splitPtrAtElem(ptr: Ptr, mid: usize): PtrSplit? {
    const layout = ptr.inner.layout;
    const sl_opt = SplitLayout.compute(layout, ptr.len(), mid);
    if (sl := sl_opt) {
        return ptr.splitAt(sl.right_offset);
    }
    return null;
}

/// Splits a plain `[]const u8` slice at `mid`, returning `SplitSliceResult` or `null`.
pub fn splitBytesAt(buf: []const u8, mid: usize): SplitSliceResult? {
    if (mid > buf.len) { return null; }
    return SplitSliceResult {
        left_bytes: buf[0..mid],
        right_bytes: buf[mid..buf.len],
        left_elems: mid,
        right_elems: buf.len - mid,
    };
}

/// Splits a plain mutable `[]u8` slice at `mid`, returning `SplitSliceMutResult` or `null`.
pub fn splitBytesAtMut(buf: []u8, mid: usize): SplitSliceMutResult? {
    if (mid > buf.len) { return null; }
    return SplitSliceMutResult {
        left_bytes: buf[0..mid],
        right_bytes: buf[mid..buf.len],
        left_elems: mid,
        right_elems: buf.len - mid,
    };
}

/// Feature-gated helper verifying `SplitAt` standard library integration.
@cfg(FEATURE_STD)
pub fn splitAtStdEnabled(): bool {
    return true;
}

/// Feature-gated helper verifying `SplitAt` allocator integration.
@cfg(FEATURE_ALLOC)
pub fn splitAtAllocEnabled(): bool {
    return true;
}

// ============================================================================
// Typed Slice Splitters & Chunk Iterators (`SplitAt` extensions)
// ============================================================================

/// Result of splitting a `[]const u16` slice at element index `mid`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SplitU16Result {
    pub left: []const u16,
    pub right: []const u16,
}

/// Result of splitting a `[]const u32` slice at element index `mid`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SplitU32Result {
    pub left: []const u32,
    pub right: []const u32,
}

/// Result of splitting a `[]const u64` slice at element index `mid`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SplitU64Result {
    pub left: []const u64,
    pub right: []const u64,
}

/// Result of splitting a `[]const i32` slice at element index `mid`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SplitI32Result {
    pub left: []const i32,
    pub right: []const i32,
}

/// Result of splitting a `[]const f32` slice at element index `mid`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SplitF32Result {
    pub left: []const f32,
    pub right: []const f32,
}

/// Result of splitting a `[]const f64` slice at element index `mid`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SplitF64Result {
    pub left: []const f64,
    pub right: []const f64,
}

/// Result of splitting a mutable `[]u16` slice at element index `mid`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SplitU16MutResult {
    pub left: []u16,
    pub right: []u16,
}

/// Result of splitting a mutable `[]u32` slice at element index `mid`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SplitU32MutResult {
    pub left: []u32,
    pub right: []u32,
}

/// Result of splitting a mutable `[]u64` slice at element index `mid`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SplitU64MutResult {
    pub left: []u64,
    pub right: []u64,
}

/// Splits a `[]const u16` slice at element index `mid`.
pub fn splitU16SliceAt(src: []const u16, mid: usize): SplitU16Result? {
    if (mid > src.len) { return null; }
    return SplitU16Result { left: src[0..mid], right: src[mid..src.len] };
}

/// Splits a `[]const u32` slice at element index `mid`.
pub fn splitU32SliceAt(src: []const u32, mid: usize): SplitU32Result? {
    if (mid > src.len) { return null; }
    return SplitU32Result { left: src[0..mid], right: src[mid..src.len] };
}

/// Splits a `[]const u64` slice at element index `mid`.
pub fn splitU64SliceAt(src: []const u64, mid: usize): SplitU64Result? {
    if (mid > src.len) { return null; }
    return SplitU64Result { left: src[0..mid], right: src[mid..src.len] };
}

/// Splits a `[]const i32` slice at element index `mid`.
pub fn splitI32SliceAt(src: []const i32, mid: usize): SplitI32Result? {
    if (mid > src.len) { return null; }
    return SplitI32Result { left: src[0..mid], right: src[mid..src.len] };
}

/// Splits a `[]const f32` slice at element index `mid`.
pub fn splitF32SliceAt(src: []const f32, mid: usize): SplitF32Result? {
    if (mid > src.len) { return null; }
    return SplitF32Result { left: src[0..mid], right: src[mid..src.len] };
}

/// Splits a `[]const f64` slice at element index `mid`.
pub fn splitF64SliceAt(src: []const f64, mid: usize): SplitF64Result? {
    if (mid > src.len) { return null; }
    return SplitF64Result { left: src[0..mid], right: src[mid..src.len] };
}

/// Splits a mutable `[]u16` slice at element index `mid`.
pub fn splitU16SliceAtMut(src: []u16, mid: usize): SplitU16MutResult? {
    if (mid > src.len) { return null; }
    return SplitU16MutResult { left: src[0..mid], right: src[mid..src.len] };
}

/// Splits a mutable `[]u32` slice at element index `mid`.
pub fn splitU32SliceAtMut(src: []u32, mid: usize): SplitU32MutResult? {
    if (mid > src.len) { return null; }
    return SplitU32MutResult { left: src[0..mid], right: src[mid..src.len] };
}

/// Splits a mutable `[]u64` slice at element index `mid`.
pub fn splitU64SliceAtMut(src: []u64, mid: usize): SplitU64MutResult? {
    if (mid > src.len) { return null; }
    return SplitU64MutResult { left: src[0..mid], right: src[mid..src.len] };
}

/// Fixed-size chunk iterator over an immutable byte slice (`chunks_exact`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SplitChunkIter {
    pub data: []const u8,
    pub chunk_size: usize,
    pub offset: usize,

    pub static fn new(data: []const u8, chunk_size: usize): SplitChunkIter {
        return SplitChunkIter { data: data, chunk_size: chunk_size, offset: 0 };
    }

    pub fn remainingChunks(): usize {
        if (_.chunk_size == 0 || _.offset >= _.data.len) { return 0; }
        return (_.data.len - _.offset) / _.chunk_size;
    }

    pub fn next(*_): ([]const u8)? {
        if (_.chunk_size == 0 || _.offset + _.chunk_size > _.data.len) { return null; }
        const slice = _.data[_.offset..(_.offset + _.chunk_size)];
        _.offset = _.offset + _.chunk_size;
        return slice;
    }

    pub fn remainder(): []const u8 {
        if (_.chunk_size == 0) { return _.data; }
        const full_bytes = (_.data.len / _.chunk_size) * _.chunk_size;
        return _.data[full_bytes.._.data.len];
    }

    pub fn reset(*_) {
        _.offset = 0;
    }
}

/// Fixed-size mutable chunk iterator over a mutable byte slice (`chunks_exact_mut`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SplitChunkMutIter {
    pub data: []u8,
    pub chunk_size: usize,
    pub offset: usize,

    pub static fn new(data: []u8, chunk_size: usize): SplitChunkMutIter {
        return SplitChunkMutIter { data: data, chunk_size: chunk_size, offset: 0 };
    }

    pub fn remainingChunks(): usize {
        if (_.chunk_size == 0 || _.offset >= _.data.len) { return 0; }
        return (_.data.len - _.offset) / _.chunk_size;
    }

    pub fn next(*_): ([]u8)? {
        if (_.chunk_size == 0 || _.offset + _.chunk_size > _.data.len) { return null; }
        const slice = _.data[_.offset..(_.offset + _.chunk_size)];
        _.offset = _.offset + _.chunk_size;
        return slice;
    }

    pub fn remainder(): []u8 {
        if (_.chunk_size == 0) { return _.data; }
        const full_bytes = (_.data.len / _.chunk_size) * _.chunk_size;
        return _.data[full_bytes.._.data.len];
    }

    pub fn reset(*_) {
        _.offset = 0;
    }
}

/// Sliding-window iterator over an immutable byte slice (`windows`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SplitWindowIter {
    pub data: []const u8,
    pub window_size: usize,
    pub pos: usize,

    pub static fn new(data: []const u8, window_size: usize): SplitWindowIter {
        return SplitWindowIter { data: data, window_size: window_size, pos: 0 };
    }

    pub fn remaining(): usize {
        if (_.window_size == 0 || _.window_size > _.data.len) { return 0; }
        const total = _.data.len - _.window_size + 1;
        if (_.pos >= total) { return 0; }
        return total - _.pos;
    }

    pub fn next(*_): ([]const u8)? {
        if (_.window_size == 0 || _.pos + _.window_size > _.data.len) { return null; }
        const w = _.data[_.pos..(_.pos + _.window_size)];
        _.pos = _.pos + 1;
        return w;
    }
}
