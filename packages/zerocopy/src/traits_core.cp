// Source: crates.io/zerocopy (https://github.com/google/zerocopy)
// Core zerocopy marker traits, layout metadata traits, field projection traits,
// and trait contract descriptors.
// Mirrors `zerocopy/src/lib.rs` (KnownLayout, PointerMetadata, HasTag, HasField,
// ProjectField, Immutable, TryFromBytes, FromZeros, FromBytes, IntoBytes, Unaligned).

import { DstLayout } from "./layout.cp";
import { Ptr } from "./pointer_ptr.cp";
import { ValidityError, SizeError, AlignmentError, CastError, ConvertError } from "./error.cp";

const FEATURE_ALLOC: bool = true;
const FEATURE_STD: bool = true;
const FEATURE_DERIVE: bool = true;

/// Pointer metadata associated with a `KnownLayout` type (`zerocopy::PointerMetadata`).
///
/// For `Sized` types, pointer metadata is unit (`0`). For slice DSTs, pointer
/// metadata is the trailing slice element count (`usize`).
pub trait PointerMetadata {
    /// Returns the numeric metadata value (`0` for `Sized`, element count for slices).
    fn metadataValue(): usize;

    /// Computes the total byte size of a referent given its `DstLayout`.
    fn sizeForLayout(layout: DstLayout): usize?;

    /// Validates whether `val` is a valid metadata value for `layout`.
    fn isValidForLayout(layout: DstLayout): bool;
}

/// Unit pointer metadata for `Sized` types.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SizedMetadata {
    pub _unit: u8,

    /// Constructs a `SizedMetadata`.
    pub static fn new(): SizedMetadata {
        return SizedMetadata { _unit: 0 };
    }
}

impl PointerMetadata for SizedMetadata {
    fn metadataValue(): usize { return 0; }
    fn sizeForLayout(layout: DstLayout): usize? {
        return layout.fixedSize();
    }
    fn isValidForLayout(layout: DstLayout): bool {
        return layout.isSized();
    }
}

/// Element-count pointer metadata for slice DSTs (`[T]` or structs ending in `[T]`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SliceMetadata {
    pub elems: usize,

    /// Constructs a `SliceMetadata` with `elems` elements.
    pub static fn new(elems: usize): SliceMetadata {
        return SliceMetadata { elems: elems };
    }
}

impl PointerMetadata for SliceMetadata {
    fn metadataValue(): usize { return _.elems; }
    fn sizeForLayout(layout: DstLayout): usize? {
        return layout.sizeForElems(_.elems);
    }
    fn isValidForLayout(layout: DstLayout): bool {
        return layout.sizeForElems(_.elems) != null;
    }
}

/// Types whose layout is known at compile time (`zerocopy::KnownLayout`).
///
/// Mirrors `pub unsafe trait KnownLayout`. Every `Sized` type and every slice DST
/// with statically known prefix offset, alignment, and element size implements
/// `KnownLayout`.
pub trait KnownLayout {
    /// Returns the `DstLayout` describing this type's alignment and size/DST structure.
    fn dstLayout(): DstLayout;

    /// Returns `true` if this type is `Sized` (not a DST).
    fn isSizedLayout(): bool;

    /// Returns the alignment requirement in bytes.
    fn layoutAlign(): usize;
}

/// Enum discriminant tag witness trait (`zerocopy::HasTag`).
///
/// Used by `TryFromBytes` derive expansion to validate enum discriminants before
/// projecting variant fields.
pub trait HasTag {
    /// Returns the byte offset of the enum tag within the enum representation.
    fn tagOffset(): usize;

    /// Returns the byte size of the enum tag (1, 2, 4, or 8).
    fn tagSize(): usize;

    /// Returns `true` if `raw_tag` corresponds to a valid variant discriminant.
    fn isValidTag(raw_tag: u64): bool;
}

/// Structural field descriptor trait (`zerocopy::HasField`).
///
/// Exposes a field's byte offset and `DstLayout` for sound pointer projection
/// during `TryFromBytes` bit-validity checking.
pub trait HasField {
    /// Returns the byte offset of the field from the start of the enclosing type.
    fn fieldOffset(): usize;

    /// Returns the `DstLayout` of the projected field.
    fn fieldLayout(): DstLayout;

    /// Returns the variant ID (`0` for structs/unions, discriminant for enums).
    fn variantId(): i64;

