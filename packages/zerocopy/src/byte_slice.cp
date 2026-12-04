// Source: crates.io/zerocopy (https://github.com/google/zerocopy)
// ByteSlice trait hierarchy and concrete byte slice container wrappers.
// Mirrors `zerocopy/src/byte_slice.rs`.

import { copyBytes, zeroBytes, bytesEqual, AsAddress } from "./util.cp";

const FEATURE_ALLOC: bool = true;
const FEATURE_STD: bool = true;

/// A mutable or immutable reference to a byte slice (`zerocopy::ByteSlice`).
///
/// Mirrors `pub unsafe trait ByteSlice: Deref<Target = [u8]> + Sized {}`.
/// Implemented by `&[u8]`, `&mut [u8]`, `Ref<[u8]>`, `RefMut<[u8]>`, `Box<[u8]>`, etc.
pub trait ByteSlice {
    /// Returns the underlying immutable byte slice view.
    fn asByteSlice(): []const u8;

    /// Returns the length in bytes of the slice.
    fn byteLen(): usize;

    /// Returns `true` if the byte slice has length 0.
    fn isEmptySlice(): bool;
}

/// A mutable reference to a byte slice (`zerocopy::ByteSliceMut`).
///
/// Mirrors `pub trait ByteSliceMut: ByteSlice + DerefMut {}`.
pub trait ByteSliceMut {
    /// Returns the underlying mutable byte slice view.
    fn asMutByteSlice(): []u8;

    /// Zeroes every byte in the mutable slice.
    fn zeroFill(*_);
}

/// A `ByteSlice` that can be copied (`zerocopy::CopyableByteSlice`).
///
/// Mirrors `pub unsafe trait CopyableByteSlice: ByteSlice + Copy + CloneableByteSlice {}`.
pub trait CopyableByteSlice {
    /// Returns a bitwise copy of the byte slice handle.
    fn copySliceHandle(): []const u8;
}

/// A `ByteSlice` that can be cloned (`zerocopy::CloneableByteSlice`).
///
/// Mirrors `pub unsafe trait CloneableByteSlice: ByteSlice + Clone {}`.
pub trait CloneableByteSlice {
    /// Clones the byte slice view.
    fn cloneSliceHandle(): []const u8;
}

/// Result of splitting a `ConstByteSlice` at an index.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ConstByteSliceSplit {
    pub left: ConstByteSlice,
    pub right: ConstByteSlice,
}

/// Result of splitting a `MutByteSlice` at an index.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MutByteSliceSplit {
    pub left: MutByteSlice,
    pub right: MutByteSlice,
}

/// A `ByteSlice` that can be split in two (`zerocopy::SplitByteSlice`).
///
/// Mirrors `pub unsafe trait SplitByteSlice: ByteSlice { fn split_at(...); ... }`.
pub trait SplitByteSlice {
    /// Returns `true` if splitting at `mid` is in bounds (`mid <= len`).
    fn canSplitAt(mid: usize): bool;

    /// Returns the prefix sub-slice `0..mid`, or `null` if `mid > len`.
    fn slicePrefix(mid: usize): ([]const u8)?;

    /// Returns the suffix sub-slice `mid..len`, or `null` if `mid > len`.
    fn sliceSuffix(mid: usize): ([]const u8)?;
}

/// A `ByteSliceMut` that can be split in two (`zerocopy::SplitByteSliceMut`).
///
/// Mirrors `pub trait SplitByteSliceMut: SplitByteSlice + ByteSliceMut {}`.
pub trait SplitByteSliceMut {
    /// Returns the mutable prefix sub-slice `0..mid`, or `null` if `mid > len`.
    fn sliceMutPrefix(mid: usize): ([]u8)?;

    /// Returns the mutable suffix sub-slice `mid..len`, or `null` if `mid > len`.
    fn sliceMutSuffix(mid: usize): ([]u8)?;
}

/// A `ByteSlice` that can be converted into a plain `&'a [u8]` (`zerocopy::IntoByteSlice`).
///
/// Mirrors `pub unsafe trait IntoByteSlice<'a>: ByteSlice`.
pub trait IntoByteSlice {
    /// Consumes the wrapper and returns the underlying immutable byte slice.
    fn intoByteSlice(): []const u8;
}

