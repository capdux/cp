# Capdux, CapClaw, CapCode & CapSurf/CapRead — Pure-CP Agent Ecosystem Integration & Migration Playbook

> **Scope**: Downstream architecture mapping, BEAM 0B hibernation hooks, capacity planning, and pre-release CI gates for **Capdux**, **CapClaw**, **CapCode**, and **CapSurf / CapRead**  
> **Foundation**: 40 Pure-CP, Zero-FFI `@cap/*` packages + `cap:agent` dual-mode runtime + RFC 8878 Zstd (`cap:pack`)  
> **Measured Baseline**: [`AGENT_PLATFORM_BENCHMARK.md`](./AGENT_PLATFORM_BENCHMARK.md) (**3 / 3 PASS**, **0 bytes leaked** under `std.heap.DebugAllocator(.{})`, **1,420 B / hibernated tenant**)

---

## 1. Architecture Overview & Dual-Mode Runtime Contract

The CP AI Agent platform decouples **execution runtime**, **multi-tenant control plane**, and **domain capabilities** into three zero-FFI layers with deterministic `~init()` / `deinit()` RAII memory reclamation:

1. **Core Runtime (`cap:agent`)**: Provides `AgentRuntime` with three storage modes (`SessionStorageMode`):
   - **Mode A (`LocalSqlite`)**: `LocalSqliteSessionStore` + `ZstdWarmPool` for CLI, laptop, and single-node standalone deployments.
   - **Mode B (`CapduxActorCallback`)**: Zero-`anyopaque` `ExternalStoreHooks` (`userdata: usize`) bridging directly into Capdux Actor KV/hibernation (`_.kv.put` / `{sleep, state}` / 3-node `ha_repl`) for **0 B idle host RAM**.
   - **Mode C (`InMemoryZstdWarm`)**: Pure user-space RFC 8878 Zstd warm pool (`ZstdWarmPool`) with zero disk I/O.
2. **Unified Facade (`@cap/agent-sdk`)**: Pre-wires 8 foundational engines (`channel-router`, `guardrail-kit`, `tenant-quota`, `billing-ledger`, `rate-shield`, `tool-cache`, `audit-trail`, `memory-sync`) behind `AgentPlatformRuntime` with single-call `provisionTenant`, `executeAgentTurn`, `hibernateTenant` (`SDK1`), and `restoreTenant`.
3. **40 Composable Domain Engines (`packages/@cap/*`)**: Independent, self-contained packages with self-verifying Zstd cold frames (4-byte magic + dual FNV-1a64 checksums) that downstream projects adopt incrementally.

```mermaid
flowchart TB
    subgraph Downstream["Downstream Applications"]
        Capdux["Capdux Multi-Tenant Host"]
        CapClaw["CapClaw Omnichannel Agents"]
        CapCode["CapCode Coding Swarm"]
        CapSurf["CapSurf & CapRead Knowledge"]
    end

    subgraph Facade["Unified Facade & Runtime"]
        SDK["@cap/agent-sdk (SDK1 Bundle)"]
        RT["cap:agent AgentRuntime (Mode A / Mode B / Mode C)"]
        Hooks["ExternalStoreHooks (putFn / getFn / delFn)"]
    end

    subgraph Storage["Cold Hibernation & Verification"]
        Zstd["RFC 8878 Zstd Frames (cap:pack)"]
        KV["SQLite / NVMe / S3 / Capdux ha_repl"]
    end

    Capdux --> SDK
    CapClaw --> SDK
    CapCode --> SDK
    CapSurf --> SDK
    SDK --> RT
    RT --> Hooks
    Hooks --> Zstd
    Zstd --> KV
```

---

## 2. Downstream-to-40-Package Precise Mapping Matrix

All **40** canonical packages verified by `scripts/verify_ecosystem_integrity.py` map cleanly across the four downstream product lines with zero FFI dependencies.

### 2.1 Capdux — Multi-Tenant Container & Control Plane (14 Packages)

**10 Mandatory Core Packages**:

