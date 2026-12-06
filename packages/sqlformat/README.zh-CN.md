[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# sqlformat

> 版本：`0.5.1` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Formats whitespace in a SQL string to make it easier to read (Generic, PostgreSql, SQLServer dialects, placeholders, fmt:off/on) — 1:1 port of crates.io/sqlformat

## 安装与导入

```bash
cap add sqlformat
```

```cp
import { format } from "sqlformat";
```

## 核心导出 API

- `export fn format(alloc: std.mem.Allocator, query: &[]u8, params: QueryParams, options: FormatOptions): ![]u8;`
- `export fn formatDefault(alloc: std.mem.Allocator, query: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`sqlformat@0.5.1`)，许可证：MIT OR Apache-2.0
