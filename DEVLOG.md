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
