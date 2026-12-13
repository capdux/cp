[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# quote-use

> Version: `0.9.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Rewrite quoted Rust token streams with # use imports and core/std prelude qualification (migrated from crates.io/quote-use)

## Install & Import

```bash
cap add quote-use
```

```cp
import { parseUseDirective } from "quote-use";
```

## Core Exported API

- `export enum PreludeMode`
- `export class UseImport`
- `export fn parseUseDirective(line: &[]u8): UseImport?;`
- `export fn expandQuoteUse(allocator: std.mem.Allocator, input: &[]u8, initial_prelude: PreludeMode): ![]u8;`
- `export fn qualifyIdentifiers(allocator: std.mem.Allocator, body: &[]u8, user_imports: &[]UseImport, prelude: PreludeMode): ![]u8;`
- `export fn lookupImport(ident: &[]u8, user_imports: &[]UseImport, prelude: PreludeMode): (&[]u8)?;`
- `export fn trailingSegment(p: &[]u8): &[]u8;`
- `export fn isIdentStart(ch: u8): bool;`
- `export fn isIdentCont(ch: u8): bool;`
