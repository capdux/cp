## 2026-12-16 — `@cap/quickjs`（736 KB 纯 C）封装与全生态共享 JS 引擎落地
- **背景与决策**：此前 `capsurf` 通过私有 `vendor/quickjs/build/libqjs.a` + `cap/src/main.zig` 硬编码兜底路径链接 QuickJS，`cappage` 等下游无法直接复用。正式将其封装为 `@cap/quickjs`（MIT，736 KB 纯 C `.so`），同时满足 CapSurf（通过 `libqjs.so` 原生 `JS_*` 符号深度绑定 DOM/WebIDL）与 CapPage/Capdux（通过 `JsEngine` 高层 CP RAII 接口无 Node 执行前端 JS/ESM/Promise 测试与沙箱脚本）。
- **零 Node 前端测试引擎下沉进 `cap test`（`d0be51bc9`、`5a4d1f80f`、`ea942eff0`、`653abdc80`）**：
  - 首先响应 `cappage_agy` 两张工单，补齐 `@cap/quickjs` 的 `JS_SetModuleLoaderFunc`（相对路径 + 扩展名探测 + `node_modules` + 虚拟模块 + 自定义转译回调）并修复 `cap` 在 `-m` 模块化模式下未读取 `.cp_modular_manifest.txt` 中 `usedPkg=` 及 `addArg("-rpath")` 误去重问题；
  - 进一步将前端测试引擎直接下沉至 `cap/src/js_test_runner.zig`：通过 `std.DynLib` 懒加载 `libcp_quickjs.so` + `libcp_swc.so`（不增加 `cap` 二进制体积），内置 `node:test`、`node:assert` 与 WinterCG 全局对象，升级真实时间顺序事件循环（`setTimeout`/`setInterval` + 微任务检查点）与沙箱隔离的 CJS 相对 `require()`（支持 `.cjs`/`.js`/`.json`/`.cts`/`.ts` 及循环引用缓存），并以 Wyhash 内容哈希缓存 SWC 转译结果至 `.cap/js-cache/`。实测 CapPage **20/20 前端套件 100% 零 Node 通过**（内存降至 4~7 MB、单文件提速 8~10x）。
- **四大原生引擎全量回归与 `@cap/ffmpeg` 色度 SIMD 缺陷根治**：
  - 在 `systemd-run --scope --slice=agy.slice -p MemoryMax=16G -p TasksMax=128` 护栏下回归 `testCapQuickjs`/`testCapWamr`/`testCapSymphonia`/`testCapFfmpeg`，捕获 FFmpeg 7.1.1 `libswscale.so.8` 未指定 `SWS_ACCURATE_RND | SWS_BITEXACT` 时的非确定性色度损坏，修复后 10/10 连续确定性通过。
- **十大瘦身原生引擎巡检与 `cpc`/`cap test -m` 双重深层 Bug 根治**：
  - 10 大瘦身 Rust `cdylib` 引擎（`wasmtime`/`datafusion`/`diesel`/`blst`/`usvg`/`rustybuzz`/`syntect`/`sea-query`/`xml5ever`/`icu-segmenter`）全量 `cap run -m` 10/10 PASS，零瘦身回退；
  - 巡检同时挖出并根治两处深层工具链 Bug：① `cpc --emit-dir` 对顶层 `test(...)` 无显式 `main()` 的文件静默丢弃顶层语句生成空 `main()`（升级 `cpc-modular-v3` 入口缓存并合成 `cp_main` + 同步箭头函数直出）；② `cap test -m` 漏调 `collectCapPrebuiltLinkFlags`。同步为 `cap test` 补齐 `--bail`/`-x`、`--json` 及永久回归套件 `testCapFrontendRunner.cp`。
