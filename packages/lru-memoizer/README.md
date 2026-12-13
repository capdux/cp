[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# lru-memoizer

> Version: `3.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Memoize sync and async functions with an LRU cache, per-item TTL, and in-flight coalescing.

## Install & Import

```bash
cap add lru-memoizer
```

```cp
import { computeKey } from "lru-memoizer";
```

## Core Exported API

- `export class MemoizerOptions`
- `export class ListenerEntry`
- `export class PendingLoad`
- `export class SyncMemoizer`
- `export class AsyncMemoizer`
- `export fn computeKey(opts: MemoizerOptions, arg: &[]u8, buf: []u8): &[]u8;`
- `export fn emitListeners(listeners: &mut std.ArrayListUnmanaged(ListenerEntry), event: MemoizerEvent, key: &[]u8, elapsed_ns: u64);`
- `export fn deepFreeze(data: &[]u8): &[]u8;`
- `export fn syncMemoizer(allocator: std.mem.Allocator, load: SyncLoadFn, opts: MemoizerOptions): SyncMemoizer;`
- `export fn asyncMemoizer(allocator: std.mem.Allocator, load: AsyncLoadFn?, opts: MemoizerOptions): AsyncMemoizer;`
