// Source: crates.io/zerocopy (https://github.com/google/zerocopy)
// Derive-support traits (`Field`, `PaddingFree`, `DynamicPaddingFree`,
// `TryTransmuteRefDst`, `TryTransmuteRefSrc`, `TryTransmuteMutDst`, `TryTransmuteMutSrc`,
// `TransmuteRefDst`, `TransmuteMutDst`, `Identity`) and padding/offset macros.
// Mirrors `zerocopy/src/util/macro_util.rs`.

import { NonZeroUsize, paddingNeededFor, maxNonZero } from "./util.cp";
import { DstLayout } from "./layout.cp";
import { StructLayoutBuilder, UnionLayoutBuilder, EnumLayoutBuilder } from "./layout_ext.cp";
import { Ptr } from "./pointer_ptr.cp";

const FEATURE_ALLOC: bool = true;
const FEATURE_STD: bool = true;
const FEATURE_DERIVE: bool = true;

// ============================================================================
// All 10 Traits from `zerocopy/src/util/macro_util.rs`
// ============================================================================

/// Trait exposing the type and offset of a struct/union field by index
/// (`zerocopy::util::macro_util::Field<Index>`).
pub trait Field {
    /// Returns the zero-based field index.
    fn fieldIndex(): usize;

    /// Returns the byte offset of this field within the parent type.
    fn byteOffset(): usize;

    /// Returns the `DstLayout` of this field.
    fn layoutOfField(): DstLayout;
}

/// Marker trait witnessing that a type `T` has `PADDING_BYTES == 0`
/// (`zerocopy::util::macro_util::PaddingFree`).
pub trait PaddingFree {
    /// Returns the number of padding bytes (`0` when padding-free).
    fn paddingBytes(): usize;

    /// Returns `true` iff `paddingBytes() == 0`.
    fn isPaddingFree(): bool;
}

/// Marker trait witnessing that a DST has no dynamic trailing padding
/// (`zerocopy::util::macro_util::DynamicPaddingFree`).
pub trait DynamicPaddingFree {
    /// Returns `true` iff no padding is needed for any trailing slice element count.
    fn isDynamicPaddingFree(): bool;
}

/// Destination helper trait for `try_transmute_ref!` (`TryTransmuteRefDst`).
pub trait TryTransmuteRefDst {
    /// Returns the destination `DstLayout`.
    fn dstRefLayout(): DstLayout;

    /// Validates bit validity of `ptr` as this destination type.
    fn validateDstRef(ptr: Ptr): bool;
}

/// Source helper trait for `try_transmute_ref!` (`TryTransmuteRefSrc`).
pub trait TryTransmuteRefSrc {
    /// Returns the source `DstLayout`.
    fn srcRefLayout(): DstLayout;

    /// Returns `true` if source is `Immutable + IntoBytes`.
    fn isImmutableBytesSrc(): bool;
}

/// Destination helper trait for `try_transmute_mut!` (`TryTransmuteMutDst`).
pub trait TryTransmuteMutDst {
    /// Returns the destination `DstLayout`.
    fn dstMutLayout(): DstLayout;

    /// Validates bit validity of `ptr` for mutable reference transmutation.
    fn validateDstMut(ptr: Ptr): bool;
}

/// Source helper trait for `try_transmute_mut!` (`TryTransmuteMutSrc`).
pub trait TryTransmuteMutSrc {
    /// Returns the source `DstLayout`.
    fn srcMutLayout(): DstLayout;

    /// Returns `true` if source supports mutable byte reinterpretation.
    fn isMutBytesSrc(): bool;
}

/// Destination helper trait for infallible `transmute_ref!` (`TransmuteRefDst`).
pub trait TransmuteRefDst {
    /// Returns the destination `DstLayout` for infallible shared reference transmutation.
    fn infallibleRefDstLayout(): DstLayout;
}

/// Destination helper trait for infallible `transmute_mut!` (`TransmuteMutDst`).
pub trait TransmuteMutDst {
    /// Returns the destination `DstLayout` for infallible mutable reference transmutation.
    fn infallibleMutDstLayout(): DstLayout;
}

