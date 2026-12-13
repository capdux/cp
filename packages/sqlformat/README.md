[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# sqlformat

> Version: `0.5.1` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Formats whitespace in a SQL string to make it easier to read (Generic, PostgreSql, SQLServer dialects, placeholders, fmt:off/on) — 1:1 port of crates.io/sqlformat

## Install & Import

```bash
cap add sqlformat
```

```cp
import { format } from "sqlformat";
```

## Core Exported API

- `export fn format(alloc: std.mem.Allocator, query: &[]u8, params: QueryParams, options: FormatOptions): ![]u8;`
- `export fn formatDefault(alloc: std.mem.Allocator, query: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`sqlformat@0.5.1`) (https://github.com/shssoichiro/sqlformat-rs), License: MIT OR Apache-2.0
