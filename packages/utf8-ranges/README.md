[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# utf8-ranges

> Version: `1.0.5` | License: `Unlicense/MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Convert ranges of Unicode scalar values to equivalent ranges of UTF-8 bytes (Utf8Range, Utf8Sequence, Utf8Sequences) — 1:1 port of crates.io/utf8-ranges

## Install & Import

```bash
cap add utf8-ranges
```

```cp
import { maxScalarValue } from "utf8-ranges";
```

## Core Exported API

- `export class Utf8Range`
- `export enum Utf8SequenceKind`
- `export class Utf8Sequence`
- `export class ScalarRange`
- `export class Utf8Sequences`
- `export fn maxScalarValue(nbytes: usize): u32;`
- `export fn matchesAny(seqs: &[]Utf8Sequence, bytes: &[]u8): bool;`
- `export fn matchesAnyExact(seqs: &[]Utf8Sequence, bytes: &[]u8): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`utf8-ranges@1.0.5`) (https://github.com/BurntSushi/utf8-ranges), License: Unlicense/MIT
