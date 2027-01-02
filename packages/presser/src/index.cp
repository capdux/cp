// Source: crates.io/presser@0.3.1 (https://github.com/EmbarkStudios/presser, MIT OR Apache-2.0) | Upstream LOC: 786 -> CP LOC: 930 (118.3%)
// Pure CP port of EmbarkStudios/presser — safe aligned copying into raw / possibly-uninitialized memory slabs.

const std = @import("std");

/// Maximum valid allocation size (isize::MAX on 64-bit platforms).
pub const MAX_SLAB_SIZE: usize = @as(usize, std.math.maxInt(isize));

/// Error returned when a memory layout cannot be constructed or aligned.
pub enum LayoutError {
    InvalidAlignment,
    SizeOverflow,
}

/// Describes the size and alignment requirements of a value or slice in memory.
/// Mirrors Rust's `core::alloc::Layout`.
pub struct Layout {
    pub size: usize,
    pub alignment: usize,

    /// Construct a `Layout` from an explicit `size` and power-of-two `align`.
    pub static fn fromSizeAlign(size: usize, alignment: usize): Layout? {
        if (alignment == 0) return null;
        if (!isPowerOfTwo(alignment)) return null;
        const maxSize = MAX_SLAB_SIZE - (alignment - 1);
        if (size > maxSize) return null;
        return Layout { size: size, alignment: alignment };
    }

    /// Construct a `Layout` for a single value of compile-time type `T`.
    pub static fn ofType(comptime T: type): Layout {
        const a = @alignOf(T);
        return Layout {
            size: @sizeOf(T),
            alignment: if (a == 0) 1 else a,
        };
    }

    /// Construct a `Layout` for a contiguous slice of `count` elements of type `T`.
    pub static fn forSlice(comptime T: type, count: usize): Layout? {
        const elemSize = @sizeOf(T);
        const elemAlign = @alignOf(T);
        const effAlign: usize = if (elemAlign == 0) 1 else elemAlign;
        const total = checkedMul(elemSize, count) orelse return null;
        return Layout.fromSizeAlign(total, effAlign);
    }

    /// Construct a `Layout` for a raw byte slice of length `len` with alignment 1.
    pub static fn forBytes(len: usize): Layout? {
        return Layout.fromSizeAlign(len, 1);
    }

    /// Return a new `Layout` with alignment raised to at least `newAlign`.
    /// Fails if `newAlign` is not a valid power of two or causes size overflow.
    pub fn alignTo(newAlign: usize): Layout? {
        if (newAlign == 0 or !isPowerOfTwo(newAlign)) return null;
        const effAlign = if (newAlign > _.alignment) newAlign else _.alignment;
        return Layout.fromSizeAlign(_.size, effAlign);
    }

    /// Return the number of padding bytes needed to round `_.size` up to a multiple of `_.alignment`.
    pub fn paddingNeededFor(alignment: usize): usize {
        if (alignment <= 1) return 0;
        const len = _.size;
        const rounded = (len +% alignment -% 1) & ~(@as(usize, alignment - 1));
        return rounded -% len;
    }

    /// Return a new `Layout` whose `size` is rounded up to a multiple of `_.alignment`.
    pub fn padToAlign(): Layout {
        const pad = _.paddingNeededFor(_.alignment);
        const newSize = _.size +% pad;
        return Layout { size: newSize, alignment: _.alignment };
    }

    /// Return a new `Layout` representing `n` consecutive elements of `self`,
    /// padded to `_.alignment`, along with the stride in bytes.
    pub fn repeat(n: usize): LayoutRepeatResult? {
        const padded = _.padToAlign();
        const total = checkedMul(padded.size, n) orelse return null;
        const out = Layout.fromSizeAlign(total, _.alignment) orelse return null;
        return LayoutRepeatResult { layout: out, stride: padded.size };
    }

    /// Extend `self` with `next` layout, returning the combined layout and the offset of `next`.
    pub fn extend(next: Layout): LayoutExtendResult? {
        const newAlign = if (_.alignment > next.alignment) _.alignment else next.alignment;
        const pad = _.paddingNeededFor(next.alignment);
        const offset = checkedAdd(_.size, pad) orelse return null;
        const nextSize = checkedAdd(offset, next.size) orelse return null;
        const combined = Layout.fromSizeAlign(nextSize, newAlign) orelse return null;
        return LayoutExtendResult { layout: combined, offset: offset };
    }

