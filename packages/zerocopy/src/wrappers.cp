// Source: crates.io/zerocopy (https://github.com/google/zerocopy)
// Wrapper types `Unalign<T>`, `MaybeUninit<T>`, and `ReadOnly<T>`.
// Mirrors `zerocopy/src/wrappers.rs`.

import { copyBytes, zeroBytes } from "./util.cp";
import { DstLayout } from "./layout.cp";
import { Unaligned, KnownLayout, Immutable } from "./traits_core.cp";

const FEATURE_ALLOC: bool = true;
const FEATURE_STD: bool = true;

/// Macro migrated from Rust `impl_read_only_fmt!` generating formatting helper
/// methods for `ReadOnly<T>` wrappers.
pub macro impl_read_only_fmt(target) {
    pub fn read_only_fmt_tag(): string {
        return "ReadOnly";
    }
}

/// A type with no alignment requirement (`zerocopy::Unalign<T>`).
///
/// `Unalign` wraps a value of type `T`, removing its alignment requirement so that
/// it can be placed in packed structs or cast from arbitrarily aligned byte slices
/// without alignment checks.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Unalign<T> {
    /// Stored inner value (accesses are value-copied to avoid misaligned references).
    pub inner: T,

    /// Constructs a new `Unalign<T>` wrapping `val` (`Unalign::new`).
    pub static fn new(val: T): Unalign<T> {
        return Unalign<T> { inner: val };
    }

    /// Consumes the `Unalign<T>` and returns the inner `T` (`Unalign::into_inner`).
    pub fn intoInner(): T {
        return _.inner;
    }

    /// Returns a copy of the inner `T` (`Unalign::get`).
    pub fn get(): T {
        return _.inner;
    }

    /// Replaces the inner value with `val` (`Unalign::set`).
    pub fn set(*_, val: T) {
        _.inner = val;
    }

    /// Swaps the inner value with `val` and returns the previous value (`Unalign::replace`).
    pub fn replace(*_, val: T): T {
        const old = _.inner;
        _.inner = val;
        return old;
    }

    /// Returns the alignment of `Unalign<T>`, which is always `1`.
    pub static fn alignBytes(): usize {
        return 1;
    }

    /// Returns the byte size of `Unalign<T>`, equal to `@sizeOf(T)`.
    pub static fn sizeBytes(): usize {
        return @sizeOf(T);
    }

    /// Returns the `DstLayout` of `Unalign<T>` (size `@sizeOf(T)`, alignment `1`).
    pub static fn dstLayout(): DstLayout {
        return DstLayout.forSized(@sizeOf(T), 1);
    }
}

/// Byte-backed unaligned storage for 2-byte values (`Unalign<u16>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UnalignU16 {
    pub bytes: [2]u8,

    /// Constructs an `UnalignU16` from a `u16`.
    pub static fn new(v: u16): UnalignU16 {
        const b: [2]u8 = [(v & 0xFF) as u8, ((v >> 8) & 0xFF) as u8];
        return UnalignU16 { bytes: b };
    }

    /// Constructs an `UnalignU16` from raw bytes.
    pub static fn fromBytes(buf: []const u8): UnalignU16? {
        if (buf.len < 2) { return null; }
        const b: [2]u8 = [buf[0], buf[1]];
        return UnalignU16 { bytes: b };
    }

    /// Returns the inner `u16`.
    pub fn get(): u16 {
        return (_.bytes[0] as u16) | ((_.bytes[1] as u16) << 8);
    }

    /// Updates the inner `u16`.
    pub fn set(*_, v: u16) {
        _.bytes[0] = (v & 0xFF) as u8;
        _.bytes[1] = ((v >> 8) & 0xFF) as u8;
    }

    /// Returns the raw 2-byte array.
    pub fn asBytes(): [2]u8 { return _.bytes; }
}

