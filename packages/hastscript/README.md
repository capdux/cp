[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# hastscript

> Version: `9.0.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

hast utility to create HTML and SVG virtual trees (hastscript 1:1 port in pure CP)

## Install & Import

```bash
cap add hastscript
```

```cp
import { serializeStyle } from "hastscript";
```

## Core Exported API

- `export enum SchemaSpace`
- `export class Schema`
- `export class StyleEntry`
- `export enum PropValueTag`
- `export class PropValue`
- `export class PropInput`
- `export class PropertyEntry`
- `export enum HastNodeType`
- `export enum ChildTag`
- `export class ChildInput`
- `export class HastNode`
- `export class HastFactory`
- `export class AutomaticRuntime`
- `export fn serializeStyle(alloc: std.mem.Allocator, entries: &[]StyleEntry): ![]u8;`
- `export fn adjustTagName(alloc: std.mem.Allocator, raw_tag: &[]u8, case_sensitive: &[]&[]u8): !struct { name: []const u8, owned: bool };`
- `export fn parseF64Slice(raw: &[]u8): f64?;`
- `export fn parsePrimitive(info: PropInfo, name: &[]u8, value: &[]u8): PropValue;`
- `export fn parseTokensOwned(alloc: std.mem.Allocator, value: &[]u8, comma: bool): ![]&[]u8;`
- `export fn mergeClassNames(alloc: std.mem.Allocator, existing: &[]&[]u8, added: &[]&[]u8): ![]&[]u8;`
- `export fn findPropInfo(schema: Schema, key: &[]u8): PropInfo;`
- `export fn addProperty(alloc: std.mem.Allocator, schema: Schema, node: &mut HastNode, key: &[]u8, value: PropValue): !void;`
- `export fn addChild(alloc: std.mem.Allocator, children: &mut std.ArrayList(HastNode), child: ChildInput): !void;`
- `export fn createH(schema: Schema): HastFactory;`
- `export fn createAutomaticRuntime(factory: HastFactory): AutomaticRuntime;`
- `export fn h(alloc: std.mem.Allocator, selector: (&[]u8)?, props: &[]PropInput, children_in: &[]ChildInput): !HastNode;`
- `export fn s(alloc: std.mem.Allocator, selector: (&[]u8)?, props: &[]PropInput, children_in: &[]ChildInput): !HastNode;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`hastscript@9.0.3`) (https://github.com/syntax-tree/hastscript), License: MIT
