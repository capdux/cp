// Source: crates.io/zerocopy (https://github.com/google/zerocopy)
// Extended layout builders, padding calculators, alignment/size proofs, and DST validation reports.
// Mirrors `zerocopy/src/layout.rs` (Part 2: composite layout computation and verification).

import {
    NonZeroUsize,
    ISIZE_MAX,
    USIZE_MAX,
    isPowerOfTwo,
    isAlignedTo,
    paddingNeededFor,
    roundDownToNextMultipleOfAlignment,
    roundUpToNextMultipleOfAlignment,
    maxNonZero,
    checkedAddUsize,
    checkedMulUsize,
} from "./util.cp";
import {
    DstLayout,
    SizeInfo,
    SizeInfoKind,
    TrailingSliceLayout,
    CastType,
    MetadataCastError,
    ValidatedCastMetadata,
} from "./layout.cp";
import { AlignmentError, SizeError, CastError } from "./error.cp";

const FEATURE_ALLOC: bool = true;
const FEATURE_STD: bool = true;

/// Memory representation attribute mirroring Rust `#[repr(...)]`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ReprKind {
    /// Standard C layout (`#[repr(C)]`).
    C,
    /// Transparent single-field layout (`#[repr(transparent)]`).
    Transparent,
    /// Packed layout with alignment 1 (`#[repr(packed)]`).
    Packed,
    /// Packed layout with explicit max alignment `N` (`#[repr(packed(N))]`).
    PackedN,
    /// Explicit minimum alignment (`#[repr(align(N))]`).
    AlignN,
    /// Rust default layout (`#[repr(Rust)]`).
    Rust,
}

/// Static proof that a source address satisfies a destination alignment requirement.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AlignmentProof {
    /// Verified memory address.
    pub addr: usize,
    /// Verified alignment in bytes.
    pub align_val: NonZeroUsize,

    /// Verifies alignment of `addr` for `layout` and produces a proof or `AlignmentError`.
    pub static fn verify(addr: usize, src_len: usize, layout: DstLayout): AlignmentProof? {
        if (isAlignedTo(addr, layout.alignBytes())) {
            return AlignmentProof { addr: addr, align_val: layout.alignment() };
        }
        return null;
    }

    /// Returns `true` if this proof also satisfies a weaker or equal alignment `other_align`.
    pub fn impliesAlign(other_align: usize): bool {
        if (other_align <= 1) { return true; }
        return (_.align_val.get() % other_align) == 0;
    }
}

/// Static proof that a byte slice length satisfies a destination `DstLayout`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SizeProof {
    /// Total verified byte length.
    pub byte_len: usize,
    /// Number of trailing slice elements (0 for sized types).
    pub elem_count: usize,
    /// Split index for prefix/suffix operations.
    pub split_at: usize,

    /// Verifies exact size fit for `layout`.
    pub static fn verifyExact(byte_len: usize, layout: DstLayout): SizeProof? {
        const res = layout.validateExactCast(byte_len);
        if (!res.ok) { return null; }
        return SizeProof {
            byte_len: res.total_size,
            elem_count: res.elems,
            split_at: res.split_at,
        };
    }

    /// Verifies prefix or suffix size fit for `layout`.
    pub static fn verifySplit(
        addr: usize,
        byte_len: usize,
        layout: DstLayout,
        cast_type: CastType,
    ): SizeProof? {
        const res = layout.validateCastAndConvertMetadata(addr, byte_len, cast_type);
        if (!res.ok) { return null; }
        return SizeProof {
            byte_len: res.total_size,
            elem_count: res.elems,
            split_at: res.split_at,
        };
    }
}

