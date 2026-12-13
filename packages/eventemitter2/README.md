[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# eventemitter2

> Version: `6.4.9` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Wildcard and delimiter-namespaced EventEmitter with TTL listeners, waitFor, emitAsync, and TargetObserver in pure CP (1:1 port of hij1nx/EventEmitter2)

## Install & Import

```bash
cap add eventemitter2
```

```cp
import { createEmitter } from "eventemitter2";
```

## Core Exported API

- `export fn createEmitter(alloc: std.mem.Allocator): !EventEmitter2;`
- `export fn onceEvent(emitter: &mut EventEmitter2, event: &[]u8, opts: WaitForOptions, now_ms: u64): !u64;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`eventemitter2@6.4.9`) (https://github.com/hij1nx/EventEmitter2), License: MIT
