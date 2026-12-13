[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# countme

> Version: `3.0.1` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Low-overhead live, total, and max-live allocation counter — 1:1 port of crates.io/countme

## Install & Import

```bash
cap add countme
```

```cp
import { Count } from "countme";
```

## Core Exported API

- `export class AllCounts`
- `export fn Count(comptime T: type): type;`
- `export fn enable(yes: bool);`
- `export fn isEnabled(): bool;`
- `export fn get(comptime T: type): Counts;`
- `export fn getByName(name: &[]u8): Counts;`
- `export fn reset();`
- `export fn resetType(comptime T: type);`
- `export fn clear();`
- `export fn formatSep(n_in: usize, buf: &mut [32]u8): &[]u8;`
- `export fn writePaddedRight(list: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, text: &[]u8, width: usize): !void;`
- `export fn writePaddedLeft(list: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, text: &[]u8, width: usize): !void;`
- `export fn getAll(alloc: std.mem.Allocator): !AllCounts;`
- `export fn get_all(alloc: std.mem.Allocator): !AllCounts;`