impl Unaligned for UnalignU16 {
    fn isUnalignedType(): bool { return true; }
}
impl KnownLayout for UnalignU16 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(2, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for UnalignU16 {
    fn isImmutable(): bool { return true; }
}

/// Byte-backed unaligned storage for 4-byte values (`Unalign<u32>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UnalignU32 {
    pub bytes: [4]u8,

    /// Constructs an `UnalignU32` from a `u32`.
    pub static fn new(v: u32): UnalignU32 {
        const b: [4]u8 = [
            (v & 0xFF) as u8,
            ((v >> 8) & 0xFF) as u8,
            ((v >> 16) & 0xFF) as u8,
            ((v >> 24) & 0xFF) as u8,
        ];
        return UnalignU32 { bytes: b };
    }

    /// Constructs an `UnalignU32` from raw bytes.
    pub static fn fromBytes(buf: []const u8): UnalignU32? {
        if (buf.len < 4) { return null; }
        const b: [4]u8 = [buf[0], buf[1], buf[2], buf[3]];
        return UnalignU32 { bytes: b };
    }

    /// Returns the inner `u32`.
    pub fn get(): u32 {
        return (_.bytes[0] as u32)
            | ((_.bytes[1] as u32) << 8)
            | ((_.bytes[2] as u32) << 16)
            | ((_.bytes[3] as u32) << 24);
    }

    /// Updates the inner `u32`.
    pub fn set(*_, v: u32) {
        _.bytes[0] = (v & 0xFF) as u8;
        _.bytes[1] = ((v >> 8) & 0xFF) as u8;
        _.bytes[2] = ((v >> 16) & 0xFF) as u8;
        _.bytes[3] = ((v >> 24) & 0xFF) as u8;
    }

    /// Returns the raw 4-byte array.
    pub fn asBytes(): [4]u8 { return _.bytes; }
}

impl Unaligned for UnalignU32 {
    fn isUnalignedType(): bool { return true; }
}
impl KnownLayout for UnalignU32 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(4, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for UnalignU32 {
    fn isImmutable(): bool { return true; }
}

/// Byte-backed unaligned storage for 8-byte values (`Unalign<u64>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UnalignU64 {
    pub bytes: [8]u8,

    /// Constructs an `UnalignU64` from a `u64`.
    pub static fn new(v: u64): UnalignU64 {
        let b: [8]u8 = [0; 8];
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            b[i] = ((v >> ((i * 8) as u6)) & 0xFF) as u8;
        }
        return UnalignU64 { bytes: b };
    }

    /// Constructs an `UnalignU64` from raw bytes.
    pub static fn fromBytes(buf: []const u8): UnalignU64? {
        if (buf.len < 8) { return null; }
        const b: [8]u8 = [buf[0], buf[1], buf[2], buf[3], buf[4], buf[5], buf[6], buf[7]];
        return UnalignU64 { bytes: b };
    }

    /// Returns the inner `u64`.
    pub fn get(): u64 {
        let v: u64 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            v = v | ((_.bytes[i] as u64) << ((i * 8) as u6));
        }
        return v;
    }

    /// Updates the inner `u64`.
    pub fn set(*_, v: u64) {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            _.bytes[i] = ((v >> ((i * 8) as u6)) & 0xFF) as u8;
        }
    }

    /// Returns the raw 8-byte array.
    pub fn asBytes(): [8]u8 { return _.bytes; }
}

impl Unaligned for UnalignU64 {
    fn isUnalignedType(): bool { return true; }
}
impl KnownLayout for UnalignU64 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(8, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for UnalignU64 {
    fn isImmutable(): bool { return true; }
}

/// A wrapper type that may hold an uninitialized value (`zerocopy::MaybeUninit<T>`).
///
/// Tracks initialization state explicitly so that `assumeInit` / `assumeInitRead`
/// can be safely checked or asserted in CP without undefined behavior.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MaybeUninit<T> {
    /// Underlying value slot.
    pub slot: T,
    /// Whether `slot` has been initialized.
    pub initialized: bool,

    /// Creates an initialized `MaybeUninit<T>` (`MaybeUninit::new`).
    pub static fn new(val: T): MaybeUninit<T> {
        return MaybeUninit<T> { slot: val, initialized: true };
    }

    /// Creates an uninitialized `MaybeUninit<T>` backed by a default placeholder (`MaybeUninit::uninit`).
    pub static fn uninit(placeholder: T): MaybeUninit<T> {
        return MaybeUninit<T> { slot: placeholder, initialized: false };
    }

    /// Creates a zero-initialized `MaybeUninit<T>` (`MaybeUninit::zeroed`).
    pub static fn zeroed(zero_val: T): MaybeUninit<T> {
        return MaybeUninit<T> { slot: zero_val, initialized: true };
    }

    /// Returns `true` if the value has been initialized.
    pub fn isInit(): bool {
        return _.initialized;
    }

    /// Writes `val` into the slot and marks it initialized (`MaybeUninit::write`).
    pub fn write(*_, val: T): T {
        _.slot = val;
        _.initialized = true;
        return _.slot;
    }

    /// Extracts the initialized value, or returns `null` if uninitialized (`MaybeUninit::assume_init`).
    pub fn assumeInit(): T? {
        if (!_.initialized) { return null; }
        return _.slot;
    }

    /// Reads the value unconditionally (caller asserts initialization) (`MaybeUninit::assume_init_read`).
    pub fn assumeInitRead(): T {
        return _.slot;
    }

    /// Resets the slot back to uninitialized state.
    pub fn markUninit(*_) {
        _.initialized = false;
    }
}

