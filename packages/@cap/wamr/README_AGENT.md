# `@cap/wamr` (Agent Quick Reference)

- **Origin**: `bytecodealliance/wasm-micro-runtime@2.4.3` (`Apache-2.0 WITH LLVM-exception`), **~584 KB** pure-C stripped `.so` (`libiwasm.so` 568 KB + `libcp_wamr.so` 15 KB; Fast Interpreter + SIMD + `WAMR_BUILD_GC=1` + AOT + WASI + `wasm_c_api` + `WAMR_DISABLE_STACK_HW_BOUND_CHECK=1` + `WAMR_BUILD_MULTI_MODULE=0`).
- **Import**: `import { version, WasmModule, WasmInstance, runWasiMain, WamrError } from "@cap/wamr";`
- **Memory**: Call `inst.deinit()` before `mod.deinit()`. Handles are `usize` (`0` = invalid/closed, zero `anyopaque`).
- **CP -> WASM**: Build `.wasm` with `cap build mod.cp --wasm=lib` (freestanding exports) or `cap build app.cp --wasm` (WASI `_start`), then load directly via `WasmModule.load` or `runWasiMain`.
