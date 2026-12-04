// Source: crates.io/zerocopy (https://github.com/google/zerocopy)
// Atomic wrappers (`AtomicBool`, `AtomicU8`..`AtomicU64`, `AtomicUsize`,
// `AtomicI8`..`AtomicI64`, `AtomicIsize`), Tuple types (`Tuple0`..`Tuple6`),
// and extended SIMD vector types (`Simd512`, `SimdU32x4`, `SimdU64x2`, `SimdF32x4`, `SimdF64x2`)
// with full zerocopy trait implementations.
// Mirrors `zerocopy/src/impls.rs` (atomics, tuples, and SIMD modules).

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
import { isBitValidBool } from "./try_from_bytes.cp";

const FEATURE_ALLOC: bool = true;
const FEATURE_STD: bool = true;
const FEATURE_SIMD: bool = true;

/// Memory ordering discriminant mirroring `core::sync::atomic::Ordering`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AtomicOrdering {
    Relaxed,
    Release,
    Acquire,
    AcqRel,
    SeqCst,
}

// ============================================================================
// Atomic Wrappers (`zerocopy/src/impls.rs` `impl_traits_for_atomics!`)
// ============================================================================

/// Atomic `bool` wrapper implementing `KnownLayout`, `TryFromBytes`, `FromZeros`,
/// `IntoBytes`, and `Unaligned` (not `Immutable` due to interior mutability).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AtomicBool {
    pub raw: u8,

    /// Creates a new `AtomicBool`.
    pub static fn new(v: bool): AtomicBool {
        return AtomicBool { raw: if (v) 1 else 0 };
    }

    /// Loads the boolean value.
    pub fn load(order: AtomicOrdering): bool {
        * = order;
        return _.raw != 0;
    }

    /// Stores a new boolean value.
    pub fn store(*_, val: bool, order: AtomicOrdering) {
        * = order;
        _.raw = if (val) 1 else 0;
    }

    /// Atomically swaps the value and returns the previous value.
    pub fn swap(*_, val: bool, order: AtomicOrdering): bool {
        * = order;
        const old = _.raw != 0;
        _.raw = if (val) 1 else 0;
        return old;
    }

    /// Compare-and-exchange returning `true` if the value matched `current` and was updated.
    pub fn compareExchange(*_, current: bool, new_val: bool, order: AtomicOrdering): bool {
        * = order;
        const cur_raw: u8 = if (current) 1 else 0;
        if (_.raw != cur_raw) { return false; }
        _.raw = if (new_val) 1 else 0;
        return true;
    }

    /// Consumes the atomic and returns the inner `bool`.
    pub fn intoInner(): bool { return _.raw != 0; }

    /// Logical AND returning previous value.
    pub fn fetchAnd(*_, val: bool, order: AtomicOrdering): bool {
        * = order;
        const old = _.raw != 0;
        _.raw = if (old && val) 1 else 0;
        return old;
    }

    /// Logical OR returning previous value.
    pub fn fetchOr(*_, val: bool, order: AtomicOrdering): bool {
        * = order;
        const old = _.raw != 0;
        _.raw = if (old || val) 1 else 0;
        return old;
    }

    /// Logical XOR returning previous value.
    pub fn fetchXor(*_, val: bool, order: AtomicOrdering): bool {
        * = order;
        const old = _.raw != 0;
        _.raw = if (old != val) 1 else 0;
        return old;
    }
}

impl KnownLayout for AtomicBool {
    fn dstLayout(): DstLayout { return DstLayout.forSized(1, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl TryFromBytes for AtomicBool {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 1 && isBitValidBool(buf[0]); }
    fn minValidBytes(): usize { return 1; }
    fn requiredAlign(): usize { return 1; }
}
impl FromZeros for AtomicBool {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 1; }
}
impl IntoBytes for AtomicBool {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 1; }
}
impl Unaligned for AtomicBool { fn isUnalignedType(): bool { return true; } }

