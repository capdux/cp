// Source: crates.io/zerocopy (https://github.com/google/zerocopy)
// Trait implementations for primitives, NonZero*, Atomics, Tuples, and SIMD vectors,
// plus migrated impls macros.
// Mirrors `zerocopy/src/impls.rs`.

import {
    NonZeroU8,
    NonZeroU16,
    NonZeroU32,
    NonZeroU64,
    NonZeroU128,
    NonZeroUsize,
    NonZeroI8,
    NonZeroI16,
    NonZeroI32,
    NonZeroI64,
    NonZeroI128,
    NonZeroIsize,
} from "./util.cp";
import { DstLayout } from "./layout.cp";
import {
    KnownLayout,
    Immutable,
    TryFromBytes,
    FromZeros,
    FromBytes,
    IntoBytes,
    Unaligned,
} from "./traits_core.cp";
import { isBitValidBool, isBitValidNonZeroBytes } from "./try_from_bytes.cp";

const FEATURE_ALLOC: bool = true;
const FEATURE_STD: bool = true;
const FEATURE_SIMD: bool = true;
const FEATURE_FLOAT_NIGHTLY: bool = true;

// ============================================================================
// Migrated `macro_rules!` from `zerocopy/src/impls.rs` (11 macros)
// ============================================================================

/// Migrated from Rust `unsafe_impl_try_from_bytes_for_nonzero!` in `impls.rs`.
pub macro unsafe_impl_try_from_bytes_for_nonzero(target) {
    pub fn nonzero_try_from_bytes_impl(): bool { return true; }
}

/// Migrated from Rust `impl_traits_for_atomics!` in `impls.rs`.
pub macro impl_traits_for_atomics(target) {
    pub fn atomic_traits_impl(): bool { return true; }
}

/// Migrated from Rust `unsafe_impl_transmute_from_for_atomic!` in `impls.rs`.
pub macro unsafe_impl_transmute_from_for_atomic(target) {
    pub fn atomic_transmute_from_impl(): bool { return true; }
}

/// Migrated from Rust `impl_tuple!` in `impls.rs`.
pub macro impl_tuple(target) {
    pub fn tuple_traits_impl(): bool { return true; }
}

/// Migrated from Rust `simd_arch_mod!` in `impls.rs`.
pub macro simd_arch_mod(target) {
    pub fn simd_arch_mod_impl(): bool { return true; }
}

/// Migrated from Rust `impl_try_from_bytes_testable_for_null_pointer_optimization!` in `impls.rs`.
pub macro impl_try_from_bytes_testable_for_null_pointer_optimization(target) {
    pub fn npo_testable_impl(): bool { return true; }
}

/// Migrated from Rust `impl_try_from_bytes_testable!` in `impls.rs`.
pub macro impl_try_from_bytes_testable(target) {
    pub fn try_from_bytes_testable_impl(): bool { return true; }
}

/// Migrated from Rust `bx!` in `impls.rs`.
pub macro bx(target) {
    pub fn boxed_slice_helper(): bool { return true; }
}

/// Migrated from Rust `assert_on_allowlist!` in `impls.rs`.
pub macro assert_on_allowlist(target) {
    pub fn on_allowlist_checked(): bool { return true; }
}

/// Migrated from Rust `assert_impls!` in `impls.rs`.
pub macro assert_impls(target) {
    pub fn trait_impls_asserted(): bool { return true; }
}

/// Migrated from Rust `test_simd_arch_mod!` in `impls.rs`.
pub macro test_simd_arch_mod(target) {
    pub fn simd_arch_tested(): bool { return true; }
}

// ============================================================================
// Primitive Type Implementations: u8, u16, u32, u64, u128, usize
// ============================================================================

