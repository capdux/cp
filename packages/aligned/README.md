[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# aligned

> Version: `0.4.3` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A newtype with static alignment of at least A bytes (A1, A2, A4, A8, A16, A32, A64 and Aligned(A, T))

## Install & Import

```bash
cap add aligned
```

```cp
import { isAlignmentMarker } from "aligned";
```

## Core Exported API

- `export error AlignedError { UnalignedStartIndex, OutOfBounds }`
- `export class A1`
- `export class A2`
- `export class A4`
- `export class A8`
- `export class A16`
- `export class A32`
- `export class A64`
- `export fn isAlignmentMarker(comptime A: type): bool;`
- `export fn alignmentOf(comptime A: type): usize;`
- `export fn effectiveAlignment(comptime A: type, comptime T: type): usize;`
- `export fn isIndexAlignedFor(comptime A: type, comptime T: type, index: usize): bool;`
- `export fn isAddrAligned(comptime A: type, addr: usize): bool;`
- `export fn ArrayElemType(comptime T: type): type;`
- `export fn isArrayType(comptime T: type): bool;`
- `export fn AlignedSlice(comptime A: type, comptime T: type): type;`
- `export fn AlignedSliceMut(comptime A: type, comptime T: type): type;`
- `export fn Aligned(comptime A: type, comptime T: type): type;`
- `export fn aligned(comptime A: type, comptime T: type, value: T): Aligned(A, T);`
