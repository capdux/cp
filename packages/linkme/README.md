[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# linkme

> Version: `0.3.38` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Safe cross-crate distributed slice registration (`DistributedSlice`) in pure CP (1:1 port of crates.io/linkme)

## Install & Import

```bash
cap add linkme
```

```cp
import { DistributedSlice } from "linkme";
```

## Core Exported API

- `export class SectionMeta`
- `export class SectionRegistry`
- `export fn DistributedSlice(comptime T: type): type;`
- `export fn SliceIterator(comptime T: type): type;`
- `export fn StaticDistributedSlice(comptime T: type, comptime MAX_LEN: usize): type;`
- `export fn LinkedSectionView(comptime T: type): type;`
- `export fn sectionByteSpan(comptime T: type, count: usize): usize;`
- `export fn isValidSectionByteSize(comptime T: type, byte_len: usize): bool;`
- `export fn isValidSectionName(name: &[]u8): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`linkme@0.3.38`) (https://github.com/dtolnay/linkme), License: MIT OR Apache-2.0