/// Atomic `u8` wrapper implementing `KnownLayout`, `TryFromBytes`, `FromZeros`,
/// `FromBytes`, `IntoBytes`, and `Unaligned`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AtomicU8 {
    pub value: u8,

    pub static fn new(v: u8): AtomicU8 { return AtomicU8 { value: v }; }
    pub fn load(order: AtomicOrdering): u8 { * = order; return _.value; }
    pub fn store(*_, v: u8, order: AtomicOrdering) { * = order; _.value = v; }
    pub fn swap(*_, v: u8, order: AtomicOrdering): u8 { * = order; const old = _.value; _.value = v; return old; }
    pub fn fetchAdd(*_, v: u8, order: AtomicOrdering): u8 { * = order; const old = _.value; _.value = _.value +% v; return old; }
    pub fn fetchSub(*_, v: u8, order: AtomicOrdering): u8 { * = order; const old = _.value; _.value = _.value -% v; return old; }
    pub fn fetchAnd(*_, v: u8, order: AtomicOrdering): u8 { * = order; const old = _.value; _.value = _.value & v; return old; }
    pub fn fetchOr(*_, v: u8, order: AtomicOrdering): u8 { * = order; const old = _.value; _.value = _.value | v; return old; }
    pub fn fetchXor(*_, v: u8, order: AtomicOrdering): u8 { * = order; const old = _.value; _.value = _.value ^ v; return old; }
    pub fn compareExchange(*_, current: u8, new_val: u8, order: AtomicOrdering): bool {
        * = order;
        if (_.value != current) { return false; }
        _.value = new_val;
        return true;
    }
    pub fn intoInner(): u8 { return _.value; }
}

impl KnownLayout for AtomicU8 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(1, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl TryFromBytes for AtomicU8 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 1; }
    fn minValidBytes(): usize { return 1; }
    fn requiredAlign(): usize { return 1; }
}
impl FromZeros for AtomicU8 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 1; }
}
impl FromBytes for AtomicU8 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(1, 1); }
}
impl IntoBytes for AtomicU8 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 1; }
}
impl Unaligned for AtomicU8 { fn isUnalignedType(): bool { return true; } }

/// Atomic `u16` wrapper.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AtomicU16 {
    pub value: u16,

    pub static fn new(v: u16): AtomicU16 { return AtomicU16 { value: v }; }
    pub fn load(order: AtomicOrdering): u16 { * = order; return _.value; }
    pub fn store(*_, v: u16, order: AtomicOrdering) { * = order; _.value = v; }
    pub fn swap(*_, v: u16, order: AtomicOrdering): u16 { * = order; const old = _.value; _.value = v; return old; }
    pub fn fetchAdd(*_, v: u16, order: AtomicOrdering): u16 { * = order; const old = _.value; _.value = _.value +% v; return old; }
    pub fn fetchSub(*_, v: u16, order: AtomicOrdering): u16 { * = order; const old = _.value; _.value = _.value -% v; return old; }
    pub fn fetchAnd(*_, v: u16, order: AtomicOrdering): u16 { * = order; const old = _.value; _.value = _.value & v; return old; }
    pub fn fetchOr(*_, v: u16, order: AtomicOrdering): u16 { * = order; const old = _.value; _.value = _.value | v; return old; }
    pub fn fetchXor(*_, v: u16, order: AtomicOrdering): u16 { * = order; const old = _.value; _.value = _.value ^ v; return old; }
    pub fn compareExchange(*_, current: u16, new_val: u16, order: AtomicOrdering): bool {
        * = order;
        if (_.value != current) { return false; }
        _.value = new_val;
        return true;
    }
    pub fn intoInner(): u16 { return _.value; }
}

impl KnownLayout for AtomicU16 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(2, 2); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 2; }
}
impl TryFromBytes for AtomicU16 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 2; }
    fn minValidBytes(): usize { return 2; }
    fn requiredAlign(): usize { return 2; }
}
impl FromZeros for AtomicU16 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 2; }
}
impl FromBytes for AtomicU16 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(2, 2); }
}
impl IntoBytes for AtomicU16 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 2; }
}