/// A `ByteSliceMut` that can be converted into a plain `&'a mut [u8]` (`zerocopy::IntoByteSliceMut`).
///
/// Mirrors `pub unsafe trait IntoByteSliceMut<'a>: IntoByteSlice<'a> + ByteSliceMut`.
pub trait IntoByteSliceMut {
    /// Consumes the wrapper and returns the underlying mutable byte slice.
    fn intoByteSliceMut(): []u8;
}

/// Immutable byte slice wrapper implementing `ByteSlice`, `CopyableByteSlice`,
/// `CloneableByteSlice`, `SplitByteSlice`, and `IntoByteSlice`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ConstByteSlice {
    pub data: []const u8,

    /// Wraps a `[]const u8` slice.
    pub static fn new(data: []const u8): ConstByteSlice {
        return ConstByteSlice { data: data };
    }

    /// Creates an empty `ConstByteSlice`.
    pub static fn empty(): ConstByteSlice {
        const e: []const u8 = [];
        return ConstByteSlice { data: e };
    }

    /// Returns the length in bytes.
    pub fn len(): usize {
        return _.data.len;
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }

    /// Returns the byte at `index`, or `null` if out of bounds.
    pub fn get(index: usize): u8? {
        if (index >= _.data.len) { return null; }
        return _.data[index];
    }

    /// Splits the slice into `(left, right)` at `mid`, or returns `null` if `mid > len`.
    pub fn splitAt(mid: usize): ConstByteSliceSplit? {
        if (mid > _.data.len) { return null; }
        return ConstByteSliceSplit {
            left: ConstByteSlice { data: _.data[0..mid] },
            right: ConstByteSlice { data: _.data[mid.._.data.len] },
        };
    }

    /// Splits off the first `n` bytes (`split_at` prefix helper).
    pub fn takePrefix(n: usize): ConstByteSliceSplit? {
        return _.splitAt(n);
    }

    /// Splits off the last `n` bytes (`split_at` suffix helper).
    pub fn takeSuffix(n: usize): ConstByteSliceSplit? {
        if (n > _.data.len) { return null; }
        return _.splitAt(_.data.len - n);
    }

    /// Returns a sub-slice `start..end`, or `null` if out of bounds.
    pub fn subslice(start: usize, end: usize): ConstByteSlice? {
        if (start > end || end > _.data.len) { return null; }
        return ConstByteSlice { data: _.data[start..end] };
    }

    /// Returns `true` if `this` has identical bytes to `other`.
    pub fn equalsBytes(other: ConstByteSlice): bool {
        return bytesEqual(_.data, other.data);
    }
}

impl AsAddress for ConstByteSlice {
    fn addr(): usize {
        unsafe { return @intFromPtr(_.data.ptr); }
    }
}

impl ByteSlice for ConstByteSlice {
    fn asByteSlice(): []const u8 { return _.data; }
    fn byteLen(): usize { return _.data.len; }
    fn isEmptySlice(): bool { return _.data.len == 0; }
}

impl CopyableByteSlice for ConstByteSlice {
    fn copySliceHandle(): []const u8 { return _.data; }
}

impl CloneableByteSlice for ConstByteSlice {
    fn cloneSliceHandle(): []const u8 { return _.data; }
}

impl SplitByteSlice for ConstByteSlice {
    fn canSplitAt(mid: usize): bool { return mid <= _.data.len; }
    fn slicePrefix(mid: usize): ([]const u8)? {
        if (mid > _.data.len) { return null; }
        return _.data[0..mid];
    }
    fn sliceSuffix(mid: usize): ([]const u8)? {
        if (mid > _.data.len) { return null; }
        return _.data[mid.._.data.len];
    }
}

impl IntoByteSlice for ConstByteSlice {
    fn intoByteSlice(): []const u8 { return _.data; }
}