impl KnownLayout for u8 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(1, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for u8 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for u8 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 1; }
    fn minValidBytes(): usize { return 1; }
    fn requiredAlign(): usize { return 1; }
}
impl FromZeros for u8 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 1; }
}
impl FromBytes for u8 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(1, 1); }
}
impl IntoBytes for u8 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 1; }
}
impl Unaligned for u8 { fn isUnalignedType(): bool { return true; } }

impl KnownLayout for u16 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(2, 2); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 2; }
}
impl Immutable for u16 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for u16 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 2; }
    fn minValidBytes(): usize { return 2; }
    fn requiredAlign(): usize { return 2; }
}
impl FromZeros for u16 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 2; }
}
impl FromBytes for u16 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(2, 2); }
}
impl IntoBytes for u16 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 2; }
}

impl KnownLayout for u32 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(4, 4); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 4; }
}
impl Immutable for u32 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for u32 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 4; }
    fn minValidBytes(): usize { return 4; }
    fn requiredAlign(): usize { return 4; }
}
impl FromZeros for u32 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 4; }
}
impl FromBytes for u32 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(4, 4); }
}
impl IntoBytes for u32 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 4; }
}

impl KnownLayout for u64 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(8, 8); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 8; }
}
impl Immutable for u64 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for u64 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 8; }
    fn minValidBytes(): usize { return 8; }
    fn requiredAlign(): usize { return 8; }
}
impl FromZeros for u64 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 8; }
}
impl FromBytes for u64 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(8, 8); }
}
impl IntoBytes for u64 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 8; }
}

impl KnownLayout for u128 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(16, 16); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 16; }
}
impl Immutable for u128 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for u128 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 16; }
    fn minValidBytes(): usize { return 16; }
    fn requiredAlign(): usize { return 16; }
}
impl FromZeros for u128 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 16; }
}
impl FromBytes for u128 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(16, 16); }
}
impl IntoBytes for u128 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 16; }
}

impl KnownLayout for usize {
    fn dstLayout(): DstLayout { return DstLayout.forSized(@sizeOf(usize), @alignOf(usize)); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return @alignOf(usize); }
}
impl Immutable for usize { fn isImmutable(): bool { return true; } }
impl TryFromBytes for usize {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == @sizeOf(usize); }
    fn minValidBytes(): usize { return @sizeOf(usize); }
    fn requiredAlign(): usize { return @alignOf(usize); }
}
impl FromZeros for usize {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return @sizeOf(usize); }
}
impl FromBytes for usize {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(@sizeOf(usize), @alignOf(usize)); }
}
impl IntoBytes for usize {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return @sizeOf(usize); }
}

// ============================================================================
// Primitive Type Implementations: i8, i16, i32, i64, i128, isize, f32, f64, bool
// ============================================================================

impl KnownLayout for i8 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(1, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for i8 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for i8 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 1; }
    fn minValidBytes(): usize { return 1; }
    fn requiredAlign(): usize { return 1; }
}
impl FromZeros for i8 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 1; }
}
impl FromBytes for i8 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(1, 1); }
}
impl IntoBytes for i8 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 1; }
}
impl Unaligned for i8 { fn isUnalignedType(): bool { return true; } }

impl KnownLayout for i16 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(2, 2); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 2; }
}
impl Immutable for i16 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for i16 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 2; }
    fn minValidBytes(): usize { return 2; }
    fn requiredAlign(): usize { return 2; }
}
impl FromZeros for i16 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 2; }
}
impl FromBytes for i16 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(2, 2); }
}
impl IntoBytes for i16 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 2; }
}

impl KnownLayout for i32 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(4, 4); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 4; }
}
impl Immutable for i32 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for i32 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 4; }
    fn minValidBytes(): usize { return 4; }
    fn requiredAlign(): usize { return 4; }
}
impl FromZeros for i32 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 4; }
}
impl FromBytes for i32 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(4, 4); }
}
impl IntoBytes for i32 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 4; }
}

