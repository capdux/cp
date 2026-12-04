// Source: crates.io/zerocopy (https://github.com/google/zerocopy)
// Memory layout representation and DST cast metadata computation.
// Mirrors `zerocopy/src/layout.rs` (Part 1: DstLayout, SizeInfo, TrailingSliceLayout, CastType).

import {
    NonZeroUsize,
    ISIZE_MAX,
    USIZE_MAX,
    isPowerOfTwo,
    paddingNeededFor,
    roundDownToNextMultipleOfAlignment,
    roundUpToNextMultipleOfAlignment,
    maxNonZero,
    checkedAddUsize,
    checkedSubUsize,
    checkedMulUsize,
} from "./util.cp";
import { SizeError } from "./error.cp";

const FEATURE_ALLOC: bool = true;
const FEATURE_STD: bool = true;

/// Specifies whether a prefix/suffix cast consumes from the beginning or the end
/// of a byte buffer (`zerocopy::CastType`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CastType {
    /// Cast from the start (prefix) of the source byte slice.
    Prefix,
    /// Cast from the end (suffix) of the source byte slice.
    Suffix,
}

/// Internal error discriminant for DST metadata validation (`MetadataCastError`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum MetadataCastError {
    /// Source byte length is smaller than the fixed prefix size.
    TooShort,
    /// Trailing byte length is not a multiple of the element size (or exceeds `isize::MAX`).
    InvalidTrailingLength,
    /// Computed total size overflows `isize::MAX`.
    SizeOverflow,
}

/// Result of computing maximum elements and byte split for a trailing slice.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MaxElemsResult {
    /// Maximum number of slice elements that fit in `bytes`.
    pub elems: usize,
    /// Total byte count consumed by those `elems` elements.
    pub split_at: usize,
}

/// Result of validating a DST cast and computing its pointer metadata (element count)
/// and byte split index (`DstLayout::validate_cast_and_convert_metadata`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ValidatedCastMetadata {
    /// Computed number of elements in the trailing slice (0 for sized types).
    pub elems: usize,
    /// Byte offset where the prefix/suffix split occurs.
    pub split_at: usize,
    /// Total size in bytes of the cast destination object.
    pub total_size: usize,
    /// Whether the validation succeeded.
    pub ok: bool,
    /// Error kind when `ok == false`.
    pub err: MetadataCastError,

    /// Constructs a successful `ValidatedCastMetadata`.
    pub static fn success(elems: usize, split_at: usize, total_size: usize): ValidatedCastMetadata {
        return ValidatedCastMetadata {
            elems: elems,
            split_at: split_at,
            total_size: total_size,
            ok: true,
            err: MetadataCastError.TooShort,
        };
    }

    /// Constructs a failed `ValidatedCastMetadata`.
    pub static fn failure(err: MetadataCastError): ValidatedCastMetadata {
        return ValidatedCastMetadata {
            elems: 0,
            split_at: 0,
            total_size: 0,
            ok: false,
            err: err,
        };
    }
}

/// Discriminant for `SizeInfo`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SizeInfoKind {
    Sized,
    SliceDst,
}

/// Trailing slice layout descriptor (`zerocopy::layout::TrailingSliceLayout`).
///
/// Represents a dynamically sized type whose trailing field is a slice `[T]`
/// starting at byte `offset` with each element occupying `elem_size` bytes.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TrailingSliceLayout {
    /// Byte offset from the start of the struct to the start of the trailing slice.
    pub offset: usize,
    /// Size in bytes of a single element of the trailing slice (`elem_size`).
    pub elem_size: usize,

    /// Creates a new `TrailingSliceLayout`.
    pub static fn new(offset: usize, elem_size: usize): TrailingSliceLayout {
        return TrailingSliceLayout { offset: offset, elem_size: elem_size };
    }

    /// Creates a layout for a bare slice `[T]` (`offset == 0`).
    pub static fn forSlice(elem_size: usize): TrailingSliceLayout {
        return TrailingSliceLayout { offset: 0, elem_size: elem_size };
    }

    /// Returns `true` if the trailing slice elements are zero-sized types (ZSTs).
    pub fn isZstElem(): bool {
        return _.elem_size == 0;
    }

    /// Computes the unpadded byte size for `elems` elements, or `null` on overflow.
    pub fn unpaddedSizeForElems(elems: usize): usize? {
        const slice_bytes = checkedMulUsize(elems, _.elem_size);
        if (sb := slice_bytes) {
            return checkedAddUsize(_.offset, sb);
        }
        return null;
    }
}

