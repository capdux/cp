# `@cap/wamr` (Agent Quick Reference)

- **Origin**: `bytecodealliance/wasm-micro-runtime@2.4.3` (`Apache-2.0 WITH LLVM-exception`), **~500 KB** pure-C stripped `.so` (`libiwasm.so` 483 KB + `libcp_wamr.so` 15 KB; Fast Interpreter + AOT + SIMD + Multi-Module + WASI + Bulk Memory + Ref Types).
- **Import**: `import { version, WasmModule, WasmInstance, runWasiMain, WamrError } from "@cap/wamr";`
- **Memory**: Call `inst.deinit()` before `mod.deinit()`. Handles are `usize` (`0` = invalid/closed, zero `anyopaque`).
- **CP -> WASM**: Build `.wasm` with `cap build mod.cp --wasm=lib` (freestanding exports) or `cap build app.cp --wasm` (WASI `_start`), then load directly via `WasmModule.load` or `runWasiMain`.