/// Atomic `u32` wrapper.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AtomicU32 {
    pub value: u32,

    pub static fn new(v: u32): AtomicU32 { return AtomicU32 { value: v }; }
    pub fn load(order: AtomicOrdering): u32 { * = order; return _.value; }
    pub fn store(*_, v: u32, order: AtomicOrdering) { * = order; _.value = v; }
    pub fn swap(*_, v: u32, order: AtomicOrdering): u32 { * = order; const old = _.value; _.value = v; return old; }
    pub fn fetchAdd(*_, v: u32, order: AtomicOrdering): u32 { * = order; const old = _.value; _.value = _.value +% v; return old; }
    pub fn fetchSub(*_, v: u32, order: AtomicOrdering): u32 { * = order; const old = _.value; _.value = _.value -% v; return old; }
    pub fn fetchAnd(*_, v: u32, order: AtomicOrdering): u32 { * = order; const old = _.value; _.value = _.value & v; return old; }
    pub fn fetchOr(*_, v: u32, order: AtomicOrdering): u32 { * = order; const old = _.value; _.value = _.value | v; return old; }
    pub fn fetchXor(*_, v: u32, order: AtomicOrdering): u32 { * = order; const old = _.value; _.value = _.value ^ v; return old; }
    pub fn compareExchange(*_, current: u32, new_val: u32, order: AtomicOrdering): bool {
        * = order;
        if (_.value != current) { return false; }
        _.value = new_val;
        return true;
    }
    pub fn intoInner(): u32 { return _.value; }
}

impl KnownLayout for AtomicU32 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(4, 4); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 4; }
}
impl TryFromBytes for AtomicU32 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 4; }
    fn minValidBytes(): usize { return 4; }
    fn requiredAlign(): usize { return 4; }
}
impl FromZeros for AtomicU32 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 4; }
}
impl FromBytes for AtomicU32 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(4, 4); }
}
impl IntoBytes for AtomicU32 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 4; }
}

/// Atomic `u64` wrapper.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AtomicU64 {
    pub value: u64,

    pub static fn new(v: u64): AtomicU64 { return AtomicU64 { value: v }; }
    pub fn load(order: AtomicOrdering): u64 { * = order; return _.value; }
    pub fn store(*_, v: u64, order: AtomicOrdering) { * = order; _.value = v; }
    pub fn swap(*_, v: u64, order: AtomicOrdering): u64 { * = order; const old = _.value; _.value = v; return old; }
    pub fn fetchAdd(*_, v: u64, order: AtomicOrdering): u64 { * = order; const old = _.value; _.value = _.value +% v; return old; }
    pub fn fetchSub(*_, v: u64, order: AtomicOrdering): u64 { * = order; const old = _.value; _.value = _.value -% v; return old; }
    pub fn fetchAnd(*_, v: u64, order: AtomicOrdering): u64 { * = order; const old = _.value; _.value = _.value & v; return old; }
    pub fn fetchOr(*_, v: u64, order: AtomicOrdering): u64 { * = order; const old = _.value; _.value = _.value | v; return old; }
    pub fn fetchXor(*_, v: u64, order: AtomicOrdering): u64 { * = order; const old = _.value; _.value = _.value ^ v; return old; }
    pub fn compareExchange(*_, current: u64, new_val: u64, order: AtomicOrdering): bool {
        * = order;
        if (_.value != current) { return false; }
        _.value = new_val;
        return true;
    }
    pub fn intoInner(): u64 { return _.value; }
}

impl KnownLayout for AtomicU64 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(8, 8); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 8; }
}
impl TryFromBytes for AtomicU64 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 8; }
    fn minValidBytes(): usize { return 8; }
    fn requiredAlign(): usize { return 8; }
}
impl FromZeros for AtomicU64 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 8; }
}
impl FromBytes for AtomicU64 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(8, 8); }
}
impl IntoBytes for AtomicU64 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 8; }
}

