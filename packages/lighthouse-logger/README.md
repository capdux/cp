[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# lighthouse-logger

> Version: `2.0.2` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Structured Lighthouse logger with level filtering, status/warning events, ANSI helpers, protocol truncation, and timing entries (migrated from npm/lighthouse-logger@2.0.2)

## Install & Import

```bash
cap add lighthouse-logger
```

```cp
import { greenify } from "lighthouse-logger";
```

## Core Exported API

- `export enum LogLevel`
- `export enum EventKind`
- `export class LogEvent`
- `export class TimeEntry`
- `export class LogRecord`
- `export class LighthouseLogger`
- `export fn greenify(allocator: std.mem.Allocator, text: &[]u8): ![]u8;`
- `export fn redify(allocator: std.mem.Allocator, text: &[]u8): ![]u8;`
