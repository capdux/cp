[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# run-async

> Version: `4.0.6` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Utility method to run a function either synchronously or asynchronously using a callback or deferred result (npm run-async 1:1 port in pure CP)

## Install & Import

```bash
cap add run-async
```

```cp
import { isPromise } from "run-async";
```

## Core Exported API

- `export enum OutcomeKind`
- `export enum WarningKind`
- `export class Deferred`
- `export class TaskAnswer`
- `export class RunResult`
- `export class DoneHandle`
- `export class RunContext`
- `export fn isPromise(obj: Deferred?): bool;`
- `export fn runAsyncInto(ctx: &mut RunContext, func: TaskFn, args: &[]&[]u8);`
- `export fn runAsync(func: TaskFn, args: &[]&[]u8, cb: CompletionCb?, proxy_property: &[]u8): RunContext;`
- `export fn runAsyncCb(func: CbTaskFn, args: &[]&[]u8, expected_arity: usize, cb: CompletionCb?): RunContext;`