/// Encodes rounding alignment and phase for DST size rounding (`RoundingAlignAndPhase`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RoundingAlignAndPhase {
    /// Alignment to round up to (always a power of two).
    pub align_val: NonZeroUsize,
    /// Phase offset modulo `align_val`.
    pub phase: usize,

    /// Constructs a `RoundingAlignAndPhase` with zero phase.
    pub static fn new(align_val: NonZeroUsize): RoundingAlignAndPhase {
        return RoundingAlignAndPhase { align_val: align_val, phase: 0 };
    }

    /// Constructs a `RoundingAlignAndPhase` with an explicit phase.
    pub static fn withPhase(align_val: NonZeroUsize, phase: usize): RoundingAlignAndPhase {
        const a = align_val.get();
        const p = if (a > 0) (phase % a) else 0;
        return RoundingAlignAndPhase { align_val: align_val, phase: p };
    }

    /// Returns the alignment value.
    pub fn alignment(): NonZeroUsize {
        return _.align_val;
    }

    /// Computes the rounded byte size for `raw_size`, or `null` on overflow.
    pub fn roundUp(raw_size: usize): usize? {
        return roundUpToNextMultipleOfAlignment(raw_size, _.align_val);
    }
}

/// Size information for a `DstLayout`: either a fixed-size `Sized` type or a
/// `SliceDst` with a `TrailingSliceLayout`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SizeInfo {
    /// Whether this describes a `Sized` type or a `SliceDst`.
    pub kind: SizeInfoKind,
    /// Fixed byte size when `kind == SizeInfoKind.Sized`.
    pub sized_size: usize,
    /// Trailing slice layout when `kind == SizeInfoKind.SliceDst`.
    pub slice_dst: TrailingSliceLayout,

    /// Constructs a `SizeInfo` for a sized type of `size` bytes.
    pub static fn sized(size: usize): SizeInfo {
        return SizeInfo {
            kind: SizeInfoKind.Sized,
            sized_size: size,
            slice_dst: TrailingSliceLayout.new(0, 0),
        };
    }

    /// Constructs a `SizeInfo` for a slice DST.
    pub static fn sliceDst(offset: usize, elem_size: usize): SizeInfo {
        return SizeInfo {
            kind: SizeInfoKind.SliceDst,
            sized_size: 0,
            slice_dst: TrailingSliceLayout.new(offset, elem_size),
        };
    }

    /// Returns `true` if this `SizeInfo` represents a sized type.
    pub fn isSized(): bool {
        return _.kind == SizeInfoKind.Sized;
    }

    /// Returns `true` if this `SizeInfo` represents a slice DST.
    pub fn isSliceDst(): bool {
        return _.kind == SizeInfoKind.SliceDst;
    }

    /// Returns the minimum possible size in bytes (the fixed size or prefix offset).
    pub fn minSize(): usize {
        if (_.kind == SizeInfoKind.Sized) {
            return _.sized_size;
        }
        return _.slice_dst.offset;
    }
}

/// Computes the maximum number of elements of size `elem_size` that fit in
/// `bytes` bytes, together with the exact byte count consumed (`max_elems_for_bytes`).
pub fn maxElemsForBytes(bytes: usize, elem_size: NonZeroUsize): MaxElemsResult {
    const es = elem_size.get();
    const elems = bytes / es;
    const split_at = elems * es;
    return MaxElemsResult { elems: elems, split_at: split_at };
}

