# CP 变更日志 (CHANGELOG) - 2026-12-16 (热数据)

> 历史变更记录已完整归档至 [CHANGELOG_H.md](file:///data/dev/cp/CHANGELOG_H.md)。本文件仅保留最新活跃记录。

## 2026-12-16 — 新增 736 KB 纯 C `@cap/quickjs`（QuickJS-NG 0.18.0）与 `@cap/wamr` CapSurf 对齐
- **新增 `@cap/quickjs` 极轻量纯 C JavaScript 引擎**：
  - 从 `/data/dev/capsurf/vendor/quickjs` 只读源码外编译无损瘦身版 `libqjs.so.0.18.0`（720 KB，完整动态导出原生 `JS_*` C API）+ `libcp_quickjs.so`（15 KB）= **736 KB**（MIT，零 C++ 依赖）；
  - 封装零 `anyopaque` CP RAII `JsEngine`（支持脚本/ESM 执行、`Promise` 微任务自动排空、`evalJson`、`setGlobalString`、内存/栈上限与 `setTimeoutMs` 死循环中断），端到端 `cap/test/testCapQuickjs.cp` 全绿，同步 4 件套文档、人/AI 双轨手册并登记 `packages/registry.json`（2,578 条）。
- **`@cap/wamr` 对齐 CapSurf WPT `/wasm/core/`**（`22ff8d0ba`）：开启 `WAMR_BUILD_GC=1`、`WAMR_DISABLE_STACK_HW_BOUND_CHECK=1`（编译期根治 8MB 栈 `PROT_NONE` 空洞）、`WAMR_BUILD_MULTI_MODULE=0`（防 `malloc_consolidate` 堆破坏），验证全部 `wasm_c_api` 跨模块链接符号导出（584 KB）。
- **跨 AGY 热修**：`packages/taffy/src/grid.cp`（`c28044346`）修复 `grid-template-areas` 超出显式轨道数时的数组越界 panic（结单 `task-capsurf-20261215-taffy-grid-areas-oob`）。
- **`@cap/quickjs` ESM 加载器、虚拟模块与自定义转译回调**（`d0be51bc9`）：
  - `packages/@cap/quickjs/c/quickjs_shim.c`（重编并 `strip` 为 23 KB `libcp_quickjs.so`）：新增 `JS_SetModuleLoaderFunc` 本地文件系统解析（`./`、`../`、`.js/.mjs/.ts/.tsx/.jsx`、`/index.*`、`node_modules/<pkg>/package.json`）、`addVirtualModule` 内存虚拟模块、`setModuleLoader` + `allocModuleBuffer` 自定义回调、以及 Rejected ES Module Promise 错误堆栈透出（结单 `task-cappage-20261216-quickjs-esm-loader`）。
  - 后续在 `ea942eff0` 中为 `cp_qjs_eval` 补齐 `'\0'` 终止缓冲，根治非 NUL 结尾切片越界读。
- **`cap` 传递 `sys.prebuilt` 自动链接与多 `-rpath` 去重修复**（`5a4d1f80f`）：
  - `cap/src/main.zig`：`scanUsedPackagesFromFile` 优先读取同目录 `.cp_modular_manifest.txt` 中的 `usedPkg=` 覆盖传递依赖；新增 `addArgPair` 原子写入 `("-rpath", dir)` 修复多预编译目录时第 2 个 `-rpath` 被误去重问题；`cap/src/project/native.zig` 兼容绝对/目标直指 `prebuilt` 路径（结单 `task-cappage-20261216-cap-sys-prebuilt-link`）。
- **`cap test` 原生内置前端测试引擎与 WinterCG 全局对象**（`ea942eff0`、`653abdc80`）：
  - 新增 `cap/src/js_test_runner.zig` 并接入 `cap/src/main.zig`：通过 `std.DynLib` 懒加载 `libcp_quickjs.so` 与 `libcp_swc.so`，自动发现并执行 `*.test.*` / `*.spec.*` / `test_*.*` / `*_test.*`（`.js/.mjs/.cjs/.ts/.mts/.cts/.jsx/.tsx`），内置 `node:test`、`node:assert`、`node:assert/strict` 及全套 WinterCG 全局对象（`URL`/`URLSearchParams`、`AbortController`/`AbortSignal`、`setTimeout`/`clearTimeout`/`setInterval`/`clearInterval`/`queueMicrotask`、`performance`、`Headers`/`Response`/`Request`、`TextEncoder`/`TextDecoder`、`atob`/`btoa`、`structuredClone`、`crypto`），支持 `.cap/js-cache/` SWC 增量缓存并完整兼容 `-m`/`-o`/`-k`/`--timeout`。
  - 升级真实时间戳事件循环调度器（`setTimeout` 延迟排序 + 回调间自动排空 Promise 微任务、`setInterval` 周期触发直至 `clearInterval`、测试结束后自动清理残留定时器）及按需开启的 CJS 相对/绝对 `require()`（`cp_qjs_enable_fs_read`，支持 `.cjs`/`.js`/`.json`/`.cts`/`.ts`、`/index.*` 与循环引用缓存，默认 `JsEngine` 与 ESM 模式保持沙箱隔离）。CapPage 实测 **20/20 前端套件 100% 零 Node 全绿**（峰值 RSS 4~7 MB，较 `node --test` 降 10x、提速 8~10x）。
- **`@cap/ffmpeg` 非确定性色彩损坏根治**：
  - 修复 `packages/@cap/ffmpeg/c/ffmpeg_shim.c` 在 FFmpeg 7.1.1 `libswscale.so.8` 下仅传 `SWS_BILINEAR` 触发 SIMD 色度转换偶发损坏的问题，补齐 `SWS_BILINEAR | SWS_ACCURATE_RND | SWS_BITEXACT`、单线程确定性编解码（`thread_count = 1`）与完整分配/可写校验，重编 `libcp_ffmpeg.so` 后 `testCapFfmpeg.cp` 连续 **10/10 PASS**（`center_rgb=(219,39,59)` 完全确定）。
- **四线文档冷热归档与人/AI 手册全量同步**：
  - 修复 `scripts/archive_hot_logs.py` 3 处排序/切分缺陷并完成无损归档（`SESSION.md` 9112→13 行、`CHANGELOG.md` 2440→17 行、`DEVLOG.md` 1089→5 行，`sync_session_audit.py --check` 遗漏数为 0）；刷新 `cp_lib_ref.md`、`cp_agent_lib_ref.md`、`cp_pkg_ref.md`、`cp_agent_pkg_ref.md`。
