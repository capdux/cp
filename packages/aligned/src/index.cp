// Source: crates.io/aligned@0.4.3 (https://github.com/rust-embedded-community/aligned, MIT OR Apache-2.0) | Upstream LOC: 459 -> CP LOC: 533 (116.1%)
//
// Statically aligned storage wrappers for CP.
// Ported from Rust `aligned` v0.4.3 (`src/lib.rs`).
//
// Provides:
// - Alignment marker types `A1`, `A2`, `A4`, `A8`, `A16`, `A32`, `A64`
// - `isAlignmentMarker(A)` / `alignmentOf(A)` comptime validation helpers
// - `Aligned(A, T)` newtype wrapper guaranteeing alignment of at least `A.ALIGN` bytes
// - `AlignedSlice(A, T)` and `AlignedSliceMut(A, T)` aligned slice views with
//   checked range slicing (`rangeFrom`, `rangeTo`, `rangeToInclusive`, `range`,
//   `rangeInclusive`, `rangeFull`) preserving alignment invariants

const std = @import("std");

/// Error returned when an aligned slice operation violates alignment or bounds.
pub error AlignedError {
    /// The start index of a slice range is not a multiple of the required
    /// byte alignment `A.ALIGN`.
    UnalignedStartIndex,
    /// The requested range exceeds the bounds of the slice or has `start > end`.
    OutOfBounds,
}

/// 1-byte alignment marker.
pub struct A1 { pub const ALIGN: usize = 1; _marker: u0 = 0 }
/// 2-byte alignment marker.
pub struct A2 { pub const ALIGN: usize = 2; _marker: u0 = 0 }
/// 4-byte alignment marker.
pub struct A4 { pub const ALIGN: usize = 4; _marker: u0 = 0 }
/// 8-byte alignment marker.
pub struct A8 { pub const ALIGN: usize = 8; _marker: u0 = 0 }
/// 16-byte alignment marker.
pub struct A16 { pub const ALIGN: usize = 16; _marker: u0 = 0 }
/// 32-byte alignment marker.
pub struct A32 { pub const ALIGN: usize = 32; _marker: u0 = 0 }
/// 64-byte alignment marker.
pub struct A64 { pub const ALIGN: usize = 64; _marker: u0 = 0 }

/// Returns `true` if `A` is one of the sealed alignment marker types
/// (`A1`, `A2`, `A4`, `A8`, `A16`, `A32`, `A64`).
pub fn isAlignmentMarker(comptime A: type): bool {
    return A == A1 or
        A == A2 or
        A == A4 or
        A == A8 or
        A == A16 or
        A == A32 or
        A == A64;
}

/// Returns the alignment in bytes for marker type `A`.
/// Emits a compile error if `A` is not a valid alignment marker.
pub fn alignmentOf(comptime A: type): usize {
    comptime {
        if (isAlignmentMarker(A) == false) {
            @compileError("Expected one of A1, A2, A4, A8, A16, A32, A64");
        }
    }
    return A.ALIGN;
}

/// Returns the effective alignment for `Aligned(A, T)`: at least `A.ALIGN`
/// and at least `@alignOf(T)`.
pub fn effectiveAlignment(comptime A: type, comptime T: type): usize {
    const marker_align: usize = alignmentOf(A);
    const natural_align: usize = @alignOf(T);
    return @max(marker_align, natural_align);
}

/// Returns `true` if indexing element `index` of element type `T` preserves
/// alignment `A.ALIGN`.
pub fn isIndexAlignedFor(comptime A: type, comptime T: type, index: usize): bool {
    const req: usize = alignmentOf(A);
    return (index * @sizeOf(T)) % req == 0;
}

/// Returns `true` if raw pointer address `addr` is aligned to `A.ALIGN`.
pub fn isAddrAligned(comptime A: type, addr: usize): bool {
    const req: usize = alignmentOf(A);
    return (addr % req) == 0;
}

/// Extracts the element type if `T` is a fixed-size array `[N]Elem`,
/// otherwise returns `T`.
fn ArrayElemType(comptime T: type): type {
    const info = @typeInfo(T);
    switch (info) {
        .array => |arr| return arr.child,
        else => return T,
    }
}

/// Returns `true` if `T` is a fixed-size array type `[N]Elem`.
fn isArrayType(comptime T: type): bool {
    const info = @typeInfo(T);
    switch (info) {
        .array => return true,
        else => return false,
    }
}

