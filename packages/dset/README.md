[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# dset

> Version: `3.1.4` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A tiny utility for safely writing deep Object values, with dset/merge support and prototype pollution protection.

## Install & Import

```bash
cap add dset
```

```cp
import { isUnsafeKey } from "dset";
```

## Core Exported API

- `export fn isUnsafeKey(k: &[]u8): bool;`
- `export fn isArrayIndexKey(key: &[]u8): bool;`
- `export fn parseArrayIndex(key: &[]u8): usize?;`
- `export fn splitPath(alloc: std.mem.Allocator, path: &[]u8): ![]&[]u8;`
- `export fn merge(alloc: std.mem.Allocator, a_in: Value, b_in: Value): !Value;`
- `export fn dsetInternal(alloc: std.mem.Allocator, obj: &mut Value, keys: &[]&[]u8, val: Value, do_merge: bool): !void;`
- `export fn dset(alloc: std.mem.Allocator, obj: &mut Value, path: &[]u8, val: Value): !void;`
- `export fn dsetKeys(alloc: std.mem.Allocator, obj: &mut Value, keys: &[]&[]u8, val: Value): !void;`
- `export fn dsetMerge(alloc: std.mem.Allocator, obj: &mut Value, path: &[]u8, val: Value): !void;`
- `export fn dsetMergeKeys(alloc: std.mem.Allocator, obj: &mut Value, keys: &[]&[]u8, val: Value): !void;`