    /// Returns true if two layouts have identical size and alignment.
    pub fn equals(other: Layout): bool {
        return _.size == other.size and _.alignment == other.alignment;
    }
}

/// Result of `Layout.repeat`.
pub struct LayoutRepeatResult {
    pub layout: Layout,
    pub stride: usize,
}

/// Result of `Layout.extend`.
pub struct LayoutExtendResult {
    pub layout: Layout,
    pub offset: usize,
}

/// An error that may occur during a copy operation into a `Slab`.
pub enum CopyError {
    /// Copy would exceed the end of the allocation.
    OutOfMemory,
    /// Requested to copy to an offset outside the bounds of the allocation.
    OffsetOutOfBounds,
    /// Computed invalid layout for copy operation (overflow or invalid alignment).
    InvalidLayout,

    /// Human-readable error message matching upstream `Display` for `CopyError`.
    pub fn message(): []const u8 {
        return switch (_) {
            .OutOfMemory => "Copy would exceed the end of the allocation",
            .OffsetOutOfBounds => "Requested copy to a location starting outside the allocation",
            .InvalidLayout => "Invalid layout, probably caused by incredibly large size, offset, or alignment parameters",
        };
    }

    /// Short machine-readable tag name.
    pub fn name(): []const u8 {
        return switch (_) {
            .OutOfMemory => "OutOfMemory",
            .OffsetOutOfBounds => "OffsetOutOfBounds",
            .InvalidLayout => "InvalidLayout",
        };
    }
}

/// Record of the results of a copy operation.
pub struct CopyRecord {
    /// The offset from the start of the allocation, in bytes, at which the
    /// copy operation began to write data (includes leading alignment padding).
    pub copyStartOffset: usize,

    /// The offset from the start of the allocation, in bytes, at which the
    /// copy operation no longer wrote data (excludes trailing alignment padding).
    pub copyEndOffset: usize,

    /// The offset from the start of the allocation, in bytes, at which the
    /// copy operation no longer wrote data, plus any trailing padding necessary
    /// to maintain derived alignment requirements.
    pub copyEndOffsetPadded: usize,

    /// Create a new `CopyRecord`.
    pub static fn init(start: usize, end: usize, endPadded: usize): CopyRecord {
        return CopyRecord {
            copyStartOffset: start,
            copyEndOffset: end,
            copyEndOffsetPadded: endPadded,
        };
    }

    /// Number of raw payload bytes written (`copyEndOffset - copyStartOffset`).
    pub fn copiedBytes(): usize {
        return _.copyEndOffset - _.copyStartOffset;
    }

    /// Number of bytes spanned including trailing alignment padding.
    pub fn paddedBytes(): usize {
        return _.copyEndOffsetPadded - _.copyStartOffset;
    }

    /// Number of trailing padding bytes (`copyEndOffsetPadded - copyEndOffset`).
    pub fn trailingPadding(): usize {
        return _.copyEndOffsetPadded - _.copyEndOffset;
    }

    /// Returns true if two `CopyRecord` values are equal.
    pub fn equals(other: CopyRecord): bool {
        return _.copyStartOffset == other.copyStartOffset
            and _.copyEndOffset == other.copyEndOffset
            and _.copyEndOffsetPadded == other.copyEndOffsetPadded;
    }
}

/// Outcome of a copy operation returning either a `CopyRecord` or a `CopyError`.
pub struct CopyOutcome {
    pub record: CopyRecord,
    pub err: CopyError?,

    pub static fn ok(record: CopyRecord): CopyOutcome {
        return CopyOutcome { record: record, err: null };
    }

    pub static fn fail(e: CopyError): CopyOutcome {
        return CopyOutcome {
            record: CopyRecord.init(0, 0, 0),
            err: e,
        };
    }

    pub fn isOk(): bool {
        return _.err == null;
    }

    pub fn isErr(): bool {
        return _.err != null;
    }

    pub fn unwrap(): CopyRecord {
        return _.record;
    }
}

/// Outcome of a packed iterator copy returning an optional `CopyRecord` or `CopyError`.
pub struct PackedCopyOutcome {
    pub record: CopyRecord?,
    pub err: CopyError?,

