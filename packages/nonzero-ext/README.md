[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# nonzero-ext

> Version: `0.3.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Extensions, generic traits, and compile-time checked constructors for non-zero integer types (migrated from crates.io/nonzero_ext@0.3.0)

## Install & Import

```bash
cap add nonzero-ext
```

```cp
import { NonZero } from "nonzero-ext";
```

## Core Exported API

- `export fn NonZero(comptime T: type): type;`
- `export fn intoNonZero(comptime T: type, n: T): NonZero(T)?;`
- `export fn asNonZero(comptime T: type, n: T): NonZero(T)?;`
- `export fn intoNonZeroUnchecked(comptime T: type, n: T): NonZero(T);`
- `export fn asNonZeroUnchecked(comptime T: type, n: T): NonZero(T);`
- `export fn nonzero(comptime T: type, comptime n: T): NonZero(T);`
- `export fn filterNonZeros(comptime T: type, input: &[]T, out: []NonZero(T)): usize;`
- `export fn allNonZero(comptime T: type, input: &[]T): bool;`
- `export fn countNonZero(comptime T: type, input: &[]T): usize;`
- `export fn nzU8(n: u8): NonZeroU8?;`
- `export fn nzU16(n: u16): NonZeroU16?;`
- `export fn nzU32(n: u32): NonZeroU32?;`
- `export fn nzU64(n: u64): NonZeroU64?;`
- `export fn nzU128(n: u128): NonZeroU128?;`
- `export fn nzUsize(n: usize): NonZeroUsize?;`
- `export fn nzI8(n: i8): NonZeroI8?;`
- `export fn nzI16(n: i16): NonZeroI16?;`
- `export fn nzI32(n: i32): NonZeroI32?;`
- `export fn nzI64(n: i64): NonZeroI64?;`
- `export fn nzI128(n: i128): NonZeroI128?;`
- `export fn nzIsize(n: isize): NonZeroIsize?;`
- `export fn comptimeU8(comptime n: u8): NonZeroU8;`
- `export fn comptimeU16(comptime n: u16): NonZeroU16;`
- `export fn comptimeU32(comptime n: u32): NonZeroU32;`
- `export fn comptimeU64(comptime n: u64): NonZeroU64;`
- `export fn comptimeU128(comptime n: u128): NonZeroU128;`
- `export fn comptimeUsize(comptime n: usize): NonZeroUsize;`
- `export fn comptimeI8(comptime n: i8): NonZeroI8;`
- `export fn comptimeI16(comptime n: i16): NonZeroI16;`
- `export fn comptimeI32(comptime n: i32): NonZeroI32;`
- `export fn comptimeI64(comptime n: i64): NonZeroI64;`
- `export fn comptimeI128(comptime n: i128): NonZeroI128;`
- `export fn comptimeIsize(comptime n: isize): NonZeroIsize;`
