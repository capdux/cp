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
- **`cap test` 工程化增强与 `cpc` 模块化顶层 `test(...)` 假绿根治**：
  - `cap/src/main.zig`：新增 `--bail`/`-x` 快速失败、`--json` 机器可读 AI/CI 报告输出、确定性字典序发现排序与 `cap test --help` 前端测试说明；修复 `runTestSingleFile` 漏调 `collectCapPrebuiltLinkFlags` 导致工作区 `packages/@cap/*` 在 `cap test -m` 下漏链接问题（`testCapBlst`/`testCapUsvg`/`testCapQuickjs` 全部 `cap test -m` PASS）。
  - 新增永久前端测试回归套件 `cap/test/testCapFrontendRunner.cp`（覆盖 ESM、CJS 相对 `require` + `.json` + 循环引用、TS/TSX + `.cap/js-cache/`、WinterCG 全局、真实 `setInterval`、`--bail`/`-x`、`--json` 及 `--help`）。
  - `cpc/src/codegen/{mod.rs,expr/control.rs}` & `cpc/src/modular.rs`（同步 `cpc_dev/src/`，已部署 Release 版）：修复 `--emit-dir` 模块化模式静默丢弃顶层 `test("...", () => { ... })` 导致 0 断言假绿的严重 Bug，并为无捕获同步箭头回调走直线代码生成路径；同步修正 `testPkgSwc.cp` / `testPkgBiome.cp` 陈旧 3 参 `VinylPipeline.src` 调用，补齐 `@cap/rspack` 脱离 Node 时的 `libcp_rspack_napi_stub.so`，五大核心套件（`Swc`/`Biome`/`Rspack`/`Rolldown`/`Sqlparser`）真实断言 10/10 全绿，10 大瘦身原生 Rust `cdylib` 引擎全量回归 10/10 PASS。
- **`@cap/wamr` GC & Bulk-Memory 3 处解释器上游 Bug 修复**（`05cea95d9`，结单 `task-capsurf-20261216-wamr-gc-3bugs`）：
  - 在 classic/fast 双解释器修复 `array.new_data`（`offset == data_length && len == 0`）、`array.fill`（越界校验移出 `if (len > 0)`）及 `table.init`（实例化期预求值被动元素段 GC 引用至 `passive_elem_objs` 并在多次 `table.init` 间共享），重编无损 `strip` 版 `libiwasm.so.2.4.3`（572 KB）并保存可复现补丁 `packages/@cap/wamr/c/wamr_gc_3bugs.patch`。
- **`cap test --jobs <N>` 多线程并行前端测试与 C/C++ 静态垫片自动链接**：
  - `cap/src/main.zig` & `cap/src/js_test_runner.zig`：实现 `cap test --jobs <N>` 多线程并行前端测试引擎（主线程预热 `g_qjs`/`g_swc`、每线程独立 `Arena` 与 QuickJS 实例、原子重命名写 `.cap/js-cache/`、100% 确定性原序输出与 `--json` 兼容），CapPage `packages/core/test`（8 文件）由 `218ms` 提速至 `74ms`（**~3.0x**）。
  - `cap/src/task.zig`：修复 `collectCapPrebuiltLinkFlags` 漏链接 `prebuilt/linux-x86_64/lib*.a` 静态垫片与 C++ 垫片缺失 `-lstdc++` 的缺陷（覆盖 DuckDB、OpenCV 等 37 个 C/C++ `@cap/*` 包）。
  - 新增 `cap/test/testCapDuckdb.cp`（2/2 PASS）与 `cap/test/testCapOpencv.cp`（5/5 PASS），并修复全部剩余 8 个陈旧 `testPkg*.cp` 套件（`LightningCss`/`Less`/`Mdx`/`MinifyHtml`/`Oxfmt`/`Oxlint`/`Sass`/`Tailwind`），全仓原生 `.so` `testPkg*.cp` 真实断言 **100% 全绿**。
