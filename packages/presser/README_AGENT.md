# presser@0.3.1 (Agent Quickref)

> Utilities to safely copy typed data and slices into raw, possibly-uninitialized aligned memory slabs — 1:1 pure CP port of crates.io/presser | License: MIT OR Apache-2.0
> Import: `import { ... } from "presser";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum LayoutError`
- `export enum CopyError`

## Functions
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
