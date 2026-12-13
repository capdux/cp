[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# sort-keys

> Version: `6.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Sort the keys of an object

## Install & Import

```bash
cap add sort-keys
```

```cp
import { shouldIgnoreKey } from "sort-keys";
```

## Core Exported API

- `export class KeyContext`
- `export class Options`
- `export fn shouldIgnoreKey(options: Options, ctx: KeyContext): bool;`
- `export fn shouldProcessDeep(options: Options, ctx: KeyContext): bool;`
- `export fn cloneValue(allocator: std.mem.Allocator, value: std.json.Value): std.json.Value ! SortKeysError;`
- `export fn buildPath(allocator: std.mem.Allocator, parent_path: &[]string, key: string): []string ! SortKeysError;`
- `export fn deepSortArray(allocator: std.mem.Allocator, arr: std.json.Array, current_path: &[]string, current_depth: i32, options: Options): std.json.Value ! SortKeysError;`
- `export fn sortObject(allocator: std.mem.Allocator, obj: std.json.ObjectMap, current_path: &[]string, current_depth: i32, options: Options): std.json.Value ! SortKeysError;`
- `export fn sortKeys(allocator: std.mem.Allocator, value: std.json.Value, options: Options): std.json.Value ! SortKeysError;`