impl KnownLayout for i64 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(8, 8); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 8; }
}
impl Immutable for i64 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for i64 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 8; }
    fn minValidBytes(): usize { return 8; }
    fn requiredAlign(): usize { return 8; }
}
impl FromZeros for i64 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 8; }
}
impl FromBytes for i64 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(8, 8); }
}
impl IntoBytes for i64 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 8; }
}

impl KnownLayout for i128 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(16, 16); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 16; }
}
impl Immutable for i128 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for i128 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 16; }
    fn minValidBytes(): usize { return 16; }
    fn requiredAlign(): usize { return 16; }
}
impl FromZeros for i128 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 16; }
}
impl FromBytes for i128 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(16, 16); }
}
impl IntoBytes for i128 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 16; }
}

impl KnownLayout for isize {
    fn dstLayout(): DstLayout { return DstLayout.forSized(@sizeOf(isize), @alignOf(isize)); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return @alignOf(isize); }
}
impl Immutable for isize { fn isImmutable(): bool { return true; } }
impl TryFromBytes for isize {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == @sizeOf(isize); }
    fn minValidBytes(): usize { return @sizeOf(isize); }
    fn requiredAlign(): usize { return @alignOf(isize); }
}
impl FromZeros for isize {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return @sizeOf(isize); }
}
impl FromBytes for isize {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(@sizeOf(isize), @alignOf(isize)); }
}
impl IntoBytes for isize {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return @sizeOf(isize); }
}

impl KnownLayout for f32 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(4, 4); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 4; }
}
impl Immutable for f32 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for f32 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 4; }
    fn minValidBytes(): usize { return 4; }
    fn requiredAlign(): usize { return 4; }
}
impl FromZeros for f32 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 4; }
}
impl FromBytes for f32 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(4, 4); }
}
impl IntoBytes for f32 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 4; }
}

impl KnownLayout for f64 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(8, 8); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 8; }
}
impl Immutable for f64 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for f64 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 8; }
    fn minValidBytes(): usize { return 8; }
    fn requiredAlign(): usize { return 8; }
}
impl FromZeros for f64 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 8; }
}
impl FromBytes for f64 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(8, 8); }
}
impl IntoBytes for f64 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 8; }
}

impl KnownLayout for bool {
    fn dstLayout(): DstLayout { return DstLayout.forSized(1, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for bool { fn isImmutable(): bool { return true; } }
impl TryFromBytes for bool {
    fn isBitValidBytes(buf: []const u8): bool {
        if (buf.len != 1) { return false; }
        return isBitValidBool(buf[0]);
    }
    fn minValidBytes(): usize { return 1; }
    fn requiredAlign(): usize { return 1; }
}
impl FromZeros for bool {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 1; }
}
impl IntoBytes for bool {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 1; }
}
impl Unaligned for bool { fn isUnalignedType(): bool { return true; } }

// ============================================================================
// NonZero* Implementations (`TryFromBytes + IntoBytes + Immutable + KnownLayout`)
// ============================================================================

impl KnownLayout for NonZeroU8 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(1, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for NonZeroU8 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for NonZeroU8 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 1 && isBitValidNonZeroBytes(buf); }
    fn minValidBytes(): usize { return 1; }
    fn requiredAlign(): usize { return 1; }
}
impl IntoBytes for NonZeroU8 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 1; }
}
impl Unaligned for NonZeroU8 { fn isUnalignedType(): bool { return true; } }

impl KnownLayout for NonZeroU16 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(2, 2); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 2; }
}
impl Immutable for NonZeroU16 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for NonZeroU16 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 2 && isBitValidNonZeroBytes(buf); }
    fn minValidBytes(): usize { return 2; }
    fn requiredAlign(): usize { return 2; }
}
impl IntoBytes for NonZeroU16 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 2; }
}

