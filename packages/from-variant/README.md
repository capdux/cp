[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# from-variant

> Version: `4.0.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Derive From<T> implementations for single-field tuple enum variants with #[from_variant(ignore)] support (migrated from crates.io/from_variant)

## Install & Import

```bash
cap add from-variant
```

```cp
import { isIgnoredAttr } from "from-variant";
```

## Core Exported API

- `export class VariantSpec`
- `export class EnumSpec`
- `export fn isIgnoredAttr(attr_str: &[]u8): bool;`
- `export fn deriveFromVariant(allocator: std.mem.Allocator, spec: EnumSpec): ![]u8;`
