# `@cap/quickjs` (Agent Quick Reference)

- **Origin**: `quickjs-ng/quickjs@0.18.0` (`MIT`), **~736 KB** pure-C stripped `.so` (`libqjs.so` 720 KB exporting full native `JS_*` C API + `libcp_quickjs.so` 15 KB).
- **Import**: `import { version, JsEngine, evalOnce, QuickJsError } from "@cap/quickjs";`
- **Features**: ES2023/ES2024 script & ES Module eval, automatic `JS_ExecutePendingJob` Promise microtask drain, `evalJson` (`JS_JSONStringify`), memory/stack caps, and wall-clock `setTimeoutMs` loop interruption.
- **Memory**: Call `eng.deinit()` and `alloc.free(res)` on returned slices. Handles are `usize` (zero `anyopaque`).
