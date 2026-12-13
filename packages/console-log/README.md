[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# console-log

> Version: `1.1.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Logger adapter formatting records for web/console output with optional CSS styling (crates.io/console_log@1.1.0)

## Install & Import

```bash
cap add console-log
```

```cp
import { formatPlain } from "console-log";
```

## Core Exported API

- `export enum LogLevel`
- `export enum LevelFilter`
- `export enum ConsoleMethod`
- `export class Style`
- `export class LogMetadata`
- `export class LogRecord`
- `export class FormattedLog`
- `export class WebConsoleLogger`
- `export fn formatPlain(allocator: std.mem.Allocator, record: &LogRecord): !FormattedLog;`
- `export fn formatStyled(allocator: std.mem.Allocator, record: &LogRecord, style: &Style): !FormattedLog;`
