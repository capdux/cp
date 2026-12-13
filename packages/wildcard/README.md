[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# wildcard

> Version: `2.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Very simple wildcard matching for strings, arrays, and key-value maps

## Install & Import

```bash
cap add wildcard
```

```cp
import { matchHere } from "wildcard";
```

## Core Exported API

- `export enum PartKind`
- `export class WildcardPart`
- `export class WildcardEntry`
- `export class WildcardMatcher`
- `export fn matchHere(pat: &[]u8, str: &[]u8): bool;`
- `export fn matchWildPart(pat: &[]u8, str: &[]u8): bool;`
- `export fn classifyPart(part: &[]u8): WildcardPart;`
- `export fn splitParts(alloc: std.mem.Allocator, text: &[]u8, sep: (&[]u8)?): ![]&[]u8;`
- `export fn wildcard(alloc: std.mem.Allocator, pattern: &[]u8, input: &[]u8, separator: (&[]u8)?): !([]&[]u8)?;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`wildcard@2.0.1`) (https://github.com/DamonOehlman/wildcard), License: MIT