| Package | Cold Magic | Primary Responsibility in Capdux |
| --- | :---: | --- |
| `@cap/agent-sdk` | `SDK1` | Unified 8-engine facade (`AgentPlatformRuntime`), one-step tenant provisioning, and `SDK1` tenant hibernation/restore |
| `@cap/agent-memory-sync` | `AMS1` | Hot/Warm/Cold tiered `TieredMemoryPool`, priority-aware LRU, idle-TTL Zstd demotion, and cross-tenant isolated hydration |
| `@cap/agent-tenant-quota` | `QTA1` | 5-dimensional hard quotas (TTL concurrency leases, RPM, memory, storage, UTC daily cost) & overload admission (`Enterprise > Pro > Free`) |
| `@cap/agent-billing-ledger` | `BLG1` | 64-bit micro-USD integer double-entry ledger, hold/settle pre-authorization, prompt-cache savings, and SHA-256 ledger chain |
| `@cap/agent-rbac-policy` | `RBP1` | Enterprise RBAC + ABAC + time-bounded least-privilege agent delegation, cyclic role guard, explicit-deny precedence, and `DecisionTrace` |
| `@cap/agent-secrets-broker` | `SEC1` | HKDF-SHA256 per-tenant DEK derivation, ChaCha20-Poly1305 envelope encryption, dual-version rotation, and short-lived HMAC capability tokens |
| `@cap/agent-audit-trail` | `AUD1` | Tamper-evident SHA-256 hash-chained compliance log, automatic secret redaction, multi-dimensional query, and NDJSON export |
| `@cap/agent-telemetry-hub` | `TEL1` | Distributed Trace/Span trees, bounded ring buffers, exact P50/P95/P99 latency percentiles, SLA alert rules, and OTLP JSON export |
| `@cap/agent-feature-flags` | `FFL1` | Deterministic FNV-1a64 progressive rollout, A/B/n experimentation, prerequisite DAG cycle guard, and millisecond global/tenant kill-switches |
| `@cap/agent-event-bus` | `EVB1` | Wildcard topic event bus, independent consumer-group cursors, idempotency dedup, tenant backpressure, safe log compaction, and DLQ replay |

**4 Companion Multi-Tenant Foundation Packages**:

| Package | Cold Magic | Primary Responsibility |
| --- | :---: | --- |
| `@cap/oauth-vault` | — | Multi-tenant OAuth 2.0 + PKCE (RFC 7636 S256) + Device Code Flow (RFC 8628) + ChaCha20-Poly1305 encrypted LLM subscription token vault |
| `@cap/usage-ledger` | Zstd | 128-bit micro-USD usage metering, sliding-window/monthly rollups, and RFC 4180 CSV/JSON invoice export |
| `@cap/agent-mcp-hub` | `MCP1` | Multi-tenant MCP tool catalog, shared read-only schema pool, 3-tier risk & HITL authorization gate, and JSON-RPC 2.0 codec |
| `@cap/agent-skill-sandbox` | `SKL1` | Skill plugin manifest catalog, least-privilege capability sandbox, and deterministic dependency DAG resolver with cycle detection |

### 2.2 CapClaw — Omnichannel & Proactive Agents (9 Packages)

**7 Core Omnichannel Packages**:

| Package | Cold Magic | Primary Responsibility in CapClaw |
| --- | :---: | --- |
| `@cap/agent-channel-router` | `CHR1` | Telegram/Discord/WebChat routing, sliding-window dedup, pairing/allowlist access control, UTF-8 & Markdown fence chunking, outbound retry/DLQ |
| `@cap/agent-cron-scheduler` | `CRN1` | Proactive heartbeats, 5-field POSIX Cron, deterministic FNV-1a64 anti-thundering-herd jitter, misfire policies, leases, and retry/DLQ breaker |
| `@cap/agent-egress-relay` | Zstd | BYO-Edge LLM egress relay, ChaCha20-Poly1305 AEAD binary tunnel framing, EWMA health scoring, and 3-strike failover (`EdgeNode -> ByoProxy -> Direct`) |
| `@cap/agent-rate-shield` | `RSH1` | Anti-429 upstream LLM key pool, RPM/TPM pre-reserve/reconcile, `Retry-After` calibration, AIMD concurrency, and retry-storm budget |
| `@cap/agent-guardrail-kit` | `GRD1` | Prompt-injection boundary scoring, reversible PII masking/unmasking vault (Luhn cards, email, phone, IPv4, API keys), output DLP & canary guard |
| `@cap/agent-webhook-sink` | `WHK1` | Outbound webhook delivery with SSRF private/cloud-metadata firewall, HMAC-SHA256 replay-resistant signing, wildcard fan-out, and DLQ replay |
| `@cap/agent-memory-graph` | `MGR1` | Bi-temporal knowledge graph & episodic memory, functional fact supersession, time-travel multi-hop BFS retrieval, and compact LLM rendering |

