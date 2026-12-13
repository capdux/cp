[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# remove-accents

> Version: `0.5.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Remove accents/diacritics from strings

## Install & Import

```bash
cap add remove-accents
```

```cp
import { findMatch } from "remove-accents";
```

## Core Exported API

- `export class AccentEntry`
- `export fn findMatch(slice: &[]u8): AccentEntry?;`
- `export fn removeAccents(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn remove(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn hasAccents(input: &[]u8): bool;`
- `export fn has(input: &[]u8): bool;`
