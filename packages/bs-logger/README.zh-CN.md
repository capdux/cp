[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# bs-logger

> 版本：`0.2.6` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Lightweight structured logger with LogLevels, LogContexts, targets, formatters, and testing mock

## 安装与导入

```bash
cap add bs-logger
```

```cp
import { resetSequence } from "bs-logger";
```

## 核心导出 API

- `export fn resetSequence(next: u64);`
- `export fn lastSequenceNumber(): u64;`
- `export fn createLogger(alloc: std.mem.Allocator, reg: &FormatterRegistry, opts: LoggerOptions): !Logger;`
- `export fn createLoggerMock(alloc: std.mem.Allocator, reg: &FormatterRegistry, mock: &mut LogTargetMock, entries: &[]ContextEntry): !Logger;`