/// A read-only wrapper preventing interior mutation (`zerocopy::ReadOnly<T>`).
///
/// Mirrors `zerocopy::wrappers::ReadOnly<T>`. Useful for wrapping types containing
/// `UnsafeCell` when only immutable access is desired.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ReadOnly<T> {
    pub inner: T,

    /// Wraps `val` in a `ReadOnly<T>` (`ReadOnly::new`).
    pub static fn new(val: T): ReadOnly<T> {
        return ReadOnly<T> { inner: val };
    }

    /// Unwraps and returns the inner `T` (`ReadOnly::into_inner`).
    pub fn intoInner(): T {
        return _.inner;
    }

    /// Returns a read-only copy of the inner value (`Deref` equivalent).
    pub fn get(): T {
        return _.inner;
    }
}

/// Feature-gated helper indicating allocator-backed wrapper utilities are active.
@cfg(FEATURE_ALLOC)
pub fn wrappersAllocEnabled(): bool {
    return true;
}

/// Feature-gated helper indicating standard library wrapper formatting is active.
@cfg(FEATURE_STD)
pub fn wrappersStdEnabled(): bool {
    return true;
}

// ============================================================================
// Extended Unaligned Wrappers: UnalignU128, UnalignI16..I128, UnalignF32/F64,
// UninitByteBuf, and ReadOnlyBytes
// ============================================================================

/// Byte-backed unaligned storage for 16-byte `u128` values (`Unalign<u128>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UnalignU128 {
    pub bytes: [16]u8,

    pub static fn new(v: u128): UnalignU128 {
        let b: [16]u8 = [0; 16];
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            b[i] = ((v >> ((i * 8) as u7)) & 0xFF) as u8;
        }
        return UnalignU128 { bytes: b };
    }

    pub static fn fromBytes(buf: []const u8): UnalignU128? {
        if (buf.len < 16) { return null; }
        let b: [16]u8 = [0; 16];
        let i: usize = 0;
        while (i < 16) : (i += 1) { b[i] = buf[i]; }
        return UnalignU128 { bytes: b };
    }

    pub fn get(): u128 {
        let v: u128 = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            v = v | ((_.bytes[i] as u128) << ((i * 8) as u7));
        }
        return v;
    }

    pub fn set(*_, v: u128) {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            _.bytes[i] = ((v >> ((i * 8) as u7)) & 0xFF) as u8;
        }
    }

    pub fn asBytes(): [16]u8 { return _.bytes; }
}

impl Unaligned for UnalignU128 { fn isUnalignedType(): bool { return true; } }
impl KnownLayout for UnalignU128 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(16, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for UnalignU128 { fn isImmutable(): bool { return true; } }

/// Byte-backed unaligned storage for `i16` values (`Unalign<i16>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UnalignI16 {
    pub bytes: [2]u8,

    pub static fn new(v: i16): UnalignI16 {
        const raw: u16 = @bitCast(v);
        const b: [2]u8 = [(raw & 0xFF) as u8, ((raw >> 8) & 0xFF) as u8];
        return UnalignI16 { bytes: b };
    }

    pub static fn fromBytes(buf: []const u8): UnalignI16? {
        if (buf.len < 2) { return null; }
        const b: [2]u8 = [buf[0], buf[1]];
        return UnalignI16 { bytes: b };
    }

    pub fn get(): i16 {
        const raw: u16 = (_.bytes[0] as u16) | ((_.bytes[1] as u16) << 8);
        const res: i16 = @bitCast(raw);
        return res;
    }

    pub fn set(*_, v: i16) {
        const raw: u16 = @bitCast(v);
        _.bytes[0] = (raw & 0xFF) as u8;
        _.bytes[1] = ((raw >> 8) & 0xFF) as u8;
    }

    pub fn asBytes(): [2]u8 { return _.bytes; }
}