/// Mutable byte slice wrapper implementing `ByteSlice`, `ByteSliceMut`,
/// `SplitByteSlice`, `SplitByteSliceMut`, `IntoByteSlice`, and `IntoByteSliceMut`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MutByteSlice {
    pub data: []u8,

    /// Wraps a `[]u8` mutable slice.
    pub static fn new(data: []u8): MutByteSlice {
        return MutByteSlice { data: data };
    }

    /// Creates an empty `MutByteSlice`.
    pub static fn empty(): MutByteSlice {
        const e: []u8 = [];
        return MutByteSlice { data: e };
    }

    /// Returns the length in bytes.
    pub fn len(): usize {
        return _.data.len;
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }

    /// Reborrows this mutable byte slice as a `ConstByteSlice`.
    pub fn asConst(): ConstByteSlice {
        return ConstByteSlice { data: _.data };
    }

    /// Reads the byte at `index`, or `null` if out of bounds.
    pub fn get(index: usize): u8? {
        if (index >= _.data.len) { return null; }
        return _.data[index];
    }

    /// Writes `value` at `index`, returning `false` if out of bounds.
    pub fn set(*_, index: usize, value: u8): bool {
        if (index >= _.data.len) { return false; }
        _.data[index] = value;
        return true;
    }

    /// Copies `src` into the front of this slice; returns `false` if `len < src.len`.
    pub fn copyFromPrefix(*_, src: []const u8): bool {
        return copyBytes(_.data, src);
    }

    /// Fills all bytes with `val`.
    pub fn fill(*_, val: u8) {
        let i: usize = 0;
        while (i < _.data.len) : (i += 1) {
            _.data[i] = val;
        }
    }

    /// Splits this mutable slice into two disjoint halves at `mid`.
    pub fn splitAt(mid: usize): MutByteSliceSplit? {
        if (mid > _.data.len) { return null; }
        return MutByteSliceSplit {
            left: MutByteSlice { data: _.data[0..mid] },
            right: MutByteSlice { data: _.data[mid.._.data.len] },
        };
    }

    /// Splits off the first `n` bytes.
    pub fn takePrefix(n: usize): MutByteSliceSplit? {
        return _.splitAt(n);
    }

    /// Splits off the last `n` bytes.
    pub fn takeSuffix(n: usize): MutByteSliceSplit? {
        if (n > _.data.len) { return null; }
        return _.splitAt(_.data.len - n);
    }
}

impl AsAddress for MutByteSlice {
    fn addr(): usize {
        unsafe { return @intFromPtr(_.data.ptr); }
    }
}

impl ByteSlice for MutByteSlice {
    fn asByteSlice(): []const u8 { return _.data; }
    fn byteLen(): usize { return _.data.len; }
    fn isEmptySlice(): bool { return _.data.len == 0; }
}

impl ByteSliceMut for MutByteSlice {
    fn asMutByteSlice(): []u8 { return _.data; }
    fn zeroFill(*_) { zeroBytes(_.data); }
}

impl SplitByteSlice for MutByteSlice {
    fn canSplitAt(mid: usize): bool { return mid <= _.data.len; }
    fn slicePrefix(mid: usize): ([]const u8)? {
        if (mid > _.data.len) { return null; }
        return _.data[0..mid];
    }
    fn sliceSuffix(mid: usize): ([]const u8)? {
        if (mid > _.data.len) { return null; }
        return _.data[mid.._.data.len];
    }
}

impl SplitByteSliceMut for MutByteSlice {
    fn sliceMutPrefix(mid: usize): ([]u8)? {
        if (mid > _.data.len) { return null; }
        return _.data[0..mid];
    }
    fn sliceMutSuffix(mid: usize): ([]u8)? {
        if (mid > _.data.len) { return null; }
        return _.data[mid.._.data.len];
    }
}

impl IntoByteSlice for MutByteSlice {
    fn intoByteSlice(): []const u8 { return _.data; }
}

impl IntoByteSliceMut for MutByteSlice {
    fn intoByteSliceMut(): []u8 { return _.data; }
}

/// RefCell-style immutable borrow wrapper over a byte slice (`core::cell::Ref<'a, [u8]>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RefByteSlice {
    pub inner: ConstByteSlice,
    pub borrow_count: u32,

    /// Wraps a `[]const u8` slice with an active shared borrow count.
    pub static fn new(data: []const u8): RefByteSlice {
        return RefByteSlice {
            inner: ConstByteSlice.new(data),
            borrow_count: 1,
        };
    }

    /// Maps the borrowed slice to a sub-range (`Ref::map_split`).
    pub fn splitAt(mid: usize): ConstByteSliceSplit? {
        return _.inner.splitAt(mid);
    }
}

