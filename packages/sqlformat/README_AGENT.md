# sqlformat@0.5.1 (Agent Quickref)

> Formats whitespace in a SQL string to make it easier to read (Generic, PostgreSql, SQLServer dialects, placeholders, fmt:off/on) — 1:1 port of crates.io/sqlformat | License: MIT OR Apache-2.0
> Import: `import { ... } from "sqlformat";` | Full types: `src/index.d.cp`

## Functions
- `export fn format(alloc: std.mem.Allocator, query: &[]u8, params: QueryParams, options: FormatOptions): ![]u8;`
- `export fn formatDefault(alloc: std.mem.Allocator, query: &[]u8): ![]u8;`
