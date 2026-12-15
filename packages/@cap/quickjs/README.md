# `@cap/quickjs`

Lightweight **QuickJS-NG `0.18.0`** (MIT) pure-C ES2023/ES2024 JavaScript engine shared library (`libqjs.so` 720 KB + `libcp_quickjs.so` 23 KB, **~743 KB total**, stripped, zero C++ deps) with safe RAII CP bindings.

- Exports all native `JS_*` C API symbols from `libqjs.so` for deep DOM/WebIDL bindings (CapSurf).
- Provides a high-level zero-`anyopaque` CP RAII wrapper (`JsEngine`) with automatic Promise microtask draining, **built-in filesystem ESM module loader** (`./`, `../`, `.js`/`.mjs`/`.ts`/`.tsx`/`.jsx`/`/index.*`, `node_modules/<pkg>/package.json`), **virtual modules** (`addVirtualModule`), **custom loader/transpiler callback** (`setModuleLoader` + `allocModuleBuffer`), `JSON.stringify` bridge, memory/stack limits, and wall-clock execution timeouts (CapPage `cap test`, Capdux edge sandboxes).

## Quick Start

```ts
const std = @import("std");
import { version, JsEngine, evalOnce } from "@cap/quickjs";

pub fn main(): void! {
    let alloc = std.heap.page_allocator;
    let sum = try evalOnce(alloc, "[1,2,3,4].reduce((a,b) => a+b, 0)");
    defer alloc.free(sum);

    let eng = try JsEngine.init(16 * 1024 * 1024, 512 * 1024);
    defer eng.deinit();
    eng.setTimeoutMs(500);
    try eng.setGlobalString(alloc, "APP", "cappage");

    let json = try eng.evalJson(alloc, "({ ok: true, app: APP })", "test.js");
    defer alloc.free(json);
}
```

## API

- `version(): []const u8`
- `evalOnce(alloc, code): ([]u8)!`
- `allocModuleBuffer(src): ([*]u8)?` — allocate runtime-owned buffer for custom `ModuleLoaderCallback`
- `JsEngine.init(memory_limit_bytes, max_stack_bytes): JsEngine!`
- `JsEngine.setTimeoutMs(timeout_ms)` / `runGc()` / `setGlobalString(alloc, key, val)`
- `JsEngine.addVirtualModule(alloc, name, code): void!` — register in-memory ESM module (e.g. `"node:test"`, `"node:assert"`)
- `JsEngine.setModuleLoader(cb: ModuleLoaderCallback?, userdata: usize)` — optional custom loader / TS transpiler hook (return `0` to override, non-zero to fall back to filesystem)
- `JsEngine.eval(alloc, code, filename)` / `evalModule(alloc, code, filename)` / `evalJson(alloc, code, filename)` / `deinit()`

## License

MIT (Upstream: [quickjs-ng/quickjs](https://github.com/quickjs-ng/quickjs))
