[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/diesel

> 版本：`2.4.1` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Diesel ORM native Rust C-ABI bindings (bundled SQLite connection, typed DSL query builder, debug_query, sql_query) for CP

## 安装与导入

```bash
cap add @cap/diesel
```

```cp
import { version } from "@cap/diesel";
```

## 核心导出 API

- `export error DieselError { OpenFailed, QueryFailed, NotFound, OutOfMemory }`
- `export class SqliteConnection`
- `export fn version(): &[]u8;`
- `export fn debugKvSelectSql(alloc: std.mem.Allocator, key: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`diesel@2.4.1`)（https://github.com/diesel-rs/diesel），许可证：MIT OR Apache-2.0
