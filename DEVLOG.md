# CP 开发日志 (DEVLOG) - 2027-01-03 (热数据)

> 历史开发日志已完整归档至 [DEVLOG_H.md](file:///data/dev/cp/DEVLOG_H.md)。本文件仅保留最新活跃记录。


## 2027-01-02 ~ 2027-01-03 — `cpc_cp` `small` 快速发版、多批下游热修与 4 节点 CapDux / `CapNode` v0.3.0
- **5-CGU 并行构建与 `small` 快速发版档位**：为 `cpc_cp` 新增 5-CGU 并行编译与 `small`（`ReleaseSmall -fstrip`）快速发版档位，`cap_cp` 同步落地 `-s`/`--small`/`--safe`/`--fast`/`--opt` 严格 CLI 优先级与优化感知构建标记；新增 native `try` 快路径与共享 `cp_drop`/`cp_errdrop` 辅助函数。
- **多批下游编译器热修闭环（`bun_agy` / `capsurf_agy` / `captun_agy` / `capcode_agy` / `capchat_agy`）**：集中根治 20+ 自举回归与代码生成缺陷，覆盖 `@callconv(expr)` 成员/编译期表达式、完整 `JSON.parse`/`JsonParser`/`FastJsonScanner`/`JsonValue` 运行时前导、imported/namespaced/generic `T?` 实参识别、元组元素借用视图递归防栈 UAF、`cp_cast_int` 统一分发、可选 `if`/`while` 捕获 drop-flag 别名传播防 double-drop、`@extern/@fix/@opaque` 值结构体判定、`void` 值 `AutoHashMap` 与 `switch` 表达式冗余 `return`。
- **标准库与 `@agent` 扩展**：`cap:doc` 新增 `styledOoxml`（Markdown → 带样式 `.xlsx`/`.docx`/`.pptx`）与 `pdfLayout`（中日韩禁则、115mm 移动 PDF、A4 毫米印章/骑缝章）；`@agent` 新增 4 项 Hermes Agent 原语（`ptcRpc`、`toolDeferral`、`skillsGuard`、`credentialVault`）。
- **4 节点 CapDux 全球集群规范与 `CapNode` v0.3.0 无头 `agy` 接入**：落盘 [CAPDUX_4NODE_EDGE_RELAY_SPEC.md](file:///data/dev/cp/doc/CAPDUX_4NODE_EDGE_RELAY_SPEC.md)（硅谷 `core-us` 热主库 + 悉尼 `compute-syd` 2T 冷库/重算力 + 新加坡 `edge-sg` / 国内 `edge-cn` 无盘边缘与全双工 `wss://` Relay/STUN 拓扑），并推进 `CapNode` v0.3.0 无头 `agy` 集群节点接入。
- **2027-01-03 跨 AGY 热修与质量里程碑**：
  - `cpc_cp` 自举不动点验证 `Stage 2 == Stage 3` **128/128** 字节级一致（0 漂移）；
  - `packages/@agent/*` 40 个 `index.d.cp` 重生（**163/163** Strict-RAII 0 违规 + **43/43** `zig ast-check` PASS）；
  - `task-capsurf-20270103-tlsdyn-alpn-and-read-err`：`lib/crypto/tlsDyn.cp` 补齐 `alpn_protos`、`selectedAlpn`、`SSL_get_error` 细粒度读错误枚举；
  - 4 项 `cpc_cp` 编译器根治：`task-bun-20270103-buncast-comptime-ptr`（嵌套函数 `type_param_names` 继承与恢复）、`task-cappage-20270103-dux-async-if-await`（`emitCpsIfStmt` 状态机 `if+await` 分支降级）、`task-capclaw-20270103-cpc-selfhost-comptime-ret`（跨模块/静态 `.Member` 方法 `comptime T: type` 返回值替换）、`task-bun-20270103-addr-of-const-array`（类内/模块级值常量不再误入 `type_namespace_vars`，保留 `&_nm_esm` 取地址语义）；
  - `task-capclaw-20270103-cpc-selfhost-emit-dir-sigsegv` 与 `cpc_cp/src/codegen/` 主动安全加固：根治 730+ 模块编译期 `string_pool` 扩容悬空切片 UAF，并在两批主动排查中消除 `cpc_cp/src/codegen/` 共 12 个文件 32 处潜在 UAF 隐患；
  - `task-capcode-20270103-cap-opentui-prebuilt-link`：`cap_cp/src/nativeBuilder.cp` 与 `cap/src/{task,main}.zig` 支持自动链接直接与传递 `@cap/*/prebuilt` 动态库；
  - `task-capsurf-20270103-pack-gunzip-inflate-alloc`：`lib/pack/gzip.cp` 新增返回 `OwnedBytes` 的 0B 泄漏 `gunzipAlloc` / `inflateAlloc`；
  - `task-capflow-20270103-browser-vault-opt-slice-type`：修正 `@agent/browser` `credentialVault.cp` 可选切片参数类型；
  - **核心生态 Strict-RAII 零违规清零**：`packages/taffy/src/` **20/20**（清零 144 处）、`packages/puppeteer/src/` **28/28**（清零 74 处）、`cap_cp/src/` **18/18** 与 `cpc_cp/src/` **100/100** 全部 0 违规；
  - **Strict-RAII 生态 Top-40 大满贯（Wave 1–4 40/40 全部清零与实测通过）**：完成 40 个最大债务裸包（累计消除 >10,300 处 `E0230`/`E0231` 违规），覆盖 Wave 1（`testcontainers`/`naga`/`ai`/`async-graphql`/`drizzle-kit`/`cranelift-isle`/`cytoscape`/`httpmock`/`metro`/`async-nats`）、Wave 2（`regalloc2`/`bollard`/`chromium-bidi`/`parley`/`wast`/`cxx-build`/`protobuf-parse`/`ts-morph`/`tabled`/`system-deps`）、Wave 3（`jake`/`trust-dns-proto`/`papergrid`/`testcontainers-modules`/`gix-config`/`goblin`/`cxxbridge-cmd`/`miette`/`hickory-net`/`playwright`）、Wave 4（`jspdf`/`http-types`/`html2canvas`/`minijinja`/`dialoguer`/`clean-css`/`dom-query`/`h3`/`mnemonist`/`google-gax`）；全生态 2,109 裸包 0 违规率提升至 **1,397/2,109 (66.2%)**，并完成 `cpc_cp` `ReleaseFast -fstrip` 正式封板部署（18.20 MB），同步启动 Wave 5 治理。

## 2027-01-01 — 纯 CP 自举编译器 `cpc_cp v1.0.0-selfhost` 正式切换默认主链
- **原子自举切换**：完成 `cpc/src` 到纯 Safe CP `cpc_cp/src`（100 文件 / ~100k LOC，0 Strict-RAII 违规）100% 迁移，通过 3 阶段自举不动点验证（`Stage 2 == Stage 3` 128/128 字节级一致，4×–11× 转译提速），将 `/root/.cap/bin/cpc` 正式切至 `cpc_cp v1.0.0-selfhost`，原 Rust 版保留为 `/root/.cap/bin/cpc-stage0` 冷备。
- **`cap:web` 32 MiB 大包体与 CapBIM 生态包下沉**：新增 `lib/web/largeBody.cp`（chunked/`100-continue`/`413`，4/4 PASS）；发布 `@cap/async-worker`、`@cap/ai-media`、`@cap/pano360`、`@cap/bom-rfq`（0 泄漏）。


## 2026-12-20 — `packages/acme/` Pure-CP RFC 8555 ACME v2 Package & `/data/dev/captun/` Incubation
- **Architectural Reuse Decision**: Instead of re-implementing Let's Encrypt / ACME certificate automation inside `CapTun`, `CapGate`, `Capdux`, and `CapGit`, built `packages/acme/` as a shared pure-CP zero-FFI installable package reusing `cap:crypto` (`EcdsaP256KeyPair`, `sha256Raw`).
- **Parallel 2-Track Delivery**: Track A built `jws.cp` + `csr.cp` (OpenSSL-verified PKCS#10 SAN CSR & PKCS#8 PEM, direct DER ECDSA signature encoding with 0 `page_allocator` leaks); Track B built `types.cp` + `challenge.cp` + `renewal.cp` (pluggable `AcmeTransport` + automatic `badNonce` retry + 30-day renewal backoff). Assembled `index.cp`, verified `cap/test/testPkgAcme.cp` **5/5 PASS (0 bytes leaked)**, emitted `src/index.d.cp`, registered in `packages/registry.json`, and verified 7/7 ecosystem CI gates.

## 2026-12-20 — `cap:net` Shared Linux 6.x `io_uring` / `epoll` / `SO_REUSEPORT` Engine (`task-captun-20261220-shared-iouring`)
- Absorbed and generalized `/data/dev/capgate/src/uring.cp` into built-in stdlib `lib/net/uring.cp` (exported from `cap:net`) so `CapGate`, `CapTun`, `Capdux`, and `CapGit` all share one zero-GC high-speed async I/O foundation: `probeIoUringAvailable`, `UringWorker` (`IOSQE_IO_LINK`), `EpollWorker`, `createReusePortTcpListener`, and `FixedSlotArena`.
- Verified `cpc brief lib/net/uring.cp` (0 violations) and `cap/test/testNetIoUring.cp` **3/3 PASS (0 bytes leaked)**, including dual-worker `SO_REUSEPORT` loopback bind + `EpollWorker` wake-up and live `io_uring` timeout batch.
- Completed `task-capdux-20261220-cp-stdlib-uring-arena` by extending `lib/net/uring.cp` with `EPOLL_EXCLUSIVE`, `createUdsListener`/`UdsListener`, and `connectUdsClient` (4/4 PASS, 0B leaked), and synced `cp_lib_ref.md` + `cp_agent_lib_ref.md` + `doc/lib/net.md`.
- Resolved `task-capdux-20261220-security-rule9-ts2cp`: hardened `lib/security/audit.cp` Gate 3 + Gate 9 for TS->CP and `Dux`/`WebDux` sandbox compliance (`plaintext_cloud_secret`, `undeclared_public_egress`, `extends Dux`/`WebDux`/`WebActor` structural recognition); `cap/test/testSecurityAudit.cp` 7/7 PASS, `cpc brief` 0 violations.
- Resolved `task-capclaw-20261220-security-10gate-rule9`: upgraded `lib/security/audit.cp` to 10-Gate with Gate 10 (`agent_rule9_ts2cp`) for TS->CP extension provenance, Rule 9 BYOK/User-Edge egress, multi-tenant isolation & prompt boundary; `cap/test/testSecurityAudit.cp` 9/9 PASS (984ms).
- Resolved `task-capdux-20261220-cap-web-app-init-inplace`: added `RadixRouter.initInPlace(*_)` and `App.initInPlace(*_)` with pure in-place field loops (verified 0 struct-literal templates in generated Zig); `cap/test/testWebAppInitInPlace.cp` 2/2 PASS (956ms, 0B leaked).

## 2026-12-21 — Zero-Node UI Build Stack & `"type": "page"` Nested Scopes (`task-capclaw-20261221-zero-node-ui-build-and-page-pkg`)
- Executed 3-track zero-contention delivery for the 4-way `cp_agy` + `cappage_agy` + `capdux_agy` + `capclaw_agy` OpenClaw UI build architecture:
  1. Main agent added `"type": "page"` (`ProjectType.page`) and hierarchical `@scope/dir/name` package support across `cap/src/project/{manifest,registry,installer}.zig`, `cap/src/main.zig`, and `cpc/src/resolver.rs` (synced to `cpc_dev/src/resolver.rs`).
  2. Track A built `@cap/html5ever` (1.1 MB stripped Rust `cdylib`, 4/4 PASS) and `@cap/rolldown/src/plugins.cp` (plugin hooks, `?raw/?url/?inline`, alias, `manualChunks`, CSS extract, 5/5 PASS).
  3. Track B implemented pure-CP Brotli `q=10..11` (`lib/pack/brotli.cp`, 40.9x lossless), Gzip `level=12` (`lib/zlib/codec.cp`, 26.8x lossless), and zero-Node browser-ESM vendor manager (`lib/pkg/webModules.cp`), verified 3/3 PASS (0B leaked).
- Resolved `task-capclaw-20261221-unify-cap-modules-type-web`: added `ProjectType.web` (`"type": "web"`) to `cap/src/project/manifest.zig` and unified `lib/pkg/webModules.cp` onto `cap_modules/<name>/` with auto-generated `cap.json` (`"type": "web"`) and ImportMap pointing to `cap_modules/`; verified 3/3 PASS (0B leaked).
- Resolved `task-capclaw-20261221-patch-oom-doublefree`: eliminated OOM double-free in `packages/@cap/patch/src/index.cp` (`applyPatchInMemory`) by reserving `ensureUnusedCapacity(alloc, 1)` before committing ownership with `appendAssumeCapacity` across Add/Delete/Update/Move branches; verified `cap/test/testCapPatch.cp` 8/8 PASS (0 double-free, 0B leaked under `FailingAllocator` sweep).

## 2026-12-21 — Safe CP Zero-Manual-Heap Hardening (`E0230`/`E0231` + `OwnedBytes`/`ManagedVec<T>`)
- Eliminated the root cause of Zig-style manual `alloc.free`/`errdefer` leaks and OOM double-frees via a 3-layer defense:
  1. `lib/col/raiiContainers.cp` (`OwnedBytes`/`OwnedStr`/`ManagedVec<T>`) gives Safe CP code allocator injection (`FailingAllocator`/`ArenaAllocator`) WITH automatic `~init()` RAII (4/4 PASS, 0B leaked).
  2. `cpc/src/sema/` & `cpc/src/brief.rs` enforce `E0230` (manual allocator calls outside `unsafe {}`) and `E0231` (unmanaged Zig containers outside `unsafe {}`) under `--strict-raii` / `CPC_STRICT_RAII=1`, while always surfacing `raw_alloc` & `zig_unmanaged` in `cpc brief` gates (`cargo test --lib` 44/44 PASS, `cpc/src` vs `cpc_dev/src` 0 drift).
  3. Codified in `GEMINI.md` & `cp_agent_ref.md` and broadcast to all downstream AGYs.
- Resolved `task-capclaw-20261221-cap-col-raii-map-and-vec-ops`: expanded `lib/col/raiiContainers.cp` with extended `ManagedVec<T>` / `OwnedBytes` operations and pure-CP open-addressing `ManagedStringMap<V>` & `ManagedAutoMap<K, V>` (internal `unsafe {}` allocator isolation so `cpc brief --strict-raii` passes with `raw_alloc: 0, zig_unmanaged: 0`); verified `cap/test/testColRaiiContainers.cp` **7/7 PASS** (0B leaked, 0 double-free under `FailingAllocator` 0..96 sweep).
## 2026-12-21 — Stage 1 (`@agent/*`) & Stage 2 (`@cap/*` + `acme`) Strict-RAII Hardening + P0 RAII Move-Flag UAF Fix
- Resolved `task-capclaw-20261221-cpc-raii-struct-field-move-uaf`: fixed `cpc`/`cpc_dev` codegen so moving a local RAII `~init()` variable into struct literals (`Expr::EnumInit`/`Expr::Object`), array literals (`Expr::Array`), field/deref assignments (`stmt.rs`), or container sink methods (`push`/`append`/`insert`/`put` etc.) automatically sets `__<var>_moved = true` via unique `blk_mv_N:` labels; also fixed `Expr::Unsafe`/`Expr::Comptime` unique `blk_u_N:`/`blk_ct_N:` labels (`cargo test --lib` 44/44 PASS, `testColRaiiContainers.cp` 8/8 PASS).
- Completed Stage 1 (`packages/@agent/*`: **58/58 PASS** `strict-raii` + `zig ast-check`, locked in CI Gate 2) and Stage 2 (`packages/@cap/*` + `packages/acme/*`: **140/141 PASS** `strict-raii` + `zig ast-check`) across 6 parallel subagents + main agent with zero public API breakage.
## 2026-12-21 — Stage 3 Wave 1 (`lib/` 388 Files) & Stage 4 Pass 1 (826 Bare Packages)
- Executed 4-way parallel stdlib hardening (`lib/{agent,security,auth,pkg}`, `lib/{http,net,web,router}`, `lib/{db,crypto,pack,zlib}`, `lib/{task,conf,time,shell}`) + 4-gate `raw_alloc`-only pass on `lib/` (161 files) and `packages/<bare>` (826 files); all 1,215 modified files verified against all 4 gates (`strict-raii` 0/0, `cpc --lib` 0, zero literal `unsafe {`, `zig ast-check` 0). `packages/@cap/*` + `packages/acme/*` reached 141/141 (100%); `lib/` reached 2,470/2,886 (85.6%, 416 remaining).
## 2026-12-21 — Stage 3 Wave 2 (`lib/` 2,886/2,886 `zig_unmanaged=0`) & Stage 4 CI Gate 8 Lock
- Completed all 4 Stage 3 Wave 2 buckets (407 files refactored across 111 stdlib directories) + Stage 4 Pass 2–3 (`203201422`, 2,808 bare package files verified across 4 gates).
- Added Gate 8 (`strict_raii_ecosystem_lock`) to `scripts/verify_ecosystem_integrity.py`, locking `packages/@agent/*` (58/58), `packages/@cap/*` + `packages/acme/*` (141/141), and `lib/` (2,886/2,886 `zig_unmanaged=0`, 2,876/2,886 `raw_alloc=0`) permanently in CI.
## 2026-12-21 — Core Regression Sweep 181 / 181 PASS (100%)
- Executed guarded (`MemoryMax=16G`) regression sweep across 181 core test files (107 `@agent/*` + 23 `@cap/*` & `acme` + 51 core `lib/` stdlib). Initial pass: 118/181; triaged all 63 failures into 5 tiny root causes (`RevBitWriter.~init()` in `lib/pack/zstd.cp`, path-insensitive `moved_vars` in `cpc`/`cpc_dev`, `memorySync` mutable `swapRemove` deinit, `raiiContainers.cp` `print`/`appendSlice`/`truncate`, and 5 one-liners). Re-verified **181 / 181 PASS (0 leaks, 0 UAF)** + **8 / 8** CI gates PASS.

## 2026-12-27 — `cap:css` HWB 1-ULP, LCH 6-SigFig & Font Math Validation (`task-capsurf-20261227-css-color4-hwb-lch-font-sign`)
- Fixed 1-ULP underflow in `lib/css/color4.cp` (`hwbToSrgbVec` + `c4ClampU8`), switched `appendC4Num` to CSSOM 6 significant digits (`lch(10 20 1.28rad)` -> `lch(10 20 73.3386)`), and hardened `lib/css/font.cp` `checkFontMathUnits` for unary `-sign(...)`, `container-progress`/`media-progress`, and `sin`/`cos`/`tan` angle-only inner validation (`testCssPageAndColor4.cp` 7/7 PASS, `testCssValidationAndColor4.cp` 13/13 PASS).

## 2026-12-27 — Orca Core Asset Absorption (`@cap/machine-link` v0.2.0 + `@agent/acp` v0.1.0)
- Executed 5-way zero-conflict parallel Pure-CP Strict-RAII absorption of Orca's highest-leverage architectural pillars (`stablyai/orca` MIT, all files tagged with `// Origin:` provenance headers):
  1. `@cap/machine-link` v0.2.0 (`relay.cp`, `callers.cp`, `ptyHandover.cp`): X25519 Relay host proof & bidirectional frame splice + disconnect ring buffer (never dropping critical control frames) + fail-closed RPC caller admission matrix + `pty-bridge-v1` 4 MiB live daemon handover & atomic `.p<hex>` socket ownership.
  2. `@agent/acp` v0.1.0 (`protocol.cp`, `session.cp`, `dialects.cp`, `hooksQuota.cp`, `aguiBridge.cp`): JSON-RPC 2.0 ACP core + Chat↔Terminal session state machine + OpenCode / Antigravity (`agy`) / Claude Code dialects + Agent Hooks "Needs You" detector + multi-account quota rotation pool + direct AG-UI SSE/RFC 6902 bridge.
- Verified 15/15 tests PASS (`testCapcodeUpstreamPartB2.cp` 7/7, `testCapMachineLinkRelay.cp` 4/4, `testAgentAcp.cp` 4/4, `std.testing.allocator` 0B leaked), 8/8 ecosystem CI gates PASS, and submitted integration handoff tickets to `capdux_agy` and `capcode_agy`.

## 2026-12-27 — Orca Batch 2 P0/P1 Host-Daemon Assets (`@agent/acp` v0.2.0, `@cap/host-io` v0.2.0, `@cap/machine-link` v0.3.0)
- Executed 5-way zero-conflict parallel Pure-CP Strict-RAII absorption (`hookInstaller.cp`, `processHost.cp`, `vtSnapshot.cp`, `fsWatch.cp`, `vaultHandoff.cp`; all carrying MIT Orca `// Origin:` provenance headers, 0 FFI, 0 `unsafe`, 0 leaks).
- Verified `cap/test/testOrcaHostdAssets.cp` 5/5 PASS & `testCapcodeUpstreamPartB1.cp` 4/4 PASS (`std.testing.allocator` 0B leaked) + 8/8 ecosystem CI gates PASS.

## 2026-12-27 — `@cap/opentui` v0.1.0 Official Native Package (`task-capcode-20261227-cap-opentui-pkg`)
- Shipped `/data/dev/cp/packages/@cap/opentui` v0.1.0 (MIT, upstream `anomalyco/opentui` `56d3791` unmodified) with 5.6 MB stripped `prebuilt/linux-x86_64/libopentui.so`, 228/228 Phase 1 C-ABI symbols isolated in `src/{_sys,_consts,_bridge}.cp`, and 100% Safe Strict-RAII public layer (`src/{context,scene,textEditor,markdown,index}.cp`). Verified `cap/test/testCapOpentui.cp` linked live against `libopentui.so` with 0B leaked & 0 active native allocations + 8/8 ecosystem CI gates PASS.

## 2026-12-27 — Orca Tier 1 & Tier 2 Final Sweep (8 Pure-CP Strict-RAII Modules + `cap-hostd` v0.2.0)
- Completed full absorption of all remaining high-leverage Orca engineering gems (`cowClone.cp`, `shellEnvDoctor.cp`, `fileLock.cp`, `portDiscovery.cp`, `diffReview.cp`, `elementGrab.cp`, `hangWatchdog.cp`, `sshDeploy.cp` — all MIT Orca `// Origin:` tagged, 0 FFI, 0 `unsafe`, 0 leaks).
- Verified `cap/test/testOrcaTier1And2.cp` 5/5 PASS (`std.testing.allocator` 0B leaked) + 8/8 ecosystem CI gates PASS, and upgraded standalone `/data/dev/caphostd` to v0.2.0 (`doctor`, `ports`, `deploy-plan`).

## 2026-12-27 — `@agent/a2ui` v0.1.0 Pure-CP Google A2UI v1.0 Generative UI Package
- Completed 4-way parallel Pure-CP Strict-RAII absorption of `a2ui-project/a2ui` (Apache-2.0, `dcc9f18`) into `packages/@agent/a2ui` (10 files, 10,141 LOC, 0 FFI, 0 `unsafe`, 0 manual heap violations): wire codec + v0.9 compat, `basic/v1` + `mcp/v1` catalogs, URL security + DFS cycle validator, RFC 6901 JSON Pointer `DataModel` + `SurfaceGroupModel`, expression evaluator + `NodeResolver`, v1.0 bidirectional `RpcHandler` + `ActionDispatcher`, `CatalogPruner` + `CapabilityNegotiator` + incremental `DirectJsonStreamParser`, and `cap:a2a` / AG-UI SSE / `@cap/opentui` + WUI bridges.
- Verified `cap/test/testAgentA2ui.cp` **4/4 PASS** (`std.testing.allocator` 0B leaked), registered in `packages/registry.json`, regenerated `cp_agent_lib_ref.md`, and passed 8/8 ecosystem CI gates.
- Upgraded `@agent/a2ui` to **v0.2.0** (Phase 2 Express DSL): added `expressCompiler.cp` (2,797 LOC) & `expressStream.cp` (2,695 LOC), aligned `Button(child, action, variant)` signature for lossless Express <-> A2UI v1.0 round-trip, verified `cap/test/testAgentA2ui.cp` **6/6 PASS** (0B leaked) + 8/8 ecosystem CI gates PASS.

## 2026-12-27 — `cpc` `spawn.cpu` Configurable `stack_size` + Deterministic `task.join()`
- Upgraded `spawn.cpu` (`cpc/src/codegen/{prelude.rs,runtime_emit.rs,expr/call.rs,expr/control.rs}`, `cpc/src/sema/safety.rs`, synced 1:1 to `cpc_dev/src`): supports `spawn.cpu({ stack_size: 64 * 1024 * 1024 }, fn() { ... })`, `spawn.cpu(bytes, fn() { ... })`, 1-arg default + `CP_THREAD_STACK_MB` env fallback, idempotent synchronous `task.join()` / `task.detach()` on `CpTask` (with automatic detach on async `await` completion), and `std.atomic.*` concurrency safety.
- Verified `cargo test --lib` 71/71 PASS, live `cap/test/testSpawnCpuJoin.cp` 1/1 PASS (3,000 × 4 KiB recursive frames on 64 MiB stack), `sync_cpc.sh release` deployed, 8/8 CI gates PASS, and broadcast/notified `capsurf_agy`.

## 2026-12-27 — `cap build` Default Resident Zig 0.17 Incremental Daemon (`cap_cp/src/zigDaemon.cp`)
- Benchmarked Zig 0.17 `--listen=- -fincremental -fno-llvm -fno-lld -fstrip` on CapSurf's real 965-file `wpt_native_cli`: cold initial build 23.5s, warm 1-function edit in 15k-line `wpt_native_runner.zig` **224–243 ms** (vs 24.3s one-shot `-fno-llvm`, **>100× speedup**), smoke-run `rc=0`.
- Implemented `cap_cp/src/zigDaemon.cp` (Strict-RAII 0 violations) and wired into `cap_cp/src/{nativeBuilder.cp,main.cp}` as the default Debug `Exe` build path (`cap build` / `cap build -d` / `-i`; bypass with `-f` / `--no-inc` / `CAP_NO_INC=1`; transparent fallback to one-shot `zig build-exe`). Verified live end-to-end warm rebuild in **32–36 ms** with atomic binary replacement (`VAL=100 -> 200 -> 300`), deployed `/root/.cap/bin/cap` (1.1M release), and broadcast to all downstream AGYs.

## 2026-12-27 — Official `@cap/rvt` v0.1.0 & `@cap/bimcraft` v0.1.0 (`task-capbim-20261227-upstream-rvt-bimcraft`)
- Upstreamed CapBIM's isolated OS subprocess worker bridges into `packages/@cap/rvt` (Apache-2.0) and `packages/@cap/bimcraft` (MIT OR Apache-2.0) with configurable `RvtClient`/`BimcraftClient` + backward-compatible top-level helpers and `_procExec.cp` timeout isolation.
- Verified `cpc brief --strict-raii` 5/5 PASS, `cap/test/testCapBimPkgs.cp` 1/1 PASS (live `/data/dev/capbim/bin/rvt-info --version` + timeout enforcement, 0B leaked), registered in `packages/registry.json`, passed 8/8 CI gates, and resolved `task-capbim-20261227-upstream-rvt-bimcraft`.