/// Combined alignment + size validation report for diagnostic tooling and casts.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LayoutValidationReport {
    /// Whether both alignment and size checks passed.
    pub valid: bool,
    /// Computed trailing element count (0 for sized types).
    pub elems: usize,
    /// Computed byte split offset.
    pub split_at: usize,
    /// Consumed byte size of the destination object.
    pub consumed_bytes: usize,
    /// Remaining leftover bytes in the source buffer.
    pub leftover_bytes: usize,
    /// Alignment error if alignment failed.
    pub align_err: AlignmentError?,
    /// Size error if size validation failed.
    pub size_err: SizeError?,

    /// Validates an exact cast of `(addr, byte_len)` to `layout`.
    pub static fn validateExact(
        addr: usize,
        byte_len: usize,
        layout: DstLayout,
        dst_name: string,
    ): LayoutValidationReport {
        if (!isAlignedTo(addr, layout.alignBytes())) {
            return LayoutValidationReport {
                valid: false,
                elems: 0,
                split_at: 0,
                consumed_bytes: 0,
                leftover_bytes: byte_len,
                align_err: AlignmentError.withDst(addr, byte_len, layout.alignBytes(), layout.minSize(), dst_name),
                size_err: null,
            };
        }
        const meta = layout.validateExactCast(byte_len);
        if (!meta.ok) {
            return LayoutValidationReport {
                valid: false,
                elems: 0,
                split_at: 0,
                consumed_bytes: 0,
                leftover_bytes: byte_len,
                align_err: null,
                size_err: layout.makeSizeError(byte_len, true, dst_name),
            };
        }
        return LayoutValidationReport {
            valid: true,
            elems: meta.elems,
            split_at: meta.split_at,
            consumed_bytes: meta.total_size,
            leftover_bytes: byte_len - meta.total_size,
            align_err: null,
            size_err: null,
        };
    }

    /// Validates a prefix or suffix cast of `(addr, byte_len)` to `layout`.
    pub static fn validateSplit(
        addr: usize,
        byte_len: usize,
        layout: DstLayout,
        cast_type: CastType,
        dst_name: string,
    ): LayoutValidationReport {
        if (cast_type == CastType.Prefix && !isAlignedTo(addr, layout.alignBytes())) {
            return LayoutValidationReport {
                valid: false,
                elems: 0,
                split_at: 0,
                consumed_bytes: 0,
                leftover_bytes: byte_len,
                align_err: AlignmentError.withDst(addr, byte_len, layout.alignBytes(), layout.minSize(), dst_name),
                size_err: null,
            };
        }
        const meta = layout.validateCastAndConvertMetadata(addr, byte_len, cast_type);
        if (!meta.ok) {
            return LayoutValidationReport {
                valid: false,
                elems: 0,
                split_at: 0,
                consumed_bytes: 0,
                leftover_bytes: byte_len,
                align_err: null,
                size_err: layout.makeSizeError(byte_len, false, dst_name),
            };
        }
        return LayoutValidationReport {
            valid: true,
            elems: meta.elems,
            split_at: meta.split_at,
            consumed_bytes: meta.total_size,
            leftover_bytes: byte_len - meta.total_size,
            align_err: null,
            size_err: null,
        };
    }

    /// Converts a failed validation report into a `CastError`, or returns `null` if valid.
    pub fn toCastError(): CastError? {
        if (_.valid) { return null; }
        if (ae := _.align_err) {
            return CastError.Alignment { err: ae };
        }
        if (se := _.size_err) {
            return CastError.Size { err: se };
        }
        return CastError.Size { err: SizeError.new(0, 0) };
    }
}