/// An immutable slice view whose base pointer is guaranteed to be aligned to
/// at least `A.ALIGN` bytes.
///
/// Mirrors `&Aligned<A, [T]>` in Rust `aligned`, supporting checked range
/// sub-slicing (`rangeFrom`, `rangeTo`, `rangeToInclusive`, `range`,
/// `rangeInclusive`, `rangeFull`).
pub fn AlignedSlice(comptime A: type, comptime T: type): type {
    const req_align: usize = alignmentOf(A);
    const eff_align: usize = @max(req_align, @alignOf(T));

    return struct {
        const Self = @This();
        pub const AlignMarker = A;
        pub const ALIGN: usize = req_align;
        pub const EFFECTIVE_ALIGN: usize = eff_align;
        pub const Element = T;

        ptr: [*]align(eff_align) const T,
        length: usize,

        /// Construct an `AlignedSlice(A, T)` from an already-aligned slice.
        pub static fn fromAligned(slice: []align(eff_align) const T): Self {
            return Self {
                ptr: slice.ptr,
                length: slice.len,
            };
        }

        /// Construct an `AlignedSlice(A, T)` from a plain slice after checking
        /// pointer alignment at runtime.
        pub static fn tryFromSlice(slice: []const T): !Self {
            if (!isAddrAligned(A, @intFromPtr(slice.ptr))) {
                return AlignedError.UnalignedStartIndex;
            }
            return Self {
                ptr: @alignCast(slice.ptr),
                length: slice.len,
            };
        }

        /// Return the number of elements in the slice.
        pub fn len(): usize {
            return _.length;
        }

        /// Return `true` when the slice has zero elements.
        pub fn isEmpty(): bool {
            return _.length == 0;
        }

        /// Return the aligned base pointer.
        pub fn asPtr(): [*]align(eff_align) const T {
            return _.ptr;
        }

        /// Return the underlying slice as `[]const T`.
        pub fn asSlice(): []const T {
            return _.ptr[0.._.length];
        }

        /// Return the underlying aligned slice `[]align(eff_align) const T`.
        pub fn asAlignedSlice(): []align(eff_align) const T {
            return _.ptr[0.._.length];
        }

        /// Returns `true` if `index` is aligned to `A.ALIGN` for element type `T`.
        pub static fn isIndexAligned(index: usize): bool {
            return isIndexAlignedFor(A, T, index);
        }

        /// Slice `[start..]` (equivalent to Rust `&a[start..]`).
        pub fn rangeFrom(start: usize): !Self {
            if (start > _.length) {
                return AlignedError.OutOfBounds;
            }
            if (!Self.isIndexAligned(start)) {
                return AlignedError.UnalignedStartIndex;
            }
            const sub = _.asSlice()[start..];
            return Self {
                ptr: @alignCast(sub.ptr),
                length: sub.len,
            };
        }

        /// Slice `[..end]` (equivalent to Rust `&a[..end]`).
        pub fn rangeTo(end: usize): !Self {
            if (end > _.length) {
                return AlignedError.OutOfBounds;
            }
            return Self {
                ptr: _.ptr,
                length: end,
            };
        }

        /// Slice `[..=end]` (equivalent to Rust `&a[..=end]`).
        pub fn rangeToInclusive(end: usize): !Self {
            if (end >= _.length) {
                return AlignedError.OutOfBounds;
            }
            return Self {
                ptr: _.ptr,
                length: end + 1,
            };
        }

        /// Slice `[start..end]` (equivalent to Rust `&a[start..end]`).
        pub fn range(start: usize, end: usize): !Self {
            if (start > end or end > _.length) {
                return AlignedError.OutOfBounds;
            }
            if (!Self.isIndexAligned(start)) {
                return AlignedError.UnalignedStartIndex;
            }
            const sub = _.asSlice()[start..end];
            return Self {
                ptr: @alignCast(sub.ptr),
                length: sub.len,
            };
        }

        /// Slice `[start..=end]` (equivalent to Rust `&a[start..=end]`).
        pub fn rangeInclusive(start: usize, end: usize): !Self {
            if (start > end or end >= _.length) {
                return AlignedError.OutOfBounds;
            }
            if (!Self.isIndexAligned(start)) {
                return AlignedError.UnalignedStartIndex;
            }
            const sub = _.asSlice()[start..end + 1];
            return Self {
                ptr: @alignCast(sub.ptr),
                length: sub.len,
            };
        }

        /// Slice `[..]` (equivalent to Rust `&a[..]`).
        pub fn rangeFull(): Self {
            return Self {
                ptr: _.ptr,
                length: _.length,
            };
        }
    };
}

