[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/sqlparser

> 版本：`0.55.0` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Apache DataFusion SQLParser native Rust C-ABI bindings for CP (multi-dialect SQL parser & formatter)

## 安装与导入

```bash
cap add @cap/sqlparser
```

```cp
import { version } from "@cap/sqlparser";
```

## 核心导出 API

- `export fn version(): &[]u8;`
- `export fn parseSql(alloc: std.mem.Allocator, sql: &[]u8, dialect: &[]u8): ![]u8;`
- `export fn formatSql(alloc: std.mem.Allocator, sql: &[]u8, dialect: &[]u8): ![]u8;`
- `export fn validateSql(sql: &[]u8, dialect: &[]u8): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`sqlparser@0.55.0`)，许可证：Apache-2.0