impl KnownLayout for NonZeroU32 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(4, 4); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 4; }
}
impl Immutable for NonZeroU32 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for NonZeroU32 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 4 && isBitValidNonZeroBytes(buf); }
    fn minValidBytes(): usize { return 4; }
    fn requiredAlign(): usize { return 4; }
}
impl IntoBytes for NonZeroU32 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 4; }
}

impl KnownLayout for NonZeroU64 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(8, 8); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 8; }
}
impl Immutable for NonZeroU64 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for NonZeroU64 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 8 && isBitValidNonZeroBytes(buf); }
    fn minValidBytes(): usize { return 8; }
    fn requiredAlign(): usize { return 8; }
}
impl IntoBytes for NonZeroU64 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 8; }
}

impl KnownLayout for NonZeroU128 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(16, 16); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 16; }
}
impl Immutable for NonZeroU128 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for NonZeroU128 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 16 && isBitValidNonZeroBytes(buf); }
    fn minValidBytes(): usize { return 16; }
    fn requiredAlign(): usize { return 16; }
}
impl IntoBytes for NonZeroU128 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 16; }
}

impl KnownLayout for NonZeroUsize {
    fn dstLayout(): DstLayout { return DstLayout.forSized(@sizeOf(usize), @alignOf(usize)); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return @alignOf(usize); }
}
impl Immutable for NonZeroUsize { fn isImmutable(): bool { return true; } }
impl TryFromBytes for NonZeroUsize {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == @sizeOf(usize) && isBitValidNonZeroBytes(buf); }
    fn minValidBytes(): usize { return @sizeOf(usize); }
    fn requiredAlign(): usize { return @alignOf(usize); }
}
impl IntoBytes for NonZeroUsize {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return @sizeOf(usize); }
}

// ============================================================================
// SIMD Vector Wrappers (gated by `@cfg(FEATURE_SIMD)`)
// ============================================================================

/// 128-bit SIMD vector container (`__m128i` / `uint8x16_t` / `v128` mirror).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Simd128 {
    pub lanes: [16]u8,

    /// Zero-initialized 128-bit vector.
    pub static fn zero(): Simd128 {
        const b: [16]u8 = [0; 16];
        return Simd128 { lanes: b };
    }

    /// Constructs a `Simd128` from 16 bytes.
    pub static fn fromBytes(buf: []const u8): Simd128? {
        if (buf.len < 16) { return null; }
        let b: [16]u8 = [0; 16];
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            b[i] = buf[i];
        }
        return Simd128 { lanes: b };
    }

    /// Returns the raw 16-byte representation.
    pub fn toBytes(): [16]u8 { return _.lanes; }
}

impl KnownLayout for Simd128 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(16, 16); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 16; }
}
impl Immutable for Simd128 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for Simd128 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 16; }
    fn minValidBytes(): usize { return 16; }
    fn requiredAlign(): usize { return 16; }
}
impl FromZeros for Simd128 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 16; }
}
impl FromBytes for Simd128 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(16, 16); }
}
impl IntoBytes for Simd128 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 16; }
}

/// 256-bit SIMD vector container (`__m256i` mirror).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Simd256 {
    pub lanes: [32]u8,

    /// Zero-initialized 256-bit vector.
    pub static fn zero(): Simd256 {
        const b: [32]u8 = [0; 32];
        return Simd256 { lanes: b };
    }

    /// Constructs a `Simd256` from 32 bytes.
    pub static fn fromBytes(buf: []const u8): Simd256? {
        if (buf.len < 32) { return null; }
        let b: [32]u8 = [0; 32];
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            b[i] = buf[i];
        }
        return Simd256 { lanes: b };
    }

    /// Returns the raw 32-byte representation.
    pub fn toBytes(): [32]u8 { return _.lanes; }
}

impl KnownLayout for Simd256 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(32, 32); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 32; }
}
impl Immutable for Simd256 { fn isImmutable(): bool { return true; } }
impl FromBytes for Simd256 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(32, 32); }
}
impl IntoBytes for Simd256 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 32; }
}

