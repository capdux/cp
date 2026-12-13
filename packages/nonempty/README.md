[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# nonempty

> Version: `0.12.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Correct by construction non-empty vector

## Install & Import

```bash
cap add nonempty
```

```cp
import { nonempty1 } from "nonempty";
```

## Core Exported API

- `export fn nonempty1(comptime T: type, alloc: std.mem.Allocator, a: T): NonEmpty<T>;`
- `export fn nonempty2(comptime T: type, alloc: std.mem.Allocator, a: T, b: T): NonEmpty<T>;`
- `export fn nonempty3(comptime T: type, alloc: std.mem.Allocator, a: T, b: T, c: T): NonEmpty<T>;`
- `export fn nonempty4(comptime T: type, alloc: std.mem.Allocator, a: T, b: T, c: T, d: T): NonEmpty<T>;`
- `export fn nonempty5(comptime T: type, alloc: std.mem.Allocator, a: T, b: T, c: T, d: T, e: T): NonEmpty<T>;`
- `export fn nonemptyFrom(comptime T: type, alloc: std.mem.Allocator, head: T, tail: &[]T): NonEmpty<T>;`