    /// Returns the field index within its struct or variant.
    fn fieldId(): i64;
}

/// Pointer field projection trait (`zerocopy::ProjectField`).
///
/// Projects a `Ptr` to an enclosing struct/enum into a `Ptr` to a specific field.
pub trait ProjectField {
    /// Projects `parent_ptr` to the field described by this projection.
    fn projectPtr(parent_ptr: Ptr): Ptr?;
}

/// Types that contain no interior mutability (`UnsafeCell`) (`zerocopy::Immutable`).
///
/// Mirrors `pub unsafe trait Immutable`. Required for sound shared-reference
/// transmutations (`transmute_ref!`, `IntoBytes::as_bytes`, `FromBytes::ref_from_bytes`).
pub trait Immutable {
    /// Returns `true` confirming the type has no `UnsafeCell` interior mutability.
    fn isImmutable(): bool;
}

/// Types for which some bit patterns are valid (`zerocopy::TryFromBytes`).
///
/// Mirrors `pub unsafe trait TryFromBytes`. Supertrait of `FromZeros` and `FromBytes`.
/// Every type implementing `TryFromBytes` provides `isBitValid` to verify at runtime
/// whether a sequence of initialized bytes forms a valid value of `Self`.
pub trait TryFromBytes {
    /// Checks whether the bytes in `buf` represent a valid bit pattern for `Self`.
    fn isBitValidBytes(buf: []const u8): bool;

    /// Returns the minimum byte size required to validate a value of `Self`.
    fn minValidBytes(): usize;

    /// Returns the required alignment in bytes for reference casts.
    fn requiredAlign(): usize;
}

/// Types for which the all-zero byte sequence is a valid instance (`zerocopy::FromZeros`).
///
/// Mirrors `pub unsafe trait FromZeros: TryFromBytes`.
pub trait FromZeros {
    /// Returns `true` confirming all-zero bytes are a valid instance of `Self`.
    fn allowsAllZeros(): bool;

    /// Returns the byte footprint to zero-initialize for a single value.
    fn zeroedByteSize(): usize;
}

/// Types for which ANY sequence of initialized bytes is a valid instance (`zerocopy::FromBytes`).
///
/// Mirrors `pub unsafe trait FromBytes: FromZeros`.
pub trait FromBytes {
    /// Returns `true` confirming every initialized bit pattern is valid for `Self`.
    fn allowsAllBitPatterns(): bool;

    /// Returns the `DstLayout` for `Self`.
    fn fromBytesLayout(): DstLayout;
}

/// Types that can be converted into a byte slice without exposing uninitialized padding
/// (`zerocopy::IntoBytes`).
///
/// Mirrors `pub unsafe trait IntoBytes`. A type may implement `IntoBytes` only if
/// it has no uninitialized padding bytes.
pub trait IntoBytes {
    /// Returns `true` confirming `Self` has no uninitialized padding bytes.
    fn isPaddingFreeBytes(): bool;

    /// Returns the byte length of the value's representation.
    fn intoBytesLen(): usize;
}

/// Types with no alignment requirement (`align_of::<Self>() == 1`) (`zerocopy::Unaligned`).
///
/// Mirrors `pub unsafe trait Unaligned`. Types implementing `Unaligned` can be cast
/// from any byte slice without alignment checks (`AlignmentError` is impossible).
pub trait Unaligned {
    /// Returns `true` confirming alignment is strictly 1 byte.
    fn isUnalignedType(): bool;
}

/// Client marker for `HasTag` / `HasField` / `ProjectField` derive expansions
/// (`zerocopy::project_clients::TryFromBytesDerive`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TryFromBytesDeriveClient {
    pub _marker: u8,

    pub static fn new(): TryFromBytesDeriveClient {
        return TryFromBytesDeriveClient { _marker: 0 };
    }
}

/// Concrete field descriptor implementing `HasField` and `ProjectField`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FieldDescriptor {
    pub offset: usize,
    pub layout: DstLayout,
    pub variant_id: i64,
    pub field_id: i64,
    pub name: string,

    /// Constructs a new `FieldDescriptor`.
    pub static fn new(
        offset: usize,
        layout: DstLayout,
        variant_id: i64,
        field_id: i64,
        name: string,
    ): FieldDescriptor {
        return FieldDescriptor {
            offset: offset,
            layout: layout,
            variant_id: variant_id,
            field_id: field_id,
            name: name,
        };
    }

    /// Constructs a struct field descriptor (`variant_id == 0`).
    pub static fn structField(offset: usize, layout: DstLayout, field_id: i64, name: string): FieldDescriptor {
        return FieldDescriptor {
            offset: offset,
            layout: layout,
            variant_id: 0,
            field_id: field_id,
            name: name,
        };
    }
}

