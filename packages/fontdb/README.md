[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# fontdb

> Version: `0.24.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Simple, in-memory font database with CSS Fonts Level 4 query matching and embedded TrueType/OpenType metadata parser — pure CP port of crates.io/fontdb

## Install & Import

```bash
cap add fontdb
```

```cp
import { collectFamilies } from "fontdb";
```

## Core Exported API

- `export class Database`
- `export fn collectFamilies(alloc: std.mem.Allocator, name_table: NameTable): std.ArrayList(FamilyEntry) ! LoadError;`
- `export fn parseFaceInfo(alloc: std.mem.Allocator, source: Source, data: &[]u8, index: u32): FaceInfo ! LoadError;`
- `export fn isFontFileName(name: &[]u8): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`fontdb@0.24.0`) (https://github.com/RazrFalcon/fontdb), License: MIT
