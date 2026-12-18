# `@cap/agent-audit-trail`

Pure-CP, zero-FFI enterprise multi-tenant tamper-evident **SHA-256 hash-chain audit trail** for AI agents with automatic secret redaction, multi-dimensional query/NDJSON export, and RFC 8878 Zstd (`"AUD1"`) self-verifying compliance cold archiving — built for Capdux.

## Features

- **Multi-Tenant Independent SHA-256 Hash Chains (`AuditTrailHub` / `AuditEvent`)**:
  - Powered by Zig 0.17 native `std.crypto.hash.sha2.Sha256` with zero C/FFI dependencies and deterministic `~init()` / `deinit()` RAII.
  - Maintains isolated append-only hash chains per `tenant_id`.
  - Every `AuditEvent` cryptographically commits to `tenant_id`, monotonic `seq`, `ts_ms`, `category` (`ToolExec`, `CodePatch`, `VaultAccess`, `EgressRelay`, `HitlDecision`, `BudgetEvent`, `AuthEvent`), `actor_id`, `action`, `summary`, `redacted_count`, and `prev_hash`.
  - `verifyTenantChain(tenant_id)` recomputes every SHA-256 link from genesis and immediately returns `AuditError.TamperDetected` on any single-byte mutation, sequence gap, or broken chain link; `inspectTenantChain(tenant_id)` exposes the exact `VerifyReport` (`failed_index`, `failed_seq`, `reason`).
- **Automatic Secret Redaction Pipeline (`redactSecrets`)**:
  - Enabled by default (`auto_redact = true`) prior to hashing and storage so audit logs never leak tenant LLM or cloud credentials.
  - Redacts `sk-...`, `sk-ant-...`, `Bearer ...`, `ghp_...`, `github_pat_...`, `AKIA...`, `AIza...`, `xoxb-...`, and `api_key=` / `access_token=` / `secret_key=` / `x-api-key:` fragments to `[REDACTED]` while tracking `redacted_count`.
- **Multi-Dimensional Querying, NDJSON Export & Zstd (`"AUD1"`) Cold Archive**:
  - Filters events by `category`, `actor_id`, `action_prefix`, `[from_ts_ms, to_ts_ms]`, and `limit`.
  - Exports standard RFC-compliant NDJSON with full JSON string escaping and 64-char hex digests.
  - `exportArchive` / `importArchive` serialize and compress tenant chains using `cap:pack` RFC 8878 Zstd into a 36-byte `"AUD1"` self-verifying frame (raw + full-frame FNV-1a checksums), automatically verifying the entire SHA-256 chain on cross-instance restore.

## Quick Example

```cp
const std = @import("std");
import {
    AuditTrailHub,
    AuditCategory,
    AuditEventInput,
    AuditQuery,
} from "@cap/agent-audit-trail";

const alloc = std.heap.page_allocator;
let hub = AuditTrailHub.init(alloc);
defer hub.deinit();

const seq = hub.recordEvent("tenant-acme", AuditEventInput {
    ts_ms: 1_700_000_000_000,
    category: .EgressRelay,
    actor_id: "agent-coder-01",
    action: "llm.invoke",
    summary: "Sent Authorization: Bearer sk-ant-api03-secret-token-1234567890",
})?;

const report = hub.verifyTenantChain("tenant-acme")?;
let ndjson = hub.exportNdjson(alloc, "tenant-acme", AuditQuery {})?;
defer alloc.free(ndjson);

let archive = hub.exportArchive(alloc, "tenant-acme")?;
defer archive.deinit(alloc);
```

## License

MIT
