# CP 变更日志 (CHANGELOG) - 2026-12-19 (热数据)

> 历史变更记录已完整归档至 [CHANGELOG_H.md](file:///data/dev/cp/CHANGELOG_H.md)。本文件仅保留最新活跃记录。


## 2026-12-20
- **New Pure-CP Ecosystem Package `packages/acme/` (RFC 8555 ACME v2)**:
  - Added `packages/acme/{cap.json,README.md,README_zh.md,src/index.cp,src/index.d.cp,src/jws.cp,src/csr.cp,src/types.cp,src/challenge.cp,src/renewal.cp}` (2,140 LOC pure CP, zero FFI, 0 purity violations): RFC 7515/7638 ES256 JWS & JWK thumbprint, RFC 2986 PKCS#10 multi-domain/wildcard SAN CSR & RFC 5958 PKCS#8 PEM (verified with `openssl req -noout -verify` & `openssl pkey -noout -check`), path-traversal-safe `Http01ChallengeStore` & DNS-01 helper, full RFC 8555 `AcmeClient` with Replay-Nonce pooling / `badNonce` auto-retry, and 30-day renewal scheduler with capped exponential backoff.
  - Added `cap/test/testPkgAcme.cp` (5/5 PASS, `DebugAllocator` 0 bytes leaked), registered `instant-acme` / `acme-client` -> `acme` in `packages/registry.json` (2,609 entries), and regenerated `cp_agent_lib_ref.md` (57.7 KB).
- **Incubated Downstream Project `/data/dev/captun/` (Stage 0)**:
  - Bootstrapped `/data/dev/captun/` skeleton, comprehensive `GEMINI.md` (Phase 1–3 architecture & cross-AGY collaboration), bilingual `README`, hot/cold four-line logs, and Stage 0 zero-alloc 443 Trojan/HTTP sniff smoke test (2/2 PASS).