impl HasField for FieldDescriptor {
    fn fieldOffset(): usize { return _.offset; }
    fn fieldLayout(): DstLayout { return _.layout; }
    fn variantId(): i64 { return _.variant_id; }
    fn fieldId(): i64 { return _.field_id; }
}

impl ProjectField for FieldDescriptor {
    fn projectPtr(parent_ptr: Ptr): Ptr? {
        return parent_ptr.project(_.offset, _.layout);
    }
}

/// Concrete enum tag descriptor implementing `HasTag`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EnumTagDescriptor {
    pub offset: usize,
    pub size: usize,
    pub min_valid_tag: u64,
    pub max_valid_tag: u64,

    /// Constructs a contiguous-range enum tag descriptor `[min_tag, max_tag]`.
    pub static fn contiguous(offset: usize, size: usize, min_tag: u64, max_tag: u64): EnumTagDescriptor {
        return EnumTagDescriptor {
            offset: offset,
            size: size,
            min_valid_tag: min_tag,
            max_valid_tag: max_tag,
        };
    }

    /// Reads the raw tag value from `buf` at `offset` (little-endian).
    pub fn readTag(buf: []const u8): u64? {
        if (_.offset + _.size > buf.len) { return null; }
        if (_.size == 1) { return buf[_.offset] as u64; }
        if (_.size == 2) {
            return (buf[_.offset] as u64) | ((buf[_.offset + 1] as u64) << 8);
        }
        if (_.size == 4) {
            return (buf[_.offset] as u64)
                | ((buf[_.offset + 1] as u64) << 8)
                | ((buf[_.offset + 2] as u64) << 16)
                | ((buf[_.offset + 3] as u64) << 24);
        }
        if (_.size == 8) {
            let v: u64 = 0;
            let i: usize = 0;
            while (i < 8) : (i += 1) {
                v = v | ((buf[_.offset + i] as u64) << ((i * 8) as u6));
            }
            return v;
        }
        return null;
    }

    /// Validates that `buf` contains a valid tag at `offset`.
    pub fn validateTagBytes(buf: []const u8): bool {
        const tag_opt = _.readTag(buf);
        if (t := tag_opt) {
            return t >= _.min_valid_tag && t <= _.max_valid_tag;
        }
        return false;
    }
}

impl HasTag for EnumTagDescriptor {
    fn tagOffset(): usize { return _.offset; }
    fn tagSize(): usize { return _.size; }
    fn isValidTag(raw_tag: u64): bool {
        return raw_tag >= _.min_valid_tag && raw_tag <= _.max_valid_tag;
    }
}

/// Summary descriptor capturing all zerocopy trait capabilities for a type.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ZerocopyTypeCapabilities {
    pub name: string,
    pub layout: DstLayout,
    pub is_immutable: bool,
    pub is_try_from_bytes: bool,
    pub is_from_zeros: bool,
    pub is_from_bytes: bool,
    pub is_into_bytes: bool,
    pub is_unaligned: bool,

    /// Constructs a full POD capability descriptor (like `u8`, `U32<O>`, `[u8; N]`).
    pub static fn pod(name: string, layout: DstLayout, unaligned: bool): ZerocopyTypeCapabilities {
        return ZerocopyTypeCapabilities {
            name: name,
            layout: layout,
            is_immutable: true,
            is_try_from_bytes: true,
            is_from_zeros: true,
            is_from_bytes: true,
            is_into_bytes: true,
            is_unaligned: unaligned,
        };
    }

    /// Constructs a capability descriptor for a type with restricted bit patterns (e.g. `bool`, `char`).
    pub static fn tryFromOnly(name: string, layout: DstLayout, allows_zero: bool, into_bytes: bool): ZerocopyTypeCapabilities {
        return ZerocopyTypeCapabilities {
            name: name,
            layout: layout,
            is_immutable: true,
            is_try_from_bytes: true,
            is_from_zeros: allows_zero,
            is_from_bytes: false,
            is_into_bytes: into_bytes,
            is_unaligned: layout.alignBytes() == 1,
        };
    }

    /// Returns `true` if `ref_from_bytes` is supported without validity checks.
    pub fn supportsInfallibleRefCast(): bool {
        return _.is_from_bytes && _.is_immutable;
    }

    /// Returns `true` if `as_bytes` is supported.
    pub fn supportsAsBytes(): bool {
        return _.is_into_bytes && _.is_immutable;
    }

    /// Returns `true` if alignment checks can be elided.
    pub fn elidesAlignmentCheck(): bool {
        return _.is_unaligned || _.layout.alignBytes() == 1;
    }
}