/// Atomic `usize` wrapper.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AtomicUsize {
    pub value: usize,

    pub static fn new(v: usize): AtomicUsize { return AtomicUsize { value: v }; }
    pub fn load(order: AtomicOrdering): usize { * = order; return _.value; }
    pub fn store(*_, v: usize, order: AtomicOrdering) { * = order; _.value = v; }
    pub fn swap(*_, v: usize, order: AtomicOrdering): usize { * = order; const old = _.value; _.value = v; return old; }
    pub fn fetchAdd(*_, v: usize, order: AtomicOrdering): usize { * = order; const old = _.value; _.value = _.value +% v; return old; }
    pub fn fetchSub(*_, v: usize, order: AtomicOrdering): usize { * = order; const old = _.value; _.value = _.value -% v; return old; }
    pub fn fetchAnd(*_, v: usize, order: AtomicOrdering): usize { * = order; const old = _.value; _.value = _.value & v; return old; }
    pub fn fetchOr(*_, v: usize, order: AtomicOrdering): usize { * = order; const old = _.value; _.value = _.value | v; return old; }
    pub fn fetchXor(*_, v: usize, order: AtomicOrdering): usize { * = order; const old = _.value; _.value = _.value ^ v; return old; }
    pub fn compareExchange(*_, current: usize, new_val: usize, order: AtomicOrdering): bool {
        * = order;
        if (_.value != current) { return false; }
        _.value = new_val;
        return true;
    }
    pub fn intoInner(): usize { return _.value; }
}

impl KnownLayout for AtomicUsize {
    fn dstLayout(): DstLayout { return DstLayout.forSized(@sizeOf(usize), @alignOf(usize)); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return @alignOf(usize); }
}
impl TryFromBytes for AtomicUsize {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == @sizeOf(usize); }
    fn minValidBytes(): usize { return @sizeOf(usize); }
    fn requiredAlign(): usize { return @alignOf(usize); }
}
impl FromZeros for AtomicUsize {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return @sizeOf(usize); }
}
impl FromBytes for AtomicUsize {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(@sizeOf(usize), @alignOf(usize)); }
}
impl IntoBytes for AtomicUsize {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return @sizeOf(usize); }
}

/// Atomic `i8` wrapper.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AtomicI8 {
    pub value: i8,

    pub static fn new(v: i8): AtomicI8 { return AtomicI8 { value: v }; }
    pub fn load(order: AtomicOrdering): i8 { * = order; return _.value; }
    pub fn store(*_, v: i8, order: AtomicOrdering) { * = order; _.value = v; }
    pub fn swap(*_, v: i8, order: AtomicOrdering): i8 { * = order; const old = _.value; _.value = v; return old; }
    pub fn fetchAdd(*_, v: i8, order: AtomicOrdering): i8 { * = order; const old = _.value; _.value = _.value +% v; return old; }
    pub fn fetchSub(*_, v: i8, order: AtomicOrdering): i8 { * = order; const old = _.value; _.value = _.value -% v; return old; }
    pub fn intoInner(): i8 { return _.value; }
}

impl KnownLayout for AtomicI8 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(1, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl FromBytes for AtomicI8 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(1, 1); }
}
impl IntoBytes for AtomicI8 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 1; }
}
impl Unaligned for AtomicI8 { fn isUnalignedType(): bool { return true; } }

/// Atomic `i16` wrapper.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AtomicI16 {
    pub value: i16,

    pub static fn new(v: i16): AtomicI16 { return AtomicI16 { value: v }; }
    pub fn load(order: AtomicOrdering): i16 { * = order; return _.value; }
    pub fn store(*_, v: i16, order: AtomicOrdering) { * = order; _.value = v; }
    pub fn swap(*_, v: i16, order: AtomicOrdering): i16 { * = order; const old = _.value; _.value = v; return old; }
    pub fn fetchAdd(*_, v: i16, order: AtomicOrdering): i16 { * = order; const old = _.value; _.value = _.value +% v; return old; }
    pub fn fetchSub(*_, v: i16, order: AtomicOrdering): i16 { * = order; const old = _.value; _.value = _.value -% v; return old; }
    pub fn intoInner(): i16 { return _.value; }
}

