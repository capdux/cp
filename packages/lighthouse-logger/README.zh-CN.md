[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# lighthouse-logger

> 版本：`2.0.2` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Structured Lighthouse logger with level filtering, status/warning events, ANSI helpers, protocol truncation, and timing entries (migrated from npm/lighthouse-logger@2.0.2)

## 安装与导入

```bash
cap add lighthouse-logger
```

```cp
import { greenify } from "lighthouse-logger";
```

## 核心导出 API

- `export enum LogLevel`
- `export enum EventKind`
- `export fn greenify(allocator: std.mem.Allocator, text: &[]u8): ![]u8;`
- `export fn redify(allocator: std.mem.Allocator, text: &[]u8): ![]u8;`