impl KnownLayout for ZerocopyTypeCapabilities {
    fn dstLayout(): DstLayout { return _.layout; }
    fn isSizedLayout(): bool { return _.layout.isSized(); }
    fn layoutAlign(): usize { return _.layout.alignBytes(); }
}

/// Feature-gated helper indicating whether derive macros are enabled.
@cfg(FEATURE_DERIVE)
pub fn deriveFeatureEnabled(): bool {
    return true;
}

/// Feature-gated helper indicating whether alloc support is enabled.
@cfg(FEATURE_ALLOC)
pub fn allocFeatureEnabled(): bool {
    return true;
}

/// Feature-gated helper indicating whether std support is enabled.
@cfg(FEATURE_STD)
pub fn stdFeatureEnabled(): bool {
    return true;
}

// ============================================================================
// Primitive Type Capability Constructors & Compatibility Checks
// ============================================================================

/// Returns the `ZerocopyTypeCapabilities` for `u8`.
pub fn capU8(): ZerocopyTypeCapabilities {
    return ZerocopyTypeCapabilities.pod("u8", DstLayout.ofU8(), true);
}

/// Returns the `ZerocopyTypeCapabilities` for `u16`.
pub fn capU16(): ZerocopyTypeCapabilities {
    return ZerocopyTypeCapabilities.pod("u16", DstLayout.ofU16(), false);
}

/// Returns the `ZerocopyTypeCapabilities` for `u32`.
pub fn capU32(): ZerocopyTypeCapabilities {
    return ZerocopyTypeCapabilities.pod("u32", DstLayout.ofU32(), false);
}

/// Returns the `ZerocopyTypeCapabilities` for `u64`.
pub fn capU64(): ZerocopyTypeCapabilities {
    return ZerocopyTypeCapabilities.pod("u64", DstLayout.ofU64(), false);
}

/// Returns the `ZerocopyTypeCapabilities` for `u128`.
pub fn capU128(): ZerocopyTypeCapabilities {
    return ZerocopyTypeCapabilities.pod("u128", DstLayout.ofU128(), false);
}

/// Returns the `ZerocopyTypeCapabilities` for `usize`.
pub fn capUsize(): ZerocopyTypeCapabilities {
    return ZerocopyTypeCapabilities.pod("usize", DstLayout.ofUsize(), false);
}

/// Returns the `ZerocopyTypeCapabilities` for `i8`.
pub fn capI8(): ZerocopyTypeCapabilities {
    return ZerocopyTypeCapabilities.pod("i8", DstLayout.ofU8(), true);
}

/// Returns the `ZerocopyTypeCapabilities` for `i16`.
pub fn capI16(): ZerocopyTypeCapabilities {
    return ZerocopyTypeCapabilities.pod("i16", DstLayout.ofU16(), false);
}

/// Returns the `ZerocopyTypeCapabilities` for `i32`.
pub fn capI32(): ZerocopyTypeCapabilities {
    return ZerocopyTypeCapabilities.pod("i32", DstLayout.ofU32(), false);
}

/// Returns the `ZerocopyTypeCapabilities` for `i64`.
pub fn capI64(): ZerocopyTypeCapabilities {
    return ZerocopyTypeCapabilities.pod("i64", DstLayout.ofU64(), false);
}

/// Returns the `ZerocopyTypeCapabilities` for `i128`.
pub fn capI128(): ZerocopyTypeCapabilities {
    return ZerocopyTypeCapabilities.pod("i128", DstLayout.ofU128(), false);
}

/// Returns the `ZerocopyTypeCapabilities` for `f32`.
pub fn capF32(): ZerocopyTypeCapabilities {
    return ZerocopyTypeCapabilities.pod("f32", DstLayout.ofF32(), false);
}

