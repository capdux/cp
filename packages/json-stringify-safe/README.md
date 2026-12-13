[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# json-stringify-safe

> Version: `5.0.1` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Like JSON.stringify, but doesn't blow up on circular references

## Install & Import

```bash
cap add json-stringify-safe
```

```cp
import { getSerialize } from "json-stringify-safe";
```

## Core Exported API

- `export enum JsonKind`
- `export class JsonField`
- `export class JsonNode`
- `export enum ReplacementKind`
- `export class Replacement`
- `export class StringifyOptions`
- `export class Serializer`
- `export fn getSerialize(replacer: ReplacerFn?, cycle_replacer: CycleReplacerFn?): Serializer;`
- `export fn writeJsonString(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): !void;`
- `export fn writeIndent(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), indent: &[]u8, depth: usize): !void;`
- `export fn serializeNode(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), ser: &mut Serializer, parent: (&JsonNode)?, key: &[]u8, node: &JsonNode, indent: &[]u8, depth: usize): !bool;`
- `export fn stringify(alloc: std.mem.Allocator, root: &JsonNode, opts: StringifyOptions): ![]u8;`
- `export fn stringifyCompact(alloc: std.mem.Allocator, root: &JsonNode): ![]u8;`
- `export fn stringifyPretty(alloc: std.mem.Allocator, root: &JsonNode, spaces: usize): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`json-stringify-safe@5.0.1`) (https://github.com/isaacs/json-stringify-safe), License: ISC
