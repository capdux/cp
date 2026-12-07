# lru-memoizer@3.0.0 (Agent Quickref)

> Memoize sync and async functions with an LRU cache, per-item TTL, and in-flight coalescing. | License: MIT
> Import: `import { ... } from "lru-memoizer";` | Full types: `src/index.d.cp`
> Deps: `lru-cache`

## Functions
- `export fn computeKey(opts: MemoizerOptions, arg: &[]u8, buf: []u8): &[]u8;`
- `export fn emitListeners(listeners: &mut std.ArrayListUnmanaged(ListenerEntry), event: MemoizerEvent, key: &[]u8, elapsed_ns: u64);`
- `export fn deepFreeze(data: &[]u8): &[]u8;`
- `export fn syncMemoizer(allocator: std.mem.Allocator, load: SyncLoadFn, opts: MemoizerOptions): SyncMemoizer;`
- `export fn asyncMemoizer(allocator: std.mem.Allocator, load: AsyncLoadFn?, opts: MemoizerOptions): AsyncMemoizer;`