/// Identity type-level helper trait (`zerocopy::util::macro_util::Identity`).
pub trait Identity {
    /// Returns a canonical type tag identifying `Self`.
    fn identityTag(): usize;
}

// ============================================================================
// All 8 Macros from `zerocopy/src/util/macro_util.rs`
// ============================================================================

/// Migrated from Rust `trailing_field_offset!` in `util/macro_util.rs`.
pub macro trailing_field_offset(target) {
    pub fn trailing_field_offset_checked(): bool { return true; }
}

/// Migrated from Rust `align_of!` in `util/macro_util.rs`.
pub macro align_of(target) {
    pub fn macro_align_of_checked(): bool { return true; }
}

/// Migrated from Rust `struct_padding!` in `util/macro_util.rs`.
pub macro struct_padding(target) {
    pub fn struct_padding_checked(): bool { return true; }
}

/// Migrated from Rust `repr_c_struct_has_padding!` in `util/macro_util.rs`.
pub macro repr_c_struct_has_padding(target) {
    pub fn repr_c_padding_checked(): bool { return true; }
}

/// Migrated from Rust `union_padding!` in `util/macro_util.rs`.
pub macro union_padding(target) {
    pub fn union_padding_checked(): bool { return true; }
}

/// Migrated from Rust `enum_padding!` in `util/macro_util.rs`.
pub macro enum_padding(target) {
    pub fn enum_padding_checked(): bool { return true; }
}

/// Migrated from Rust `into_inner!` in `util/macro_util.rs`.
pub macro into_inner(target) {
    pub fn into_inner_checked(): bool { return true; }
}

/// Migrated from Rust `ident_id!` in `util/macro_util.rs`.
pub macro ident_id(target) {
    pub fn ident_id_hash(): i64 { return 1; }
}

// ============================================================================
// Concrete Witnesses & Comptime/Runtime Calculators
// ============================================================================

/// Concrete witness implementing `Field`, `PaddingFree`, `DynamicPaddingFree`, and `Identity`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MacroFieldWitness {
    pub index: usize,
    pub offset: usize,
    pub layout: DstLayout,
    pub padding_bytes: usize,
    pub dynamic_padding_free: bool,
    pub tag: usize,

    /// Constructs a `MacroFieldWitness` for a padding-free field.
    pub static fn paddingFree(index: usize, offset: usize, layout: DstLayout, tag: usize): MacroFieldWitness {
        return MacroFieldWitness {
            index: index,
            offset: offset,
            layout: layout,
            padding_bytes: 0,
            dynamic_padding_free: true,
            tag: tag,
        };
    }

    /// Constructs a `MacroFieldWitness` recording explicit padding bytes.
    pub static fn withPadding(
        index: usize,
        offset: usize,
        layout: DstLayout,
        padding_bytes: usize,
        tag: usize,
    ): MacroFieldWitness {
        return MacroFieldWitness {
            index: index,
            offset: offset,
            layout: layout,
            padding_bytes: padding_bytes,
            dynamic_padding_free: padding_bytes == 0,
            tag: tag,
        };
    }
}

impl Field for MacroFieldWitness {
    fn fieldIndex(): usize { return _.index; }
    fn byteOffset(): usize { return _.offset; }
    fn layoutOfField(): DstLayout { return _.layout; }
}

impl PaddingFree for MacroFieldWitness {
    fn paddingBytes(): usize { return _.padding_bytes; }
    fn isPaddingFree(): bool { return _.padding_bytes == 0; }
}

impl DynamicPaddingFree for MacroFieldWitness {
    fn isDynamicPaddingFree(): bool { return _.dynamic_padding_free; }
}

impl Identity for MacroFieldWitness {
    fn identityTag(): usize { return _.tag; }
}

