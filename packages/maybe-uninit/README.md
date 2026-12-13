[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# maybe-uninit

> Version: `2.0.0` | License: `Apache-2.0 OR MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Explicitly uninitialized memory wrapper MaybeUninit(T) and slice/array helpers in pure CP (1:1 port of crates.io/maybe-uninit)

## Install & Import

```bash
cap add maybe-uninit
```

```cp
import { MaybeUninit } from "maybe-uninit";
```

## Core Exported API

- `export class BorrowedBuf`
- `export fn MaybeUninit(comptime T: type): type;`
- `export fn CheckedMaybeUninit(comptime T: type): type;`
- `export fn writeSlice(comptime T: type, dst: []MaybeUninit(T), src: &[]T): ![]T;`
- `export fn fillSlice(comptime T: type, dst: []MaybeUninit(T), value: T): []T;`
- `export fn zeroSlice(comptime T: type, dst: []MaybeUninit(T)): []T;`
- `export fn sliceAssumeInitRef(comptime T: type, slice: &[]MaybeUninit(T)): &[]T;`
- `export fn sliceAssumeInitMut(comptime T: type, slice: []MaybeUninit(T)): []T;`
- `export fn arrayAssumeInit(comptime T: type, comptime N: usize, arr: [N]MaybeUninit(T)): [N]T;`
- `export fn initArrayWith(comptime T: type, comptime N: usize, ctx: auto, gen: &(@TypeOf(ctx), usize) => T): [N]T;`
- `export fn allocUninitSlice(comptime T: type, allocator: std.mem.Allocator, len: usize): ![]MaybeUninit(T);`
- `export fn allocZeroedSlice(comptime T: type, allocator: std.mem.Allocator, len: usize): ![]MaybeUninit(T);`
- `export fn UninitBuffer(comptime T: type, comptime CAP: usize): type;`
- `export fn cloneSliceViaUninit(comptime T: type, allocator: std.mem.Allocator, src: &[]T): ![]T;`
- `export fn boxInit(comptime T: type, allocator: std.mem.Allocator, val: T): !&mut T;`
- `export fn boxZeroed(comptime T: type, allocator: std.mem.Allocator): !&mut T;`
- `export fn readUnaligned(comptime T: type, bytes: &[]u8): !T;`
- `export fn writeUnaligned(comptime T: type, val: T, dst: []u8): !usize;`
- `export fn swapUninit(comptime T: type, a: &mut MaybeUninit(T), b: &mut MaybeUninit(T));`
- `export fn isAllZeroBytes(comptime T: type, slot: &MaybeUninit(T)): bool;`
- `export fn eqlBytes(comptime T: type, a: &MaybeUninit(T), b: &MaybeUninit(T)): bool;`
- `export fn copyFromSlice(comptime T: type, dst: []MaybeUninit(T), src: &[]T): !usize;`
- `export fn bytesAsUninit(bytes: []u8): []MaybeUninit(u8);`
- `export fn zeroBytes(bytes: []u8);`
- `export fn filledWithByte(comptime T: type, byte: u8): MaybeUninit(T);`
- `export fn fromValue(comptime T: type, val: T): MaybeUninit(T);`
- `export fn isTransparent(comptime T: type): bool;`
- `export fn initPair(comptime T: type, a: T, b: T): [2]T;`
- `export fn initTriple(comptime T: type, a: T, b: T, c: T): [3]T;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`maybe-uninit@2.0.0`) (https://github.com/est31/maybe-uninit), License: Apache-2.0 OR MIT
