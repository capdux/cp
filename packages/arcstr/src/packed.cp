// Internal packed flag integer, range types, UTF-8 boundary helpers,
// and single-allocation ThinInner header layout for `ArcStr`.

const std = @import("std");

/// Error set returned by fallible `ArcStr` and `Substr` operations.
pub error ArcStrError {
    /// Allocation failed or requested capacity exceeded limits.
    OutOfMemory,
    /// String length or arithmetic overflowed `PackedFlagUint::UINT_PART_MAX`.
    LengthOverflow,
    /// Substring index exceeded `u32::MAX` or parent string length.
    IndexOutOfBounds,
    /// Substring start was greater than end.
    InvalidRange,
    /// Substring boundary did not fall on a valid UTF-8 code point boundary.
    NotCharBoundary,
    /// Provided slice does not point within the parent `ArcStr` memory buffer.
    NotASubstring,
    /// Byte slice is not valid UTF-8.
    InvalidUtf8,
    /// Reference count exceeded `RC_MAX`.
    RefCountOverflow,
    /// Deserialization encountered malformed input or unexpected EOF.
    InvalidFormat,
}

/// Half-open byte range `[start, end)` mirroring `core::ops::Range<usize>`.
pub struct Range {
    pub start: usize,
    pub end: usize,

    /// Creates a new half-open range `[start, end)`.
    pub static fn new(start: usize, end: usize): Range {
        return Range { start: start, end: end };
    }

    /// Returns the number of bytes covered by the range (`0` if `start >= end`).
    pub fn len(): usize {
        if (_.end <= _.start) {
            return 0;
        }
        return _.end - _.start;
    }

    /// Returns `true` if the range contains no bytes.
    pub fn isEmpty(): bool {
        return _.start >= _.end;
    }

    /// Returns `true` if `idx` lies within `[start, end)`.
    pub fn contains(idx: usize): bool {
        return idx >= _.start && idx < _.end;
    }

    /// Returns `true` if two ranges have identical bounds.
    pub fn eql(other: Range): bool {
        return _.start == other.start && _.end == other.end;
    }
}

/// Ordering result mirroring `core::cmp::Ordering`.
pub enum Ordering {
    Less,
    Equal,
    Greater,
}

/// Packs a 1-bit boolean flag together with a `(usize::BITS - 1)`-bit unsigned
/// integer into a single machine word, matching `arcstr::arc_str::PackedFlagUint`.
///
/// The flag occupies bit 0 (LSB) and the unsigned value occupies bits `1..BITS`.
pub struct PackedFlagUint {
    pub raw: usize,

    /// Maximum representable unsigned integer part (`(1 << (BITS - 1)) - 1`).
    pub const UINT_PART_MAX: usize = std.math.maxInt(usize) >> 1;

    /// Maximum safe reference count before aborting/failing (`UINT_PART_MAX / 2`).
    pub const RC_MAX: usize = UINT_PART_MAX / 2;

    /// Encoded value for `(flag = false, uint = 1)`.
    pub const FALSE_ONE: PackedFlagUint = PackedFlagUint.newRaw(false, 1);

    /// Encoded value for `(flag = true, uint = 1)` used by static literals.
    pub const STATIC_COUNT: PackedFlagUint = PackedFlagUint.newRaw(true, 1);

    /// Constructs a `PackedFlagUint`, returning `null` if `uint_part > UINT_PART_MAX`.
    pub static fn new(flag_part: bool, uint_part: usize): PackedFlagUint? {
        if (uint_part > UINT_PART_MAX) {
            return null;
        }
        return PackedFlagUint.newRaw(flag_part, uint_part);
    }

    /// Constructs a `PackedFlagUint` without bounds checking.
    pub static fn newRaw(flag_part: bool, uint_part: usize): PackedFlagUint {
        const flag_bit: usize = if (flag_part) @as(usize, 1) else @as(usize, 0);
        return PackedFlagUint { raw: (uint_part << 1) | flag_bit };
    }

    /// Extracts the unsigned integer payload.
    pub fn uintPart(): usize {
        return _.raw >> 1;
    }

    /// Extracts the boolean flag bit.
    pub fn flagPart(): bool {
        return (_.raw & 1) != 0;
    }

    /// Returns the raw encoded machine word.
    pub fn encodedValue(): usize {
        return _.raw;
    }

    /// Returns a copy with the flag bit replaced.
    pub fn withFlag(flag_part: bool): PackedFlagUint {
        return PackedFlagUint.newRaw(flag_part, _.uintPart());
    }

    /// Returns a copy with the integer part replaced if in range.
    pub fn withUint(uint_part: usize): PackedFlagUint? {
        return PackedFlagUint.new(_.flagPart(), uint_part);
    }
}

/// Alignment required for `ThinInner` heap blocks.
pub const THIN_INNER_ALIGN: usize = @alignOf(ThinInner);

