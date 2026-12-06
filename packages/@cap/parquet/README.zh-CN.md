[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/parquet

> 版本：`54.0.0` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Apache Arrow Parquet native Rust C-ABI bindings for CP (inspect metadata, read JSON rows, write Parquet)

## 安装与导入

```bash
cap add @cap/parquet
```

```cp
import { version } from "@cap/parquet";
```

## 核心导出 API

- `export fn version(): &[]u8;`
- `export fn inspectFile(alloc: std.mem.Allocator, path: &[]u8): ![]u8;`
- `export fn readRowsJson(alloc: std.mem.Allocator, path: &[]u8, max_rows: usize): ![]u8;`
- `export fn writeSampleFile(path: &[]u8): !void;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`parquet@54.0.0`)，许可证：Apache-2.0
