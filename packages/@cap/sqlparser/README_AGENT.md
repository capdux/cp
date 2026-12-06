# @cap/sqlparser@0.55.0 (Agent Quickref)

> Apache DataFusion SQLParser native Rust C-ABI bindings for CP (multi-dialect SQL parser & formatter) | License: Apache-2.0
> Import: `import { ... } from "@cap/sqlparser";` | Full types: `src/index.d.cp`

## Functions
- `export fn version(): &[]u8;`
- `export fn parseSql(alloc: std.mem.Allocator, sql: &[]u8, dialect: &[]u8): ![]u8;`
- `export fn formatSql(alloc: std.mem.Allocator, sql: &[]u8, dialect: &[]u8): ![]u8;`
- `export fn validateSql(sql: &[]u8, dialect: &[]u8): bool;`
