[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# linebreak

> Version: `2.2.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Unicode UAX #14 Line Breaking Algorithm with LineBreaker, pair table, and contextual rules

## Install & Import

```bash
cap add linebreak
```

```cp
import { isQuoteStart } from "linebreak";
```

## Core Exported API

- `export class CharContext`
- `export class Break`
- `export class BreakSlice`
- `export class LineBreaker`
- `export fn isQuoteStart(c: u8): bool;`
- `export fn isQuoteEnd(c: u8): bool;`
- `export fn isCombiningException(c: u8): bool;`
- `export fn isHyphenStart(c: u8): bool;`
- `export fn isClosingClass(c: u8): bool;`
- `export fn isAksaraCtx(ctx: CharContext?): bool;`
- `export fn mapClass(c: u8): u8;`
- `export fn mapFirst(c: u8): u8;`