/// The layout of a dynamically sized type (DST) or sized type (`zerocopy::DstLayout`).
///
/// `DstLayout` encodes alignment and size information for any `KnownLayout` type,
/// supporting compile-time and runtime composition via `alignTo`, `extend`,
/// `padToAlign`, `repeat`, and `array`, as well as full DST cast validation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DstLayout {
    /// Required alignment in bytes (always a power of two).
    pub align_val: NonZeroUsize,
    /// Size descriptor (`Sized` or `SliceDst`).
    pub size_info: SizeInfo,

    /// Constructs a `DstLayout` from explicit alignment and `SizeInfo`.
    pub static fn new(align_val: NonZeroUsize, size_info: SizeInfo): DstLayout {
        return DstLayout { align_val: align_val, size_info: size_info };
    }

    /// Constructs a `DstLayout` for a sized type with `size` bytes and `align_bytes` alignment.
    pub static fn forSized(size: usize, align_bytes: usize): DstLayout {
        const a = NonZeroUsize.newUnchecked(if (align_bytes == 0) 1 else align_bytes);
        return DstLayout {
            align_val: a,
            size_info: SizeInfo.sized(size),
        };
    }

    /// Constructs a `DstLayout` for a slice `[T]` with element `size` and `align_bytes`.
    pub static fn forSlice(elem_size: usize, align_bytes: usize): DstLayout {
        const a = NonZeroUsize.newUnchecked(if (align_bytes == 0) 1 else align_bytes);
        return DstLayout {
            align_val: a,
            size_info: SizeInfo.sliceDst(0, elem_size),
        };
    }

    /// Constructs a `DstLayout` for a slice DST with prefix `offset`, `elem_size`, and `align_bytes`.
    pub static fn forSliceDst(offset: usize, elem_size: usize, align_bytes: usize): DstLayout {
        const a = NonZeroUsize.newUnchecked(if (align_bytes == 0) 1 else align_bytes);
        return DstLayout {
            align_val: a,
            size_info: SizeInfo.sliceDst(offset, elem_size),
        };
    }

    /// Constructs a `DstLayout` for a zero-sized type with alignment 1 (`()`).
    pub static fn unit(): DstLayout {
        return DstLayout.forSized(0, 1);
    }

    /// Constructs a `DstLayout` for a `u8` (size 1, align 1).
    pub static fn ofU8(): DstLayout { return DstLayout.forSized(1, 1); }

    /// Constructs a `DstLayout` for a `u16` (size 2, align 2).
    pub static fn ofU16(): DstLayout { return DstLayout.forSized(2, 2); }

    /// Constructs a `DstLayout` for a `u32` (size 4, align 4).
    pub static fn ofU32(): DstLayout { return DstLayout.forSized(4, 4); }

    /// Constructs a `DstLayout` for a `u64` (size 8, align 8).
    pub static fn ofU64(): DstLayout { return DstLayout.forSized(8, 8); }

    /// Constructs a `DstLayout` for a `u128` (size 16, align 16).
    pub static fn ofU128(): DstLayout { return DstLayout.forSized(16, 16); }

    /// Constructs a `DstLayout` for a `usize`.
    pub static fn ofUsize(): DstLayout { return DstLayout.forSized(@sizeOf(usize), @alignOf(usize)); }

    /// Constructs a `DstLayout` for an `f32` (size 4, align 4).
    pub static fn ofF32(): DstLayout { return DstLayout.forSized(4, 4); }

    /// Constructs a `DstLayout` for an `f64` (size 8, align 8).
    pub static fn ofF64(): DstLayout { return DstLayout.forSized(8, 8); }

    /// Constructs a `DstLayout` for a `bool` (size 1, align 1).
    pub static fn ofBool(): DstLayout { return DstLayout.forSized(1, 1); }

    /// Constructs a `DstLayout` for a `char` / Unicode scalar (size 4, align 4).
    pub static fn ofChar(): DstLayout { return DstLayout.forSized(4, 4); }

    /// Returns the alignment in bytes as a `NonZeroUsize`.
    pub fn alignment(): NonZeroUsize {
        return _.align_val;
    }

    /// Returns the alignment in bytes as a `usize`.
    pub fn alignBytes(): usize {
        return _.align_val.get();
    }

    /// Returns `true` if this layout represents a sized type.
    pub fn isSized(): bool {
        return _.size_info.isSized();
    }

    /// Returns `true` if this layout represents a slice DST.
    pub fn isSliceDst(): bool {
        return _.size_info.isSliceDst();
    }

    /// Returns `true` if this layout is a zero-sized type (sized with size 0).
    pub fn isZst(): bool {
        return _.size_info.isSized() && _.size_info.sized_size == 0;
    }

    /// Returns the fixed size if sized, or `null` if this is a slice DST.
    pub fn fixedSize(): usize? {
        if (!_.size_info.isSized()) { return null; }
        return _.size_info.sized_size;
    }

    /// Returns the minimum byte size required for any valid value of this layout.
    pub fn minSize(): usize {
        if (_.size_info.isSized()) {
            return _.size_info.sized_size;
        }
        const rounded = roundUpToNextMultipleOfAlignment(_.size_info.slice_dst.offset, _.align_val);
        if (r := rounded) {
            return r;
        }
        return _.size_info.slice_dst.offset;
    }

    /// Increases the alignment of this layout to at least `new_align` (`#[repr(align(N))]`).
    ///
    /// Mirrors `DstLayout::align_to`.
    pub fn alignTo(new_align: NonZeroUsize): DstLayout {
        return DstLayout {
            align_val: maxNonZero(_.align_val, new_align),
            size_info: _.size_info,
        };
    }

    /// Pads the end of a `Sized` layout to a multiple of its alignment (`DstLayout::pad_to_align`).
    ///
    /// For `SliceDst`, returns `this` unchanged because trailing padding depends on element count.
    /// Returns `null` if rounding overflows `ISIZE_MAX`.
    pub fn padToAlign(): DstLayout? {
        if (!_.size_info.isSized()) {
            return _;
        }
        const rounded = roundUpToNextMultipleOfAlignment(_.size_info.sized_size, _.align_val);
        if (r := rounded) {
            if (r > ISIZE_MAX) { return null; }
            return DstLayout {
                align_val: _.align_val,
                size_info: SizeInfo.sized(r),
            };
        }
        return null;
    }

    /// Extends a `Sized` layout with a subsequent field `next` (as in `#[repr(C)]`),
    /// inserting alignment padding between the two fields (`DstLayout::extend`).
    ///
    /// Returns `null` if `this` is already a `SliceDst` or if the combined size overflows `ISIZE_MAX`.
    pub fn extend(next: DstLayout): DstLayout? {
        if (!_.size_info.isSized()) {
            return null;
        }
        const new_align = maxNonZero(_.align_val, next.align_val);
        const pad = paddingNeededFor(_.size_info.sized_size, next.align_val);
        const field_offset = checkedAddUsize(_.size_info.sized_size, pad);
        if (fo := field_offset) {
            if (next.size_info.isSized()) {
                const total = checkedAddUsize(fo, next.size_info.sized_size);
                if (t := total) {
                    if (t > ISIZE_MAX) { return null; }
                    return DstLayout {
                        align_val: new_align,
                        size_info: SizeInfo.sized(t),
                    };
                }
                return null;
            }
            const dst_offset = checkedAddUsize(fo, next.size_info.slice_dst.offset);
            if (doff := dst_offset) {
                if (doff > ISIZE_MAX) { return null; }
                return DstLayout {
                    align_val: new_align,
                    size_info: SizeInfo.sliceDst(doff, next.size_info.slice_dst.elem_size),
                };
            }
            return null;
        }
        return null;
    }

    /// Extends a `Sized` layout with a packed field `next` (`#[repr(packed)]`, alignment 1).
    pub fn extendPacked(next: DstLayout): DstLayout? {
        if (!_.size_info.isSized()) {
            return null;
        }
        if (next.size_info.isSized()) {
            const total = checkedAddUsize(_.size_info.sized_size, next.size_info.sized_size);
            if (t := total) {
                if (t > ISIZE_MAX) { return null; }
                return DstLayout {
                    align_val: NonZeroUsize.min(),
                    size_info: SizeInfo.sized(t),
                };
            }
            return null;
        }
        const dst_offset = checkedAddUsize(_.size_info.sized_size, next.size_info.slice_dst.offset);
        if (doff := dst_offset) {
            if (doff > ISIZE_MAX) { return null; }
            return DstLayout {
                align_val: NonZeroUsize.min(),
                size_info: SizeInfo.sliceDst(doff, next.size_info.slice_dst.elem_size),
            };
        }
        return null;
    }

    /// Repeats a `Sized` layout `n` times to produce the layout of `[T; n]` (`DstLayout::array`).
    ///
    /// Returns `null` if `this` is not `Sized` or if `size * n > ISIZE_MAX`.
    pub fn array(n: usize): DstLayout? {
        if (!_.size_info.isSized()) {
            return null;
        }
        const padded = _.padToAlign();
        if (p := padded) {
            const total = checkedMulUsize(p.size_info.sized_size, n);
            if (t := total) {
                if (t > ISIZE_MAX) { return null; }
                return DstLayout {
                    align_val: p.align_val,
                    size_info: SizeInfo.sized(t),
                };
            }
            return null;
        }
        return null;
    }

    /// Repeats a `Sized` layout `n` times and returns the padded layout plus stride (`DstLayout::repeat`).
    pub fn repeat(n: usize): DstLayout? {
        return _.array(n);
    }

    /// Converts a `Sized` element layout into the corresponding slice layout `[T]`.
    pub fn intoSliceLayout(): DstLayout? {
        if (!_.size_info.isSized()) {
            return null;
        }
        const padded = _.padToAlign();
        if (p := padded) {
            return DstLayout {
                align_val: p.align_val,
                size_info: SizeInfo.sliceDst(0, p.size_info.sized_size),
            };
        }
        return null;
    }

    /// Computes the exact byte size of an instance with `elems` trailing slice elements.
    ///
    /// For `Sized` layouts, `elems` is ignored and `sized_size` is returned.
    /// Returns `null` if the resulting size exceeds `ISIZE_MAX`.
    pub fn sizeForElems(elems: usize): usize? {
        if (_.size_info.isSized()) {
            return _.size_info.sized_size;
        }
        const raw = _.size_info.slice_dst.unpaddedSizeForElems(elems);
        if (r := raw) {
            const rounded = roundUpToNextMultipleOfAlignment(r, _.align_val);
            if (sz := rounded) {
                if (sz > ISIZE_MAX) { return null; }
                return sz;
            }
            return null;
        }
        return null;
    }

    /// Validates whether `bytes_len` bytes can be cast to this `DstLayout` with an
    /// exact length match (no leftover bytes), returning the validated metadata.
    pub fn validateExactCast(bytes_len: usize): ValidatedCastMetadata {
        if (_.size_info.isSized()) {
            if (bytes_len != _.size_info.sized_size) {
                if (bytes_len < _.size_info.sized_size) {
                    return ValidatedCastMetadata.failure(MetadataCastError.TooShort);
                }
                return ValidatedCastMetadata.failure(MetadataCastError.InvalidTrailingLength);
            }
            return ValidatedCastMetadata.success(0, bytes_len, bytes_len);
        }
        const off = _.size_info.slice_dst.offset;
        const es = _.size_info.slice_dst.elem_size;
        if (bytes_len < off) {
            return ValidatedCastMetadata.failure(MetadataCastError.TooShort);
        }
        if (bytes_len > ISIZE_MAX) {
            return ValidatedCastMetadata.failure(MetadataCastError.SizeOverflow);
        }
        if (es == 0) {
            const min_sz = _.minSize();
            if (bytes_len != min_sz) {
                return ValidatedCastMetadata.failure(MetadataCastError.InvalidTrailingLength);
            }
            return ValidatedCastMetadata.success(0, bytes_len, bytes_len);
        }
        const rem_bytes = bytes_len - off;
        const elems = rem_bytes / es;
        const check_sz = _.sizeForElems(elems);
        if (cs := check_sz) {
            if (cs == bytes_len) {
                return ValidatedCastMetadata.success(elems, bytes_len, bytes_len);
            }
        }
        return ValidatedCastMetadata.failure(MetadataCastError.InvalidTrailingLength);
    }

    /// Validates a prefix or suffix cast of `bytes_len` bytes into this `DstLayout`,
    /// computing the maximum valid trailing element count and split offset.
    ///
    /// Mirrors `DstLayout::validate_cast_and_convert_metadata`.
    pub fn validateCastAndConvertMetadata(
        addr: usize,
        bytes_len: usize,
        cast_type: CastType,
    ): ValidatedCastMetadata {
        if (_.size_info.isSized()) {
            const sz = _.size_info.sized_size;
            if (bytes_len < sz) {
                return ValidatedCastMetadata.failure(MetadataCastError.TooShort);
            }
            const split_at = switch (cast_type) {
                CastType.Prefix => sz,
                CastType.Suffix => bytes_len - sz,
            };
            return ValidatedCastMetadata.success(0, split_at, sz);
        }

        const off = _.size_info.slice_dst.offset;
        const es = _.size_info.slice_dst.elem_size;
        const min_sz = _.minSize();
        if (bytes_len < min_sz) {
            return ValidatedCastMetadata.failure(MetadataCastError.TooShort);
        }
        if (es == 0) {
            const split_at = switch (cast_type) {
                CastType.Prefix => min_sz,
                CastType.Suffix => bytes_len - min_sz,
            };
            return ValidatedCastMetadata.success(0, split_at, min_sz);
        }

        const usable_len = if (bytes_len > ISIZE_MAX) ISIZE_MAX else bytes_len;
        const avail_for_elems = usable_len - off;
        const nz_es = NonZeroUsize.newUnchecked(es);
        const max_res = maxElemsForBytes(avail_for_elems, nz_es);
        let elems = max_res.elems;

        // Shrink `elems` until the aligned total size fits in `usable_len`
        // and for Suffix casts, the starting address `addr + (bytes_len - total_size)` is aligned.
        while (true) {
            const maybe_sz = _.sizeForElems(elems);
            if (total_sz := maybe_sz) {
                if (total_sz <= usable_len) {
                    const split_at = switch (cast_type) {
                        CastType.Prefix => total_sz,
                        CastType.Suffix => bytes_len - total_sz,
                    };
                    if (cast_type == CastType.Prefix) {
                        return ValidatedCastMetadata.success(elems, split_at, total_sz);
                    }
                    const suffix_addr = addr +% split_at;
                    const a = _.align_val.get();
                    if (a <= 1 || (suffix_addr % a) == 0) {
                        return ValidatedCastMetadata.success(elems, split_at, total_sz);
                    }
                }
            }
            if (elems == 0) {
                return ValidatedCastMetadata.failure(MetadataCastError.TooShort);
            }
            elems = elems - 1;
        }
    }

    /// Validates a cast with an explicit requested trailing element count `count`.
    pub fn validateCastWithElems(
        bytes_len: usize,
        count: usize,
        cast_type: CastType,
    ): ValidatedCastMetadata {
        const maybe_sz = _.sizeForElems(count);
        if (total_sz := maybe_sz) {
            if (bytes_len < total_sz) {
                return ValidatedCastMetadata.failure(MetadataCastError.TooShort);
            }
            const split_at = switch (cast_type) {
                CastType.Prefix => total_sz,
                CastType.Suffix => bytes_len - total_sz,
            };
            return ValidatedCastMetadata.success(count, split_at, total_sz);
        }
        return ValidatedCastMetadata.failure(MetadataCastError.SizeOverflow);
    }

    /// Builds a `SizeError` from a failed `bytes_len` check against this layout.
    pub fn makeSizeError(bytes_len: usize, is_exact: bool, dst_name: string): SizeError {
        if (_.size_info.isSized()) {
            return SizeError.forDst(bytes_len, _.size_info.sized_size, 0, is_exact, dst_name);
        }
        return SizeError.forDst(
            bytes_len,
            _.minSize(),
            _.size_info.slice_dst.elem_size,
            is_exact,
            dst_name,
        );
    }
}

