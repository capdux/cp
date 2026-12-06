# byte-slice-cast@1.2.3 (Agent Quickref)

> Safely cast byte slices from/to slices of built-in fundamental numeric types with alignment and length verification — 1:1 port of crates.io/byte-slice-cast | License: MIT
> Import: `import { ... } from "byte-slice-cast";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum CastErrorKind`

## Functions
- `export fn typeNameOf(comptime T: type): string;`
- `export fn checkAlignment(comptime U: type, data: &[]u8): CastError?;`
- `export fn checkLength(comptime U: type, data: &[]u8): CastError?;`
- `export fn checkConstraints(comptime U: type, data: &[]u8): ConstraintCheckResult;`
- `export fn fromByteSlice(comptime T: type, slice: &[]u8): SliceCastResult<T>;`
- `export fn fromMutByteSlice(comptime T: type, slice: []u8): MutSliceCastResult<T>;`
- `export fn toByteSlice(comptime T: type, slice: &[]T): &[]u8;`
- `export fn toMutByteSlice(comptime T: type, slice: []T): []u8;`
- `export fn asSliceOf(comptime T: type, slice: &[]u8): SliceCastResult<T>;`
- `export fn asMutSliceOf(comptime T: type, slice: []u8): MutSliceCastResult<T>;`
- `export fn asByteSlice(comptime T: type, slice: &[]T): &[]u8;`
- `export fn asMutByteSlice(comptime T: type, slice: []T): []u8;`
- `export fn asSliceOfArray(comptime T: type, comptime N: usize, slice: &[]u8): SliceCastResult<[N]T>;`
- `export fn asMutSliceOfArray(comptime T: type, comptime N: usize, slice: []u8): MutSliceCastResult<[N]T>;`
- `export fn asByteSliceFromArray(comptime T: type, comptime N: usize, slice: &[][N]T): &[]u8;`
- `export fn asMutByteSliceFromArray(comptime T: type, comptime N: usize, slice: [][N]T): []u8;`
- `export fn unitToByteSlice(count: usize): &[]u8;`
- `export fn unitToMutByteSlice(count: usize): []u8;`
- `export fn asSliceOfU8(slice: &[]u8): SliceCastResult<u8>;`
- `export fn asMutSliceOfU8(slice: []u8): MutSliceCastResult<u8>;`
- `export fn asByteSliceU8(slice: &[]u8): &[]u8;`
- `export fn asMutByteSliceU8(slice: []u8): []u8;`
- `export fn asSliceOfU16(slice: &[]u8): SliceCastResult<u16>;`
- `export fn asMutSliceOfU16(slice: []u8): MutSliceCastResult<u16>;`
- *(+50 more in `src/index.d.cp`)*
