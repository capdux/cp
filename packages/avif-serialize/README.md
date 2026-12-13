[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# avif-serialize

> Version: `0.8.9` | License: `BSD-3-Clause` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Minimal writer for AVIF header structure (MPEG/HEIF/MIAF/ISO-BMFF) — 1:1 port of crates.io/avif-serialize

## Install & Import

```bash
cap add avif-serialize
```

```cp
import { exifIlocItem } from "avif-serialize";
```

## Core Exported API

- `export class AvifFileResult`
- `export class AvifVecResult`
- `export class Aviffy`
- `export fn exifIlocItem(exif_id: u16, exif: &[]u8): IlocItem;`
- `export fn looksLikeHeifExifItem(exif: &[]u8): bool;`
- `export fn looksLikeTiffHeader(data: &[]u8): bool;`
- `export fn serialize(out: &mut []u8, color_av1_data: &[]u8, alpha_av1_data: (&[]u8)?, width: u32, height: u32, depth_bits: u8): AvifError;`
- `export fn serializeToVec(color_av1_data: &[]u8, alpha_av1_data: (&[]u8)?, width: u32, height: u32, depth_bits: u8): AvifVecResult;`
- `export fn emptyAvifFile(): AvifFile;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`avif-serialize@0.8.9`) (https://github.com/kornelski/avif-serialize), License: BSD-3-Clause