    pub static fn ok(record: CopyRecord?): PackedCopyOutcome {
        return PackedCopyOutcome { record: record, err: null };
    }

    pub static fn fail(e: CopyError): PackedCopyOutcome {
        return PackedCopyOutcome { record: null, err: e };
    }

    pub fn isOk(): bool {
        return _.err == null;
    }

    pub fn isErr(): bool {
        return _.err != null;
    }
}

const EMPTY_COPY_RECORDS: [0]CopyRecord = [];

/// Outcome of copying an iterator of items with per-item `CopyRecord`s.
pub struct IterCopyOutcome {
    pub records: []const CopyRecord,
    pub err: CopyError?,
    pub allocator: std.mem.Allocator?,

    pub static fn ok(records: []const CopyRecord, allocator: std.mem.Allocator): IterCopyOutcome {
        return IterCopyOutcome {
            records: records,
            err: null,
            allocator: allocator,
        };
    }

    pub static fn fail(e: CopyError): IterCopyOutcome {
        return IterCopyOutcome {
            records: EMPTY_COPY_RECORDS[0..],
            err: e,
            allocator: null,
        };
    }

    pub fn isOk(): bool {
        return _.err == null;
    }

    pub fn isErr(): bool {
        return _.err != null;
    }

    pub fn deinit(*_) {
        if (alloc := _.allocator) {
            if (_.records.len > 0) {
                unsafe { alloc.free(_.records); }
            }
            _.records = EMPTY_COPY_RECORDS[0..];
            _.allocator = null;
        }
    }
}

// ============================================================================
// Low-level checked arithmetic and alignment utilities
// ============================================================================

/// Returns true if `n` is a power of two (`n > 0` and `n & (n - 1) == 0`).
pub fn isPowerOfTwo(n: usize): bool {
    return n != 0 and (n & (n - 1)) == 0;
}

/// Returns the smallest power of two greater than or equal to `n`.
/// Returns `null` if the result would overflow `usize` (matches Rust's `next_power_of_two` checked).
pub fn checkedNextPowerOfTwo(n: usize): usize? {
    if (n <= 1) return 1;
    const highBit: usize = @as(usize, 1) << (@bitSizeOf(usize) - 1);
    if (n > highBit) return null;
    let v: usize = n - 1;
    v |= v >> 1;
    v |= v >> 2;
    v |= v >> 4;
    v |= v >> 8;
    v |= v >> 16;
    if (@bitSizeOf(usize) >= 64) {
        v |= v >> 32;
    }
    return v + 1;
}

/// Checked addition for `usize`.
pub fn checkedAdd(a: usize, b: usize): usize? {
    const res = @addWithOverflow(a, b);
    if (res[1] != 0) return null;
    return res[0];
}

/// Checked multiplication for `usize`.
pub fn checkedMul(a: usize, b: usize): usize? {
    const res = @mulWithOverflow(a, b);
    if (res[1] != 0) return null;
    return res[0];
}

/// Given a base pointer address `ptr` and a byte `offset`, returns a new offset
/// such that `ptr + new_offset` is aligned up to `alignment`.
///
/// `alignment` must be a power of two >= 1.
pub fn alignOffsetUpTo(ptr: usize, offset: usize, alignment: usize): usize? {
    if (alignment == 0 or !isPowerOfTwo(alignment)) return null;
    const offsettedPtr = checkedAdd(ptr, offset) orelse return null;
    const alignedPlus = checkedAdd(offsettedPtr, alignment - 1) orelse return null;
    const alignedPtr = alignedPlus & ~(@as(usize, alignment - 1));
    return alignedPtr - ptr;
}

// ============================================================================
// Slab, RawAllocation, and BorrowedRawAllocation
// ============================================================================

/// Represents a contiguous piece of a single allocation with some layout that is
/// used as a data copying destination. May be wholly or partially uninitialized.
///
/// Direct CP counterpart to Rust's `unsafe trait Slab` + `[MaybeUninit<u8>]` impl.
pub struct Slab {
    ptr: [*]u8,
    len: usize,

    /// Create a `Slab` from a raw pointer and byte length.
    pub static fn fromRawParts(ptr: [*]u8, byteSize: usize): Slab {
        return Slab { ptr: ptr, len: byteSize };
    }