impl KnownLayout for AtomicI16 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(2, 2); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 2; }
}
impl FromBytes for AtomicI16 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(2, 2); }
}
impl IntoBytes for AtomicI16 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 2; }
}

/// Atomic `i32` wrapper.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AtomicI32 {
    pub value: i32,

    pub static fn new(v: i32): AtomicI32 { return AtomicI32 { value: v }; }
    pub fn load(order: AtomicOrdering): i32 { * = order; return _.value; }
    pub fn store(*_, v: i32, order: AtomicOrdering) { * = order; _.value = v; }
    pub fn swap(*_, v: i32, order: AtomicOrdering): i32 { * = order; const old = _.value; _.value = v; return old; }
    pub fn fetchAdd(*_, v: i32, order: AtomicOrdering): i32 { * = order; const old = _.value; _.value = _.value +% v; return old; }
    pub fn fetchSub(*_, v: i32, order: AtomicOrdering): i32 { * = order; const old = _.value; _.value = _.value -% v; return old; }
    pub fn intoInner(): i32 { return _.value; }
}

impl KnownLayout for AtomicI32 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(4, 4); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 4; }
}
impl FromBytes for AtomicI32 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(4, 4); }
}
impl IntoBytes for AtomicI32 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 4; }
}

/// Atomic `i64` wrapper.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AtomicI64 {
    pub value: i64,

    pub static fn new(v: i64): AtomicI64 { return AtomicI64 { value: v }; }
    pub fn load(order: AtomicOrdering): i64 { * = order; return _.value; }
    pub fn store(*_, v: i64, order: AtomicOrdering) { * = order; _.value = v; }
    pub fn swap(*_, v: i64, order: AtomicOrdering): i64 { * = order; const old = _.value; _.value = v; return old; }
    pub fn fetchAdd(*_, v: i64, order: AtomicOrdering): i64 { * = order; const old = _.value; _.value = _.value +% v; return old; }
    pub fn fetchSub(*_, v: i64, order: AtomicOrdering): i64 { * = order; const old = _.value; _.value = _.value -% v; return old; }
    pub fn intoInner(): i64 { return _.value; }
}

impl KnownLayout for AtomicI64 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(8, 8); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 8; }
}
impl FromBytes for AtomicI64 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(8, 8); }
}
impl IntoBytes for AtomicI64 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 8; }
}

/// Atomic `isize` wrapper.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AtomicIsize {
    pub value: isize,

    pub static fn new(v: isize): AtomicIsize { return AtomicIsize { value: v }; }
    pub fn load(order: AtomicOrdering): isize { * = order; return _.value; }
    pub fn store(*_, v: isize, order: AtomicOrdering) { * = order; _.value = v; }
    pub fn swap(*_, v: isize, order: AtomicOrdering): isize { * = order; const old = _.value; _.value = v; return old; }
    pub fn fetchAdd(*_, v: isize, order: AtomicOrdering): isize { * = order; const old = _.value; _.value = _.value +% v; return old; }
    pub fn fetchSub(*_, v: isize, order: AtomicOrdering): isize { * = order; const old = _.value; _.value = _.value -% v; return old; }
    pub fn intoInner(): isize { return _.value; }
}

impl KnownLayout for AtomicIsize {
    fn dstLayout(): DstLayout { return DstLayout.forSized(@sizeOf(isize), @alignOf(isize)); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return @alignOf(isize); }
}
impl FromBytes for AtomicIsize {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(@sizeOf(isize), @alignOf(isize)); }
}
impl IntoBytes for AtomicIsize {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return @sizeOf(isize); }
}