impl ByteSlice for RefByteSlice {
    fn asByteSlice(): []const u8 { return _.inner.data; }
    fn byteLen(): usize { return _.inner.data.len; }
    fn isEmptySlice(): bool { return _.inner.data.len == 0; }
}

impl SplitByteSlice for RefByteSlice {
    fn canSplitAt(mid: usize): bool { return _.inner.canSplitAt(mid); }
    fn slicePrefix(mid: usize): ([]const u8)? { return _.inner.slicePrefix(mid); }
    fn sliceSuffix(mid: usize): ([]const u8)? { return _.inner.sliceSuffix(mid); }
}

/// RefCell-style mutable borrow wrapper over a byte slice (`core::cell::RefMut<'a, [u8]>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RefMutByteSlice {
    pub inner: MutByteSlice,
    pub exclusive_lock: bool,

    /// Wraps a `[]u8` slice with an exclusive borrow flag.
    pub static fn new(data: []u8): RefMutByteSlice {
        return RefMutByteSlice {
            inner: MutByteSlice.new(data),
            exclusive_lock: true,
        };
    }

    /// Splits the mutable borrow at `mid` (`RefMut::map_split`).
    pub fn splitAt(mid: usize): MutByteSliceSplit? {
        return _.inner.splitAt(mid);
    }
}

impl ByteSlice for RefMutByteSlice {
    fn asByteSlice(): []const u8 { return _.inner.data; }
    fn byteLen(): usize { return _.inner.data.len; }
    fn isEmptySlice(): bool { return _.inner.data.len == 0; }
}

impl ByteSliceMut for RefMutByteSlice {
    fn asMutByteSlice(): []u8 { return _.inner.data; }
    fn zeroFill(*_) { _.inner.zeroFill(); }
}

impl SplitByteSlice for RefMutByteSlice {
    fn canSplitAt(mid: usize): bool { return _.inner.canSplitAt(mid); }
    fn slicePrefix(mid: usize): ([]const u8)? { return _.inner.slicePrefix(mid); }
    fn sliceSuffix(mid: usize): ([]const u8)? { return _.inner.sliceSuffix(mid); }
}

impl SplitByteSliceMut for RefMutByteSlice {
    fn sliceMutPrefix(mid: usize): ([]u8)? { return _.inner.sliceMutPrefix(mid); }
    fn sliceMutSuffix(mid: usize): ([]u8)? { return _.inner.sliceMutSuffix(mid); }
}

/// Feature-gated `Box<[u8]>`-like owned byte slice handle.
@cfg(FEATURE_ALLOC)
pub fn byteSliceAllocSupported(): bool {
    return true;
}

/// Feature-gated standard library byte slice support check.
@cfg(FEATURE_STD)
pub fn byteSliceStdSupported(): bool {
    return true;
}

// ============================================================================
// Fixed-Capacity Owned & Aligned Byte Buffers (`OwnedByteSlice`, `AlignedByteBuf*`)
// ============================================================================

/// Inline fixed-capacity owned byte slice (up to 256 bytes) implementing `ByteSlice`,
/// `ByteSliceMut`, `SplitByteSlice`, and `SplitByteSliceMut`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct OwnedByteSlice {
    pub buf: [256]u8,
    pub len: usize,

    /// Creates an empty `OwnedByteSlice`.
    pub static fn empty(): OwnedByteSlice {
        const b: [256]u8 = [0; 256];
        return OwnedByteSlice { buf: b, len: 0 };
    }

    /// Creates a zero-filled `OwnedByteSlice` of `count` bytes (clamped to 256).
    pub static fn zeroed(count: usize): OwnedByteSlice {
        const b: [256]u8 = [0; 256];
        const n = if (count > 256) 256 else count;
        return OwnedByteSlice { buf: b, len: n };
    }

    /// Copies up to 256 bytes from `src` into a new `OwnedByteSlice`.
    pub static fn fromSlice(src: []const u8): OwnedByteSlice? {
        if (src.len > 256) { return null; }
        let b: [256]u8 = [0; 256];
        let i: usize = 0;
        while (i < src.len) : (i += 1) {
            b[i] = src[i];
        }
        return OwnedByteSlice { buf: b, len: src.len };
    }

    /// Appends a single byte if capacity remains.
    pub fn push(*_, byte_val: u8): bool {
        if (_.len >= 256) { return false; }
        _.buf[_.len] = byte_val;
        _.len = _.len + 1;
        return true;
    }

    /// Appends `src` bytes if capacity remains.
    pub fn extendFromSlice(*_, src: []const u8): bool {
        if (_.len + src.len > 256) { return false; }
        let i: usize = 0;
        while (i < src.len) : (i += 1) {
            _.buf[_.len + i] = src[i];
        }
        _.len = _.len + src.len;
        return true;
    }

    /// Truncates the buffer to `new_len` bytes.
    pub fn truncate(*_, new_len: usize) {
        if (new_len < _.len) {
            _.len = new_len;
        }
    }

    /// Clears the buffer to length 0.
    pub fn clear(*_) {
        _.len = 0;
    }

    /// Returns the remaining spare capacity in bytes.
    pub fn spareCapacity(): usize {
        if (_.len >= 256) { return 0; }
        return 256 - _.len;
    }
}