/// Incremental builder for `#[repr(C)]` and `#[repr(packed)]` struct layouts.
///
/// Tracks running offset, max alignment, total interior padding bytes, and
/// trailing DST state so `IntoBytes` padding-freeness checks can be evaluated
/// deterministically.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct StructLayoutBuilder {
    /// Current accumulated layout.
    pub current: DstLayout,
    /// Representation mode (`C`, `Packed`, `PackedN`, `Transparent`).
    pub repr: ReprKind,
    /// Packed alignment cap when `repr == ReprKind.PackedN`.
    pub packed_align: usize,
    /// Total interior padding bytes inserted between fields so far.
    pub interior_padding: usize,
    /// Total sum of raw field sizes added so far.
    pub sum_field_sizes: usize,
    /// Number of fields added.
    pub field_count: usize,
    /// Whether any field addition overflowed or violated DST-must-be-last.
    pub failed: bool,

    /// Starts a new `#[repr(C)]` struct layout builder.
    pub static fn reprC(): StructLayoutBuilder {
        return StructLayoutBuilder {
            current: DstLayout.unit(),
            repr: ReprKind.C,
            packed_align: 0,
            interior_padding: 0,
            sum_field_sizes: 0,
            field_count: 0,
            failed: false,
        };
    }

    /// Starts a new `#[repr(packed)]` struct layout builder.
    pub static fn reprPacked(): StructLayoutBuilder {
        return StructLayoutBuilder {
            current: DstLayout.unit(),
            repr: ReprKind.Packed,
            packed_align: 1,
            interior_padding: 0,
            sum_field_sizes: 0,
            field_count: 0,
            failed: false,
        };
    }

    /// Starts a new `#[repr(packed(N))]` struct layout builder.
    pub static fn reprPackedN(max_align: usize): StructLayoutBuilder {
        const cap = if (max_align == 0) 1 else max_align;
        return StructLayoutBuilder {
            current: DstLayout.unit(),
            repr: ReprKind.PackedN,
            packed_align: cap,
            interior_padding: 0,
            sum_field_sizes: 0,
            field_count: 0,
            failed: false,
        };
    }

    /// Starts a new `#[repr(transparent)]` struct layout builder.
    pub static fn reprTransparent(): StructLayoutBuilder {
        return StructLayoutBuilder {
            current: DstLayout.unit(),
            repr: ReprKind.Transparent,
            packed_align: 0,
            interior_padding: 0,
            sum_field_sizes: 0,
            field_count: 0,
            failed: false,
        };
    }

    /// Appends a field with `field_layout` and returns the byte offset of that field,
    /// or `null` if the struct already ended with a DST or overflowed.
    pub fn addField(*_, field_layout: DstLayout): usize? {
        if (_.failed || !_.current.isSized()) {
            _.failed = true;
            return null;
        }
        let eff_align_bytes = field_layout.alignBytes();
        if (_.repr == ReprKind.Packed) {
            eff_align_bytes = 1;
        } else if (_.repr == ReprKind.PackedN && eff_align_bytes > _.packed_align) {
            eff_align_bytes = _.packed_align;
        }
        const eff_align = NonZeroUsize.newUnchecked(eff_align_bytes);
        const cur_size = _.current.size_info.sized_size;
        const pad = paddingNeededFor(cur_size, eff_align);
        const offset_opt = checkedAddUsize(cur_size, pad);
        if (field_off := offset_opt) {
            const eff_layout = DstLayout.new(eff_align, field_layout.size_info);
            const next_opt = if (_.repr == ReprKind.Packed) _.current.extendPacked(eff_layout) else _.current.extend(eff_layout);
            if (next_layout := next_opt) {
                _.current = next_layout;
                _.interior_padding = _.interior_padding + pad;
                if (field_layout.isSized()) {
                    _.sum_field_sizes = _.sum_field_sizes + field_layout.size_info.sized_size;
                } else {
                    _.sum_field_sizes = _.sum_field_sizes + field_layout.size_info.slice_dst.offset;
                }
                _.field_count = _.field_count + 1;
                return field_off;
            }
        }
        _.failed = true;
        return null;
    }

    /// Applies an explicit `#[repr(align(N))]` constraint to the struct.
    pub fn withMinAlign(*_, min_align: usize) {
        if (min_align > 1) {
            _.current = _.current.alignTo(NonZeroUsize.newUnchecked(min_align));
        }
    }

    /// Finalizes the struct layout by padding the tail to a multiple of struct alignment.
    pub fn finish(): DstLayout? {
        if (_.failed) { return null; }
        return _.current.padToAlign();
    }

    /// Computes trailing padding bytes added at the end of a sized struct.
    pub fn trailingPadding(): usize {
        if (_.failed || !_.current.isSized()) { return 0; }
        return paddingNeededFor(_.current.size_info.sized_size, _.current.alignment());
    }

    /// Returns total padding bytes (interior + trailing) for a sized struct.
    pub fn totalPadding(): usize {
        return _.interior_padding + _.trailingPadding();
    }

    /// Returns `true` if the finalized struct has zero padding bytes (required for `IntoBytes`).
    pub fn isPaddingFree(): bool {
        if (_.failed) { return false; }
        return _.totalPadding() == 0;
    }
}

