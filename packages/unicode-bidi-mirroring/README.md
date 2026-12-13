[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# unicode-bidi-mirroring

> Version: `0.4.0` | License: `MIT/Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Unicode Bidi Mirroring property detection (Unicode 16.0.0)

## Install & Import

```bash
cap add unicode-bidi-mirroring
```

```cp
import { binarySearchFirst } from "unicode-bidi-mirroring";
```

## Core Exported API

- `export class UnicodeVersion`
- `export class MirrorPair`
- `export fn binarySearchFirst(c: u21): usize?;`
- `export fn binarySearchSecond(c: u21): usize?;`
- `export fn binarySearchOther(c: u21): bool;`
- `export fn getMirrored(c: u21): u21?;`
- `export fn isMirroring(c: u21): bool;`
- `export fn get_mirrored(c: u21): u21?;`
- `export fn is_mirroring(c: u21): bool;`
