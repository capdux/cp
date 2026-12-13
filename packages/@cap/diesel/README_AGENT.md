# @cap/diesel@2.4.1 (Agent Quickref)

> Diesel ORM native Rust C-ABI bindings (bundled SQLite connection, typed DSL query builder, debug_query, sql_query) for CP | License: MIT OR Apache-2.0
> Import: `import { ... } from "@cap/diesel";` | Full types: `src/index.d.cp`

## Types & Constants
- `export error DieselError { OpenFailed, QueryFailed, NotFound, OutOfMemory }`
- `export class SqliteConnection`

## Functions
- `export fn version(): &[]u8;`
- `export fn debugKvSelectSql(alloc: std.mem.Allocator, key: &[]u8): ![]u8;`