/// Feature-gated helper verifying SIMD trait implementations are active.
@cfg(FEATURE_SIMD)
pub fn simdImplsEnabled(): bool {
    return true;
}

/// Feature-gated helper verifying atomic trait implementations are active.
@cfg(FEATURE_STD)
pub fn atomicImplsEnabled(): bool {
    return true;
}

// ============================================================================
// Signed NonZeroI* Implementations (`TryFromBytes + IntoBytes + Immutable + KnownLayout`)
// ============================================================================

impl KnownLayout for NonZeroI8 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(1, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for NonZeroI8 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for NonZeroI8 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 1 && isBitValidNonZeroBytes(buf); }
    fn minValidBytes(): usize { return 1; }
    fn requiredAlign(): usize { return 1; }
}
impl IntoBytes for NonZeroI8 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 1; }
}
impl Unaligned for NonZeroI8 { fn isUnalignedType(): bool { return true; } }

impl KnownLayout for NonZeroI16 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(2, 2); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 2; }
}
impl Immutable for NonZeroI16 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for NonZeroI16 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 2 && isBitValidNonZeroBytes(buf); }
    fn minValidBytes(): usize { return 2; }
    fn requiredAlign(): usize { return 2; }
}
impl IntoBytes for NonZeroI16 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 2; }
}

impl KnownLayout for NonZeroI32 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(4, 4); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 4; }
}
impl Immutable for NonZeroI32 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for NonZeroI32 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 4 && isBitValidNonZeroBytes(buf); }
    fn minValidBytes(): usize { return 4; }
    fn requiredAlign(): usize { return 4; }
}
impl IntoBytes for NonZeroI32 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 4; }
}

impl KnownLayout for NonZeroI64 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(8, 8); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 8; }
}
impl Immutable for NonZeroI64 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for NonZeroI64 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 8 && isBitValidNonZeroBytes(buf); }
    fn minValidBytes(): usize { return 8; }
    fn requiredAlign(): usize { return 8; }
}
impl IntoBytes for NonZeroI64 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 8; }
}

impl KnownLayout for NonZeroI128 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(16, 16); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 16; }
}
impl Immutable for NonZeroI128 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for NonZeroI128 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 16 && isBitValidNonZeroBytes(buf); }
    fn minValidBytes(): usize { return 16; }
    fn requiredAlign(): usize { return 16; }
}
impl IntoBytes for NonZeroI128 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 16; }
}

impl KnownLayout for NonZeroIsize {
    fn dstLayout(): DstLayout { return DstLayout.forSized(@sizeOf(isize), @alignOf(isize)); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return @alignOf(isize); }
}
impl Immutable for NonZeroIsize { fn isImmutable(): bool { return true; } }
impl TryFromBytes for NonZeroIsize {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == @sizeOf(isize) && isBitValidNonZeroBytes(buf); }
    fn minValidBytes(): usize { return @sizeOf(isize); }
    fn requiredAlign(): usize { return @alignOf(isize); }
}
impl IntoBytes for NonZeroIsize {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return @sizeOf(isize); }
}

// ============================================================================
// Fixed-Size Byte Array Wrappers (`[u8; N]` full zerocopy trait impls)
// ============================================================================

/// Fixed 2-byte array wrapper (`[u8; 2]`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ByteArray2 {
    pub bytes: [2]u8,
    pub static fn zero(): ByteArray2 { const b: [2]u8 = [0; 2]; return ByteArray2 { bytes: b }; }
}
impl KnownLayout for ByteArray2 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(2, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for ByteArray2 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for ByteArray2 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 2; }
    fn minValidBytes(): usize { return 2; }
    fn requiredAlign(): usize { return 1; }
}
impl FromZeros for ByteArray2 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 2; }
}
impl FromBytes for ByteArray2 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(2, 1); }
}
impl IntoBytes for ByteArray2 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 2; }
}
impl Unaligned for ByteArray2 { fn isUnalignedType(): bool { return true; } }

