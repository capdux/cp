# CP 开发日志 (DEVLOG) - 2026-12-19 (热数据)

> 历史开发日志已完整归档至 [DEVLOG_H.md](file:///data/dev/cp/DEVLOG_H.md)。本文件仅保留最新活跃记录。


## 2026-12-20 — `packages/acme/` Pure-CP RFC 8555 ACME v2 Package & `/data/dev/captun/` Incubation
- **Architectural Reuse Decision**: Instead of re-implementing Let's Encrypt / ACME certificate automation inside `CapTun`, `CapGate`, `Capdux`, and `CapGit`, built `packages/acme/` as a shared pure-CP zero-FFI installable package reusing `cap:crypto` (`EcdsaP256KeyPair`, `sha256Raw`).
- **Parallel 2-Track Delivery**: Track A built `jws.cp` + `csr.cp` (OpenSSL-verified PKCS#10 SAN CSR & PKCS#8 PEM, direct DER ECDSA signature encoding with 0 `page_allocator` leaks); Track B built `types.cp` + `challenge.cp` + `renewal.cp` (pluggable `AcmeTransport` + automatic `badNonce` retry + 30-day renewal backoff). Assembled `index.cp`, verified `cap/test/testPkgAcme.cp` **5/5 PASS (0 bytes leaked)**, emitted `src/index.d.cp`, registered in `packages/registry.json`, and verified 7/7 ecosystem CI gates.
