[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# presser

> 版本：`0.3.1` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Utilities to safely copy typed data and slices into raw, possibly-uninitialized aligned memory slabs — 1:1 pure CP port of crates.io/presser

## 安装与导入

```bash
cap add presser
```

```cp
import { isPowerOfTwo } from "presser";
```

## 核心导出 API

- `export enum LayoutError`
- `export enum CopyError`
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
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`presser@0.3.1`)，许可证：MIT OR Apache-2.0