/// A mutable slice view whose base pointer is guaranteed to be aligned to
/// at least `A.ALIGN` bytes.
///
/// Mirrors `&mut Aligned<A, [T]>` in Rust `aligned`.
pub fn AlignedSliceMut(comptime A: type, comptime T: type): type {
    const req_align: usize = alignmentOf(A);
    const eff_align: usize = @max(req_align, @alignOf(T));

    return struct {
        const Self = @This();
        pub const AlignMarker = A;
        pub const ALIGN: usize = req_align;
        pub const EFFECTIVE_ALIGN: usize = eff_align;
        pub const Element = T;

        ptr: [*]align(eff_align) T,
        length: usize,

        /// Construct an `AlignedSliceMut(A, T)` from an already-aligned mutable slice.
        pub static fn fromAligned(slice: []align(eff_align) T): Self {
            return Self {
                ptr: slice.ptr,
                length: slice.len,
            };
        }

        /// Construct an `AlignedSliceMut(A, T)` from a plain mutable slice after
        /// checking pointer alignment at runtime.
        pub static fn tryFromSlice(slice: []T): !Self {
            if (!isAddrAligned(A, @intFromPtr(slice.ptr))) {
                return AlignedError.UnalignedStartIndex;
            }
            return Self {
                ptr: @alignCast(slice.ptr),
                length: slice.len,
            };
        }

        /// Return the number of elements in the slice.
        pub fn len(): usize {
            return _.length;
        }

        /// Return `true` when the slice has zero elements.
        pub fn isEmpty(): bool {
            return _.length == 0;
        }

        /// Return the aligned mutable base pointer.
        pub fn asMutPtr(): [*]align(eff_align) T {
            return _.ptr;
        }

        /// Return the underlying slice as `[]const T`.
        pub fn asSlice(): []const T {
            return _.ptr[0.._.length];
        }

        /// Return the underlying slice as `[]T`.
        pub fn asMutSlice(): []T {
            return _.ptr[0.._.length];
        }

        /// Downgrade to an immutable `AlignedSlice(A, T)`.
        pub fn asConst(): AlignedSlice(A, T) {
            return AlignedSlice(A, T).fromAligned(_.ptr[0.._.length]);
        }

        /// Returns `true` if `index` is aligned to `A.ALIGN` for element type `T`.
        pub static fn isIndexAligned(index: usize): bool {
            return isIndexAlignedFor(A, T, index);
        }

        /// Mutable slice `[start..]`.
        pub fn rangeFrom(start: usize): !Self {
            if (start > _.length) {
                return AlignedError.OutOfBounds;
            }
            if (!Self.isIndexAligned(start)) {
                return AlignedError.UnalignedStartIndex;
            }
            const sub = _.asMutSlice()[start..];
            return Self {
                ptr: @alignCast(sub.ptr),
                length: sub.len,
            };
        }

        /// Mutable slice `[..end]`.
        pub fn rangeTo(end: usize): !Self {
            if (end > _.length) {
                return AlignedError.OutOfBounds;
            }
            return Self {
                ptr: _.ptr,
                length: end,
            };
        }

        /// Mutable slice `[..=end]`.
        pub fn rangeToInclusive(end: usize): !Self {
            if (end >= _.length) {
                return AlignedError.OutOfBounds;
            }
            return Self {
                ptr: _.ptr,
                length: end + 1,
            };
        }

        /// Mutable slice `[start..end]`.
        pub fn range(start: usize, end: usize): !Self {
            if (start > end or end > _.length) {
                return AlignedError.OutOfBounds;
            }
            if (!Self.isIndexAligned(start)) {
                return AlignedError.UnalignedStartIndex;
            }
            const sub = _.asMutSlice()[start..end];
            return Self {
                ptr: @alignCast(sub.ptr),
                length: sub.len,
            };
        }

        /// Mutable slice `[start..=end]`.
        pub fn rangeInclusive(start: usize, end: usize): !Self {
            if (start > end or end >= _.length) {
                return AlignedError.OutOfBounds;
            }
            if (!Self.isIndexAligned(start)) {
                return AlignedError.UnalignedStartIndex;
            }
            const sub = _.asMutSlice()[start..end + 1];
            return Self {
                ptr: @alignCast(sub.ptr),
                length: sub.len,
            };
        }

        /// Mutable slice `[..]`.
        pub fn rangeFull(): Self {
            return Self {
                ptr: _.ptr,
                length: _.length,
            };
        }
    };
}

