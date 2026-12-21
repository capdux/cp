# CP 变更日志 (CHANGELOG) - 2026-12-19 (热数据)

> 历史变更记录已完整归档至 [CHANGELOG_H.md](file:///data/dev/cp/CHANGELOG_H.md)。本文件仅保留最新活跃记录。


## 2026-12-20
- **New Pure-CP Ecosystem Package `packages/acme/` (RFC 8555 ACME v2)**:
  - Added `packages/acme/{cap.json,README.md,README_zh.md,src/index.cp,src/index.d.cp,src/jws.cp,src/csr.cp,src/types.cp,src/challenge.cp,src/renewal.cp}` (2,140 LOC pure CP, zero FFI, 0 purity violations): RFC 7515/7638 ES256 JWS & JWK thumbprint, RFC 2986 PKCS#10 multi-domain/wildcard SAN CSR & RFC 5958 PKCS#8 PEM (verified with `openssl req -noout -verify` & `openssl pkey -noout -check`), path-traversal-safe `Http01ChallengeStore` & DNS-01 helper, full RFC 8555 `AcmeClient` with Replay-Nonce pooling / `badNonce` auto-retry, and 30-day renewal scheduler with capped exponential backoff.
  - Added `cap/test/testPkgAcme.cp` (5/5 PASS, `DebugAllocator` 0 bytes leaked), registered `instant-acme` / `acme-client` -> `acme` in `packages/registry.json` (2,609 entries), and regenerated `cp_agent_lib_ref.md` (57.7 KB).
- **Incubated Downstream Project `/data/dev/captun/` (Stage 0)**:
  - Bootstrapped `/data/dev/captun/` skeleton, comprehensive `GEMINI.md` (Phase 1–3 architecture & cross-AGY collaboration), bilingual `README`, hot/cold four-line logs, and Stage 0 zero-alloc 443 Trojan/HTTP sniff smoke test (2/2 PASS).
- **Standard Library `cap:net` High-Speed Async Engine (`lib/net/uring.cp`) — Resolved `task-captun-20261220-shared-iouring`**:
  - Promoted CapGate's battle-tested Linux 6.x `io_uring` engine (`UringWorker` with `SINGLE_ISSUER | DEFER_TASKRUN` + `IOSQE_IO_LINK` batched `queueUpstreamSendAndRecv`), automatic `epoll` fallback (`EpollWorker`), `SO_REUSEPORT` multi-worker TCP listener helper (`createReusePortTcpListener`), and O(1) `FixedSlotArena` into `lib/net/uring.cp` & re-exported via `lib/net/index.cp` (`cap:net`).
  - Added zero-leak end-to-end test `cap/test/testNetIoUring.cp` (3/3 PASS) and updated `doc/lib/net.md`.
- **Standalone Project Handoffs (`/data/dev/capgit/` & `/data/dev/capgate/`)**:
  - Completed `GEMINI.md`, bilingual docs, hot/cold four-line logs, and hardened `.gitignore` for independent `capgit_agy` (`89ab28f`) and `capgate_agy` (`6373c8c`).
- **Standard Library `cap:net` UDS/EPOLLEXCLUSIVE & Reference Sync — Resolved `task-capdux-20261220-cp-stdlib-uring-arena`**:
  - Added `EPOLL_EXCLUSIVE`, `UdsListener`, `createUdsListener` (auto-unlink stale `.sock`), and `connectUdsClient` to `lib/net/uring.cp` & `lib/net/index.cp` (`ad17574b0`); expanded `cap/test/testNetIoUring.cp` to **4/4 PASS (0B leaked)**.
  - Synced `cp_lib_ref.md` (`cap:net` row), `doc/lib/net.md`, and regenerated `cp_agent_lib_ref.md`.
- **Standard Library `cap:security` 9-Gate Audit Hardening (`lib/security/audit.cp`) — Resolved `task-capdux-20261220-security-rule9-ts2cp`**:
  - Enhanced Gate 3 & Gate 9 (`audRunGate3SecretScan` / `audRunGate9ShadowCompliance`) with zero-plaintext cloud secret linkage (`sk-ant-`, `sk-proj-`, `AIzaSy`, `cf_api_token`/`cfut_`, Telegram Bot Token, `ghp_`/`xoxb-`/`xoxp-`), undeclared public non-RFC1918 IPv4 & unwhitelisted webhook/tunnel egress checks (respecting `@egress-allow:`), and `extends Dux` / `extends WebDux` / `extends WebActor` structural recognition (`onMessage`/`onRequest`/`onFetch`).
  - Expanded `cap/test/testSecurityAudit.cp` to **7/7 PASS** and synced `doc/lib/security.md`.
- **Standard Library `cap:security` 10-Gate Upgrade (`lib/security/audit.cp`) — Resolved `task-capclaw-20261220-security-10gate-rule9`**:
  - Upgraded `cap:security` from 9-Gate to **10-Gate** by adding Gate 10 (`agent_rule9_ts2cp`): blocks plaintext/shared platform LLM keys, enforces User-Edge egress allowlist (blocking direct LLM provider URLs & unwhitelisted public egress unless `@egress-allow:`), detects global mutable tenant state & hardcoded privileged `tenant_id`, and validates `@generated_from_ts` SPDX provenance + prompt boundary.
  - Expanded `cap/test/testSecurityAudit.cp` to **9/9 PASS** and updated `doc/lib/security.md`.
- **Standard Library `cap:web` & `cap:router` Zero-RODATA In-Place Init — Resolved `task-capdux-20261220-cap-web-app-init-inplace`**:
  - Added `RadixRouter.initInPlace(*_)` (`lib/router/radixRouter.cp`) and `App.initInPlace(*_)` (`lib/web/app.cp`) to eliminate the ~964 KB `.data.rel.ro` struct template materialized when returning `App.init()` by value in downstream `.cap` dynamic libraries (keeping `.cap` bundles at ~46 KB while preserving `init()` backward compatibility).
  - Added `cap/test/testWebAppInitInPlace.cp` (**2/2 PASS**, `DebugAllocator` 0B leaked) and updated `doc/lib/{web,router}.md`.

## 2026-12-21
- **Zero-Node OpenClaw UI Build & CapPage Nested Package Support — Resolved `task-capclaw-20261221-zero-node-ui-build-and-page-pkg`**:
  - **New Native Rust Package `packages/@cap/html5ever/`** (`html5ever@0.40.1` + `markup5ever_rcdom@0.40.1`, stripped `libcp_html5ever.so` 1.1 MB): spec-compliant HTML5 DOM `parseAndSerialize`, `rewriteIndexHtml` (injects `<base>`, `<script type="importmap">`, CSS `<link>`, ESM `<script type="module">`), and `extractAssetLinks` (`parse5` replacement). Registered in `packages/registry.json` (`html5ever` / `parse5` -> `@cap/html5ever`) with `cap/test/testCapHtml5ever.cp` (**4/4 PASS**).
  - **Enhanced `packages/@cap/rolldown/` (`src/plugins.cp`)**: added `RolldownPlugin` / `RolldownPluginPipeline` (`resolveId`/`load`/`transform`/`generateBundle`), `?raw`/`?url`/`?inline` asset queries, `alias` map (`@openclaw/*`), `manualChunks` splitting, and `CssExtractCollector`; verified `cap/test/testCapRolldownPlugins.cp` (**5/5 PASS**) & `testPkgRolldown.cp` backward compatibility.
  - **High-Compression Static Web Assets & Zero-Node Browser-ESM**:
    - `lib/pack/brotli.cp`: added `brotliCompressWithQuality(alloc, input, quality: 0..11)` with deep LZ77/lazy matching + canonical Huffman for `q=10..11` (40.9x ratio on JS/HTML, 100% lossless);
    - `lib/zlib/{types,codec,index}.cp`: added `ZlibLevel.Ultra = 12` & `gzipCompressLevel(alloc, input, level: 0..12)` (`XFL=2`, 26.8x ratio, 100% lossless);
    - `lib/pkg/webModules.cp`: added pure-CP zero-Node browser-ESM vendor manager (`WebModuleManifest`, `.cap/web_modules`, `buildEsmCdnUrl`, traversal-safe `localWebModulePath`, `emitImportMapJson`, SHA-256 disk caching); verified `cap/test/testZeroNodeWebBuildPrimitives.cp` (**3/3 PASS, 0B leaked**).
  - **`cap.json` `"type": "page"` & Nested Scoped Packages (`@scope/dir/name`)**:
    - Added `ProjectType.page` & `isValidPackageName` in `cap/src/project/manifest.zig`, top-level `"type"` propagation in `cap/src/project/registry.zig`, recursive parent directory creation in `cap/src/main.zig`, 3-level `@scope/dir/name` scan in `cap/src/project/installer.zig`, and nested scoped normalization in `cpc/src/resolver.rs` & `cpc_dev/src/resolver.rs`.
- **Unified `cap_modules/` & `cap.json` `"type": "web"` — Resolved `task-capclaw-20261221-unify-cap-modules-type-web`**:
  - Added `ProjectType.web` (`"web"` / `"browser"` / `"esm"`, `isWeb()`) to `cap/src/project/manifest.zig` (automatically propagated in `cap publish` via `registry.zig`) and rebuilt ReleaseFast `/root/.cap/bin/cap`.
  - Refactored `lib/pkg/webModules.cp` (exported from `cap:pkg`) to eliminate `.cap/web_modules/` and install all browser-ESM packages directly into unified `cap_modules/<name>/` (auto-writing `cap.json` with `"type": "web"`, `"main": "index.mjs"`, and emitting ImportMap entries under `/cap_modules/...`); verified `cap/test/testZeroNodeWebBuildPrimitives.cp` **3/3 PASS (0B leaked)**.
- **Fixed `@cap/patch` OOM Double-Free (`packages/@cap/patch/src/index.cp`) — Resolved `task-capclaw-20261221-patch-oom-doublefree`**:
  - Pre-reserved `resulting_files` and `changes` capacity via `ensureUnusedCapacity(alloc, 1)` and completed all fallible allocations BEFORE transferring ownership into the working snapshot (`appendAssumeCapacity`) across `AddFile`, `DeleteFile`, and `UpdateFile`/`Move` branches in `applyPatchInMemory`, eliminating `errdefer` double-free under OOM.
  - Added Test #8 (`FailingAllocator` 0..95 sweep across Add/Update/Move/Delete + `DebugAllocator` 0B leak) in `cap/test/testCapPatch.cp` (**8/8 PASS**).
- **Safe CP Zero-Manual-Heap Hardening (`E0230` / `E0231` + `cpc brief --strict-raii` + `cap:col` RAII Containers)**:
  - Added `lib/col/raiiContainers.cp` (exported from `cap:col`): `RaiiColError`, `OwnedBytes`, `OwnedStr`, `ManagedVec<T>` — allocator-injectable (works with `FailingAllocator` / `ArenaAllocator`) with automatic idempotent `~init()` destructors and internal `unsafe {}` isolation; verified `cap/test/testColRaiiContainers.cp` **4/4 PASS (0B leaked, 0 double-free, 0 manual `errdefer`)**.
  - Added `E0230` (manual `Allocator.{alloc,dupe,dupeZ,free,create,destroy,realloc}` outside `unsafe {}`) and `E0231` (`std.ArrayListUnmanaged`/`std.ArrayList`/`std.*HashMapUnmanaged` outside `unsafe {}`) in `cpc/src/sema/` (synced identically to `cpc_dev/src/`), enabled via `--strict-raii` / `CPC_STRICT_RAII=1`, plus `raw_alloc` and `zig_unmanaged` purity counters in `cpc brief` (`cargo test --lib` 44/44 PASS).
  - Codified the Safe CP Zero-Manual-Heap Rule in `GEMINI.md` (§6.47) and `cp_agent_ref.md` (`[SYNC_PENDING: 2026-12-21]`), and broadcast across all downstream AGYs.
- **Enhanced `cap:col` RAII Containers (`lib/col/raiiContainers.cp`) — Resolved `task-capclaw-20261221-cap-col-raii-map-and-vec-ops`**:
  - Extended `OwnedBytes`/`OwnedStr` with `asMutSlice`, `capacity`, `ensureUnusedCapacity`, `appendFmt`, `clearRetainingCapacity`, `toOwnedSlice`, and extended `ManagedVec<T>` with `asMutSlice`, `ensureUnusedCapacity`, `appendAssumeCapacity`, `atMut`, `swapRemove`, `orderedRemove`, `insert`, `clearRetainingCapacity`.
  - Added pure-CP open-addressing RAII hash maps `ManagedStringMap<V>` (with owned key copies and automatic key cleanup) and `ManagedAutoMap<K, V>`, both allocator-injectable (`FailingAllocator`/`ArenaAllocator`) with idempotent `~init()` and passing `cpc brief --strict-raii` with `raw_alloc: 0, zig_unmanaged: 0`.
  - Expanded `cap/test/testColRaiiContainers.cp` to **7/7 PASS** (including `FailingAllocator` 0..96 OOM sweep on `ManagedStringMap` & `ManagedAutoMap`, 0 leaks, 0 double-free) and updated `doc/lib/col.md`.