    /// Create a `Slab` backed by a mutable byte slice.
    pub static fn fromSlice(buf: []u8): Slab {
        return Slab { ptr: buf.ptr, len: buf.len };
    }

    /// Create a `Slab` backed by a `BorrowedRawAllocation`.
    pub static fn fromBorrowed(borrowed: BorrowedRawAllocation): Slab {
        return Slab { ptr: borrowed.basePtr, len: borrowed.size };
    }

    /// Get a const pointer to the beginning of the allocation.
    pub fn basePtr(): [*]const u8 {
        return _.ptr;
    }

    /// Get a mutable pointer to the beginning of the allocation.
    pub fn basePtrMut(*_): [*]u8 {
        return _.ptr;
    }

    /// Get the base address as `usize`.
    pub fn baseAddr(): usize {
        return unsafe { @intFromPtr(_.ptr) };
    }

    /// Get the total size of the allocation in bytes.
    pub fn size(): usize {
        return _.len;
    }

    /// Returns true if the slab has zero bytes.
    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    /// View the entire slab as a read-only byte slice (analogous to `as_maybe_uninit_bytes`).
    pub fn asMaybeUninitBytes(): []const u8 {
        return unsafe { _.ptr[0.._.len] };
    }

    /// View the entire slab as a mutable byte slice (analogous to `as_maybe_uninit_bytes_mut`).
    pub fn asMaybeUninitBytesMut(*_): []u8 {
        return unsafe { _.ptr[0.._.len] };
    }

    /// Interpret the entire slab as an initialized read-only byte slice.
    pub fn assumeInitializedAsBytes(): []const u8 {
        return unsafe { _.ptr[0.._.len] };
    }

    /// Interpret the entire slab as an initialized mutable byte slice.
    pub fn assumeInitializedAsBytesMut(*_): []u8 {
        return unsafe { _.ptr[0.._.len] };
    }

    /// Interpret `[start..end]` of the slab as an initialized read-only byte slice.
    /// Returns `null` if the range is out of bounds.
    pub fn assumeRangeInitializedAsBytes(start: usize, end: usize): ([]const u8)? {
        if (start > end or end > _.len) return null;
        return unsafe { _.ptr[start..end] };
    }

    /// Interpret `[start..end]` of the slab as an initialized mutable byte slice.
    /// Returns `null` if the range is out of bounds.
    pub fn assumeRangeInitializedAsBytesMut(*_, start: usize, end: usize): ([]u8)? {
        if (start > end or end > _.len) return null;
        return unsafe { _.ptr[start..end] };
    }

    /// Interpret the exact byte range written by a `CopyRecord` as initialized bytes.
    pub fn assumeRecordInitializedAsBytes(record: CopyRecord): ([]const u8)? {
        return _.assumeRangeInitializedAsBytes(record.copyStartOffset, record.copyEndOffset);
    }

    /// Create a sub-slab covering `[start..end]`. Returns `null` if out of bounds.
    pub fn subslab(start: usize, end: usize): Slab? {
        if (start > end or end > _.len) return null;
        return Slab {
            ptr: _.ptr + start,
            len: end - start,
        };
    }

    /// Fill every byte in the slab with `value`.
    pub fn fillByte(*_, value: u8) {
        if (_.len == 0) return;
        @memset(_.ptr[0.._.len], value);
    }

    /// Zero-initialize every byte in the slab.
    pub fn zeroFill(*_) {
        _.fillByte(0);
    }
}

/// Represents a contiguous piece of a single allocation with some layout.
/// May be wholly or partially uninitialized.
///
/// Mirrors Rust's `presser::RawAllocation`.
pub struct RawAllocation {
    /// A pointer to the base address of the allocation.
    pub basePtr: [*]u8,
    /// The size of the allocation in bytes.
    pub size: usize,

    /// Create a new `RawAllocation` from a raw pointer and byte size.
    pub static fn fromRawParts(basePtr: [*]u8, size: usize): RawAllocation {
        return RawAllocation { basePtr: basePtr, size: size };
    }

    /// Create a new `RawAllocation` from a mutable byte slice.
    pub static fn fromSlice(buf: []u8): RawAllocation {
        return RawAllocation { basePtr: buf.ptr, size: buf.len };
    }