/// Single-allocation heap header for dynamic `ArcStr` instances.
///
/// The UTF-8 string bytes immediately follow this header in memory so that
/// allocation, reference counting, and deallocation require only a single
/// heap block.
pub struct ThinInner {
    /// Packed `(is_static_flag, byte_len)`.
    pub len_flag: PackedFlagUint,
    /// Atomic strong reference count (starts at 1 for dynamic allocations).
    pub strong_count: std.atomic.Value(usize),
    /// Allocator that owns this single-block allocation.
    pub alloc: std.mem.Allocator,
    /// Total allocated byte size (`@sizeOf(ThinInner) + byte_len`).
    pub alloc_size: usize,

    /// Returns the byte length of the string payload.
    pub fn byteLen(): usize {
        return _.len_flag.uintPart();
    }

    /// Returns `true` if this header represents a static string.
    pub fn isStatic(): bool {
        return _.len_flag.flagPart();
    }

    /// Returns a const byte slice pointing to the inline UTF-8 payload.
    pub static fn dataSlice(ptr: *const ThinInner): []const u8 {
        unsafe {
            const base: [*]const u8 = @ptrCast(ptr);
            const start = base + @sizeOf(ThinInner);
            return start[0..ptr.byteLen()];
        }
    }

    /// Returns a mutable byte slice pointing to the inline UTF-8 payload.
    pub static fn dataSliceMut(ptr: *ThinInner): []u8 {
        unsafe {
            const base: [*]u8 = @ptrCast(ptr);
            const start = base + @sizeOf(ThinInner);
            return start[0..ptr.byteLen()];
        }
    }

    /// Allocates a single contiguous block holding `ThinInner` followed by `byte_len` bytes.
    pub static fn allocUninit(alloc: std.mem.Allocator, byte_len: usize): ArcStrError!*ThinInner {
        const lf = PackedFlagUint.new(false, byte_len) ?? return ArcStrError.LengthOverflow;
        const header_size = @sizeOf(ThinInner);
        const total = std.math.add(usize, header_size, byte_len) catch return ArcStrError.LengthOverflow;
        const mem = alloc.alignedAlloc(u8, std.mem.Alignment.fromByteUnits(THIN_INNER_ALIGN), total) catch return ArcStrError.OutOfMemory;
        unsafe {
            const inner: *ThinInner = @ptrCast(@alignCast(mem.ptr));
            inner.len_flag = lf;
            inner.strong_count = std.atomic.Value(usize).init(1);
            inner.alloc = alloc;
            inner.alloc_size = total;
            return inner;
        }
    }

    /// Frees the single contiguous block previously created by `allocUninit`.
    pub static fn dealloc(ptr: *ThinInner) {
        const alloc = ptr.alloc;
        const total = ptr.alloc_size;
        unsafe {
            const raw_ptr: [*]align(THIN_INNER_ALIGN) u8 = @ptrCast(@alignCast(ptr));
            unsafe { alloc.free(raw_ptr[0..total]); }
        }
    }
}

/// Returns `true` if `index` is a valid UTF-8 code point boundary in `s`.
///
/// Mirrors Rust's `str::is_char_boundary`: `0` and `s.len` are always boundaries,
/// and interior positions are boundaries iff `(s[index] & 0xC0) != 0x80` (not a
/// UTF-8 continuation byte).
pub fn isCharBoundary(s: []const u8, index: usize): bool {
    if (index == 0 || index == s.len) {
        return true;
    }
    if (index > s.len) {
        return false;
    }
    return (s[index] & 0xC0) != 0x80;
}

/// Lexicographically compares two byte slices and returns an `Ordering`.
pub fn cmpBytes(a: []const u8, b: []const u8): Ordering {
    const order = std.mem.order(u8, a, b);
    switch (order) {
        .lt => return Ordering.Less,
        .eq => return Ordering.Equal,
        .gt => return Ordering.Greater,
    }
}

/// Computes a 64-bit Wyhash over a byte slice.
pub fn hashBytes(s: []const u8): u64 {
    return std.hash.Wyhash.hash(0, s);
}

/// Computes the byte range of `sub` inside `parent` if `sub`'s memory lies
/// entirely within `parent`'s backing buffer, or returns `null` otherwise.
///
/// Mirrors `arcstr`'s pointer-provenance substring range check.
pub fn subsliceRange(parent: []const u8, sub: []const u8): Range? {
    unsafe {
        if (sub.len == 0) {
            const p_start = @intFromPtr(parent.ptr);
            const p_end = p_start + parent.len;
            const s_start = @intFromPtr(sub.ptr);
            if (s_start >= p_start && s_start <= p_end) {
                const off = s_start - p_start;
                return Range.new(off, off);
            }
            return null;
        }
        if (sub.len > parent.len) {
            return null;
        }
        const p_start = @intFromPtr(parent.ptr);
        const p_end = p_start + parent.len;
        const s_start = @intFromPtr(sub.ptr);
        const s_end = s_start + sub.len;
        if (s_start >= p_start && s_end <= p_end) {
            return Range.new(s_start - p_start, s_end - p_start);
        }
        return null;
    }
}

/// Returns `true` if `b` is an ASCII whitespace byte (`' '`, `'\t'`, `'\n'`, `'\r'`, `0x0B`, `0x0C`).
pub fn isAsciiWhitespace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0B || b == 0x0C;
}
