# CP 开发日志 (DEVLOG) - 2026-12-19 (热数据)

> 历史开发日志已完整归档至 [DEVLOG_H.md](file:///data/dev/cp/DEVLOG_H.md)。本文件仅保留最新活跃记录。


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
