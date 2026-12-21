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
