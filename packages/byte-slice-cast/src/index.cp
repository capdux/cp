// Source: crates.io/byte-slice-cast@1.2.3 (https://github.com/sdroege/bytes-num-slice-cast, MIT) | Upstream LOC: 535 -> CP LOC: 566 (105.8%)
//
// Safely cast byte slices from/to slices of built-in fundamental numeric types.
// 1:1 port of `crates.io/byte-slice-cast@1.2.3`.
//
// During casting, checks are performed to ensure that the output slice is safe to use:
// the input slice must be properly aligned for the output type and contain an integer
// number of values. The content of the output slice is bitwise equivalent to the input
// slice (native endianness).

const std = @import("std");

/// Discriminant for `CastError`.
/// Mirrors `byte_slice_cast::Error`.
pub enum CastErrorKind {
    /// The input slice is not properly aligned for the output data type.
    AlignmentMismatch,
    /// A non-integer number of values from the output type would be in the output slice.
    LengthMismatch,
}

/// Possible errors during slice conversion.
/// Mirrors `byte_slice_cast::Error`.
pub struct CastError {
    pub kind: CastErrorKind = CastErrorKind.AlignmentMismatch;
    pub dst_type: string = "";
    pub dst_minimum_alignment: usize = 0;
    pub src_slice_size: usize = 0;
    pub dst_type_size: usize = 0;

    /// Construct an `AlignmentMismatch` error.
    pub static fn alignmentMismatch(dst_type: string, dst_minimum_alignment: usize): CastError {
        return CastError {
            kind: CastErrorKind.AlignmentMismatch,
            dst_type: dst_type,
            dst_minimum_alignment: dst_minimum_alignment,
            src_slice_size: 0,
            dst_type_size: 0,
        };
    }

    /// Construct a `LengthMismatch` error.
    pub static fn lengthMismatch(dst_type: string, src_slice_size: usize, dst_type_size: usize): CastError {
        return CastError {
            kind: CastErrorKind.LengthMismatch,
            dst_type: dst_type,
            dst_minimum_alignment: 0,
            src_slice_size: src_slice_size,
            dst_type_size: dst_type_size,
        };
    }

    /// Short description mirroring `std::error::Error::description()`.
    pub fn description(): string {
        match (_.kind) {
            CastErrorKind.AlignmentMismatch => return "Alignment Mismatch",
            CastErrorKind.LengthMismatch => return "Length Mismatch",
        }
    }

    /// Equality comparison mirroring `PartialEq` / `Eq`.
    pub fn eql(other: CastError): bool {
        if (_.kind != other.kind) { return false; }
        if (_.dst_type != other.dst_type) { return false; }
        return _.dst_minimum_alignment == other.dst_minimum_alignment
            && _.src_slice_size == other.src_slice_size
            && _.dst_type_size == other.dst_type_size;
    }

    /// Format a detailed error message matching Rust's `fmt::Display` into an allocated string.
    pub fn formatDisplay(allocator: std.mem.Allocator): ![]u8 {
        if (_.kind == CastErrorKind.AlignmentMismatch) {
            const msg = try std.fmt.allocPrint(
                allocator,
                "cannot cast a &[u8] into a &[{s}]: the slice's address is not divisible by the minimum alignment ({d}) of {s}",
                .{ _.dst_type, _.dst_minimum_alignment, _.dst_type },
            );
            return msg;
        }
        const msg = try std.fmt.allocPrint(
            allocator,
            "cannot cast a &[u8] into a &[{s}]: the size ({d}) of the slice is not divisible by the size ({d}) of {s}",
            .{ _.dst_type, _.src_slice_size, _.dst_type_size, _.dst_type },
        );
        return msg;
    }
}

/// Result of casting an immutable byte slice into `[]const T`.
pub struct SliceCastResult<T> {
    pub ok: bool = false;
    pub slice: []const T = &.{};
    pub err: CastError = CastError {};

    pub static fn fromOk(s: []const T): SliceCastResult<T> {
        return SliceCastResult<T> {
            ok: true,
            slice: s,
            err: CastError {},
        };
    }