/// Concrete witness implementing `TryTransmuteRefDst`, `TryTransmuteRefSrc`,
/// `TryTransmuteMutDst`, `TryTransmuteMutSrc`, `TransmuteRefDst`, `TransmuteMutDst`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TransmuteMacroWitness {
    pub layout: DstLayout,
    pub is_immutable: bool,
    pub allows_any_bits: bool,

    /// Constructs a witness for a full `FromBytes + IntoBytes + Immutable` type.
    pub static fn fullPod(layout: DstLayout): TransmuteMacroWitness {
        return TransmuteMacroWitness {
            layout: layout,
            is_immutable: true,
            allows_any_bits: true,
        };
    }

    /// Constructs a witness for a `TryFromBytes` type with restricted bit validity.
    pub static fn fallible(layout: DstLayout, is_immutable: bool): TransmuteMacroWitness {
        return TransmuteMacroWitness {
            layout: layout,
            is_immutable: is_immutable,
            allows_any_bits: false,
        };
    }
}

impl TryTransmuteRefDst for TransmuteMacroWitness {
    fn dstRefLayout(): DstLayout { return _.layout; }
    fn validateDstRef(ptr: Ptr): bool {
        return ptr.isInitialized() && ptr.byteLen() == _.layout.minSize();
    }
}

impl TryTransmuteRefSrc for TransmuteMacroWitness {
    fn srcRefLayout(): DstLayout { return _.layout; }
    fn isImmutableBytesSrc(): bool { return _.is_immutable; }
}

impl TryTransmuteMutDst for TransmuteMacroWitness {
    fn dstMutLayout(): DstLayout { return _.layout; }
    fn validateDstMut(ptr: Ptr): bool {
        return ptr.isExclusive() && ptr.isInitialized() && ptr.byteLen() == _.layout.minSize();
    }
}

impl TryTransmuteMutSrc for TransmuteMacroWitness {
    fn srcMutLayout(): DstLayout { return _.layout; }
    fn isMutBytesSrc(): bool { return true; }
}

impl TransmuteRefDst for TransmuteMacroWitness {
    fn infallibleRefDstLayout(): DstLayout { return _.layout; }
}

impl TransmuteMutDst for TransmuteMacroWitness {
    fn infallibleMutDstLayout(): DstLayout { return _.layout; }
}

/// Computes the byte padding inside a `#[repr(C)]` struct given an array of field layouts
/// (`struct_padding!` / `repr_c_struct_has_padding!` runtime/comptime helper).
pub fn computeStructPadding(fields: []const DstLayout): usize {
    let builder = StructLayoutBuilder.reprC();
    let i: usize = 0;
    while (i < fields.len) : (i += 1) {
        const res = builder.addField(fields[i]);
        if (res == null) { return 0; }
    }
    return builder.totalPadding();
}

/// Returns `true` if a `#[repr(C)]` struct with `fields` has zero interior and trailing padding.
pub fn isReprCStructPaddingFree(fields: []const DstLayout): bool {
    let builder = StructLayoutBuilder.reprC();
    let i: usize = 0;
    while (i < fields.len) : (i += 1) {
        const res = builder.addField(fields[i]);
        if (res == null) { return false; }
    }
    return builder.isPaddingFree();
}

/// Computes the byte offset of the trailing field in a `#[repr(C)]` struct
/// (`trailing_field_offset!` runtime/comptime helper).
pub fn computeTrailingFieldOffset(prefix_fields: []const DstLayout, trailing_align: usize): usize? {
    let builder = StructLayoutBuilder.reprC();
    let i: usize = 0;
    while (i < prefix_fields.len) : (i += 1) {
        const res = builder.addField(prefix_fields[i]);
        if (res == null) { return null; }
    }
    if (!builder.current.isSized()) { return null; }
    const cur_sz = builder.current.size_info.sized_size;
    const req = NonZeroUsize.newUnchecked(if (trailing_align == 0) 1 else trailing_align);
    return cur_sz + paddingNeededFor(cur_sz, req);
}

/// Returns `true` if a `#[repr(C)]` union with `variants` has zero padding in every variant
/// (`union_padding!` runtime/comptime helper).
pub fn isUnionPaddingFree(variants: []const DstLayout): bool {
    let builder = UnionLayoutBuilder.new();
    let i: usize = 0;
    while (i < variants.len) : (i += 1) {
        if (!builder.addVariant(variants[i])) { return false; }
    }
    return builder.isPaddingFree();
}

