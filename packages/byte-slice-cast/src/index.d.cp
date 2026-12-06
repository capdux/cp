// Type definitions for CP

export enum CastErrorKind {
    AlignmentMismatch,
    LengthMismatch
}

export class CastError {
    kind: CastErrorKind,
    dst_type: string,
    dst_minimum_alignment: usize,
    src_slice_size: usize,
    dst_type_size: usize,
    fn alignmentMismatch(dst_type: string, dst_minimum_alignment: usize): CastError;
    fn lengthMismatch(dst_type: string, src_slice_size: usize, dst_type_size: usize): CastError;
    fn description(): string;
    fn eql(other: CastError): bool;
    fn formatDisplay(allocator: std.mem.Allocator): ![]u8;
}

export class SliceCastResult {
    ok: bool,
    slice: &[]T,
    err: CastError,
    fn fromOk(s: &[]T): SliceCastResult<T>;
    fn fromErr(e: CastError): SliceCastResult<T>;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class MutSliceCastResult {
    ok: bool,
    slice: []T,
    err: CastError,
    fn fromOk(s: []T): MutSliceCastResult<T>;
    fn fromErr(e: CastError): MutSliceCastResult<T>;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class ConstraintCheckResult {
    ok: bool,
    count: usize,
    err: CastError,
    fn fromOk(n: usize): ConstraintCheckResult;
    fn fromErr(e: CastError): ConstraintCheckResult;
}

export fn typeNameOf(comptime T: type): string;
export fn checkAlignment(comptime U: type, data: &[]u8): CastError?;
export fn checkLength(comptime U: type, data: &[]u8): CastError?;
export fn checkConstraints(comptime U: type, data: &[]u8): ConstraintCheckResult;
export fn fromByteSlice(comptime T: type, slice: &[]u8): SliceCastResult<T>;
export fn fromMutByteSlice(comptime T: type, slice: []u8): MutSliceCastResult<T>;
export fn toByteSlice(comptime T: type, slice: &[]T): &[]u8;
export fn toMutByteSlice(comptime T: type, slice: []T): []u8;
export fn asSliceOf(comptime T: type, slice: &[]u8): SliceCastResult<T>;
export fn asMutSliceOf(comptime T: type, slice: []u8): MutSliceCastResult<T>;
export fn asByteSlice(comptime T: type, slice: &[]T): &[]u8;
export fn asMutByteSlice(comptime T: type, slice: []T): []u8;
export fn asSliceOfArray(comptime T: type, comptime N: usize, slice: &[]u8): SliceCastResult<[N]T>;
export fn asMutSliceOfArray(comptime T: type, comptime N: usize, slice: []u8): MutSliceCastResult<[N]T>;
export fn asByteSliceFromArray(comptime T: type, comptime N: usize, slice: &[][N]T): &[]u8;
export fn asMutByteSliceFromArray(comptime T: type, comptime N: usize, slice: [][N]T): []u8;
export fn unitToByteSlice(count: usize): &[]u8;
export fn unitToMutByteSlice(count: usize): []u8;
export fn asSliceOfU8(slice: &[]u8): SliceCastResult<u8>;
export fn asMutSliceOfU8(slice: []u8): MutSliceCastResult<u8>;
export fn asByteSliceU8(slice: &[]u8): &[]u8;
export fn asMutByteSliceU8(slice: []u8): []u8;
export fn asSliceOfU16(slice: &[]u8): SliceCastResult<u16>;
export fn asMutSliceOfU16(slice: []u8): MutSliceCastResult<u16>;
export fn asByteSliceU16(slice: &[]u16): &[]u8;
export fn asMutByteSliceU16(slice: []u16): []u8;
export fn asSliceOfU32(slice: &[]u8): SliceCastResult<u32>;
export fn asMutSliceOfU32(slice: []u8): MutSliceCastResult<u32>;
export fn asByteSliceU32(slice: &[]u32): &[]u8;
export fn asMutByteSliceU32(slice: []u32): []u8;
export fn asSliceOfU64(slice: &[]u8): SliceCastResult<u64>;
export fn asMutSliceOfU64(slice: []u8): MutSliceCastResult<u64>;
export fn asByteSliceU64(slice: &[]u64): &[]u8;
export fn asMutByteSliceU64(slice: []u64): []u8;
export fn asSliceOfU128(slice: &[]u8): SliceCastResult<u128>;
export fn asMutSliceOfU128(slice: []u8): MutSliceCastResult<u128>;
export fn asByteSliceU128(slice: &[]u128): &[]u8;
export fn asMutByteSliceU128(slice: []u128): []u8;
export fn asSliceOfI8(slice: &[]u8): SliceCastResult<i8>;
export fn asMutSliceOfI8(slice: []u8): MutSliceCastResult<i8>;
export fn asByteSliceI8(slice: &[]i8): &[]u8;
export fn asMutByteSliceI8(slice: []i8): []u8;
export fn asSliceOfI16(slice: &[]u8): SliceCastResult<i16>;
export fn asMutSliceOfI16(slice: []u8): MutSliceCastResult<i16>;
export fn asByteSliceI16(slice: &[]i16): &[]u8;
export fn asMutByteSliceI16(slice: []i16): []u8;
export fn asSliceOfI32(slice: &[]u8): SliceCastResult<i32>;
export fn asMutSliceOfI32(slice: []u8): MutSliceCastResult<i32>;
export fn asByteSliceI32(slice: &[]i32): &[]u8;
export fn asMutByteSliceI32(slice: []i32): []u8;
export fn asSliceOfI64(slice: &[]u8): SliceCastResult<i64>;
export fn asMutSliceOfI64(slice: []u8): MutSliceCastResult<i64>;
export fn asByteSliceI64(slice: &[]i64): &[]u8;
export fn asMutByteSliceI64(slice: []i64): []u8;
export fn asSliceOfI128(slice: &[]u8): SliceCastResult<i128>;
export fn asMutSliceOfI128(slice: []u8): MutSliceCastResult<i128>;
export fn asByteSliceI128(slice: &[]i128): &[]u8;
export fn asMutByteSliceI128(slice: []i128): []u8;
export fn asSliceOfF32(slice: &[]u8): SliceCastResult<f32>;
export fn asMutSliceOfF32(slice: []u8): MutSliceCastResult<f32>;
export fn asByteSliceF32(slice: &[]f32): &[]u8;
export fn asMutByteSliceF32(slice: []f32): []u8;
export fn asSliceOfF64(slice: &[]u8): SliceCastResult<f64>;
export fn asMutSliceOfF64(slice: []u8): MutSliceCastResult<f64>;
export fn asByteSliceF64(slice: &[]f64): &[]u8;
export fn asMutByteSliceF64(slice: []f64): []u8;
export fn asSliceOfUsize(slice: &[]u8): SliceCastResult<usize>;
export fn asMutSliceOfUsize(slice: []u8): MutSliceCastResult<usize>;
export fn asByteSliceUsize(slice: &[]usize): &[]u8;
export fn asMutByteSliceUsize(slice: []usize): []u8;
export fn asSliceOfIsize(slice: &[]u8): SliceCastResult<isize>;
export fn asMutSliceOfIsize(slice: []u8): MutSliceCastResult<isize>;
export fn asByteSliceIsize(slice: &[]isize): &[]u8;
export fn asMutByteSliceIsize(slice: []isize): []u8;