    pub static fn fromErr(e: CastError): SliceCastResult<T> {
        return SliceCastResult<T> {
            ok: false,
            slice: &.{},
            err: e,
        };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

/// Result of casting a mutable byte slice into `[]T`.
pub struct MutSliceCastResult<T> {
    pub ok: bool = false;
    pub slice: []T = &.{};
    pub err: CastError = CastError {};

    pub static fn fromOk(s: []T): MutSliceCastResult<T> {
        return MutSliceCastResult<T> {
            ok: true,
            slice: s,
            err: CastError {},
        };
    }

    pub static fn fromErr(e: CastError): MutSliceCastResult<T> {
        return MutSliceCastResult<T> {
            ok: false,
            slice: &.{},
            err: e,
        };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

/// Constraint check result (element count or `CastError`).
pub struct ConstraintCheckResult {
    pub ok: bool = false;
    pub count: usize = 0;
    pub err: CastError = CastError {};

    pub static fn fromOk(n: usize): ConstraintCheckResult {
        return ConstraintCheckResult {
            ok: true,
            count: n,
            err: CastError {},
        };
    }

    pub static fn fromErr(e: CastError): ConstraintCheckResult {
        return ConstraintCheckResult {
            ok: false,
            count: 0,
            err: e,
        };
    }
}

/// Returns the canonical type name string for a numeric or array type.
/// Mirrors `byte_slice_cast::TypeName::TYPE_NAME`.
pub fn typeNameOf(comptime T: type): string {
    return @typeName(T);
}

/// Verify that `data`'s base address satisfies the minimum alignment of `U`.
/// Mirrors `check_alignment`.
pub fn checkAlignment(comptime U: type, data: []const u8): CastError? {
    const alignment: usize = @alignOf(U);
    if (alignment > 1) {
        let addr: usize = 0;
        unsafe {
            addr = @intFromPtr(data.ptr);
        }
        if (addr % alignment != 0) {
            return CastError.alignmentMismatch(@typeName(U), alignment);
        }
    }
    return null;
}

/// Verify that `data.len` is an exact multiple of `@sizeOf(U)`.
/// Mirrors `check_length`.
pub fn checkLength(comptime U: type, data: []const u8): CastError? {
    const size_out: usize = @sizeOf(U);
    if (size_out == 0) {
        return null;
    }
    if (data.len % size_out != 0) {
        return CastError.lengthMismatch(@typeName(U), data.len, size_out);
    }
    return null;
}

/// Verify both alignment and length constraints for casting `data` to `[]const U`.
/// Returns the resulting element count or a `CastError`.
/// Mirrors `check_constraints`.
pub fn checkConstraints(comptime U: type, data: []const u8): ConstraintCheckResult {
    if (data.len == 0) {
        return ConstraintCheckResult.fromOk(0);
    }
    const align_err = checkAlignment(U, data);
    if (align_err != null) {
        return ConstraintCheckResult.fromErr(align_err.?);
    }
    const len_err = checkLength(U, data);
    if (len_err != null) {
        return ConstraintCheckResult.fromErr(len_err.?);
    }
    const size_out: usize = @sizeOf(U);
    if (size_out == 0) {
        return ConstraintCheckResult.fromOk(0);
    }
    return ConstraintCheckResult.fromOk(data.len / size_out);
}

/// Convert from an immutable byte slice to an immutable slice of a fundamental numeric type `T`.
/// Mirrors `FromByteSlice::from_byte_slice` and `AsSliceOf::as_slice_of`.
pub fn fromByteSlice(comptime T: type, slice: []const u8): SliceCastResult<T> {
    const check = checkConstraints(T, slice);
    if (!check.ok) {
        return SliceCastResult<T>.fromErr(check.err);
    }
    if (check.count == 0) {
        return SliceCastResult<T>.fromOk(&.{});
    }
    unsafe {
        const aligned_ptr: [*]const T = @ptrCast(@alignCast(slice.ptr));
        return SliceCastResult<T>.fromOk(aligned_ptr[0..check.count]);
    }
}

/// Convert from a mutable byte slice to a mutable slice of a fundamental numeric type `T`.
/// Mirrors `FromByteSlice::from_mut_byte_slice` and `AsMutSliceOf::as_mut_slice_of`.
pub fn fromMutByteSlice(comptime T: type, slice: []u8): MutSliceCastResult<T> {
    const check = checkConstraints(T, slice);
    if (!check.ok) {
        return MutSliceCastResult<T>.fromErr(check.err);
    }
    if (check.count == 0) {
        return MutSliceCastResult<T>.fromOk(&.{});
    }
    unsafe {
        const aligned_ptr: [*]T = @ptrCast(@alignCast(slice.ptr));
        return MutSliceCastResult<T>.fromOk(aligned_ptr[0..check.count]);
    }
}

/// Convert from an immutable slice of a fundamental numeric type `T` to an immutable byte slice.
/// Mirrors `ToByteSlice::to_byte_slice` and `AsByteSlice::as_byte_slice`.
pub fn toByteSlice(comptime T: type, slice: []const T): []const u8 {
    if (slice.len == 0 || @sizeOf(T) == 0) {
        return &.{};
    }
    return std.mem.sliceAsBytes(slice);
}

/// Convert from a mutable slice of a fundamental numeric type `T` to a mutable byte slice.
/// Mirrors `ToMutByteSlice::to_mut_byte_slice` and `AsMutByteSlice::as_mut_byte_slice`.
pub fn toMutByteSlice(comptime T: type, slice: []T): []u8 {
    if (slice.len == 0 || @sizeOf(T) == 0) {
        return &.{};
    }
    return std.mem.sliceAsBytes(slice);
}

/// Alias for `fromByteSlice`, mirroring `AsSliceOf::as_slice_of`.
pub fn asSliceOf(comptime T: type, slice: []const u8): SliceCastResult<T> {
    return fromByteSlice(T, slice);
}

/// Alias for `fromMutByteSlice`, mirroring `AsMutSliceOf::as_mut_slice_of`.
pub fn asMutSliceOf(comptime T: type, slice: []u8): MutSliceCastResult<T> {
    return fromMutByteSlice(T, slice);
}

/// Alias for `toByteSlice`, mirroring `AsByteSlice::as_byte_slice`.
pub fn asByteSlice(comptime T: type, slice: []const T): []const u8 {
    return std.mem.sliceAsBytes(slice);
}

/// Alias for `toMutByteSlice`, mirroring `AsMutByteSlice::as_mut_byte_slice`.
pub fn asMutByteSlice(comptime T: type, slice: []T): []u8 {
    return std.mem.sliceAsBytes(slice);
}

/// Cast an immutable byte slice to a slice of fixed-size arrays `[]const [N]T`.
/// Mirrors `impl_trait_array!` `FromByteSlice::from_byte_slice`.
pub fn asSliceOfArray(comptime T: type, comptime N: usize, slice: []const u8): SliceCastResult<[N]T> {
    return fromByteSlice([N]T, slice);
}

/// Cast a mutable byte slice to a mutable slice of fixed-size arrays `[][N]T`.
/// Mirrors `impl_trait_array!` `FromByteSlice::from_mut_byte_slice`.
pub fn asMutSliceOfArray(comptime T: type, comptime N: usize, slice: []u8): MutSliceCastResult<[N]T> {
    return fromMutByteSlice([N]T, slice);
}

/// Cast an immutable slice of fixed-size arrays `[]const [N]T` to an immutable byte slice.
/// Mirrors `impl_trait_array!` `ToByteSlice::to_byte_slice`.
pub fn asByteSliceFromArray(comptime T: type, comptime N: usize, slice: []const [N]T): []const u8 {
    return std.mem.sliceAsBytes(slice);
}

/// Cast a mutable slice of fixed-size arrays `[][N]T` to a mutable byte slice.
/// Mirrors `impl_trait_array!` `ToMutByteSlice::to_mut_byte_slice`.
pub fn asMutByteSliceFromArray(comptime T: type, comptime N: usize, slice: [][N]T): []u8 {
    return std.mem.sliceAsBytes(slice);
}

/// Unit slice (`&[()]`) to empty byte slice (`impl ToByteSlice for ()`).
pub fn unitToByteSlice(count: usize): []const u8 {
    if (count == 0) { return ""; }
    return "";
}

/// Mutable unit slice (`&mut [()]`) to empty mutable byte slice (`impl ToMutByteSlice for ()`).
pub fn unitToMutByteSlice(count: usize): []u8 {
    if (count == 0) { return &.{}; }
    return &.{};
}

// ---------------------------------------------------------------------------
// Monomorphic convenience wrappers for all 14 Rust fundamental numeric types
// (u8, u16, u32, u64, u128, i8, i16, i32, i64, i128, f32, f64, usize, isize)
// ---------------------------------------------------------------------------

pub fn asSliceOfU8(slice: []const u8): SliceCastResult<u8> {
    return fromByteSlice(u8, slice);
}

pub fn asMutSliceOfU8(slice: []u8): MutSliceCastResult<u8> {
    return fromMutByteSlice(u8, slice);
}

pub fn asByteSliceU8(slice: []const u8): []const u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asMutByteSliceU8(slice: []u8): []u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asSliceOfU16(slice: []const u8): SliceCastResult<u16> {
    return fromByteSlice(u16, slice);
}

pub fn asMutSliceOfU16(slice: []u8): MutSliceCastResult<u16> {
    return fromMutByteSlice(u16, slice);
}

pub fn asByteSliceU16(slice: []const u16): []const u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asMutByteSliceU16(slice: []u16): []u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asSliceOfU32(slice: []const u8): SliceCastResult<u32> {
    return fromByteSlice(u32, slice);
}

pub fn asMutSliceOfU32(slice: []u8): MutSliceCastResult<u32> {
    return fromMutByteSlice(u32, slice);
}

pub fn asByteSliceU32(slice: []const u32): []const u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asMutByteSliceU32(slice: []u32): []u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asSliceOfU64(slice: []const u8): SliceCastResult<u64> {
    return fromByteSlice(u64, slice);
}

pub fn asMutSliceOfU64(slice: []u8): MutSliceCastResult<u64> {
    return fromMutByteSlice(u64, slice);
}

pub fn asByteSliceU64(slice: []const u64): []const u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asMutByteSliceU64(slice: []u64): []u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asSliceOfU128(slice: []const u8): SliceCastResult<u128> {
    return fromByteSlice(u128, slice);
}

pub fn asMutSliceOfU128(slice: []u8): MutSliceCastResult<u128> {
    return fromMutByteSlice(u128, slice);
}

pub fn asByteSliceU128(slice: []const u128): []const u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asMutByteSliceU128(slice: []u128): []u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asSliceOfI8(slice: []const u8): SliceCastResult<i8> {
    return fromByteSlice(i8, slice);
}

pub fn asMutSliceOfI8(slice: []u8): MutSliceCastResult<i8> {
    return fromMutByteSlice(i8, slice);
}

pub fn asByteSliceI8(slice: []const i8): []const u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asMutByteSliceI8(slice: []i8): []u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asSliceOfI16(slice: []const u8): SliceCastResult<i16> {
    return fromByteSlice(i16, slice);
}

pub fn asMutSliceOfI16(slice: []u8): MutSliceCastResult<i16> {
    return fromMutByteSlice(i16, slice);
}

pub fn asByteSliceI16(slice: []const i16): []const u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asMutByteSliceI16(slice: []i16): []u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asSliceOfI32(slice: []const u8): SliceCastResult<i32> {
    return fromByteSlice(i32, slice);
}

pub fn asMutSliceOfI32(slice: []u8): MutSliceCastResult<i32> {
    return fromMutByteSlice(i32, slice);
}

pub fn asByteSliceI32(slice: []const i32): []const u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asMutByteSliceI32(slice: []i32): []u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asSliceOfI64(slice: []const u8): SliceCastResult<i64> {
    return fromByteSlice(i64, slice);
}

pub fn asMutSliceOfI64(slice: []u8): MutSliceCastResult<i64> {
    return fromMutByteSlice(i64, slice);
}

pub fn asByteSliceI64(slice: []const i64): []const u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asMutByteSliceI64(slice: []i64): []u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asSliceOfI128(slice: []const u8): SliceCastResult<i128> {
    return fromByteSlice(i128, slice);
}

pub fn asMutSliceOfI128(slice: []u8): MutSliceCastResult<i128> {
    return fromMutByteSlice(i128, slice);
}

pub fn asByteSliceI128(slice: []const i128): []const u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asMutByteSliceI128(slice: []i128): []u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asSliceOfF32(slice: []const u8): SliceCastResult<f32> {
    return fromByteSlice(f32, slice);
}

pub fn asMutSliceOfF32(slice: []u8): MutSliceCastResult<f32> {
    return fromMutByteSlice(f32, slice);
}

pub fn asByteSliceF32(slice: []const f32): []const u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asMutByteSliceF32(slice: []f32): []u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asSliceOfF64(slice: []const u8): SliceCastResult<f64> {
    return fromByteSlice(f64, slice);
}

pub fn asMutSliceOfF64(slice: []u8): MutSliceCastResult<f64> {
    return fromMutByteSlice(f64, slice);
}

pub fn asByteSliceF64(slice: []const f64): []const u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asMutByteSliceF64(slice: []f64): []u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asSliceOfUsize(slice: []const u8): SliceCastResult<usize> {
    return fromByteSlice(usize, slice);
}

pub fn asMutSliceOfUsize(slice: []u8): MutSliceCastResult<usize> {
    return fromMutByteSlice(usize, slice);
}

pub fn asByteSliceUsize(slice: []const usize): []const u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asMutByteSliceUsize(slice: []usize): []u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asSliceOfIsize(slice: []const u8): SliceCastResult<isize> {
    return fromByteSlice(isize, slice);
}

pub fn asMutSliceOfIsize(slice: []u8): MutSliceCastResult<isize> {
    return fromMutByteSlice(isize, slice);
}

pub fn asByteSliceIsize(slice: []const isize): []const u8 {
    return std.mem.sliceAsBytes(slice);
}

pub fn asMutByteSliceIsize(slice: []isize): []u8 {
    return std.mem.sliceAsBytes(slice);
}
