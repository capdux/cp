# eventemitter2@6.4.9 (Agent Quickref)

> Wildcard and delimiter-namespaced EventEmitter with TTL listeners, waitFor, emitAsync, and TargetObserver in pure CP (1:1 port of hij1nx/EventEmitter2) | License: MIT
> Import: `import { ... } from "eventemitter2";` | Full types: `src/index.d.cp`

## Functions
- `export fn createEmitter(alloc: std.mem.Allocator): !EventEmitter2;`
- `export fn onceEvent(emitter: &mut EventEmitter2, event: &[]u8, opts: WaitForOptions, now_ms: u64): !u64;`