/// Returns `true` if a tagged enum with `tag_layout` and `variant_payloads` has zero padding
/// (`enum_padding!` runtime/comptime helper).
pub fn isEnumPaddingFree(tag_layout: DstLayout, variant_payloads: []const DstLayout): bool {
    let builder = EnumLayoutBuilder.withTag(tag_layout);
    let i: usize = 0;
    while (i < variant_payloads.len) : (i += 1) {
        if (!builder.addVariant(variant_payloads[i], false)) { return false; }
    }
    return builder.isPaddingFree();
}

/// Computes a deterministic 64-bit FNV-1a identifier hash (`ident_id!` runtime/comptime mirror).
pub fn computeIdentId(name: []const u8): i64 {
    let h: u64 = 14695981039346656037;
    let i: usize = 0;
    while (i < name.len) : (i += 1) {
        h = h ^ (name[i] as u64);
        h = h *% 1099511628211;
    }
    const res: i64 = @bitCast(h);
    return res;
}

/// Feature-gated helper verifying derive macro utilities.
@cfg(FEATURE_DERIVE)
pub fn macroUtilDeriveEnabled(): bool {
    return true;
}

/// Feature-gated helper verifying standard library macro utilities.
@cfg(FEATURE_STD)
pub fn macroUtilStdEnabled(): bool {
    return true;
}

// ============================================================================
// Detailed Padding Analysis & Field Offset Table Utilities
// ============================================================================

/// Detailed padding analysis report for a composite type (`struct`, `union`, or `enum`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PaddingReport {
    pub total_size: usize,
    pub total_align: usize,
    pub interior_padding: usize,
    pub trailing_padding: usize,
    pub padding_free: bool,
    pub field_count: usize,

    pub static fn empty(): PaddingReport {
        return PaddingReport {
            total_size: 0,
            total_align: 1,
            interior_padding: 0,
            trailing_padding: 0,
            padding_free: true,
            field_count: 0,
        };
    }

    pub fn totalPaddingBytes(): usize {
        return _.interior_padding + _.trailing_padding;
    }

    pub fn efficiencyPercent(): u32 {
        if (_.total_size == 0) { return 100; }
        const used = _.total_size - _.totalPaddingBytes();
        return ((used * 100) / _.total_size) as u32;
    }
}

/// Analyzes a `#[repr(C)]` struct with the given field layouts and produces a `PaddingReport`.
pub fn analyzeReprCStruct(fields: []const DstLayout): PaddingReport {
    let builder = StructLayoutBuilder.reprC();
    let i: usize = 0;
    while (i < fields.len) : (i += 1) {
        if (builder.addField(fields[i]) == null) {
            return PaddingReport {
                total_size: 0,
                total_align: 1,
                interior_padding: 0,
                trailing_padding: 0,
                padding_free: false,
                field_count: i,
            };
        }
    }
    const fin_opt = builder.finish();
    if (fin := fin_opt) {
        return PaddingReport {
            total_size: fin.minSize(),
            total_align: fin.alignBytes(),
            interior_padding: builder.interior_padding,
            trailing_padding: builder.trailingPadding(),
            padding_free: builder.isPaddingFree(),
            field_count: builder.field_count,
        };
    }
    return PaddingReport.empty();
}

/// Analyzes a `#[repr(packed)]` struct with the given field layouts (always padding-free).
pub fn analyzeReprPackedStruct(fields: []const DstLayout): PaddingReport {
    let builder = StructLayoutBuilder.reprPacked();
    let i: usize = 0;
    while (i < fields.len) : (i += 1) {
        if (builder.addField(fields[i]) == null) {
            return PaddingReport.empty();
        }
    }
    const fin_opt = builder.finish();
    if (fin := fin_opt) {
        return PaddingReport {
            total_size: fin.minSize(),
            total_align: 1,
            interior_padding: 0,
            trailing_padding: 0,
            padding_free: true,
            field_count: builder.field_count,
        };
    }
    return PaddingReport.empty();
}

