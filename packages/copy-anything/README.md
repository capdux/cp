[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# copy-anything

> Version: `4.1.5` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Deep clone utility for structured values with circular reference handling, prop filtering, and nonenumerable options

## Install & Import

```bash
cap add copy-anything
```

```cp
import { isPlainObject } from "copy-anything";
```

## Core Exported API

- `export class ObjectProp`
- `export enum CopyKind`
- `export class CopyValue`
- `export class CopyOptions`
- `export fn isPlainObject(val: &CopyValue): bool;`
- `export fn containsKey(keys: &[]&[]u8, key: &[]u8): bool;`
- `export fn cloneRef(alloc: std.mem.Allocator, val: &mut CopyValue, clones: &mut std.AutoHashMapUnmanaged(usize, *CopyValue), sources: &mut std.ArrayListUnmanaged(*CopyValue), dests: &mut std.ArrayListUnmanaged(*CopyValue)): &mut CopyValue ! CopyError;`
- `export fn copy(alloc: std.mem.Allocator, target: &mut CopyValue, options: CopyOptions): &mut CopyValue ! CopyError;`
- `export fn freeCopyValue(alloc: std.mem.Allocator, root: &mut CopyValue);`