/// Feature-gated helper indicating whether heap DST layout allocation is enabled.
@cfg(FEATURE_ALLOC)
pub fn dstLayoutAllocSupported(): bool {
    return true;
}

/// Feature-gated helper indicating whether standard library layout diagnostics are enabled.
@cfg(FEATURE_STD)
pub fn dstLayoutStdSupported(): bool {
    return true;
}

// ============================================================================
// Extended `DstLayout` Constructors & Query Utilities
// ============================================================================

/// Returns a `DstLayout` for `i8` (size 1, align 1).
pub fn layoutOfI8(): DstLayout { return DstLayout.forSized(1, 1); }

/// Returns a `DstLayout` for `i16` (size 2, align 2).
pub fn layoutOfI16(): DstLayout { return DstLayout.forSized(2, 2); }

/// Returns a `DstLayout` for `i32` (size 4, align 4).
pub fn layoutOfI32(): DstLayout { return DstLayout.forSized(4, 4); }

/// Returns a `DstLayout` for `i64` (size 8, align 8).
pub fn layoutOfI64(): DstLayout { return DstLayout.forSized(8, 8); }

/// Returns a `DstLayout` for `i128` (size 16, align 16).
pub fn layoutOfI128(): DstLayout { return DstLayout.forSized(16, 16); }

