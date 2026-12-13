[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# set-value

> Version: `4.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Create nested values and any intermediaries using dot notation ('a.b.c') paths

## Install & Import

```bash
cap add set-value
```

```cp
import { isUnsafeKey } from "set-value";
```

## Core Exported API

- `export class Options`
- `export class SplitCache`
- `export fn isUnsafeKey(key: string): bool;`
- `export fn validateKey(key: string): void ! SetValueError;`
- `export fn freeSegments(allocator: std.mem.Allocator, segments: &[]PathSegment);`
- `export fn pushPart(allocator: std.mem.Allocator, parts: &mut std.ArrayList(PathSegment), raw: string): void ! SetValueError;`
- `export fn splitString(allocator: std.mem.Allocator, input: string, options: Options): []PathSegment ! SetValueError;`
- `export fn split(allocator: std.mem.Allocator, input: string, options: Options): []PathSegment ! SetValueError;`
- `export fn ensureArraySlot(allocator: std.mem.Allocator, arr: &mut std.json.Array, idx: usize): &mut std.json.Value ! SetValueError;`
- `export fn mergeObjects(allocator: std.mem.Allocator, dst: &mut std.json.ObjectMap, src: std.json.ObjectMap): void ! SetValueError;`
- `export fn assignProp(allocator: std.mem.Allocator, container: &mut std.json.Value, seg: PathSegment, value: std.json.Value?, options: Options): void ! SetValueError;`
- `export fn stepInto(allocator: std.mem.Allocator, container: &mut std.json.Value, seg: PathSegment, next: PathSegment): &mut std.json.Value ! SetValueError;`
- `export fn setValueKeys(allocator: std.mem.Allocator, target: &mut std.json.Value, keys: &[]PathSegment, value: std.json.Value?, options: Options): void ! SetValueError;`
- `export fn setValue(allocator: std.mem.Allocator, target: &mut std.json.Value, path: string, value: std.json.Value?, options: Options): void ! SetValueError;`