/// Incremental builder for `#[repr(C)]` union layouts.
///
/// A union has size equal to the padded maximum of its variant sizes, and alignment
/// equal to the maximum of its variant alignments. A union is padding-free iff every
/// variant has the exact same size as the finalized union.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UnionLayoutBuilder {
    /// Maximum variant size observed so far.
    pub max_size: usize,
    /// Minimum variant size observed so far.
    pub min_size: usize,
    /// Maximum alignment observed so far.
    pub max_align: NonZeroUsize,
    /// Number of variants added.
    pub variant_count: usize,

    /// Starts an empty union layout builder.
    pub static fn new(): UnionLayoutBuilder {
        return UnionLayoutBuilder {
            max_size: 0,
            min_size: USIZE_MAX,
            max_align: NonZeroUsize.min(),
            variant_count: 0,
        };
    }

    /// Adds a sized variant layout to the union.
    pub fn addVariant(*_, variant_layout: DstLayout): bool {
        if (!variant_layout.isSized()) { return false; }
        const sz = variant_layout.size_info.sized_size;
        if (sz > _.max_size) { _.max_size = sz; }
        if (sz < _.min_size) { _.min_size = sz; }
        _.max_align = maxNonZero(_.max_align, variant_layout.alignment());
        _.variant_count = _.variant_count + 1;
        return true;
    }

    /// Finalizes the union layout.
    pub fn finish(): DstLayout? {
        const raw = DstLayout.forSized(_.max_size, _.max_align.get());
        return raw.padToAlign();
    }

    /// Returns `true` if the union has no padding in any variant.
    pub fn isPaddingFree(): bool {
        if (_.variant_count == 0) { return true; }
        const fin = _.finish();
        if (f := fin) {
            return _.min_size == f.size_info.sized_size && _.max_size == f.size_info.sized_size;
        }
        return false;
    }
}

