[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# unic-char-range

> Version: `0.9.0` | License: `MIT/Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

UNIC — Unicode Character Tools — Character Range (CharRange, CharIter, surrogate-skipping step) — 1:1 port of crates.io/unic-char-range

## Install & Import

```bash
cap add unic-char-range
```

```cp
import { isValidScalar } from "unic-char-range";
```

## Core Exported API

- `export enum Ordering`
- `export enum BoundKind`
- `export class CharBound`
- `export class SizeHint`
- `export class CompactRange`
- `export class CharRangePair`
- `export class CharRange`
- `export class CharIter`
- `export class RevCharIter`
- `export fn isValidScalar(cp: u32): bool;`
- `export fn stepForward(ch: u32): u32;`
- `export fn stepBackward(ch: u32): u32;`
- `export fn charsClosed(start: u32, stop: u32): CharRange;`
- `export fn charsOpenRight(start: u32, stop: u32): CharRange;`
- `export fn charsAll(): CharRange;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`unic-char-range@0.9.0`) (https://github.com/open-i18n/rust-unic/), License: MIT/Apache-2.0