**2 Companion Gateway & Scheduler Packages**: `@cap/agent-gateway` (sticky actor routing, constant-time HMAC-SHA256/Slack webhook verification, Zstd offline DLQ) and `@cap/agent-scheduler` (16-byte bitmask 5-field cron evaluator, leap-year UTC calendar arithmetic, missed-window coalescing).

### 2.3 CapCode — Coding Agent Swarm & Durable Execution (11 Packages)

**9 Core Coding Swarm Packages**:

| Package | Cold Magic | Primary Responsibility in CapCode |
| --- | :---: | --- |
| `@cap/code-workspace` | `CWK1` | Strict path sandbox jail, atomic Unified Diff & SEARCH/REPLACE patch engine, and multi-language RepoMap symbol skeleton builder |
| `@cap/code-session` | `CSN1` | Branching & rewind session tree, token-budgeted linear history, content-hashed LSP diagnostic cache, and 3-strike multi-provider router |
| `@cap/agent-handoff-bus` | `HNB1` | Cycle-safe swarm capability handoff router, optimistic-CAS shared blackboard, and weighted consensus voting engine |
| `@cap/agent-approval-gate` | `APG1` | Wildcard HITL policy router, multi-approver Quorum sign-offs (anti-self-approval), single-use execution grants, and IM approval cards |
| `@cap/agent-state-machine` | `STM1` | Deterministic step replay log, strict LIFO Saga compensating transactions, external signal/timer suspension, and Markdown workflow diagnostics |
| `@cap/agent-session-replay` | `SRP1` | Deterministic flight recorder, time-travel replay cursor, offline tool stub injector, fork-replay branching, and structured trajectory diff |
| `@cap/agent-schema-guard` | `SCG1` | LLM structured-output JSON extraction & auto-repair, recursive JSON Schema validator with JSONPath diagnostics, and self-healing retry prompts |
| `@cap/agent-model-router` | `MRT1` | Capability/context filtering, `CheapestQualified`/`LowestLatency`/`QualityFirst`/`BalancedPareto` policies, data-residency compliance, EMA fallback |
| `@cap/agent-tool-cache` | `TLC1` | Deterministic tool-call cache, hard byte-budget LRU, TTL/SWR/negative caching, tag invalidation, and Singleflight request coalescing |

**2 Companion Orchestration & Prompt Packages**: `@cap/harness-orchestrator` (`HRN1`: DAG planning, parallel Fan-Out, Critique & Verify loop, hard step/token/cost breakers) and `@cap/agent-prompt-registry` (`PRM1`: versioned prompt registry, shared read-only pool, injection-safe interpolation, FNV-1a A/B canary routing).

### 2.4 CapSurf / CapRead — Perception, Ingestion, RAG & Eval (6 Packages)

| Package | Cold Magic | Primary Responsibility in CapSurf / CapRead |
| --- | :---: | --- |
| `@cap/agent-browser-kit` | `BRK1` | DOM/AX tree extreme compression, hidden directive stripping, zero-trust URL/SSRF & sensitive-field policy, element ref lookup, and loop guard |
| `@cap/agent-doc-chunker` | `DCK1` | Structured document chunking, content-hash incremental deduplication, and verifiable anti-hallucination citation anchors |
| `@cap/agent-rag-index` | `RAG1` | Hybrid search (Okapi BM25 + Int8 symmetric vector quantization 4x RAM reduction + RRF fusion) with shared read-only knowledge base |
| `@cap/agent-context-router` | `CTX1` | Prompt prefix cache planner, exact + 3-gram Jaccard semantic response cache (TTL/LRU), and adaptive token-budget context compactor |
| `@cap/agent-artifact-vault` | `AVT1` | SHA-256 CAS deduplication, auto Zstd storage, hard tenant quotas, TTL/refcount GC, multipart upload, byte-range reads, HMAC-SHA256 pre-signed URLs |
| `@cap/agent-eval-suite` | `EVL1` | Offline/online evaluation benchmark, unbiased Pass@k estimator, tool-call trajectory assertions, release regression gate, and Markdown scorecard |

