[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# is-property

> Version: `1.0.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Tests if a JSON property can be accessed using . syntax

## Install & Import

```bash
cap add is-property
```

```cp
import { inRanges } from "is-property";
```

## Core Exported API

- `export class CodeRange`
- `export fn inRanges(cp: u21, ranges: &[]CodeRange): bool;`
- `export fn isIdentifierStart(cp: u21): bool;`
- `export fn isIdentifierPart(cp: u21): bool;`
- `export fn isProperty(str: &[]u8): bool;`