    /// Borrow this `RawAllocation` as a `BorrowedRawAllocation` (which acts as a `Slab`).
    pub fn borrowAsSlab(*_): BorrowedRawAllocation {
        return BorrowedRawAllocation {
            basePtr: _.basePtr,
            size: _.size,
        };
    }

    /// Base address as `usize`.
    pub fn baseAddr(): usize {
        return unsafe { @intFromPtr(_.basePtr) };
    }

    /// End address as `usize` (`baseAddr + size`).
    pub fn endAddr(): usize {
        return unsafe { @intFromPtr(_.basePtr) + _.size };
    }

    /// Returns true if `size == 0`.
    pub fn isEmpty(): bool {
        return _.size == 0;
    }
}

/// Represents the unique borrow of a contiguous piece of a single allocation
/// obtained through `RawAllocation.borrowAsSlab`.
pub struct BorrowedRawAllocation {
    basePtr: [*]u8,
    size: usize,

    /// Convert into a `Slab` view for passing to copy helpers.
    pub fn asSlab(): Slab {
        return Slab.fromRawParts(_.basePtr, _.size);
    }

    /// Get a const pointer to the beginning of the allocation.
    pub fn basePtrConst(): [*]const u8 {
        return _.basePtr;
    }

    /// Get a mutable pointer to the beginning of the allocation.
    pub fn basePtrMut(*_): [*]u8 {
        return _.basePtr;
    }

    /// Get the total size of the allocation in bytes.
    pub fn getSize(): usize {
        return _.size;
    }

    /// Interpret the entire borrowed allocation as initialized read-only bytes.
    pub fn assumeInitializedAsBytes(): []const u8 {
        return unsafe { _.basePtr[0.._.size] };
    }

    /// Interpret the entire borrowed allocation as initialized mutable bytes.
    pub fn assumeInitializedAsBytesMut(*_): []u8 {
        return unsafe { _.basePtr[0.._.size] };
    }

    /// Interpret `[start..end]` as initialized read-only bytes.
    pub fn assumeRangeInitializedAsBytes(start: usize, end: usize): ([]const u8)? {
        if (start > end or end > _.size) return null;
        return unsafe { _.basePtr[start..end] };
    }

    /// Interpret `[start..end]` as initialized mutable bytes.
    pub fn assumeRangeInitializedAsBytesMut(*_, start: usize, end: usize): ([]u8)? {
        if (start > end or end > _.size) return null;
        return unsafe { _.basePtr[start..end] };
    }
}

// ============================================================================
// Offset computation & validation
// ============================================================================

/// Compute and validate aligned offsets for a copy operation with the given parameters.
/// Directly mirrors upstream `compute_offsets`.
pub fn computeOffsets(
    dst: Slab,
    startOffset: usize,
    tLayout: Layout,
    minAlignment: usize,
): CopyOutcome {
    const reqAlign = checkedNextPowerOfTwo(minAlignment) orelse {
        return CopyOutcome.fail(.InvalidLayout);
    };
    const copyLayout = tLayout.alignTo(reqAlign) orelse {
        return CopyOutcome.fail(.InvalidLayout);
    };

    const copyStartOffset = alignOffsetUpTo(dst.baseAddr(), startOffset, copyLayout.alignment) orelse {
        return CopyOutcome.fail(.InvalidLayout);
    };
    const copyEndOffset = checkedAdd(copyStartOffset, copyLayout.size) orelse {
        return CopyOutcome.fail(.InvalidLayout);
    };
    const copyEndOffsetPadded = checkedAdd(copyStartOffset, copyLayout.padToAlign().size) orelse {
        return CopyOutcome.fail(.InvalidLayout);
    };

    // Check start is inside slab
    if (copyStartOffset > dst.size()) {
        return CopyOutcome.fail(.OffsetOutOfBounds);
    }

    // Check padded end is inside slab
    if (copyEndOffsetPadded > dst.size()) {
        return CopyOutcome.fail(.OutOfMemory);
    }

    return CopyOutcome.ok(CopyRecord.init(
        copyStartOffset,
        copyEndOffset,
        copyEndOffsetPadded,
    ));
}

// ============================================================================
// Core Copy Functions (mirrors presser root API)
// ============================================================================