/// Incremental builder for C-like and tagged `#[repr(u8/u16/u32/u64/C)]` enum layouts.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EnumLayoutBuilder {
    /// Layout of the discriminant tag.
    pub tag_layout: DstLayout,
    /// Maximum payload size across all variants.
    pub max_payload_size: usize,
    /// Minimum payload size across all variants.
    pub min_payload_size: usize,
    /// Maximum alignment across tag and all variant payloads.
    pub max_align: NonZeroUsize,
    /// Number of variants registered.
    pub variant_count: usize,
    /// Whether any variant had internal padding.
    pub any_variant_has_padding: bool,

    /// Starts a new enum layout builder with the given tag layout (e.g. `DstLayout.ofU8()`).
    pub static fn withTag(tag_layout: DstLayout): EnumLayoutBuilder {
        return EnumLayoutBuilder {
            tag_layout: tag_layout,
            max_payload_size: 0,
            min_payload_size: USIZE_MAX,
            max_align: tag_layout.alignment(),
            variant_count: 0,
            any_variant_has_padding: false,
        };
    }

    /// Registers a unit variant (payload size 0, align 1).
    pub fn addUnitVariant(*_) {
        if (0 < _.min_payload_size) { _.min_payload_size = 0; }
        _.variant_count = _.variant_count + 1;
    }

    /// Registers a variant with `payload_layout` and whether the payload itself has padding.
    pub fn addVariant(*_, payload_layout: DstLayout, payload_has_padding: bool): bool {
        if (!payload_layout.isSized()) { return false; }
        const sz = payload_layout.size_info.sized_size;
        if (sz > _.max_payload_size) { _.max_payload_size = sz; }
        if (sz < _.min_payload_size) { _.min_payload_size = sz; }
        _.max_align = maxNonZero(_.max_align, payload_layout.alignment());
        if (payload_has_padding) { _.any_variant_has_padding = true; }
        _.variant_count = _.variant_count + 1;
        return true;
    }

    /// Computes the finalized enum layout (`tag` followed by aligned max payload).
    pub fn finish(): DstLayout? {
        if (_.variant_count == 0) {
            return DstLayout.unit();
        }
        if (_.max_payload_size == 0) {
            return _.tag_layout.padToAlign();
        }
        const payload_max = DstLayout.forSized(_.max_payload_size, _.max_align.get());
        const combined = _.tag_layout.extend(payload_max);
        if (c := combined) {
            return c.padToAlign();
        }
        return null;
    }

    /// Returns `true` if every variant fills the entire enum footprint with zero padding.
    pub fn isPaddingFree(): bool {
        if (_.any_variant_has_padding) { return false; }
        if (_.variant_count == 0) { return true; }
        if (_.max_payload_size == 0) { return true; }
        if (_.min_payload_size != _.max_payload_size) { return false; }
        const fin = _.finish();
        if (f := fin) {
            const expected = _.tag_layout.size_info.sized_size + _.max_payload_size;
            return f.size_info.sized_size == expected;
        }
        return false;
    }
}

/// Computes the split layout offsets for splitting a `SliceDst` at element index `mid`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SplitLayout {
    /// Byte length of the left half (prefix + `mid` elements, rounded to alignment).
    pub left_bytes: usize,
    /// Byte offset where the right half (remaining elements) starts.
    pub right_offset: usize,
    /// Number of elements in the left half.
    pub left_elems: usize,
    /// Number of elements in the right half.
    pub right_elems: usize,

    /// Computes a `SplitLayout` for a slice DST with `total_elems` split at `mid`.
    pub static fn compute(layout: DstLayout, total_elems: usize, mid: usize): SplitLayout? {
        if (!layout.isSliceDst() || mid > total_elems) {
            return null;
        }
        const off = layout.size_info.slice_dst.offset;
        const es = layout.size_info.slice_dst.elem_size;
        const left_raw = checkedMulUsize(mid, es);
        if (lr := left_raw) {
            const left_end = checkedAddUsize(off, lr);
            if (le := left_end) {
                return SplitLayout {
                    left_bytes: le,
                    right_offset: le,
                    left_elems: mid,
                    right_elems: total_elems - mid,
                };
            }
        }
        return null;
    }
}

/// Computes whether a `#[repr(C)]` struct of two fields has interior or trailing padding.
pub fn reprCTwoFieldsHasPadding(a: DstLayout, b: DstLayout): bool {
    let builder = StructLayoutBuilder.reprC();
    const o1 = builder.addField(a);
    const o2 = builder.addField(b);
    if (o1 == null || o2 == null) { return true; }
    return !builder.isPaddingFree();
}

/// Computes whether a `#[repr(C)]` struct of three fields has interior or trailing padding.
pub fn reprCThreeFieldsHasPadding(a: DstLayout, b: DstLayout, c: DstLayout): bool {
    let builder = StructLayoutBuilder.reprC();
    const o1 = builder.addField(a);
    const o2 = builder.addField(b);
    const o3 = builder.addField(c);
    if (o1 == null || o2 == null || o3 == null) { return true; }
    return !builder.isPaddingFree();
}

/// Feature-gated helper verifying extended layout diagnostics.
@cfg(FEATURE_STD)
pub fn layoutExtStdEnabled(): bool {
    return true;
}

