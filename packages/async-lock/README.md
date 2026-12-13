[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# async-lock

> Version: `1.5.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Lock on asynchronous code for keyed mutual exclusion with timeout, maxPending, maxExecutionTime, and domainReentrant

## Install & Import

```bash
cap add async-lock
```

```cp
import { example } from "async-lock";
```

## Core Exported API

- `export class TaskOutcome`
- `export class AsyncLockOptions`
- `export class AcquireOptions`
- `export class Ticket`
- `export class KeyQueue`
- `export class AcquireResult`
- `export class AsyncLock`
