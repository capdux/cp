# `@cap/quickjs`

极轻量 **QuickJS-NG `0.18.0`**（MIT）纯 C ES2023/ES2024 JavaScript 引擎动态库（`libqjs.so` 720 KB + `libcp_quickjs.so` 15 KB，全量仅 **736 KB**，已 `strip`，零 C++ 依赖）及安全 RAII CP 封装。

- `libqjs.so` 完整动态导出全部原生 `JS_*` C API 符号，供 **CapSurf** 浏览器内核直接做 DOM/WebIDL 深度绑定；
- 上层提供开箱即用、零 `anyopaque` 的 CP RAII 封装（`JsEngine`），内置 `Promise` 微任务自动排空、ES Module 执行、`JSON.stringify` 桥接、内存/栈上限及毫秒级超时中断防死循环，专为 **CapPage**（`cap test` 零 Node 执行前端测试）与 **Capdux** 边缘脚本沙箱打造。

## 快速上手

```ts
const std = @import("std");
import { JsEngine, evalOnce } from "@cap/quickjs";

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

## 核心 API

- `version(): []const u8` — 返回 QuickJS-NG 版本（`0.18.0`）
- `evalOnce(alloc, code): ([]u8)!` — 一次性 16 MB 沙箱执行 JS 并返回结果字符串
- `JsEngine.init(memory_limit_bytes, max_stack_bytes)` / `deinit()` — RAII JS 运行时与上下文
- `setTimeoutMs(ms)` / `runGc()` / `setGlobalString(alloc, key, val)`
- `eval(alloc, code, filename)` / `evalModule(alloc, code, filename)` / `evalJson(alloc, code, filename)`

## 许可证

MIT（上游项目：[quickjs-ng/quickjs](https://github.com/quickjs-ng/quickjs)）