/// Returns a `DstLayout` for `isize`.
pub fn layoutOfIsize(): DstLayout { return DstLayout.forSized(@sizeOf(isize), @alignOf(isize)); }

/// Returns a `DstLayout` for `[u8]` slice.
pub fn layoutOfU8Slice(): DstLayout { return DstLayout.forSlice(1, 1); }

/// Returns a `DstLayout` for `[u16]` slice.
pub fn layoutOfU16Slice(): DstLayout { return DstLayout.forSlice(2, 2); }

/// Returns a `DstLayout` for `[u32]` slice.
pub fn layoutOfU32Slice(): DstLayout { return DstLayout.forSlice(4, 4); }

/// Returns a `DstLayout` for `[u64]` slice.
pub fn layoutOfU64Slice(): DstLayout { return DstLayout.forSlice(8, 8); }

/// Returns a `DstLayout` for `[u128]` slice.
pub fn layoutOfU128Slice(): DstLayout { return DstLayout.forSlice(16, 16); }

/// Returns a `DstLayout` for `[i16]` slice.
pub fn layoutOfI16Slice(): DstLayout { return DstLayout.forSlice(2, 2); }

/// Returns a `DstLayout` for `[i32]` slice.
pub fn layoutOfI32Slice(): DstLayout { return DstLayout.forSlice(4, 4); }

