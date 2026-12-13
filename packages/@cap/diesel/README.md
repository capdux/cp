[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/diesel

> Version: `2.4.1` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Diesel ORM native Rust C-ABI bindings (bundled SQLite connection, typed DSL query builder, debug_query, sql_query) for CP

## Install & Import

```bash
cap add @cap/diesel
```

```cp
import { version } from "@cap/diesel";
```

## Core Exported API

- `export error DieselError { OpenFailed, QueryFailed, NotFound, OutOfMemory }`
- `export class SqliteConnection`
- `export fn version(): &[]u8;`
- `export fn debugKvSelectSql(alloc: std.mem.Allocator, key: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`diesel@2.4.1`) (https://github.com/diesel-rs/diesel), License: MIT OR Apache-2.0
