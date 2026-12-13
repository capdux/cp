[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# quansync

> Version: `1.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Write functions that work in both sync and async modes via dual-mode quansync generators and thenable unwrapping.

## Install & Import

```bash
cap add quansync
```

```cp
import { QuansyncValue } from "quansync";
```

## Core Exported API

- `export fn QuansyncValue(comptime T: type): type;`
- `export fn isThenable(comptime T: type, val: QuansyncValue(T)): bool;`
- `export fn StepResult(comptime T: type): type;`
- `export fn QuansyncGenerator(comptime T: type): type;`
- `export fn isQuansyncGenerator(comptime T: type, gen: QuansyncGenerator(T)): bool;`
- `export fn defaultOnYield(comptime T: type, value: QuansyncValue(T), _: bool): QuansyncValue(T);`
- `export fn unwrapYield(comptime T: type, value: QuansyncValue(T), is_async: bool): QuansyncValue(T) ! QuansyncError;`
- `export fn iterateSync(comptime T: type, gen: &mut QuansyncGenerator(T), on_yield: (&(QuansyncValue(T), bool) => QuansyncValue(T))?): T ! QuansyncError;`
- `export fn iterateAsync(comptime T: type, gen: &mut QuansyncGenerator(T), on_yield: (&(QuansyncValue(T), bool) => QuansyncValue(T))?): T ! QuansyncError;`
- `export fn QuansyncPair(comptime Arg: type, comptime Ret: type): type;`
- `export fn fromObject(comptime Arg: type, comptime Ret: type, sync_fn: &(Arg) => Ret, async_fn: &(Arg) => Ret): QuansyncPair(Arg, Ret);`
- `export fn resolveValue(comptime T: type, val: QuansyncValue(T), is_async: bool): T ! QuansyncError;`
- `export fn getIsAsync(is_async: bool): bool;`