/// Returns a `DstLayout` for `[i64]` slice.
pub fn layoutOfI64Slice(): DstLayout { return DstLayout.forSlice(8, 8); }

/// Returns a `DstLayout` for `[f32]` slice.
pub fn layoutOfF32Slice(): DstLayout { return DstLayout.forSlice(4, 4); }

/// Returns a `DstLayout` for `[f64]` slice.
pub fn layoutOfF64Slice(): DstLayout { return DstLayout.forSlice(8, 8); }

/// Returns a `DstLayout` for a fixed `[u8; n]` array, or `null` if `n > ISIZE_MAX`.
pub fn layoutOfU8Array(n: usize): DstLayout? {
    return DstLayout.ofU8().array(n);
}

/// Returns a `DstLayout` for a fixed `[u16; n]` array, or `null` on overflow.
pub fn layoutOfU16Array(n: usize): DstLayout? {
    return DstLayout.ofU16().array(n);
}

/// Returns a `DstLayout` for a fixed `[u32; n]` array, or `null` on overflow.
pub fn layoutOfU32Array(n: usize): DstLayout? {
    return DstLayout.ofU32().array(n);
}

/// Returns a `DstLayout` for a fixed `[u64; n]` array, or `null` on overflow.
pub fn layoutOfU64Array(n: usize): DstLayout? {
    return DstLayout.ofU64().array(n);
}