/// Returns the `ZerocopyTypeCapabilities` for `f64`.
pub fn capF64(): ZerocopyTypeCapabilities {
    return ZerocopyTypeCapabilities.pod("f64", DstLayout.ofF64(), false);
}

/// Returns the `ZerocopyTypeCapabilities` for `bool` (`TryFromBytes + FromZeros + IntoBytes + Unaligned`).
pub fn capBool(): ZerocopyTypeCapabilities {
    return ZerocopyTypeCapabilities.tryFromOnly("bool", DstLayout.ofBool(), true, true);
}

/// Returns the `ZerocopyTypeCapabilities` for `char` (`TryFromBytes + FromZeros + IntoBytes`).
pub fn capChar(): ZerocopyTypeCapabilities {
    return ZerocopyTypeCapabilities.tryFromOnly("char", DstLayout.ofChar(), true, true);
}

/// Returns the `ZerocopyTypeCapabilities` for `NonZeroU32` (`TryFromBytes + IntoBytes`, not `FromZeros`).
pub fn capNonZeroU32(): ZerocopyTypeCapabilities {
    return ZerocopyTypeCapabilities.tryFromOnly("NonZeroU32", DstLayout.ofU32(), false, true);
}

/// Returns the `ZerocopyTypeCapabilities` for `NonZeroU64` (`TryFromBytes + IntoBytes`, not `FromZeros`).
pub fn capNonZeroU64(): ZerocopyTypeCapabilities {
    return ZerocopyTypeCapabilities.tryFromOnly("NonZeroU64", DstLayout.ofU64(), false, true);
}

/// Checks whether a value of `src` capabilities can be infallibly transmuted to `dst` (`transmute!`).
pub fn canTransmuteCaps(src: ZerocopyTypeCapabilities, dst: ZerocopyTypeCapabilities): bool {
    if (!src.is_into_bytes || !dst.is_from_bytes) { return false; }
    return src.layout.minSize() == dst.layout.minSize();
}

/// Checks whether `&Src` can be infallibly transmuted to `&Dst` (`transmute_ref!`).
pub fn canTransmuteRefCaps(src: ZerocopyTypeCapabilities, dst: ZerocopyTypeCapabilities): bool {
    if (!canTransmuteCaps(src, dst)) { return false; }
    if (!src.is_immutable || !dst.is_immutable) { return false; }
    const da = dst.layout.alignBytes();
    if (da <= 1) { return true; }
    return (src.layout.alignBytes() % da) == 0;
}

/// Checks whether `&mut Src` can be infallibly transmuted to `&mut Dst` (`transmute_mut!`).
pub fn canTransmuteMutCaps(src: ZerocopyTypeCapabilities, dst: ZerocopyTypeCapabilities): bool {
    if (!src.is_from_bytes || !src.is_into_bytes) { return false; }
    if (!dst.is_from_bytes || !dst.is_into_bytes) { return false; }
    if (src.layout.minSize() != dst.layout.minSize()) { return false; }
    const da = dst.layout.alignBytes();
    if (da <= 1) { return true; }
    return (src.layout.alignBytes() % da) == 0;
}

/// Checks whether a value of `src` can be fallibly transmuted to `dst` (`try_transmute!`).
pub fn canTryTransmuteCaps(src: ZerocopyTypeCapabilities, dst: ZerocopyTypeCapabilities): bool {
    if (!src.is_into_bytes || !dst.is_try_from_bytes) { return false; }
    return src.layout.minSize() == dst.layout.minSize();
}

/// Checks whether a slice `&[Src]` can be zero-copy cast to `&[Dst]` (`FromBytes` slice cast).
pub fn canCastSliceCaps(src: ZerocopyTypeCapabilities, dst: ZerocopyTypeCapabilities): bool {
    if (!src.is_into_bytes || !src.is_immutable) { return false; }
    if (!dst.is_from_bytes || !dst.is_immutable) { return false; }
    const da = dst.layout.alignBytes();
    if (da > 1 && (src.layout.alignBytes() % da) != 0) { return false; }
    const ss = src.layout.minSize();
    const ds = dst.layout.minSize();
    if (ds == 0) { return ss == 0; }
    return (ss % ds) == 0 || (ds % ss) == 0;
}