/// Copies a single value `src` of type `T` into `dst` starting at a minimum
/// offset of `startOffset` bytes past the start of `dst`.
pub fn copyToOffset(
    comptime T: type,
    src: *const T,
    dst: *Slab,
    startOffset: usize,
): CopyOutcome {
    return copyToOffsetWithAlign(T, src, dst, startOffset, 1);
}

/// Copies a single value `src` of type `T` into `dst` starting at a minimum
/// offset of `startOffset` bytes and with minimum alignment `minAlignment`.
pub fn copyToOffsetWithAlign(
    comptime T: type,
    src: *const T,
    dst: *Slab,
    startOffset: usize,
    minAlignment: usize,
): CopyOutcome {
    const tLayout = Layout.ofType(T);
    const outcome = computeOffsets(dst.*, startOffset, tLayout, minAlignment);
    if (outcome.isErr()) return outcome;

    const record = outcome.record;
    const byteSize = @sizeOf(T);
    if (byteSize > 0) {
        const dstAll = dst.assumeInitializedAsBytesMut();
        const dstSlice = dstAll[record.copyStartOffset..record.copyStartOffset + byteSize];
        unsafe {
            const srcBytes: [*]const u8 = @ptrCast(src);
            @memcpy(dstSlice, srcBytes[0..byteSize]);
        }
    }

    return CopyOutcome.ok(record);
}

/// Copies a slice `src` of type `[]const T` into `dst` starting at a minimum
/// offset of `startOffset` bytes past the start of `dst`.
pub fn copyFromSliceToOffset(
    comptime T: type,
    src: []const T,
    dst: *Slab,
    startOffset: usize,
): CopyOutcome {
    return copyFromSliceToOffsetWithAlign(T, src, dst, startOffset, 1);
}

/// Copies a slice `src` of type `[]const T` into `dst` starting at a minimum
/// offset of `startOffset` bytes with minimum alignment `minAlignment`.
/// Alignment between elements follows `@alignOf(T)` (whole slice copied contiguously).
pub fn copyFromSliceToOffsetWithAlign(
    comptime T: type,
    src: []const T,
    dst: *Slab,
    startOffset: usize,
    minAlignment: usize,
): CopyOutcome {
    const tLayout = Layout.forSlice(T, src.len) orelse {
        return CopyOutcome.fail(.InvalidLayout);
    };
    const outcome = computeOffsets(dst.*, startOffset, tLayout, minAlignment);
    if (outcome.isErr()) return outcome;

    const record = outcome.record;
    const totalBytes = src.len * @sizeOf(T);
    if (totalBytes > 0) {
        const dstAll = dst.assumeInitializedAsBytesMut();
        const dstSlice = dstAll[record.copyStartOffset..record.copyStartOffset + totalBytes];
        unsafe {
            const srcBytes: [*]const u8 = @ptrCast(src.ptr);
            @memcpy(dstSlice, srcBytes[0..totalBytes]);
        }
    }

    return CopyOutcome.ok(record);
}

/// Copies raw bytes `src` into `dst` starting at `startOffset` with alignment 1.
pub fn copyBytesToOffset(
    src: []const u8,
    dst: *Slab,
    startOffset: usize,
): CopyOutcome {
    return copyBytesToOffsetWithAlign(src, dst, startOffset, 1);
}

/// Copies raw bytes `src` into `dst` starting at `startOffset` with minimum alignment `minAlignment`.
pub fn copyBytesToOffsetWithAlign(
    src: []const u8,
    dst: *Slab,
    startOffset: usize,
    minAlignment: usize,
): CopyOutcome {
    return copyFromSliceToOffsetWithAlign(u8, src, dst, startOffset, minAlignment);
}