/// Returns `true` if `outer` can hold at least one instance of `inner` (by min size and alignment).
pub fn layoutCanContain(outer: DstLayout, inner: DstLayout): bool {
    if (outer.minSize() < inner.minSize()) { return false; }
    const ia = inner.alignBytes();
    if (ia <= 1) { return true; }
    return (outer.alignBytes() % ia) == 0;
}

/// Returns the trailing slice element stride of `layout` (`0` for sized types).
pub fn layoutElemStride(layout: DstLayout): usize {
    if (layout.isSized()) { return 0; }
    return layout.size_info.slice_dst.elem_size;
}

/// Returns the fixed prefix byte offset of `layout` (`sized_size` for sized types).
pub fn layoutPrefixOffset(layout: DstLayout): usize {
    if (layout.isSized()) { return layout.size_info.sized_size; }
    return layout.size_info.slice_dst.offset;
}

/// Computes the maximum number of trailing elements that fit in `available_bytes`.
pub fn layoutMaxElemsIn(layout: DstLayout, available_bytes: usize): usize {
    if (layout.isSized()) { return 0; }
    const off = layout.size_info.slice_dst.offset;
    const es = layout.size_info.slice_dst.elem_size;
    if (available_bytes < off || es == 0) { return 0; }
    const meta = layout.validateCastAndConvertMetadata(0, available_bytes, CastType.Prefix);
    if (!meta.ok) { return 0; }
    return meta.elems;
}

/// Returns `true` if `layout` requires alignment strictly greater than 1.
pub fn layoutRequiresAlignment(layout: DstLayout): bool {
    return layout.alignBytes() > 1;
}

/// Computes the byte padding needed after `prefix_size` to align a trailing slice element.
pub fn layoutTrailingPadding(prefix_size: usize, elem_align: usize): usize {
    if (elem_align <= 1) { return 0; }
    return paddingNeededFor(prefix_size, NonZeroUsize.newUnchecked(elem_align));
}
