[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/sea-query

> Version: `1.0.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

sea-query native Rust dynamic SQL query builder (MySQL/Postgres/SQLite) C-ABI bindings for CP

## Install & Import

```bash
cap add @cap/sea-query
```

```cp
import { dialectCode } from "@cap/sea-query";
```

## Core Exported API

- `export error SeaQueryError { BuildFailed, OutOfMemory }`
- `export enum Dialect`
- `export fn dialectCode(d: Dialect): u32;`
- `export fn version(): &[]u8;`
- `export fn buildSelect(alloc: std.mem.Allocator, dialect: Dialect, table: &[]u8, cols_csv: &[]u8, where_col: &[]u8, where_val: &[]u8, limit: u64): ![]u8;`
- `export fn buildInsert(alloc: std.mem.Allocator, dialect: Dialect, table: &[]u8, cols_csv: &[]u8, vals_csv: &[]u8): ![]u8;`
- `export fn buildDelete(alloc: std.mem.Allocator, dialect: Dialect, table: &[]u8, where_col: &[]u8, where_val: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`sea-query@1.0.2`) (https://github.com/SeaQL/sea-query), License: MIT OR Apache-2.0