/// Copies each element from `items` into `dst`, respecting `minAlignment` between
/// EVERY element (matches `copy_from_iter_to_offset_with_align`).
/// Returns a `IterCopyOutcome` containing one `CopyRecord` per element.
pub fn copyFromIterToOffsetWithAlign(
    comptime T: type,
    items: []const T,
    dst: *Slab,
    startOffset: usize,
    minAlignment: usize,
    allocator: std.mem.Allocator,
): IterCopyOutcome {
    if (items.len == 0) {
        return IterCopyOutcome.ok(EMPTY_COPY_RECORDS[0..], allocator);
    }

    let records = unsafe { allocator.alloc(CopyRecord, items.len) } catch {
        return IterCopyOutcome.fail(.OutOfMemory);
    };

    let offset = startOffset;
    let i: usize = 0;
    while (i < items.len) {
        const itemOutcome = copyToOffsetWithAlign(T, &items[i], dst, offset, minAlignment);
        if (err := itemOutcome.err) {
            unsafe { allocator.free(records); }
            return IterCopyOutcome.fail(err);
        }
        records[i] = itemOutcome.record;
        offset = itemOutcome.record.copyEndOffset;
        i += 1;
    }

    return IterCopyOutcome.ok(records, allocator);
}

/// Copies each element from `items` into `dst`, applying `minAlignment` only to the
/// first element and packing subsequent elements at `@alignOf(T)`.
/// Matches `copy_from_iter_to_offset_with_align_packed`.
/// Returns `PackedCopyOutcome.ok(null)` if `items` is empty.
pub fn copyFromIterToOffsetWithAlignPacked(
    comptime T: type,
    items: []const T,
    dst: *Slab,
    startOffset: usize,
    minAlignment: usize,
): PackedCopyOutcome {
    if (items.len == 0) {
        return PackedCopyOutcome.ok(null);
    }

    const firstOutcome = copyToOffsetWithAlign(T, &items[0], dst, startOffset, minAlignment);
    if (err := firstOutcome.err) {
        return PackedCopyOutcome.fail(err);
    }

    const firstRecord = firstOutcome.record;
    let prevRecord = firstRecord;

    let i: usize = 1;
    while (i < items.len) {
        const nextOutcome = copyToOffsetWithAlign(T, &items[i], dst, prevRecord.copyEndOffset, 1);
        if (err := nextOutcome.err) {
            return PackedCopyOutcome.fail(err);
        }
        prevRecord = nextOutcome.record;
        i += 1;
    }

    return PackedCopyOutcome.ok(CopyRecord.init(
        firstRecord.copyStartOffset,
        prevRecord.copyEndOffset,
        prevRecord.copyEndOffsetPadded,
    ));
}

// ============================================================================
// MaybeUninit slice copy & clone helpers
// ============================================================================

/// Copies elements from `src` into `dst` (which must have the same length),
/// returning `dst` as an initialized mutable slice.
/// Mirrors `copy_into_maybe_uninit_slice`. Returns `null` if lengths differ.
pub fn copyIntoMaybeUninitSlice(
    comptime T: type,
    src: []const T,
    dst: []T,
): ([]T)? {
    if (src.len != dst.len) return null;
    if (src.len > 0) {
        @memcpy(dst, src);
    }
    return dst;
}

/// Clones elements from `src` into `dst` using `cloneFn`, returning `dst`.
/// Mirrors `clone_into_maybe_uninit_slice`. Returns `null` if lengths differ.
pub fn cloneIntoMaybeUninitSlice(
    comptime T: type,
    src: []const T,
    dst: []T,
    cloneFn: *const fn (T) T,
): ([]T)? {
    if (src.len != dst.len) return null;
    let i: usize = 0;
    while (i < src.len) {
        dst[i] = cloneFn(src[i]);
        i += 1;
    }
    return dst;
}

/// Resize an `ArrayListUnmanaged` to `length` (assuming capacity >= `length`)
/// and return the mutable slice of length `length` for direct writing.
/// Mirrors `maybe_uninit_slice_from_vec`.
pub fn maybeUninitSliceFromVec(
    comptime T: type,
    vec: *std.ArrayListUnmanaged(T),
    length: usize,
): ([]T)? {
    if (length > vec.capacity) return null;
    vec.items.len = length;
    return vec.items;
}

// ============================================================================
// Typed readback helpers & SlabCursor builder
// ============================================================================

/// Read back a single value of type `T` from `slab` at `offset`.
/// Returns `null` if `offset + @sizeOf(T) > slab.size()`.
pub fn readBackValue(comptime T: type, slab: Slab, offset: usize): T? {
    const byteSize = @sizeOf(T);
    const end = checkedAdd(offset, byteSize) orelse return null;
    if (end > slab.size()) return null;
    let value: T = undefined;
    if (byteSize > 0) {
        const srcAll = slab.assumeInitializedAsBytes();
        const srcSlice = srcAll[offset..offset + byteSize];
        unsafe {
            const dstBytes: [*]u8 = @ptrCast(&value);
            @memcpy(dstBytes[0..byteSize], srcSlice);
        }
    }
    return value;
}

