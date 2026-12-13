[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# test-log

> Version: `0.2.21` | License: `Apache-2.0 OR MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Test runner logging & tracing initialization wrapper in pure CP (1:1 port of crates.io/test-log)

## Install & Import

```bash
cap add test-log
```

```cp
import { initTestLogging } from "test-log";
```

## Core Exported API

- `export class TestLogConfig`
- `export fn initTestLogging(cfg: TestLogConfig): bool;`
- `export fn resetTestLogging();`
- `export fn activeLevel(): LogLevel;`
- `export fn isInitialized(): bool;`
- `export fn runWithLogging(comptime R: type, cfg: TestLogConfig, ctx: auto, test_fn: &(@TypeOf(ctx)) => R): R;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`test-log@0.2.21`) (https://github.com/d-e-s-o/test-log), License: Apache-2.0 OR MIT