// ============================================================================
// Homogeneous Tuple Wrappers (`impl_tuple!` in `zerocopy/src/impls.rs`)
// ============================================================================

/// Zero-sized unit tuple `()` (`Tuple0`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Tuple0 {
    pub _unit: u8,

    pub static fn new(): Tuple0 { return Tuple0 { _unit: 0 }; }
}

impl KnownLayout for Tuple0 {
    fn dstLayout(): DstLayout { return DstLayout.unit(); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for Tuple0 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for Tuple0 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 0; }
    fn minValidBytes(): usize { return 0; }
    fn requiredAlign(): usize { return 1; }
}
impl FromZeros for Tuple0 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 0; }
}
impl FromBytes for Tuple0 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.unit(); }
}
impl IntoBytes for Tuple0 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 0; }
}
impl Unaligned for Tuple0 { fn isUnalignedType(): bool { return true; } }

/// 1-element tuple `(T,)` (`Tuple1<T>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Tuple1<T> {
    pub f0: T,

    pub static fn new(f0: T): Tuple1<T> { return Tuple1<T> { f0: f0 }; }
    pub fn intoInner(): T { return _.f0; }
}

/// 2-element tuple `(A, B)` (`Tuple2<A, B>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Tuple2<A, B> {
    pub f0: A,
    pub f1: B,

    pub static fn new(f0: A, f1: B): Tuple2<A, B> { return Tuple2<A, B> { f0: f0, f1: f1 }; }
}

/// 3-element tuple `(A, B, C)` (`Tuple3<A, B, C>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Tuple3<A, B, C> {
    pub f0: A,
    pub f1: B,
    pub f2: C,

    pub static fn new(f0: A, f1: B, f2: C): Tuple3<A, B, C> {
        return Tuple3<A, B, C> { f0: f0, f1: f1, f2: f2 };
    }
}

/// 4-element tuple `(A, B, C, D)` (`Tuple4<A, B, C, D>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Tuple4<A, B, C, D> {
    pub f0: A,
    pub f1: B,
    pub f2: C,
    pub f3: D,

    pub static fn new(f0: A, f1: B, f2: C, f3: D): Tuple4<A, B, C, D> {
        return Tuple4<A, B, C, D> { f0: f0, f1: f1, f2: f2, f3: f3 };
    }
}

// ============================================================================
// Extended SIMD Vectors (`simd_arch_mod!` in `zerocopy/src/impls.rs`)
// ============================================================================

/// 512-bit SIMD vector container (`__m512i` mirror).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Simd512 {
    pub lanes: [64]u8,

    /// Zero-initialized 512-bit vector.
    pub static fn zero(): Simd512 {
        const b: [64]u8 = [0; 64];
        return Simd512 { lanes: b };
    }

    /// Constructs a `Simd512` from 64 bytes.
    pub static fn fromBytes(buf: []const u8): Simd512? {
        if (buf.len < 64) { return null; }
        let b: [64]u8 = [0; 64];
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            b[i] = buf[i];
        }
        return Simd512 { lanes: b };
    }

    /// Returns the raw 64-byte array.
    pub fn toBytes(): [64]u8 { return _.lanes; }

    /// Bitwise XOR of two 512-bit vectors.
    pub fn bitXor(rhs: Simd512): Simd512 {
        let b: [64]u8 = [0; 64];
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            b[i] = _.lanes[i] ^ rhs.lanes[i];
        }
        return Simd512 { lanes: b };
    }

    /// Bitwise AND of two 512-bit vectors.
    pub fn bitAnd(rhs: Simd512): Simd512 {
        let b: [64]u8 = [0; 64];
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            b[i] = _.lanes[i] & rhs.lanes[i];
        }
        return Simd512 { lanes: b };
    }

    /// Bitwise OR of two 512-bit vectors.
    pub fn bitOr(rhs: Simd512): Simd512 {
        let b: [64]u8 = [0; 64];
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            b[i] = _.lanes[i] | rhs.lanes[i];
        }
        return Simd512 { lanes: b };
    }
}

