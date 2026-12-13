[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# byte-slice-cast

> Version: `1.2.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Safely cast byte slices from/to slices of built-in fundamental numeric types with alignment and length verification — 1:1 port of crates.io/byte-slice-cast

## Install & Import

```bash
cap add byte-slice-cast
```

```cp
import { typeNameOf } from "byte-slice-cast";
```

## Core Exported API

- `export enum CastErrorKind`
- `export class CastError`
- `export class SliceCastResult`
- `export class MutSliceCastResult`
- `export class ConstraintCheckResult`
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
- `export fn asByteSliceU16(slice: &[]u16): &[]u8;`
- `export fn asMutByteSliceU16(slice: []u16): []u8;`
- `export fn asSliceOfU32(slice: &[]u8): SliceCastResult<u32>;`
- `export fn asMutSliceOfU32(slice: []u8): MutSliceCastResult<u32>;`
- `export fn asByteSliceU32(slice: &[]u32): &[]u8;`
- `export fn asMutByteSliceU32(slice: []u32): []u8;`
- `export fn asSliceOfU64(slice: &[]u8): SliceCastResult<u64>;`
- `export fn asMutSliceOfU64(slice: []u8): MutSliceCastResult<u64>;`
- `export fn asByteSliceU64(slice: &[]u64): &[]u8;`
- `export fn asMutByteSliceU64(slice: []u64): []u8;`
- `export fn asSliceOfU128(slice: &[]u8): SliceCastResult<u128>;`
- `export fn asMutSliceOfU128(slice: []u8): MutSliceCastResult<u128>;`
- `export fn asByteSliceU128(slice: &[]u128): &[]u8;`
- `export fn asMutByteSliceU128(slice: []u128): []u8;`
- `export fn asSliceOfI8(slice: &[]u8): SliceCastResult<i8>;`
- `export fn asMutSliceOfI8(slice: []u8): MutSliceCastResult<i8>;`
- See [src/index.d.cp](./src/index.d.cp) for full signatures.
