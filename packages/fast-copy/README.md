[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# fast-copy

> Version: `4.3.4` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A blazing fast deep object copier supporting circular references, maxDepth, strict property descriptors, and rich JS/JSON value types. (npm fast-copy 1:1 port in pure CP)

## Install & Import

```bash
cap add fast-copy
```

```cp
import { copyPropsList } from "fast-copy";
```

## Core Exported API

- `export enum ValueKind`
- `export class PropertyDescriptor`
- `export class MapEntry`
- `export class RegExpData`
- `export class BufferData`
- `export class DataViewData`
- `export class BlobData`
- `export class CopyValue`
- `export class CacheEntry`
- `export class CopyCache`
- `export class CopyOptions`
- `export class CopyState`
- `export class Copier`
- `export fn copyPropsList(src_props: &[]PropertyDescriptor, state: &mut CopyState): []PropertyDescriptor ! CopyError;`
- `export fn copyArrayNode(src: &CopyValue, state: &mut CopyState): &mut CopyValue ! CopyError;`
- `export fn copyObjectNode(src: &CopyValue, state: &mut CopyState): &mut CopyValue ! CopyError;`
- `export fn copyArrayBufferNode(src: &CopyValue, state: &mut CopyState): &mut CopyValue ! CopyError;`
- `export fn copyDataViewNode(src: &CopyValue, state: &mut CopyState): &mut CopyValue ! CopyError;`
- `export fn copyBlobNode(src: &CopyValue, state: &mut CopyState): &mut CopyValue ! CopyError;`
- `export fn copyDateNode(src: &CopyValue, state: &mut CopyState): &mut CopyValue ! CopyError;`
- `export fn copyRegExpNode(src: &CopyValue, state: &mut CopyState): &mut CopyValue ! CopyError;`
- `export fn copyMapNode(src: &CopyValue, state: &mut CopyState): &mut CopyValue ! CopyError;`
- `export fn copySetNode(src: &CopyValue, state: &mut CopyState): &mut CopyValue ! CopyError;`
- `export fn isPrimitiveKind(k: ValueKind): bool;`
- `export fn copyNode(src: &CopyValue, state: &mut CopyState): &mut CopyValue ! CopyError;`
- `export fn createCopier(options: CopyOptions): Copier;`
- `export fn copy(alloc: std.mem.Allocator, value: &CopyValue): &mut CopyValue ! CopyError;`
- `export fn copyStrict(alloc: std.mem.Allocator, value: &CopyValue): &mut CopyValue ! CopyError;`
- `export fn fromJsonValue(alloc: std.mem.Allocator, jv: &JsonValue): !&mut CopyValue;`
- `export fn copyJsonValue(alloc: std.mem.Allocator, jv: &JsonValue, opts: CopyOptions): !&mut CopyValue;`
- `export fn copyJsonString(alloc: std.mem.Allocator, json_src: &[]u8, opts: CopyOptions): !&mut CopyValue;`
- `export fn hasVisited(visited: &[]usize, addr: usize): bool;`
- `export fn collectNodes(alloc: std.mem.Allocator, node: &mut CopyValue, visited: &mut std.ArrayList(usize), list: &mut std.ArrayList(*CopyValue)): !void;`
- `export fn deinitCopyValue(alloc: std.mem.Allocator, root: &mut CopyValue);`