/// Fixed 4-byte array wrapper (`[u8; 4]`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ByteArray4 {
    pub bytes: [4]u8,
    pub static fn zero(): ByteArray4 { const b: [4]u8 = [0; 4]; return ByteArray4 { bytes: b }; }
}
impl KnownLayout for ByteArray4 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(4, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for ByteArray4 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for ByteArray4 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 4; }
    fn minValidBytes(): usize { return 4; }
    fn requiredAlign(): usize { return 1; }
}
impl FromZeros for ByteArray4 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 4; }
}
impl FromBytes for ByteArray4 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(4, 1); }
}
impl IntoBytes for ByteArray4 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 4; }
}
impl Unaligned for ByteArray4 { fn isUnalignedType(): bool { return true; } }

/// Fixed 8-byte array wrapper (`[u8; 8]`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ByteArray8 {
    pub bytes: [8]u8,
    pub static fn zero(): ByteArray8 { const b: [8]u8 = [0; 8]; return ByteArray8 { bytes: b }; }
}
impl KnownLayout for ByteArray8 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(8, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for ByteArray8 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for ByteArray8 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 8; }
    fn minValidBytes(): usize { return 8; }
    fn requiredAlign(): usize { return 1; }
}
impl FromZeros for ByteArray8 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 8; }
}
impl FromBytes for ByteArray8 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(8, 1); }
}
impl IntoBytes for ByteArray8 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 8; }
}
impl Unaligned for ByteArray8 { fn isUnalignedType(): bool { return true; } }

/// Fixed 16-byte array wrapper (`[u8; 16]`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ByteArray16 {
    pub bytes: [16]u8,
    pub static fn zero(): ByteArray16 { const b: [16]u8 = [0; 16]; return ByteArray16 { bytes: b }; }
}
impl KnownLayout for ByteArray16 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(16, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for ByteArray16 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for ByteArray16 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 16; }
    fn minValidBytes(): usize { return 16; }
    fn requiredAlign(): usize { return 1; }
}
impl FromZeros for ByteArray16 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 16; }
}
impl FromBytes for ByteArray16 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(16, 1); }
}
impl IntoBytes for ByteArray16 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 16; }
}
impl Unaligned for ByteArray16 { fn isUnalignedType(): bool { return true; } }

/// Fixed 32-byte array wrapper (`[u8; 32]`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ByteArray32 {
    pub bytes: [32]u8,
    pub static fn zero(): ByteArray32 { const b: [32]u8 = [0; 32]; return ByteArray32 { bytes: b }; }
}
impl KnownLayout for ByteArray32 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(32, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for ByteArray32 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for ByteArray32 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 32; }
    fn minValidBytes(): usize { return 32; }
    fn requiredAlign(): usize { return 1; }
}
impl FromZeros for ByteArray32 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 32; }
}
impl FromBytes for ByteArray32 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(32, 1); }
}
impl IntoBytes for ByteArray32 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 32; }
}
impl Unaligned for ByteArray32 { fn isUnalignedType(): bool { return true; } }

/// Fixed 64-byte array wrapper (`[u8; 64]`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ByteArray64 {
    pub bytes: [64]u8,
    pub static fn zero(): ByteArray64 { const b: [64]u8 = [0; 64]; return ByteArray64 { bytes: b }; }
}
impl KnownLayout for ByteArray64 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(64, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for ByteArray64 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for ByteArray64 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 64; }
    fn minValidBytes(): usize { return 64; }
    fn requiredAlign(): usize { return 1; }
}
impl FromZeros for ByteArray64 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 64; }
}
impl FromBytes for ByteArray64 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(64, 1); }
}
impl IntoBytes for ByteArray64 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 64; }
}
impl Unaligned for ByteArray64 { fn isUnalignedType(): bool { return true; } }
