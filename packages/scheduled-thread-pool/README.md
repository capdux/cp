[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# scheduled-thread-pool

> Version: `0.2.8` | License: `MIT/Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Scheduled thread pool supporting immediate, delayed, fixed-rate, dynamic-rate, fixed-delay, and dynamic-delay job execution with cancellation — pure CP port of crates.io/scheduled-thread-pool

## Install & Import

```bash
cap add scheduled-thread-pool
```

```cp
import { workerMain } from "scheduled-thread-pool";
```

## Core Exported API

- `export enum PoolError`
- `export enum OnPoolDropBehavior`
- `export class CancelFlag`
- `export class JobHandle`
- `export enum JobKind`
- `export class Job`
- `export class JobMinHeap`
- `export class SharedPool`
- `export class ScheduledThreadPool`
- `export fn workerMain(shared: &mut SharedPool, thread_name: ([]u8)?);`
- `export fn formatThreadName(allocator: std.mem.Allocator, pattern: &[]u8, index: usize): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`scheduled-thread-pool@0.2.8`) (https://github.com/sfackler/scheduled-thread-pool), License: MIT/Apache-2.0