---

## 3. BEAM 0B Hibernation Protocol (`ExternalStoreHooks` & `SDK1`)

### 3.1 Mode B: Zero-`anyopaque` `ExternalStoreHooks` (`cap:agent`)

Capdux Actors achieve **0 B idle host RAM** by binding `ExternalStoreHooks` (`lib/agent/compressedStore.cp`) directly to the Actor's KV/replication backend (`_.kv.put`, `_.kv.get`, `{sleep, state}`, 3-node `ha_repl`) using a type-safe `userdata: usize` context handle:

```cp
const std = @import("std");
import {
    AgentRuntime,
    ExternalStoreHooks,
} from "cap:agent";

fn capduxPut(
    userdata: usize,
    session_id: []const u8,
    blob: []const u8,
    raw_len: usize,
    updated_at: i64,
): bool {
    // Persist Zstd blob into Capdux Actor KV / ha_repl using context pointer from userdata
    _ = userdata; _ = session_id; _ = blob; _ = raw_len; _ = updated_at;
    return true;
}

fn capduxGet(
    userdata: usize,
    alloc: std.mem.Allocator,
    session_id: []const u8,
): ([]u8)? {
    _ = userdata; _ = alloc; _ = session_id;
    return null; // Return allocator-owned Zstd slice on wake-up (caller frees)
}

fn capduxDel(userdata: usize, session_id: []const u8): bool {
    _ = userdata; _ = session_id;
    return true;
}

pub fn attachCapduxRuntime(actor_ctx_addr: usize): AgentRuntime! {
    const hooks = ExternalStoreHooks {
        userdata: actor_ctx_addr,
        putFn: &capduxPut,
        getFn: &capduxGet,
        delFn: &capduxDel,
    };
    return AgentRuntime.initCapduxActor(hooks, "system-prompt", "tool-schema");
}
```

### 3.2 Full-Stack Tenant Hibernation via `@cap/agent-sdk` (`SDK1`)

For multi-engine tenants running under `AgentPlatformRuntime`, pack all 8 engines into a single self-verifying `"SDK1"` Zstd bundle before hibernating the BEAM process, then tear down the heap cleanly:

```cp
// 1. Before BEAM Actor hibernation: export self-verifying "SDK1" Zstd bundle
let bundle = rt.hibernateTenant(alloc, "acme-prod", now_ms)?;
defer bundle.deinit();
// Persist `bundle.bytes` to Capdux KV / SQLite / S3, then call `rt.deinit()` -> 0 B RAM.

// 2. On Actor wake-up (new node or fresh instance): restore losslessly
let rt2 = AgentPlatformRuntime.init(alloc)?;
defer rt2.deinit();
let summary = rt2.restoreTenant(alloc, bundle.bytes, now_ms + 60_000)?;
defer summary.deinit();
```

### 3.3 Recommended 3-Phase Migration Path

1. **Phase 1 — Drop-in Core (`@cap/agent-sdk`)**: Replace ad-hoc middleware with `AgentPlatformRuntime` (`provisionTenant` + `executeAgentTurn`) and enable `DebugAllocator` leak checks in integration tests.
2. **Phase 2 — Domain Expansion**: Attach project-specific packages from Section 2 (e.g., `code-workspace` + `code-session` + `approval-gate` for CapCode; `browser-kit` + `doc-chunker` + `rag-index` for CapSurf/CapRead).
3. **Phase 3 — 0B Hibernation Spillover**: Wire `ExternalStoreHooks` (`Mode B`) and `TieredMemoryPool.exportAllColdFrames` / `hibernateTenant` into Capdux Actor sleep hooks to move idle tenants off heap.

---

## 4. Cold Zstd Hibernation & Single-Host Million-Tenant Memory Planning

All capacity numbers below derive directly from measured hardware results in [`AGENT_PLATFORM_BENCHMARK.md`](./AGENT_PLATFORM_BENCHMARK.md) (`cap/test/testCapAgentPlatform30PkgCapstoneE2E.cp`, Debug mode, 50 live tenants across 10 stateful engines):

