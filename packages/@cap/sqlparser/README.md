[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/sqlparser

> Version: `0.55.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Apache DataFusion SQLParser native Rust C-ABI bindings for CP (multi-dialect SQL parser & formatter)

## Install & Import

```bash
cap add @cap/sqlparser
```

```cp
import { version } from "@cap/sqlparser";
```

## Core Exported API

- `export error SqlParserError { ParseFailed, FormatFailed, OutOfMemory }`
- `export fn version(): &[]u8;`
- `export fn parseSql(alloc: std.mem.Allocator, sql: &[]u8, dialect: &[]u8): ![]u8;`
- `export fn formatSql(alloc: std.mem.Allocator, sql: &[]u8, dialect: &[]u8): ![]u8;`
- `export fn validateSql(sql: &[]u8, dialect: &[]u8): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`sqlparser@0.55.0`) (https://github.com/apache/datafusion-sqlparser-rs), License: Apache-2.0