/// Read back `dst.len` values of type `T` from `slab` starting at `offset`.
/// Returns `true` on success, `false` if out of bounds.
pub fn readBackSlice(comptime T: type, slab: Slab, offset: usize, dst: []T): bool {
    const totalBytes = checkedMul(dst.len, @sizeOf(T)) orelse return false;
    const end = checkedAdd(offset, totalBytes) orelse return false;
    if (end > slab.size()) return false;
    if (totalBytes > 0) {
        const srcAll = slab.assumeInitializedAsBytes();
        const srcSlice = srcAll[offset..offset + totalBytes];
        unsafe {
            const dstBytes: [*]u8 = @ptrCast(dst.ptr);
            @memcpy(dstBytes[0..totalBytes], srcSlice);
        }
    }
    return true;
}

/// Sequential cursor for packing multiple heterogeneous values into a `Slab`.
/// Tracks the current write offset and respects per-push alignment.
pub struct SlabCursor {
    slab: Slab,
    cursor: usize,

    /// Create a new cursor positioned at offset 0 of `slab`.
    pub static fn init(slab: Slab): SlabCursor {
        return SlabCursor { slab: slab, cursor: 0 };
    }

    /// Create a new cursor starting at `initialOffset`.
    pub static fn initAt(slab: Slab, initialOffset: usize): SlabCursor {
        return SlabCursor { slab: slab, cursor: initialOffset };
    }

    /// Current write offset in bytes from the start of the slab.
    pub fn offset(): usize {
        return _.cursor;
    }

    /// Remaining bytes from the current cursor to the end of the slab.
    pub fn remaining(): usize {
        if (_.cursor >= _.slab.size()) return 0;
        return _.slab.size() - _.cursor;
    }

    /// Reset the cursor back to offset 0.
    pub fn reset(*_) {
        _.cursor = 0;
    }

    /// Advance the cursor to the next offset aligned to `alignment`.
    /// Returns `false` if alignment is invalid or exceeds the slab size.
    pub fn alignTo(*_, alignment: usize): bool {
        const next = alignOffsetUpTo(_.slab.baseAddr(), _.cursor, alignment) orelse return false;
        if (next > _.slab.size()) return false;
        _.cursor = next;
        return true;
    }

    /// Push a single value `src` into the slab at its natural alignment.
    pub fn pushValue(*_, comptime T: type, src: *const T): CopyOutcome {
        return _.pushValueWithAlign(T, src, 1);
    }

    /// Push a single value `src` into the slab with at least `minAlignment`.
    pub fn pushValueWithAlign(*_, comptime T: type, src: *const T, minAlignment: usize): CopyOutcome {
        const outcome = copyToOffsetWithAlign(T, src, &_.slab, _.cursor, minAlignment);
        if (outcome.isOk()) {
            _.cursor = outcome.record.copyEndOffsetPadded;
        }
        return outcome;
    }

    /// Push a slice `src` into the slab at its natural alignment.
    pub fn pushSlice(*_, comptime T: type, src: []const T): CopyOutcome {
        return _.pushSliceWithAlign(T, src, 1);
    }

    /// Push a slice `src` into the slab with at least `minAlignment`.
    pub fn pushSliceWithAlign(*_, comptime T: type, src: []const T, minAlignment: usize): CopyOutcome {
        const outcome = copyFromSliceToOffsetWithAlign(T, src, &_.slab, _.cursor, minAlignment);
        if (outcome.isOk()) {
            _.cursor = outcome.record.copyEndOffsetPadded;
        }
        return outcome;
    }

    /// Push raw bytes into the slab.
    pub fn pushBytes(*_, src: []const u8): CopyOutcome {
        return _.pushSliceWithAlign(u8, src, 1);
    }

    /// Return the initialized prefix written so far (`[0..cursor]`).
    pub fn writtenBytes(): []const u8 {
        const end = if (_.cursor <= _.slab.size()) _.cursor else _.slab.size();
        return unsafe { _.slab.basePtr()[0..end] };
    }
}
