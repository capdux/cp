[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# async-sema

> Version: `3.1.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Counting Semaphore and RateLimit token-bucket concurrency controller with power-of-two ring-buffer deque.

## Install & Import

```bash
cap add async-sema
```

```cp
import { pow2AtLeast } from "async-sema";
```

## Core Exported API

- `export class Deque`
- `export class SemaOptions`
- `export class AcquireOutcome`
- `export class ReleaseOutcome`
- `export class Sema`
- `export class RateLimitOptions`
- `export class RateLimit`
- `export fn pow2AtLeast(n_in: usize): usize;`
- `export fn getCapacity(cap: usize): usize;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`async-sema@3.1.1`) (https://github.com/vercel/async-sema), License: MIT