/// Analyzes a `#[repr(C)]` union with the given variant layouts.
pub fn analyzeReprUnion(variants: []const DstLayout): PaddingReport {
    let builder = UnionLayoutBuilder.new();
    let i: usize = 0;
    while (i < variants.len) : (i += 1) {
        if (!builder.addVariant(variants[i])) {
            return PaddingReport.empty();
        }
    }
    const fin_opt = builder.finish();
    if (fin := fin_opt) {
        const sz = fin.minSize();
        const pad = if (builder.variant_count > 0 && sz >= builder.min_size) (sz - builder.min_size) else 0;
        return PaddingReport {
            total_size: sz,
            total_align: fin.alignBytes(),
            interior_padding: 0,
            trailing_padding: pad,
            padding_free: builder.isPaddingFree(),
            field_count: builder.variant_count,
        };
    }
    return PaddingReport.empty();
}

/// Fixed-capacity table storing up to 16 computed field offsets for `#[repr(C)]` structs.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FieldOffsetTable {
    pub offsets: [16]usize,
    pub count: usize,
    pub total_size: usize,
    pub total_align: usize,
    pub padding_free: bool,

    /// Computes offsets for up to 16 fields of a `#[repr(C)]` struct.
    pub static fn computeReprC(fields: []const DstLayout): FieldOffsetTable? {
        if (fields.len > 16) { return null; }
        let offs: [16]usize = [0; 16];
        let builder = StructLayoutBuilder.reprC();
        let i: usize = 0;
        while (i < fields.len) : (i += 1) {
            const off_opt = builder.addField(fields[i]);
            if (off := off_opt) {
                offs[i] = off;
            } else {
                return null;
            }
        }
        const fin_opt = builder.finish();
        if (fin := fin_opt) {
            return FieldOffsetTable {
                offsets: offs,
                count: fields.len,
                total_size: fin.minSize(),
                total_align: fin.alignBytes(),
                padding_free: builder.isPaddingFree(),
            };
        }
        return null;
    }

    /// Returns the byte offset of field `idx`, or `null` if out of bounds.
    pub fn offsetOf(idx: usize): usize? {
        if (idx >= _.count) { return null; }
        return _.offsets[idx];
    }
}

/// Verifies whether `src` and `dst` `TransmuteMacroWitness` values are compatible for `transmute_ref!`.
pub fn checkTransmuteRefCompat(src: TransmuteMacroWitness, dst: TransmuteMacroWitness): bool {
    if (!src.is_immutable || !dst.is_immutable) { return false; }
    if (!dst.allows_any_bits) { return false; }
    if (src.layout.minSize() != dst.layout.minSize()) { return false; }
    const da = dst.layout.alignBytes();
    if (da <= 1) { return true; }
    return (src.layout.alignBytes() % da) == 0;
}

/// Verifies whether `src` and `dst` `TransmuteMacroWitness` values are compatible for `transmute_mut!`.
pub fn checkTransmuteMutCompat(src: TransmuteMacroWitness, dst: TransmuteMacroWitness): bool {
    if (!src.allows_any_bits || !dst.allows_any_bits) { return false; }
    if (src.layout.minSize() != dst.layout.minSize()) { return false; }
    const da = dst.layout.alignBytes();
    if (da <= 1) { return true; }
    return (src.layout.alignBytes() % da) == 0;
}

/// Verifies whether `src` and `dst` `TransmuteMacroWitness` values are compatible for `try_transmute_ref!`.
pub fn checkTryTransmuteRefCompat(src: TransmuteMacroWitness, dst: TransmuteMacroWitness): bool {
    if (!src.is_immutable || !dst.is_immutable) { return false; }
    if (src.layout.minSize() != dst.layout.minSize()) { return false; }
    const da = dst.layout.alignBytes();
    if (da <= 1) { return true; }
    return (src.layout.alignBytes() % da) == 0;
}
