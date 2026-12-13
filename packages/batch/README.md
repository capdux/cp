[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# batch

> Version: `0.6.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Simple async/concurrent batch runner with configurable concurrency, progress tracking, and error collection

## Install & Import

```bash
cap add batch
```

```cp
import { monotonicNs } from "batch";
```

## Core Exported API

- `export fn monotonicNs(): i64;`
- `export fn ProgressEvent(comptime T: type): type;`
- `export fn BatchTask(comptime Ctx: type, comptime T: type): type;`
- `export fn BatchResult(comptime T: type): type;`
- `export fn Batch(comptime Ctx: type, comptime T: type): type;`