impl Unaligned for UnalignI16 { fn isUnalignedType(): bool { return true; } }
impl KnownLayout for UnalignI16 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(2, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for UnalignI16 { fn isImmutable(): bool { return true; } }

/// Byte-backed unaligned storage for `i32` values (`Unalign<i32>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UnalignI32 {
    pub bytes: [4]u8,

    pub static fn new(v: i32): UnalignI32 {
        const raw: u32 = @bitCast(v);
        const b: [4]u8 = [
            (raw & 0xFF) as u8,
            ((raw >> 8) & 0xFF) as u8,
            ((raw >> 16) & 0xFF) as u8,
            ((raw >> 24) & 0xFF) as u8,
        ];
        return UnalignI32 { bytes: b };
    }

    pub static fn fromBytes(buf: []const u8): UnalignI32? {
        if (buf.len < 4) { return null; }
        const b: [4]u8 = [buf[0], buf[1], buf[2], buf[3]];
        return UnalignI32 { bytes: b };
    }

    pub fn get(): i32 {
        const raw: u32 = (_.bytes[0] as u32)
            | ((_.bytes[1] as u32) << 8)
            | ((_.bytes[2] as u32) << 16)
            | ((_.bytes[3] as u32) << 24);
        const res: i32 = @bitCast(raw);
        return res;
    }

    pub fn set(*_, v: i32) {
        const raw: u32 = @bitCast(v);
        _.bytes[0] = (raw & 0xFF) as u8;
        _.bytes[1] = ((raw >> 8) & 0xFF) as u8;
        _.bytes[2] = ((raw >> 16) & 0xFF) as u8;
        _.bytes[3] = ((raw >> 24) & 0xFF) as u8;
    }

    pub fn asBytes(): [4]u8 { return _.bytes; }
}

impl Unaligned for UnalignI32 { fn isUnalignedType(): bool { return true; } }
impl KnownLayout for UnalignI32 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(4, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for UnalignI32 { fn isImmutable(): bool { return true; } }

/// Byte-backed unaligned storage for `i64` values (`Unalign<i64>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UnalignI64 {
    pub bytes: [8]u8,

    pub static fn new(v: i64): UnalignI64 {
        const raw: u64 = @bitCast(v);
        let b: [8]u8 = [0; 8];
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            b[i] = ((raw >> ((i * 8) as u6)) & 0xFF) as u8;
        }
        return UnalignI64 { bytes: b };
    }

    pub static fn fromBytes(buf: []const u8): UnalignI64? {
        if (buf.len < 8) { return null; }
        const b: [8]u8 = [buf[0], buf[1], buf[2], buf[3], buf[4], buf[5], buf[6], buf[7]];
        return UnalignI64 { bytes: b };
    }

    pub fn get(): i64 {
        let raw: u64 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            raw = raw | ((_.bytes[i] as u64) << ((i * 8) as u6));
        }
        const res: i64 = @bitCast(raw);
        return res;
    }

    pub fn set(*_, v: i64) {
        const raw: u64 = @bitCast(v);
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            _.bytes[i] = ((raw >> ((i * 8) as u6)) & 0xFF) as u8;
        }
    }

    pub fn asBytes(): [8]u8 { return _.bytes; }
}

impl Unaligned for UnalignI64 { fn isUnalignedType(): bool { return true; } }
impl KnownLayout for UnalignI64 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(8, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for UnalignI64 { fn isImmutable(): bool { return true; } }

/// Byte-backed unaligned storage for `f32` values (`Unalign<f32>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UnalignF32 {
    pub bytes: [4]u8,

    pub static fn new(v: f32): UnalignF32 {
        const raw: u32 = @bitCast(v);
        const b: [4]u8 = [
            (raw & 0xFF) as u8,
            ((raw >> 8) & 0xFF) as u8,
            ((raw >> 16) & 0xFF) as u8,
            ((raw >> 24) & 0xFF) as u8,
        ];
        return UnalignF32 { bytes: b };
    }

    pub static fn fromBytes(buf: []const u8): UnalignF32? {
        if (buf.len < 4) { return null; }
        const b: [4]u8 = [buf[0], buf[1], buf[2], buf[3]];
        return UnalignF32 { bytes: b };
    }

    pub fn get(): f32 {
        const raw: u32 = (_.bytes[0] as u32)
            | ((_.bytes[1] as u32) << 8)
            | ((_.bytes[2] as u32) << 16)
            | ((_.bytes[3] as u32) << 24);
        const res: f32 = @bitCast(raw);
        return res;
    }

    pub fn set(*_, v: f32) {
        const raw: u32 = @bitCast(v);
        _.bytes[0] = (raw & 0xFF) as u8;
        _.bytes[1] = ((raw >> 8) & 0xFF) as u8;
        _.bytes[2] = ((raw >> 16) & 0xFF) as u8;
        _.bytes[3] = ((raw >> 24) & 0xFF) as u8;
    }

    pub fn asBytes(): [4]u8 { return _.bytes; }
}

