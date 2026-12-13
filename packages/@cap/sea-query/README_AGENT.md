# @cap/sea-query@1.0.0 (Agent Quickref)

> sea-query native Rust dynamic SQL query builder (MySQL/Postgres/SQLite) C-ABI bindings for CP | License: MIT OR Apache-2.0
> Import: `import { ... } from "@cap/sea-query";` | Full types: `src/index.d.cp`

## Types & Constants
- `export error SeaQueryError { BuildFailed, OutOfMemory }`
- `export enum Dialect`

## Functions
- `export fn dialectCode(d: Dialect): u32;`
- `export fn version(): &[]u8;`
- `export fn buildSelect(alloc: std.mem.Allocator, dialect: Dialect, table: &[]u8, cols_csv: &[]u8, where_col: &[]u8, where_val: &[]u8, limit: u64): ![]u8;`
- `export fn buildInsert(alloc: std.mem.Allocator, dialect: Dialect, table: &[]u8, cols_csv: &[]u8, vals_csv: &[]u8): ![]u8;`
- `export fn buildDelete(alloc: std.mem.Allocator, dialect: Dialect, table: &[]u8, where_col: &[]u8, where_val: &[]u8): ![]u8;`
