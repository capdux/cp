[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/parquet

> Version: `54.0.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Apache Arrow Parquet native Rust C-ABI bindings for CP (inspect metadata, read JSON rows, write Parquet)

## Install & Import

```bash
cap add @cap/parquet
```

```cp
import { version } from "@cap/parquet";
```

## Core Exported API

- `export error ParquetError { InspectFailed, ReadFailed, WriteFailed, OutOfMemory }`
- `export fn version(): &[]u8;`
- `export fn inspectFile(alloc: std.mem.Allocator, path: &[]u8): ![]u8;`
- `export fn readRowsJson(alloc: std.mem.Allocator, path: &[]u8, max_rows: usize): ![]u8;`
- `export fn writeSampleFile(path: &[]u8): !void;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`parquet@54.0.0`) (https://github.com/apache/arrow-rs), License: Apache-2.0
