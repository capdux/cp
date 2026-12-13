[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# performance-now

> Version: `2.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Implements performance.now (based on cap:perf monotonic nanosecond clock)

## Install & Import

```bash
cap add performance-now
```

```cp
import { ensureInitialized } from "performance-now";
```

## Core Exported API

- `export fn ensureInitialized(): u64;`
- `export fn now(): f64;`
- `export fn nowNs(): u64;`
- `export fn nowWithClock(clock: &PerfClock, origin_ns: u64): f64;`