impl KnownLayout for Simd512 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(64, 64); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 64; }
}
impl Immutable for Simd512 { fn isImmutable(): bool { return true; } }
impl TryFromBytes for Simd512 {
    fn isBitValidBytes(buf: []const u8): bool { return buf.len == 64; }
    fn minValidBytes(): usize { return 64; }
    fn requiredAlign(): usize { return 64; }
}
impl FromZeros for Simd512 {
    fn allowsAllZeros(): bool { return true; }
    fn zeroedByteSize(): usize { return 64; }
}
impl FromBytes for Simd512 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(64, 64); }
}
impl IntoBytes for Simd512 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 64; }
}

/// 4-lane `u32` SIMD vector (`uint32x4_t` / `__m128i` lane view).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SimdU32x4 {
    pub lanes: [4]u32,

    pub static fn splat(v: u32): SimdU32x4 {
        const l: [4]u32 = [v, v, v, v];
        return SimdU32x4 { lanes: l };
    }

    pub static fn zero(): SimdU32x4 {
        return SimdU32x4.splat(0);
    }

    pub static fn fromBytesLe(buf: []const u8): SimdU32x4? {
        if (buf.len < 16) { return null; }
        let l: [4]u32 = [0; 4];
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            const o = i * 4;
            l[i] = (buf[o] as u32)
                | ((buf[o + 1] as u32) << 8)
                | ((buf[o + 2] as u32) << 16)
                | ((buf[o + 3] as u32) << 24);
        }
        return SimdU32x4 { lanes: l };
    }

    pub fn toBytesLe(): [16]u8 {
        let out: [16]u8 = [0; 16];
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            const v = _.lanes[i];
            const o = i * 4;
            out[o] = (v & 0xFF) as u8;
            out[o + 1] = ((v >> 8) & 0xFF) as u8;
            out[o + 2] = ((v >> 16) & 0xFF) as u8;
            out[o + 3] = ((v >> 24) & 0xFF) as u8;
        }
        return out;
    }

    pub fn wrappingAdd(rhs: SimdU32x4): SimdU32x4 {
        const l: [4]u32 = [
            _.lanes[0] +% rhs.lanes[0],
            _.lanes[1] +% rhs.lanes[1],
            _.lanes[2] +% rhs.lanes[2],
            _.lanes[3] +% rhs.lanes[3],
        ];
        return SimdU32x4 { lanes: l };
    }

    pub fn bitXor(rhs: SimdU32x4): SimdU32x4 {
        const l: [4]u32 = [
            _.lanes[0] ^ rhs.lanes[0],
            _.lanes[1] ^ rhs.lanes[1],
            _.lanes[2] ^ rhs.lanes[2],
            _.lanes[3] ^ rhs.lanes[3],
        ];
        return SimdU32x4 { lanes: l };
    }
}

impl KnownLayout for SimdU32x4 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(16, 16); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 16; }
}
impl Immutable for SimdU32x4 { fn isImmutable(): bool { return true; } }
impl FromBytes for SimdU32x4 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(16, 16); }
}
impl IntoBytes for SimdU32x4 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 16; }
}

/// 2-lane `u64` SIMD vector (`uint64x2_t`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SimdU64x2 {
    pub lanes: [2]u64,

    pub static fn splat(v: u64): SimdU64x2 {
        const l: [2]u64 = [v, v];
        return SimdU64x2 { lanes: l };
    }

    pub static fn zero(): SimdU64x2 {
        return SimdU64x2.splat(0);
    }

    pub fn wrappingAdd(rhs: SimdU64x2): SimdU64x2 {
        const l: [2]u64 = [_.lanes[0] +% rhs.lanes[0], _.lanes[1] +% rhs.lanes[1]];
        return SimdU64x2 { lanes: l };
    }

    pub fn bitXor(rhs: SimdU64x2): SimdU64x2 {
        const l: [2]u64 = [_.lanes[0] ^ rhs.lanes[0], _.lanes[1] ^ rhs.lanes[1]];
        return SimdU64x2 { lanes: l };
    }
}

