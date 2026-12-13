[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# uc.micro

> Version: `3.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Micro subset of Unicode character category matchers Any, Cc, Cf, P, S, Z (npm uc.micro 1:1 port in pure CP)

## Install & Import

```bash
cap add uc.micro
```

```cp
import { inRanges } from "uc.micro";
```

## Core Exported API

- `export class CodepointRange`
- `export enum Category`
- `export class Any`
- `export class Cc`
- `export class Cf`
- `export class P`
- `export class S`
- `export class Z`
- `export fn inRanges(ranges: &[]CodepointRange, cp: u21): bool;`
- `export fn isAny(cp: u21): bool;`
- `export fn isCc(cp: u21): bool;`
- `export fn isCf(cp: u21): bool;`
- `export fn isP(cp: u21): bool;`
- `export fn isS(cp: u21): bool;`
- `export fn isZ(cp: u21): bool;`
- `export fn classify(cp: u21): Category;`
- `export fn anyCodepointMatches(s: &[]u8, pred: (u21) => bool): bool;`
- `export fn testAny(s: &[]u8): bool;`
- `export fn testCc(s: &[]u8): bool;`
- `export fn testCf(s: &[]u8): bool;`
- `export fn testP(s: &[]u8): bool;`
- `export fn testS(s: &[]u8): bool;`
- `export fn testZ(s: &[]u8): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`uc.micro@3.0.0`) (https://github.com/markdown-it/uc.micro), License: MIT
