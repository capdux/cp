[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# console-log

> 版本：`1.1.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Logger adapter formatting records for web/console output with optional CSS styling (crates.io/console_log@1.1.0)

## 安装与导入

```bash
cap add console-log
```

```cp
import { formatPlain } from "console-log";
```

## 核心导出 API

- `export enum LogLevel`
- `export enum LevelFilter`
- `export enum ConsoleMethod`
- `export fn formatPlain(allocator: std.mem.Allocator, record: &LogRecord): !FormattedLog;`
- `export fn formatStyled(allocator: std.mem.Allocator, record: &LogRecord, style: &Style): !FormattedLog;`