impl Unaligned for UnalignF32 { fn isUnalignedType(): bool { return true; } }
impl KnownLayout for UnalignF32 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(4, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for UnalignF32 { fn isImmutable(): bool { return true; } }

/// Byte-backed unaligned storage for `f64` values (`Unalign<f64>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UnalignF64 {
    pub bytes: [8]u8,

    pub static fn new(v: f64): UnalignF64 {
        const raw: u64 = @bitCast(v);
        let b: [8]u8 = [0; 8];
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            b[i] = ((raw >> ((i * 8) as u6)) & 0xFF) as u8;
        }
        return UnalignF64 { bytes: b };
    }

    pub static fn fromBytes(buf: []const u8): UnalignF64? {
        if (buf.len < 8) { return null; }
        const b: [8]u8 = [buf[0], buf[1], buf[2], buf[3], buf[4], buf[5], buf[6], buf[7]];
        return UnalignF64 { bytes: b };
    }

    pub fn get(): f64 {
        let raw: u64 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            raw = raw | ((_.bytes[i] as u64) << ((i * 8) as u6));
        }
        const res: f64 = @bitCast(raw);
        return res;
    }

    pub fn set(*_, v: f64) {
        const raw: u64 = @bitCast(v);
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            _.bytes[i] = ((raw >> ((i * 8) as u6)) & 0xFF) as u8;
        }
    }

    pub fn asBytes(): [8]u8 { return _.bytes; }
}

impl Unaligned for UnalignF64 { fn isUnalignedType(): bool { return true; } }
impl KnownLayout for UnalignF64 {
    fn dstLayout(): DstLayout { return DstLayout.forSized(8, 1); }
    fn isSizedLayout(): bool { return true; }
    fn layoutAlign(): usize { return 1; }
}
impl Immutable for UnalignF64 { fn isImmutable(): bool { return true; } }

/// Partially-initialized mutable byte buffer tracking its initialized prefix length
/// (`MaybeUninit<[u8]>` slice builder).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UninitByteBuf {
    pub storage: []u8,
    pub init_len: usize,

    pub static fn new(storage: []u8): UninitByteBuf {
        return UninitByteBuf { storage: storage, init_len: 0 };
    }

    pub fn capacity(): usize { return _.storage.len; }
    pub fn initializedLen(): usize { return _.init_len; }
    pub fn spareCapacity(): usize {
        if (_.init_len >= _.storage.len) { return 0; }
        return _.storage.len - _.init_len;
    }

    pub fn initializedSlice(): []const u8 {
        return _.storage[0.._.init_len];
    }

    pub fn writeSlice(*_, src: []const u8): bool {
        if (_.init_len + src.len > _.storage.len) { return false; }
        if (!copyBytes(_.storage[_.init_len.._.storage.len], src)) { return false; }
        _.init_len = _.init_len + src.len;
        return true;
    }

    pub fn zeroRemaining(*_) {
        if (_.init_len < _.storage.len) {
            zeroBytes(_.storage[_.init_len.._.storage.len]);
            _.init_len = _.storage.len;
        }
    }

    pub fn clear(*_) {
        _.init_len = 0;
    }
}

/// Read-only byte slice wrapper (`ReadOnly<&[u8]>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ReadOnlyBytes {
    pub data: []const u8,

    pub static fn new(data: []const u8): ReadOnlyBytes {
        return ReadOnlyBytes { data: data };
    }

    pub fn asSlice(): []const u8 { return _.data; }
    pub fn len(): usize { return _.data.len; }
    pub fn isEmpty(): bool { return _.data.len == 0; }
}

impl Immutable for ReadOnlyBytes { fn isImmutable(): bool { return true; } }
impl Unaligned for ReadOnlyBytes { fn isUnalignedType(): bool { return true; } }
