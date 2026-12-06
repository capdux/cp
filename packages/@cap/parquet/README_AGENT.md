# @cap/parquet@54.0.0 (Agent Quickref)

> Apache Arrow Parquet native Rust C-ABI bindings for CP (inspect metadata, read JSON rows, write Parquet) | License: Apache-2.0
> Import: `import { ... } from "@cap/parquet";` | Full types: `src/index.d.cp`

## Functions
- `export fn version(): &[]u8;`
- `export fn inspectFile(alloc: std.mem.Allocator, path: &[]u8): ![]u8;`
- `export fn readRowsJson(alloc: std.mem.Allocator, path: &[]u8, max_rows: usize): ![]u8;`
- `export fn writeSampleFile(path: &[]u8): !void;`
