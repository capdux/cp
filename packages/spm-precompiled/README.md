[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# spm-precompiled

> Version: `0.1.4` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

SentencePiece precompiled double-array trie Unicode normalizer (Precompiled, DoubleArray, transform, normalizeString) — 1:1 port of crates.io/spm_precompiled

## Install & Import

```bash
cap add spm-precompiled
```

```cp
import { unitHasLeaf } from "spm-precompiled";
```

## Core Exported API

- `export enum PrecompiledError`
- `export class DoubleArray`
- `export class ParsedCharsmap`
- `export class Precompiled`
- `export fn unitHasLeaf(unit: ArrayUnit): bool;`
- `export fn unitValue(unit: ArrayUnit): isize;`
- `export fn unitLabel(unit: ArrayUnit): usize;`
- `export fn unitOffset(unit: ArrayUnit): usize;`
- `export fn parseCharsmap(alloc: std.mem.Allocator, raw: &[]u8): !ParsedCharsmap;`
- `export fn isCombiningMark(cp: u32): bool;`
- `export fn nextGraphemeLen(s: &[]u8, offset: usize): usize;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`spm_precompiled@0.1.4`) (https://github.com/huggingface/spm_precompiled), License: Apache-2.0
