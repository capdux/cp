[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# more-asserts

> Version: `0.3.1` | License: `Unlicense OR MIT OR Apache-2.0 OR CC0-1.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Comparison, range, float, slice, and debug assertions with detailed failure diagnostics (migrated from crates.io/more-asserts@0.3.1)

## Install & Import

```bash
cap add more-asserts
```

```cp
import { assertGt } from "more-asserts";
```

## Core Exported API

- `export fn assertGt(comptime T: type, left: T, right: T);`
- `export fn assertGtMsg(comptime T: type, left: T, right: T, msg: &[]u8);`
- `export fn assertGe(comptime T: type, left: T, right: T);`
- `export fn assertGeMsg(comptime T: type, left: T, right: T, msg: &[]u8);`
- `export fn assertLt(comptime T: type, left: T, right: T);`
- `export fn assertLtMsg(comptime T: type, left: T, right: T, msg: &[]u8);`
- `export fn assertLe(comptime T: type, left: T, right: T);`
- `export fn assertLeMsg(comptime T: type, left: T, right: T, msg: &[]u8);`
- `export fn debugAssertGt(comptime T: type, left: T, right: T);`
- `export fn debugAssertGe(comptime T: type, left: T, right: T);`
- `export fn debugAssertLt(comptime T: type, left: T, right: T);`
- `export fn debugAssertLe(comptime T: type, left: T, right: T);`
- `export fn debugAssertUnreachable(msg: (&[]u8)?);`
- `export fn expectGt(comptime T: type, left: T, right: T): !void;`
- `export fn expectGe(comptime T: type, left: T, right: T): !void;`
- `export fn expectLt(comptime T: type, left: T, right: T): !void;`
- `export fn expectLe(comptime T: type, left: T, right: T): !void;`
- `export fn expectInRangeInclusive(comptime T: type, value: T, low: T, high: T): !void;`
- `export fn expectInRangeExclusive(comptime T: type, value: T, low: T, high: T): !void;`
- `export fn assertInRangeInclusive(comptime T: type, value: T, low: T, high: T);`
- `export fn assertInRangeExclusive(comptime T: type, value: T, low: T, high: T);`
- `export fn expectNearF64(left: f64, right: f64, epsilon: f64): !void;`
- `export fn expectNearF32(left: f32, right: f32, epsilon: f32): !void;`
- `export fn assertNearF64(left: f64, right: f64, epsilon: f64);`
- `export fn assertNearF32(left: f32, right: f32, epsilon: f32);`
- `export fn expectStrGt(left: &[]u8, right: &[]u8): !void;`
- `export fn expectStrGe(left: &[]u8, right: &[]u8): !void;`
- `export fn expectStrLt(left: &[]u8, right: &[]u8): !void;`
- `export fn expectStrLe(left: &[]u8, right: &[]u8): !void;`
- `export fn expectContains(haystack: &[]u8, needle: &[]u8): !void;`
- `export fn expectStartsWith(haystack: &[]u8, prefix: &[]u8): !void;`
- `export fn expectEndsWith(haystack: &[]u8, suffix: &[]u8): !void;`
- `export fn expectStrictlySorted(comptime T: type, items: &[]T): !void;`
- `export fn expectSorted(comptime T: type, items: &[]T): !void;`
- `export fn expectLenGt(comptime T: type, items: &[]T, min_len: usize): !void;`
- `export fn expectLenGe(comptime T: type, items: &[]T, min_len: usize): !void;`
- `export fn expectLenLt(comptime T: type, items: &[]T, max_len: usize): !void;`
- `export fn expectLenLe(comptime T: type, items: &[]T, max_len: usize): !void;`
- `export fn expectAllGt(comptime T: type, left: &[]T, right: &[]T): !void;`
- `export fn expectAllGe(comptime T: type, left: &[]T, right: &[]T): !void;`
- See [src/index.d.cp](./src/index.d.cp) for full signatures.