/// Feature-gated helper verifying allocator-backed layout checks.
@cfg(FEATURE_ALLOC)
pub fn layoutExtAllocEnabled(): bool {
    return true;
}

// ============================================================================
// Extended Layout Verification, Tuple/Array Calculators, and Symmetry Checks
// ============================================================================

/// Result of comparing two `DstLayout` instances for layout compatibility.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LayoutDiff {
    pub align_matches: bool,
    pub size_matches: bool,
    pub kind_matches: bool,
    pub src_align: usize,
    pub dst_align: usize,
    pub src_min_size: usize,
    pub dst_min_size: usize,

    pub static fn compare(src: DstLayout, dst: DstLayout): LayoutDiff {
        return LayoutDiff {
            align_matches: src.alignBytes() == dst.alignBytes(),
            size_matches: src.minSize() == dst.minSize(),
            kind_matches: src.isSized() == dst.isSized(),
            src_align: src.alignBytes(),
            dst_align: dst.alignBytes(),
            src_min_size: src.minSize(),
            dst_min_size: dst.minSize(),
        };
    }

    pub fn isIdentical(): bool {
        return _.align_matches && _.size_matches && _.kind_matches;
    }

    pub fn isAlignCompatible(): bool {
        if (_.dst_align <= 1) { return true; }
        return (_.src_align % _.dst_align) == 0;
    }
}

/// Computes the `#[repr(C)]` layout of a 2-element tuple `(A, B)`.
pub fn tuple2Layout(a: DstLayout, b: DstLayout): DstLayout? {
    let builder = StructLayoutBuilder.reprC();
    if (builder.addField(a) == null) { return null; }
    if (builder.addField(b) == null) { return null; }
    return builder.finish();
}

/// Computes the `#[repr(C)]` layout of a 3-element tuple `(A, B, C)`.
pub fn tuple3Layout(a: DstLayout, b: DstLayout, c: DstLayout): DstLayout? {
    let builder = StructLayoutBuilder.reprC();
    if (builder.addField(a) == null) { return null; }
    if (builder.addField(b) == null) { return null; }
    if (builder.addField(c) == null) { return null; }
    return builder.finish();
}

/// Computes the `#[repr(C)]` layout of a 4-element tuple `(A, B, C, D)`.
pub fn tuple4Layout(a: DstLayout, b: DstLayout, c: DstLayout, d: DstLayout): DstLayout? {
    let builder = StructLayoutBuilder.reprC();
    if (builder.addField(a) == null) { return null; }
    if (builder.addField(b) == null) { return null; }
    if (builder.addField(c) == null) { return null; }
    if (builder.addField(d) == null) { return null; }
    return builder.finish();
}

/// Verifies prefix/suffix cast symmetry for a `DstLayout` on a buffer of `buf_len` bytes
/// at an aligned address `addr`.
pub fn checkPrefixSuffixSymmetry(layout: DstLayout, addr: usize, buf_len: usize): bool {
    const p = layout.validateCastAndConvertMetadata(addr, buf_len, CastType.Prefix);
    const s = layout.validateCastAndConvertMetadata(addr, buf_len, CastType.Suffix);
    if (!p.ok && !s.ok) { return true; }
    if (p.ok && s.ok) {
        return p.total_size == s.total_size && p.elems == s.elems;
    }
    return false;
}

/// Verifies round-trip consistency between `sizeForElems(n)` and `validateExactCast(sz)`.
pub fn checkMetadataRoundTrip(layout: DstLayout, elems: usize): bool {
    const sz_opt = layout.sizeForElems(elems);
    if (sz := sz_opt) {
        const meta = layout.validateExactCast(sz);
        if (!meta.ok) { return false; }
        if (layout.isSized()) { return meta.total_size == sz; }
        if (layout.size_info.slice_dst.elem_size == 0) { return meta.total_size == sz; }
        return meta.elems == elems && meta.total_size == sz;
    }
    return false;
}