/// A newtype wrapper storing a value of type `T` with static alignment of at
/// least `A.ALIGN` bytes (`A1`, `A2`, `A4`, `A8`, `A16`, `A32`, or `A64`).
///
/// Mirrors Rust `aligned::Aligned<A, T>`.
pub fn Aligned(comptime A: type, comptime T: type): type {
    const req_align: usize = alignmentOf(A);
    const eff_align: usize = @max(req_align, @alignOf(T));

    return struct {
        const Self = @This();

        /// The alignment marker type (`A1`..`A64`).
        pub const AlignMarker = A;
        /// The requested minimum alignment in bytes.
        pub const ALIGN: usize = req_align;
        /// The actual alignment in bytes (`max(A.ALIGN, @alignOf(T))`).
        pub const EFFECTIVE_ALIGN: usize = eff_align;
        /// The wrapped value type.
        pub const ValueType = T;

        value: T align(eff_align),

        /// Construct a new `Aligned(A, T)` wrapping `value`.
        pub static fn init(value: T): Self {
            return Self { value: value };
        }

        /// Construct a zero-initialized `Aligned(A, T)` (mirrors `Default`).
        pub static fn zeroed(): Self {
            return Self { value: std.mem.zeroes(T) };
        }

        /// Return the guaranteed alignment in bytes of this type.
        pub static fn alignBytes(): usize {
            return @alignOf(Self);
        }

        /// Dereference to a const pointer to the inner value (`Deref` / `Borrow`).
        pub fn deref(): *align(eff_align) const T {
            return &_.value;
        }

        /// Dereference to a mutable pointer to the inner value (`DerefMut` / `BorrowMut`).
        pub fn derefMut(*_): *align(eff_align) T {
            return &_.value;
        }

        /// Borrow the inner value as a const pointer.
        pub fn borrow(): *align(eff_align) const T {
            return &_.value;
        }

        /// Borrow the inner value as a mutable pointer.
        pub fn borrowMut(*_): *align(eff_align) T {
            return &_.value;
        }

        /// Clone the wrapper by value.
        pub fn clone(): Self {
            return Self { value: _.value };
        }

        /// Unwrap and return the inner value by copy.
        pub fn intoInner(): T {
            return _.value;
        }

        /// Returns `true` if two `Aligned(A, T)` values are byte-wise equal.
        pub fn eql(other: Self): bool {
            return std.meta.eql(_.value, other.value);
        }

        /// Compare two `Aligned(A, T)` values when `T` is an array or scalar.
        pub fn cmp(other: Self): std.math.Order {
            const a_bytes = std.mem.asBytes(&_.value);
            const b_bytes = std.mem.asBytes(&other.value);
            return std.mem.order(u8, a_bytes, b_bytes);
        }

        /// Hash the underlying bytes of `value` into `hasher` (mirrors `Hash`).
        pub fn hash(hasher: anytype) {
            hasher.update(std.mem.asBytes(&_.value));
        }

        /// Return the underlying bytes of `value` as a const byte slice.
        pub fn asBytes(): []const u8 {
            return std.mem.asBytes(&_.value);
        }

        /// Return the underlying bytes of `value` as a mutable byte slice.
        pub fn asBytesMut(*_): []u8 {
            return std.mem.asBytes(&_.value);
        }

        /// Return an `AlignedSlice(A, Elem)` view when `T` is a fixed-size array `[N]Elem`.
        pub fn asAlignedSlice(*_): AlignedSlice(A, ArrayElemType(T)) {
            comptime {
                if (isArrayType(T) == false) {
                    @compileError("asAlignedSlice requires Aligned(A, [N]Elem)");
                }
            }
            const Elem = ArrayElemType(T);
            const slice_ref: []align(eff_align) const Elem = &_.value;
            return AlignedSlice(A, Elem).fromAligned(slice_ref);
        }

        /// Return an `AlignedSliceMut(A, Elem)` view when `T` is a fixed-size array `[N]Elem`.
        pub fn asAlignedSliceMut(*_): AlignedSliceMut(A, ArrayElemType(T)) {
            comptime {
                if (isArrayType(T) == false) {
                    @compileError("asAlignedSliceMut requires Aligned(A, [N]Elem)");
                }
            }
            const Elem = ArrayElemType(T);
            const slice_ref: []align(eff_align) Elem = &_.value;
            return AlignedSliceMut(A, Elem).fromAligned(slice_ref);
        }

        /// Return a plain `[]const Elem` slice when `T` is `[N]Elem` (mirrors `AsSlice`).
        pub fn asSlice(): []const ArrayElemType(T) {
            comptime {
                if (isArrayType(T) == false) {
                    @compileError("asSlice requires Aligned(A, [N]Elem)");
                }
            }
            return &_.value;
        }

        /// Return a plain `[]Elem` mutable slice when `T` is `[N]Elem` (mirrors `AsMutSlice`).
        pub fn asMutSlice(*_): []ArrayElemType(T) {
            comptime {
                if (isArrayType(T) == false) {
                    @compileError("asMutSlice requires Aligned(A, [N]Elem)");
                }
            }
            return &_.value;
        }
    };
}

/// Convenience constructor mirroring Rust's `aligned::Aligned::<A, T>(value)`.
pub fn aligned(comptime A: type, comptime T: type, value: T): Aligned(A, T) {
    return Aligned(A, T).init(value);
}
