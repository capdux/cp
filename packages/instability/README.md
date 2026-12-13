[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# instability

> Version: `0.3.14` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

API stability attribute expansion and documentation generator (#[unstable], #[stable]) for public items (migrated from crates.io/instability)

## Install & Import

```bash
cap add instability
```

```cp
import { parseAttributeArgs } from "instability";
```

## Core Exported API

- `export enum Visibility`
- `export enum ItemKind`
- `export class ChildField`
- `export class ItemDecl`
- `export class UnstableAttribute`
- `export class StableAttribute`
- `export class ParsedAttrArgs`
- `export fn parseAttributeArgs(raw: &[]u8): !ParsedAttrArgs;`
- `export fn appendDocAttr(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), doc: &[]u8): !void;`
