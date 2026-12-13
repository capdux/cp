[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# ascii-utils

> Version: `0.9.3` | License: `MPL-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

ASCII character classification, control-character table, and printable validation utilities (1:1 port of crates.io/ascii_utils, backed by cap:ascii)

## Install & Import

```bash
cap add ascii-utils
```

```cp
import { checkAsciiPrintable } from "ascii-utils";
```

## Core Exported API

- `export class Check`
- `export fn checkAsciiPrintable(name: &[]u8): AsciiError?;`
- `export fn isAscii(s: &[]u8): bool;`
- `export fn isAlnum(b: u8): bool;`
- `export fn isHexDigit(b: u8): bool;`
- `export fn trimStart(s: &[]u8): &[]u8;`
- `export fn trimEnd(s: &[]u8): &[]u8;`
- `export fn trim(s: &[]u8): &[]u8;`
- `export fn toLowerByte(b: u8): u8;`
- `export fn toUpperByte(b: u8): u8;`
- `export fn toLower(s: &[]u8, out: []u8): usize;`
- `export fn toUpper(s: &[]u8, out: []u8): usize;`
- `export fn eqIgnoreCase(a: &[]u8, b: &[]u8): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`ascii_utils@0.9.3`) (https://github.com/tredoe/ascii_utils), License: MPL-2.0