| Benchmark Metric | Measured Value | Engineering Implication |
| --- | ---: | --- |
| **50-Tenant 10-Magic Raw State** | **266,097 B** (`5,321 B / tenant`) | Full state across `AMS1`, `RSH1`, `BLG1`, `CHR1`, `CRN1`, `APG1`, `HNB1`, `TLC1`, `AVT1`, `AUD1` |
| **50-Tenant 10-Magic Cold State** | **71,032 B** (`1,420 B / tenant`) | **3.74x (-73.31%)** aggregate compression incl. frame headers & dual FNV-1a64 checksums |
| **8 Cluster-Aggregated Engines** | **21,150 B** (`423 B / tenant`) | `RSH1`–`AVT1` achieve **4.29x – 24.09x** (**10.37x** combined) via cross-tenant Zstd redundancy |
| **Full Cold Export Latency** | **1.42 ms / tenant** (`70.76 ms` / 50) | Debug build; sub-millisecond in Release builds |
| **Cross-Instance Restore Latency** | **1.61 ms / tenant** (`80.49 ms` / 50) | Includes FNV-1a64 verification + 50 independent SHA-256 audit chain re-verifications |
| **1 GB RAM Hibernation Capacity** | **756,156 tenants** | `floor(1,073,741,824 B / 1,420 B)` in-RAM cold frames |
| **16 GB RAM Hibernation Capacity** | **12,098,496 tenants** | ~12.1M cold tenants in RAM; **0 B / tenant** when spilled to SQLite / NVMe / S3 |

### 4.1 Three-Tier Memory Budget Formula (16 GB Single-Node Reference)

Plan node RAM using three explicit pools:

$$\text{RAM}_{\text{total}} = (N_{\text{hot}} \times S_{\text{hot}}) + \text{warm\_budget\_bytes} + (N_{\text{cold\_ram}} \times 1{,}420\text{ B}) + \text{OS/BEAM Overhead}$$

| Tier | Recommended Allocation (16 GB Host) | Typical Capacity | Recommended `PoolConfig` Parameters |
| --- | ---: | ---: | --- |
| **Hot Tier (Active Turns)** | 4 GB | ~4,000 – 8,000 concurrent active turns | `hot_budget_bytes = 4 GiB`, `hot_idle_ttl_ms = 30_000` |
| **Warm Tier (`TieredMemoryPool`)** | 6 GB | ~150,000 – 400,000 warm Zstd contexts | `warm_budget_bytes = 6 GiB`, `warm_idle_ttl_ms = 300_000`, `zstd_level = 3` |
| **Cold Tier (In-RAM Index / Spill)** | 2 GB RAM + NVMe/S3 | **1,400,000+** in-RAM cold or **10M+** spilled | `cold_zstd_level = 6`, spill via `exportAllColdFrames` / `hibernateTenant` |
| **OS / BEAM / Guard Headroom** | 4 GB | Scheduler + I/O buffers + peak bursts | Reserve >= 25% headroom for traffic spikes |

### 4.2 Operational Notes on Per-Magic Compression Behavior

- **Batch vs. Per-Entry Framing (`AMS1`)**: Individual tiny `AMS1` frames (~180 B raw) pay ~96 B of self-verifying header overhead (`0.65x`), whereas realistic 4 KB–64 KB conversation transcripts compress at **4x–10x**. Consolidate small key-value metadata into one session JSON entry per tenant before eviction.
- **Compliance Chains (`AUD1`)**: High-entropy 32-byte SHA-256 digests (`prev_hash`, `event_hash`) naturally compress around **1.28x** (`444 B / tenant` for 3 events); archive completed compliance epochs to object storage (`AVT1` / S3) rather than retaining indefinite history in RAM.

---

## 5. CI Quality Gates & Pre-Release Checklist

Every downstream integration PR and platform release must pass three automated verification pillars before production rollout:

### 5.1 Gate 1 — Ecosystem Integrity (`scripts/verify_ecosystem_integrity.py`)

Fast (< 2.5s), read-only repository invariant gate (`--json` supported for CI dashboards) enforcing **6 core invariants**:

