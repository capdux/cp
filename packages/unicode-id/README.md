[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# unicode-id

> Version: `0.3.7` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Determine whether characters have the ID_Start or ID_Continue properties according to Unicode Standard Annex #31

## Install & Import

```bash
cap add unicode-id
```

```cp
import { isIdStart } from "unicode-id";
```

## Core Exported API

- `export class UnicodeID`
- `export fn isIdStart(c: u21): bool;`
- `export fn isIdContinue(c: u21): bool;`
- `export fn isAsciiIdStart(b: u8): bool;`
- `export fn isAsciiIdContinue(b: u8): bool;`
- `export fn isValidIdentifier(s: &[]u8): bool;`
