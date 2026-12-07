[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# loglevel

> 版本：`1.9.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Minimal lightweight logging library with levels (trace/debug/info/warn/error/silent), named loggers, persistence, and custom methodFactory

## 安装与导入

```bash
cap add loglevel
```

```cp
import { levelName } from "loglevel";
```

## 核心导出 API

- `export fn levelName(lvl: LogLevel): &[]u8;`
- `export fn parseLevel(name: &[]u8): LogLevel ! LevelError;`
- `export fn levelFromNum(n: u8): LogLevel ! LevelError;`
- `export fn normalizeLevel(input: &[]u8): LogLevel ! LevelError;`
- `export fn noopLogFn(_ctx: (&mut anyopaque)?, _method_name: &[]u8, _level: LogLevel, _logger_name: (&[]u8)?, _msg: &[]u8);`
- `export fn defaultLogFn(_ctx: (&mut anyopaque)?, method_name: &[]u8, _level: LogLevel, logger_name: (&[]u8)?, msg: &[]u8);`
- `export fn defaultMethodFactory(_method_name: &[]u8, _level: LogLevel, _logger_name: (&[]u8)?): LogFn;`