/// 16-byte aligned 16-byte buffer suitable for zero-copy casting to `u16`/`u32`/`u64`/`u128`/`Simd128`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AlignedByteBuf16 {
    pub words: [2]u64,

    pub static fn zeroed(): AlignedByteBuf16 {
        const w: [2]u64 = [0, 0];
        return AlignedByteBuf16 { words: w };
    }

    pub static fn fromBytes(src: []const u8): AlignedByteBuf16? {
        if (src.len != 16) { return null; }
        let w: [2]u64 = [0, 0];
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            w[0] = w[0] | ((src[i] as u64) << ((i * 8) as u6));
            w[1] = w[1] | ((src[8 + i] as u64) << ((i * 8) as u6));
        }
        return AlignedByteBuf16 { words: w };
    }

    pub fn toBytes(): [16]u8 {
        let out: [16]u8 = [0; 16];
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            out[i] = ((_.words[0] >> ((i * 8) as u6)) & 0xFF) as u8;
            out[8 + i] = ((_.words[1] >> ((i * 8) as u6)) & 0xFF) as u8;
        }
        return out;
    }
}

/// 8-byte aligned 64-byte buffer suitable for zero-copy casting to `u16`/`u32`/`u64` slices.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AlignedByteBuf64 {
    pub words: [8]u64,

    pub static fn zeroed(): AlignedByteBuf64 {
        const w: [8]u64 = [0; 8];
        return AlignedByteBuf64 { words: w };
    }

    pub fn wordCount(): usize { return 8; }
    pub fn byteLen(): usize { return 64; }
}

/// Checks whether `buf` starts with `prefix`.
pub fn byteSliceStartsWith(buf: []const u8, prefix: []const u8): bool {
    if (buf.len < prefix.len) { return false; }
    return bytesEqual(buf[0..prefix.len], prefix);
}

/// Checks whether `buf` ends with `suffix`.
pub fn byteSliceEndsWith(buf: []const u8, suffix: []const u8): bool {
    if (buf.len < suffix.len) { return false; }
    return bytesEqual(buf[(buf.len - suffix.len)..buf.len], suffix);
}

/// Strips `prefix` from the front of `buf`, returning the remainder or `null`.
pub fn byteSliceStripPrefix(buf: []const u8, prefix: []const u8): ([]const u8)? {
    if (!byteSliceStartsWith(buf, prefix)) { return null; }
    return buf[prefix.len..buf.len];
}

/// Strips `suffix` from the end of `buf`, returning the leading portion or `null`.
pub fn byteSliceStripSuffix(buf: []const u8, suffix: []const u8): ([]const u8)? {
    if (!byteSliceEndsWith(buf, suffix)) { return null; }
    return buf[0..(buf.len - suffix.len)];
}

/// Finds the first index of `needle` in `buf`, or returns `null`.
pub fn byteSliceFindByte(buf: []const u8, needle: u8): usize? {
    let i: usize = 0;
    while (i < buf.len) : (i += 1) {
        if (buf[i] == needle) { return i; }
    }
    return null;
}

/// Finds the last index of `needle` in `buf`, or returns `null`.
pub fn byteSliceRfindByte(buf: []const u8, needle: u8): usize? {
    let i: usize = buf.len;
    while (i > 0) {
        i = i - 1;
        if (buf[i] == needle) { return i; }
    }
    return null;
}
