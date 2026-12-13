[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# utf8-width

> Version: `0.1.9` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Determine the width of a UTF-8 character by providing its first byte (RFC 3629) — 1:1 port of crates.io/utf8-width

## Install & Import

```bash
cap add utf8-width
```

```cp
import { isWidth1 } from "utf8-width";
```

## Core Exported API

- `export fn isWidth1(byte: u8): bool;`
- `export fn isWidth2(byte: u8): bool;`
- `export fn isWidth3(byte: u8): bool;`
- `export fn isWidth4(byte: u8): bool;`
- `export fn isWidth0(byte: u8): bool;`
- `export fn getWidth(byte: u8): usize;`
- `export fn getWidthAssumeValid(byte: u8): usize;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`utf8-width@0.1.9`) (https://github.com/magiclen/utf8-width), License: MIT