- **跨 AGY 优化与编译器/C++ 引擎测试补齐**（结单 `task-capdux-20261216-tls-pending-poll-unwatch`）：
  - `lib/crypto/tlsServer.cp`：通过 `dlsym` 加载 `SSL_pending` 并在 `TlsConn` 暴露 `pub fn pending(): usize`，支持 HTTP/1.1 Keep-Alive 归还 TLS fd 到 EventLoop 前探测 OpenSSL 内部读缓冲剩余字节；
  - `lib/event/filePoll.cp`：`PollEngine.poll()` 引入 `in_poll` + 延迟 `compactRemoved()` 机制，回调内调用 `unwatch()`/`unregister()` 不再提前 swap-remove 导致跳过被换入槽位的当轮 `revents`；
  - `cpc/src/codegen/runtime_emit.rs`（同步 `cpc_dev/src/`，已发布 Release `cpc`）：`cp_eq` 补齐跨 `.error_set`（如 `anyerror == MyError.Variant`）比较分支；
  - 新增 4 套零外部夹具 C/C++ 原生引擎回归测试：`testCapCurl.cp`（3/3）、`testCapOpenblas.cp`（5/5）、`testCapDav1d.cp`（3/3）、`testCapPdfium.cp`（2/2），全部 `cap test -m` PASS。
- **`cap:agent` 实弹闭环与双模式超低内存运行时落地**（作为 OpenClaw / Codex / OpenCode / DeepSeek Harness 统一开源公共底座）：
  - 新增 `lib/agent/httpLlm.cp`（16 KB 固定缓冲流式 HTTP/HTTPS SSE 客户端，支持 OpenAI / Anthropic / DeepSeek / Ollama 增量回调与零堆 chunked 解码）；
  - 新增 `lib/agent/builtinTools.cp`（6 大带 32 KB 输出硬上限核心工具：`readFile`/`writeFile`/`applyPatch`/`grepSearch`/`execShell` + 32 槽可扩展 `ToolRegistry`）；
  - 新增 `lib/agent/compressedStore.cp` 与 `lib/agent/agentRuntime.cp`（基于纯血 CP RFC 8878 Zstd 实现跨 Linux/macOS/Windows 用户态温压缩池 `ZstdWarmPool`、普通用户本地 `LocalSqliteSessionStore`、托管 Capdux 零内存休眠 `ExternalStoreHooks` 与全局共享只读 Prompt/Schema 的 `AgentRuntime`），并统一挂载至 `lib/agent/index.cp`；
  - 新增端到端测试与 1,000 并发压测 `cap/test/testAgentRuntimeE2E.cp`：4/4 PASS（1,000 并发温态 Agent 仅占 **686 KB**，平均 **702 B/Agent**；Capdux 托管模式休眠后热池占 **0 B**）。
- **OpenClaw 全部 P0–P2 缺口依赖 100% 纯血 CP 补齐**（`801a0c214`、`6b90b191c`、`5515968dc` 及本提交，结单 `task-capclaw-20261217-p1-p2-deps`）：
  - `cap:agent` 补齐 Google Gemini SSE 流式协议与 `lib/agent/profiles.cp`（6/6 PASS）；
  - 新增 `@cap/telegram`（4/4 PASS）与 `@cap/proxyline`（4/4 PASS）；
  - 新增 `cap:mdns`（`lib/mdns/index.cp`，RFC 6762/6763 mDNS/DNS-SD 报文编解码 + 压缩环防护 + 局域网服务注册表，5/5 PASS）、`@cap/acp`（Agent Client Protocol JSON-RPC 2.0 桥接，4/4 PASS）、`@cap/web-push`（RFC 8291/8292 VAPID & RFC 8030，5/5 PASS）及 `@cap/edge-tts`（Edge Neural TTS SSML、`Sec-MS-GEC` SHA-256 与二进制音频帧零拷贝解析，5/5 PASS）。
