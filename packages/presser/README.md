[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# presser

> Version: `0.3.1` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Utilities to safely copy typed data and slices into raw, possibly-uninitialized aligned memory slabs — 1:1 pure CP port of crates.io/presser

## Install & Import

```bash
cap add presser
```

```cp
import { isPowerOfTwo } from "presser";
```

## Core Exported API

- `export enum LayoutError`
- `export class Layout`
- `export class LayoutRepeatResult`
- `export class LayoutExtendResult`
- `export enum CopyError`
- `export class CopyRecord`
- `export class CopyOutcome`
- `export class PackedCopyOutcome`
- `export class IterCopyOutcome`
- `export class Slab`
- `export class RawAllocation`
- `export class BorrowedRawAllocation`
- `export class SlabCursor`
- `export fn isPowerOfTwo(n: usize): bool;`
- `export fn checkedNextPowerOfTwo(n: usize): usize?;`
- `export fn checkedAdd(a: usize, b: usize): usize?;`
- `export fn checkedMul(a: usize, b: usize): usize?;`
- `export fn alignOffsetUpTo(ptr: usize, offset: usize, alignment: usize): usize?;`
- `export fn computeOffsets(dst: Slab, startOffset: usize, tLayout: Layout, minAlignment: usize): CopyOutcome;`
- `export fn copyToOffset(comptime T: type, src: &T, dst: &mut Slab, startOffset: usize): CopyOutcome;`
- `export fn copyToOffsetWithAlign(comptime T: type, src: &T, dst: &mut Slab, startOffset: usize, minAlignment: usize): CopyOutcome;`
- `export fn copyFromSliceToOffset(comptime T: type, src: &[]T, dst: &mut Slab, startOffset: usize): CopyOutcome;`
- `export fn copyFromSliceToOffsetWithAlign(comptime T: type, src: &[]T, dst: &mut Slab, startOffset: usize, minAlignment: usize): CopyOutcome;`
- `export fn copyBytesToOffset(src: &[]u8, dst: &mut Slab, startOffset: usize): CopyOutcome;`
- `export fn copyBytesToOffsetWithAlign(src: &[]u8, dst: &mut Slab, startOffset: usize, minAlignment: usize): CopyOutcome;`
- `export fn copyFromIterToOffsetWithAlign(comptime T: type, items: &[]T, dst: &mut Slab, startOffset: usize, minAlignment: usize, allocator: std.mem.Allocator): IterCopyOutcome;`
- `export fn copyFromIterToOffsetWithAlignPacked(comptime T: type, items: &[]T, dst: &mut Slab, startOffset: usize, minAlignment: usize): PackedCopyOutcome;`
- `export fn copyIntoMaybeUninitSlice(comptime T: type, src: &[]T, dst: []T): ([]T)?;`
- `export fn cloneIntoMaybeUninitSlice(comptime T: type, src: &[]T, dst: []T, cloneFn: &(T) => T): ([]T)?;`
- `export fn maybeUninitSliceFromVec(comptime T: type, vec: &mut std.ArrayListUnmanaged(T), length: usize): ([]T)?;`
- `export fn readBackValue(comptime T: type, slab: Slab, offset: usize): T?;`
- `export fn readBackSlice(comptime T: type, slab: Slab, offset: usize, dst: []T): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`presser@0.3.1`) (https://github.com/EmbarkStudios/presser), License: MIT OR Apache-2.0
