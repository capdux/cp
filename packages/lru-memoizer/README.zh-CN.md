[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# lru-memoizer

> 版本：`3.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Memoize sync and async functions with an LRU cache, per-item TTL, and in-flight coalescing.

## 安装与导入

```bash
cap add lru-memoizer
```

```cp
import { computeKey } from "lru-memoizer";
```

## 核心导出 API

- `export fn computeKey(opts: MemoizerOptions, arg: &[]u8, buf: []u8): &[]u8;`
- `export fn emitListeners(listeners: &mut std.ArrayListUnmanaged(ListenerEntry), event: MemoizerEvent, key: &[]u8, elapsed_ns: u64);`
- `export fn deepFreeze(data: &[]u8): &[]u8;`
- `export fn syncMemoizer(allocator: std.mem.Allocator, load: SyncLoadFn, opts: MemoizerOptions): SyncMemoizer;`
- `export fn asyncMemoizer(allocator: std.mem.Allocator, load: AsyncLoadFn?, opts: MemoizerOptions): AsyncMemoizer;`