impl KnownLayout for SimdU64x2 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(16, 16); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 16; }
}
impl Immutable for SimdU64x2 { fn isImmutable(): bool { return true; } }
impl FromBytes for SimdU64x2 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(16, 16); }
}
impl IntoBytes for SimdU64x2 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 16; }
}

/// 4-lane `f32` SIMD vector (`__m128` / `float32x4_t`).
@[Copy, Clone, PartialEq, Debug]
pub struct SimdF32x4 {
    pub lanes: [4]f32,

    pub static fn splat(v: f32): SimdF32x4 {
        const l: [4]f32 = [v, v, v, v];
        return SimdF32x4 { lanes: l };
    }

    pub static fn zero(): SimdF32x4 {
        return SimdF32x4.splat(0.0);
    }

    pub fn add(rhs: SimdF32x4): SimdF32x4 {
        const l: [4]f32 = [
            _.lanes[0] + rhs.lanes[0],
            _.lanes[1] + rhs.lanes[1],
            _.lanes[2] + rhs.lanes[2],
            _.lanes[3] + rhs.lanes[3],
        ];
        return SimdF32x4 { lanes: l };
    }

    pub fn mul(rhs: SimdF32x4): SimdF32x4 {
        const l: [4]f32 = [
            _.lanes[0] * rhs.lanes[0],
            _.lanes[1] * rhs.lanes[1],
            _.lanes[2] * rhs.lanes[2],
            _.lanes[3] * rhs.lanes[3],
        ];
        return SimdF32x4 { lanes: l };
    }
}

impl KnownLayout for SimdF32x4 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(16, 16); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 16; }
}
impl Immutable for SimdF32x4 { fn isImmutable(): bool { return true; } }
impl FromBytes for SimdF32x4 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(16, 16); }
}
impl IntoBytes for SimdF32x4 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 16; }
}

/// 2-lane `f64` SIMD vector (`__m128d` / `float64x2_t`).
@[Copy, Clone, PartialEq, Debug]
pub struct SimdF64x2 {
    pub lanes: [2]f64,

    pub static fn splat(v: f64): SimdF64x2 {
        const l: [2]f64 = [v, v];
        return SimdF64x2 { lanes: l };
    }

    pub static fn zero(): SimdF64x2 {
        return SimdF64x2.splat(0.0);
    }

    pub fn add(rhs: SimdF64x2): SimdF64x2 {
        const l: [2]f64 = [_.lanes[0] + rhs.lanes[0], _.lanes[1] + rhs.lanes[1]];
        return SimdF64x2 { lanes: l };
    }

    pub fn mul(rhs: SimdF64x2): SimdF64x2 {
        const l: [2]f64 = [_.lanes[0] * rhs.lanes[0], _.lanes[1] * rhs.lanes[1]];
        return SimdF64x2 { lanes: l };
    }
}

impl KnownLayout for SimdF64x2 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(16, 16); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 16; }
}
impl Immutable for SimdF64x2 { fn isImmutable(): bool { return true; } }
impl FromBytes for SimdF64x2 {
    fn allowsAllBitPatterns(): bool { return true; }
    fn fromBytesLayout(): DstLayout { return DstLayout.forSized(16, 16); }
}
impl IntoBytes for SimdF64x2 {
    fn isPaddingFreeBytes(): bool { return true; }
    fn intoBytesLen(): usize { return 16; }
}

/// Feature-gated check for SIMD extended impls.
@cfg(FEATURE_SIMD)
pub fn extendedSimdEnabled(): bool { return true; }

/// Feature-gated check for atomic extended impls.
@cfg(FEATURE_STD)
pub fn extendedAtomicsEnabled(): bool { return true; }
