[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# async-mutex

> Version: `0.5.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Mutex, weighted priority Semaphore, tryAcquire, and timeout guard state machine in pure CP (1:1 port of DirtyHairy/async-mutex)

## Install & Import

```bash
cap add async-mutex
```

```cp
import { example } from "async-mutex";
```

## Core Exported API

- `export class AcquireTicket`
- `export class UnlockWaiter`
- `export class Semaphore`
- `export class Mutex`
- `export class DeadlineEntry`
- `export class TimeoutGuard`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`async-mutex@0.5.0`) (https://github.com/DirtyHairy/async-mutex), License: MIT
