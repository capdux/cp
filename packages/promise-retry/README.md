[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# promise-retry

> Version: `2.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Retries a function that returns a result/error with exponential backoff — pure CP port of IndigoUnited/node-promise-retry

## Install & Import

```bash
cap add promise-retry
```

```cp
import { AttemptOutcome } from "promise-retry";
```

## Core Exported API

- `export fn AttemptOutcome(comptime T: type): type;`
- `export fn RetryResult(comptime T: type): type;`
- `export fn isRetryError(code: &[]u8): bool;`
- `export fn promiseRetry(comptime T: type, comptime Ctx: type, options: RetryOptions, ctx: Ctx, attempt_fn: &(Ctx, u32) => AttemptOutcome(T)): RetryResult(T);`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`promise-retry@2.0.1`) (https://github.com/IndigoUnited/node-promise-retry), License: MIT