1. **Stdlib Docs & Manual 100% Coverage**: Every non-private `lib/*` module is indexed in `cp_lib_ref.md` Section II (`cap:<mod>`) and has a non-empty `doc/lib/<mod>.md`.
2. **40 Pure-CP Zero-FFI Agent Platform Packages**: Every package in `AGENT_PLATFORM_40_PACKAGES` has valid `cap.json`, `src/index.cp`, `README.md`, `README_zh.md`, `packages/registry.json` entry, `cp_lib_ref.md` entry, and a matching `cap/test/testCap*.cp` unit test.
3. **`packages/registry.json` Structural Health**: Valid JSON, 0 duplicate keys, 0 duplicate entries, and 100% of physical `packages/@cap/*` directories registered.
4. **`cpc/src` vs `cpc_dev/src` Dual-Track Zero Drift**: Byte-for-byte SHA-256 parity across compiler tracks.
5. **`cp_agent_lib_ref.md` Size & Sync Health**: Strictly `< 64 KB` (65,536 bytes) and synchronized with `cp_lib_ref.md`.
6. **`SESSION.md` Zero-Omission Health**: Runs `scripts/sync_session_audit.py --check` enforcing `missing_tickets=0` and `missing_user_turns=0`.

### 5.2 Gate 2 — Negative Compiler Diagnostics (`scripts/verify_negative_compiler_tests.py`)

Concurrent read-only regression gate verifying all negative compile-time tests in `cap/test/` against Release `cpc`:
- **Non-Zero Exit Enforcement (`rc > 0`)**: Prevents silent regressions in ownership, borrow-checking, lifetime, decorator, unsafe, or syntax checks.
- **Zero-Crash Enforcement**: Rejects any Rust panic (`panicked at`), `SIGSEGV`, `SIGABRT`, or signal termination (`rc < 0`).
- **AI-First Diagnostic Audit**: Tracks `error[E####]` codes, `= help:` / `= suggestion:` coverage, `--mode both` (`cpc --lib` vs `cpc check` parity), and `--strict-debug-panic` to eliminate codegen fallbacks.

### 5.3 Gate 3 — Deterministic RAII & Zero-Trust Runtime Criteria

- **Strict 0-Byte Heap Leak Mandate**: Every integration test and capstone pipeline must execute under `std.heap.DebugAllocator(.{})` and assert `gpa.deinit() == .ok` (**0 bytes leaked**).
- **6 Zero-Trust Security Boundaries** (modeled on `testCapAgentPlatform30PkgCapstoneE2E.cp` Scenario 3):
  - Cross-tenant isolation (`TokenTenantMismatch`, `TenantMismatch` across `AVT1`/`AUD1`/`AMS1`);
  - Prompt-injection & output canary defense (`canary_leaked == true` -> `.Block`);
  - Single-bit cold-frame tamper detection (`ChecksumMismatch` on 1-bit flip);
  - Approval anti-self-approval (`SelfApprovalForbidden`) & single-use grant anti-replay;
  - HMAC-SHA256 token forgery rejection (`InvalidTokenSignature`), expiry (`TokenExpired`), and instant key rotation (`rotateSigningSecret`).

### 5.4 Pre-Release Go-Live Checklist

```bash
# 1. Verify all 6 ecosystem invariants (< 2.5s, read-only)
python3 scripts/verify_ecosystem_integrity.py

# 2. Verify negative compiler diagnostics & zero-crash parity
python3 scripts/verify_negative_compiler_tests.py --mode both

# 3. Run full 3-scenario E2E + 50-tenant Zstd benchmark + 0B leak verification
cap test -m cap/test/testCapAgentPlatform30PkgCapstoneE2E.cp
```

- [ ] All 6 invariants in `verify_ecosystem_integrity.py` report `PASS (6/6)`.
- [ ] `verify_negative_compiler_tests.py` reports `0` crashes/panics and `0` unexpected exit-0 regressions.
- [ ] Downstream `cap test -m` suites pass with `std.heap.DebugAllocator(.{}).deinit() == .ok` (**0 bytes leaked**).
- [ ] Cold archive export/restore round-trip verified across fresh runtime instances with single-bit tamper rejection.
- [ ] `ExternalStoreHooks` (`putFn` / `getFn` / `delFn`) wired to Capdux KV / `ha_repl` and verified under simulated Actor sleep/wake cycles.
