[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# bs-logger

> Version: `0.2.6` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Lightweight structured logger with LogLevels, LogContexts, targets, formatters, and testing mock

## Install & Import

```bash
cap add bs-logger
```

```cp
import { resetSequence } from "bs-logger";
```

## Core Exported API

- `export class LoggerOptions`
- `export class Logger`
- `export fn resetSequence(next: u64);`
- `export fn lastSequenceNumber(): u64;`
- `export fn createLogger(alloc: std.mem.Allocator, reg: &FormatterRegistry, opts: LoggerOptions): !Logger;`
- `export fn createLoggerMock(alloc: std.mem.Allocator, reg: &FormatterRegistry, mock: &mut LogTargetMock, entries: &[]ContextEntry): !Logger;`
