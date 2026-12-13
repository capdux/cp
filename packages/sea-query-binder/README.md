[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# sea-query-binder

> Version: `0.7.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

SQLx parameter binder for SeaQuery (PostgreSQL, MySQL, SQLite, Any) in pure CP (1:1 port of crates.io/sea-query-binder)

## Install & Import

```bash
cap add sea-query-binder
```

```cp
import { formatUuidHex } from "sea-query-binder";
```

## Core Exported API

- `export class SqlValue`
- `export class SqlxValues`
- `export class BoundArg`
- `export class BoundQuery`
- `export class StatementBinder`
- `export class SelectStatement`
- `export class InsertStatement`
- `export fn formatUuidHex(allocator: std.mem.Allocator, bytes: [16]u8): ![]u8;`
- `export fn formatBytesHex(allocator: std.mem.Allocator, bytes: &[]u8, prefix: &[]u8): ![]u8;`
- `export fn bindPostgresArg(allocator: std.mem.Allocator, idx: usize, val: SqlValue): !BoundArg;`
- `export fn bindMysqlArg(allocator: std.mem.Allocator, idx: usize, val: SqlValue): !BoundArg;`
- `export fn bindSqliteArg(allocator: std.mem.Allocator, idx: usize, val: SqlValue): !BoundArg;`
- `export fn bindAnyArg(allocator: std.mem.Allocator, idx: usize, val: SqlValue): !BoundArg;`
- `export fn rewritePlaceholders(allocator: std.mem.Allocator, sql_template: &[]u8, dialect: SqlDialect): ![]u8;`
- `export fn buildSqlxQuery(allocator: std.mem.Allocator, dialect: SqlDialect, sql_template: &[]u8, values: &SqlxValues): !BoundQuery;`
- `export fn quoteIdentifier(allocator: std.mem.Allocator, dialect: SqlDialect, ident: &[]u8): ![]u8;`
- `export fn countPlaceholders(sql_template: &[]u8): usize;`
- `export fn validateArity(sql_template: &[]u8, values: &SqlxValues): bool;`
- `export fn debugRenderQuery(allocator: std.mem.Allocator, q: &BoundQuery): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`sea-query-binder@0.7.0`) (https://github.com/SeaQL/sea-query), License: MIT OR Apache-2.0
