# `@cap/quickjs` (Agent Quick Reference)

- **Origin**: `quickjs-ng/quickjs@0.18.0` (`MIT`), **~743 KB** pure-C stripped `.so` (`libqjs.so` 720 KB exporting full native `JS_*` C API + `libcp_quickjs.so` 23 KB).
- **Import**: `import { version, JsEngine, evalOnce, allocModuleBuffer, ModuleLoaderCallback, QuickJsError } from "@cap/quickjs";`
- **ESM Loader**: Built-in `JS_SetModuleLoaderFunc` resolves `./`, `../`, `.js/.mjs/.ts/.tsx/.jsx`, `/index.*`, and `node_modules/<pkg>/package.json` (`"module"`/`"main"`). Resolution priority: `addVirtualModule(alloc, name, code)` -> `setModuleLoader(cb, userdata)` (return `0` + `allocModuleBuffer(js)` to override, non-zero to fallback) -> local filesystem. Rejected ES module Promises surface as `QuickJsError.EvalFailed`.
- **Features**: ES2023/ES2024 script & ES Module eval, automatic `JS_ExecutePendingJob` Promise microtask drain, `evalJson` (`JS_JSONStringify`), memory/stack caps, and wall-clock `setTimeoutMs` loop interruption.
- **Memory**: Call `eng.deinit()` and `alloc.free(res)` on returned slices. Handles are `usize` (zero `anyopaque`).
