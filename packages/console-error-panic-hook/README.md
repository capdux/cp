[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# console-error-panic-hook

> Version: `0.1.7` | License: `Apache-2.0/MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Panic hook that formats panic location, message, and stack trace to console/stderr with atomic setOnce guard (migrated from crates.io/console_error_panic_hook@0.1.7)

## Install & Import

```bash
cap add console-error-panic-hook
```

```cp
import { setSink } from "console-error-panic-hook";
```

## Core Exported API

- `export class PanicInfo`
- `export fn setSink(sink: HookSink?);`
- `export fn setStackTraceLimit(limit: u32);`
- `export fn getStackTraceLimit(): u32;`
- `export fn isInstalled(): bool;`
- `export fn invocationCount(): usize;`
- `export fn resetForTest();`
- `export fn formatPanicMessage(allocator: std.mem.Allocator, info: PanicInfo): ![]u8;`
- `export fn hook(info: PanicInfo);`
- `export fn setOnce(): bool;`
