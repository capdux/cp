# CP Multi-Tenant AI Agent Platform Architecture Guide

> **Status**: Production-Verified (All 40 Pure-CP Packages Registered in `packages/registry.json`, Documented in `cp_lib_ref.md` & Verified with `DebugAllocator` 0 Bytes Leaked)
> **Scope**: 40 Pure-CP, Zero-FFI `@cap/*` Infrastructure & SDK Packages (**97,016 LOC** production source + **23,947 LOC** unit tests + **35,032 LOC** across 35 E2E suites = **155,995 LOC** total, ~156,000 LOC milestone)
> **Related Docs**: [Chinese Version (中文版)](./AGENT_PLATFORM_ARCHITECTURE_zh.md) | [5-Minute Quickstart](./AGENT_PLATFORM_QUICKSTART.md) | [Performance & Hibernation Benchmark](./AGENT_PLATFORM_BENCHMARK.md)

---

## 1. Executive Summary & Architectural Philosophy

The CP Multi-Tenant AI Agent Platform powers both **single-node local agents** (CapClaw / CapCode desktop & CLI workflows) and **10,000-tenant hosted cloud deployments** (Capdux) on a single unified, pure-CP codebase.

Every package in this platform adheres to four strict systems-engineering invariants:

1. **100% Pure CP, Zero FFI, Zero GC**: No C/C++ runtime bindings, no Python/Node.js sidecars, no Redis/Postgres/Pinecone prerequisites for core state. All cryptography (`HKDF-SHA256`, `HMAC-SHA256`, `ChaCha20-Poly1305`), compression (RFC 8878 Zstd via `cap:pack`), tokenization, BM25, Int8 quantized vector search, and JSON-RPC framing run natively in compiled Zig/CP code.
2. **Deterministic RAII (`~init()` / `deinit()`) & Zero-Leak Verification**: Every stateful hub, session, archive, and token vault provides deterministic destruction and is continuously verified under `std.heap.DebugAllocator(.{})` with strict `deinit() == .ok` (**0 bytes leaked**).
3. **Uniform Self-Verifying Zstd Hibernation Frames**: 36 packages emit compact, cross-instance-portable RFC 8878 Zstd archives with 4-byte ASCII magic headers (`"AMS1"`, `"APG1"`, `"AUD1"`, `"AVT1"`, `"BLG1"`, `"BRK1"`, `"CHR1"`, `"CPS1"`, `"CRA1"`, `"CRN1"`, `"CSN1"`, `"CTX1"`, `"CWK1"`, `"DCK1"`, `"EVB1"`, `"EVL1"`, `"FFL1"`, `"GRD1"`, `"HNB1"`, `"HRN1"`, `"MCP1"`, `"MGR1"`, `"MRT1"`, `"PRM1"`, `"QTA1"`, `"RAG1"`, `"RBP1"`, `"RSH1"`, `"SCG1"`, `"SDK1"`, `"SEC1"`, `"SKL1"`, `"SRP1"`, `"STM1"`, `"TEL1"`, `"TLC1"`, `"WHK1"`) plus dual FNV-1a checksums, enabling **0B idle RAM hibernation** and lossless cross-node wakeup.
4. **Strict Multi-Tenant Isolation by Construction**: Every lookup, cache key, DEK derivation (`HKDF-SHA256` with length-delimited domain separation), hash chain, path jail, egress route, and quota lease is cryptographically or structurally scoped to `tenant_id`.

---

## 2. Layered Platform Architecture

```mermaid
flowchart TD
    subgraph L0["Top Facade Layer: Unified SDK & Starter Kit (2,309 LOC)"]
        SDK["@cap/agent-sdk (2,309 LOC — SDK1 Bundle)"]
    end

    subgraph L1["Layer 1: Ingress, Omnichannel Routing, Event Bus, Scheduling & Webhooks (14,042 LOC)"]
        GW["@cap/agent-gateway (919 LOC)"]
        CHR["@cap/agent-channel-router (3,392 LOC)"]
        EVB["@cap/agent-event-bus (2,945 LOC)"]
        CRN["@cap/agent-cron-scheduler (3,355 LOC)"]
        SCH["@cap/agent-scheduler (1,160 LOC)"]
        WHK["@cap/agent-webhook-sink (2,271 LOC)"]
    end

    subgraph L2["Layer 2: Security, Zero-Trust, Compliance & Model Routing (23,725 LOC)"]
        RBP["@cap/agent-rbac-policy (3,926 LOC)"]
        MRT["@cap/agent-model-router (2,487 LOC)"]
        SCG["@cap/agent-schema-guard (3,842 LOC)"]
        APG["@cap/agent-approval-gate (3,345 LOC)"]
        GRD["@cap/agent-guardrail-kit (1,771 LOC)"]
        RSH["@cap/agent-rate-shield (2,526 LOC)"]
        SEC["@cap/agent-secrets-broker (1,810 LOC)"]
        OAU["@cap/oauth-vault (1,355 LOC)"]
        EGR["@cap/agent-egress-relay (983 LOC)"]
        AUD["@cap/agent-audit-trail (1,680 LOC)"]
    end

    subgraph L3["Layer 3: Cost, Billing, Artifact Vault, Tool Cache, Tiered Memory, Knowledge Graph, Doc Chunker & Hybrid RAG (22,605 LOC)"]
        MGR["@cap/agent-memory-graph (3,086 LOC)"]
        MEM["@cap/agent-memory-sync (1,907 LOC)"]
        CTX["@cap/agent-context-router (1,736 LOC)"]
        TLC["@cap/agent-tool-cache (3,408 LOC)"]
        AVT["@cap/agent-artifact-vault (2,594 LOC)"]
        DCK["@cap/agent-doc-chunker (3,066 LOC)"]
        RAG["@cap/agent-rag-index (1,941 LOC)"]
        USG["@cap/usage-ledger (1,368 LOC)"]
        BLG["@cap/agent-billing-ledger (3,499 LOC)"]
    end

    subgraph L4["Layer 4: Orchestration, Durable Workflows, Coding, Browser-Use & Platform Governance (34,335 LOC)"]
        STM["@cap/agent-state-machine (3,506 LOC)"]
        FFL["@cap/agent-feature-flags (3,206 LOC)"]
        BRK["@cap/agent-browser-kit (3,856 LOC)"]
        HNB["@cap/agent-handoff-bus (4,261 LOC)"]
        HRN["@cap/harness-orchestrator (1,972 LOC)"]
        CWK["@cap/code-workspace (1,784 LOC)"]
        CSN["@cap/code-session (1,745 LOC)"]
        MCP["@cap/agent-mcp-hub (2,235 LOC)"]
        PRM["@cap/agent-prompt-registry (1,748 LOC)"]
        SKL["@cap/agent-skill-sandbox (1,530 LOC)"]
        EVL["@cap/agent-eval-suite (2,158 LOC)"]
        SRP["@cap/agent-session-replay (3,022 LOC)"]
        TEL["@cap/agent-telemetry-hub (1,809 LOC)"]
        QTA["@cap/agent-tenant-quota (1,503 LOC)"]
    end

    SDK --> CHR
    SDK --> GRD
    SDK --> QTA
    SDK --> BLG
    SDK --> RSH
    SDK --> TLC
    SDK --> AUD
    SDK --> MEM
    GW --> QTA
    CHR --> QTA
    CHR --> GRD
    CHR --> SRP
    CHR --> BLG
    CHR --> AUD
    CHR --> MEM
    CRN --> CHR
    CRN --> BLG
    CRN --> RSH
    CRN --> TEL
    CRN --> AUD
    CRN --> MEM
    SCH --> QTA
    QTA --> GRD
    GRD --> APG
    APG --> CHR
    APG --> CWK
    APG --> SRP
    APG --> AUD
    APG --> MEM
    GRD --> HRN
    HNB --> HRN
    HNB --> APG
    HNB --> CWK
    HNB --> SRP
    HNB --> AUD
    HNB --> MEM
    HRN --> CWK
    HRN --> CSN
    HRN --> MCP
    HRN --> PRM
    HRN --> SKL
    PRM --> EVL
    HRN --> SRP
    SRP --> EVL
    SRP --> TEL
    SRP --> MEM
    HRN --> RAG
    RAG --> CTX
    CTX --> RSH
    RSH --> EGR
    SEC --> EGR
    OAU --> EGR
    RSH --> AUD
    RSH --> TEL
    SEC --> WHK
    CTX --> USG
    CTX --> BLG
    QTA --> BLG
    BLG --> WHK
    BLG --> AUD
    BLG --> MEM
    HRN --> MEM
    MEM --> QTA
    TEL --> WHK
    GRD --> AUD
    MCP --> TLC
    TLC --> CTX
    TLC --> BLG
    TLC --> TEL
    TLC --> AUD
    TLC --> MEM
    CWK --> AVT
    SEC --> AVT
    AVT --> CHR
    AVT --> BLG
    AVT --> AUD
    AVT --> MEM
    MCP --> AUD
    SEC --> AUD
    BRK --> GRD
    BRK --> APG
    BRK --> AVT
    BRK --> BLG
    BRK --> AUD
    BRK --> MEM
    AVT --> DCK
    DCK --> RAG
    DCK --> BLG
    DCK --> AUD
    DCK --> MEM
    SCG --> GRD
    SCG --> MCP
    SCG --> SRP
    SCG --> BLG
    SCG --> AUD
    SCG --> MEM
    FFL --> PRM
    FFL --> EVL
    FFL --> TEL
    FFL --> WHK
    FFL --> AUD
    FFL --> MEM
    CRN --> EVB
    EVB --> BLG
    EVB --> WHK
    EVB --> TEL
    EVB --> AUD
    EVB --> MEM
    FFL --> MRT
    MRT --> RSH
    MRT --> BLG
    MRT --> TEL
    MRT --> AUD
    MRT --> MEM
    RBP --> APG
    RBP --> SEC
    RBP --> MCP
    RBP --> GRD
    RBP --> AUD
    RBP --> MEM
    STM --> BLG
    STM --> APG
    STM --> EVB
    STM --> CRN
    STM --> AUD
    STM --> MEM
    QTA --> TEL
```

### Data & Control Flow Highlights
- **Unified Top-Level Facade (`@cap/agent-sdk`)**: Single-import `AgentPlatformRuntime` wires 8 core engines (`@cap/agent-channel-router`, `@cap/agent-guardrail-kit`, `@cap/agent-tenant-quota`, `@cap/agent-billing-ledger`, `@cap/agent-rate-shield`, `@cap/agent-tool-cache`, `@cap/agent-audit-trail`, `@cap/agent-memory-sync`) into a turnkey 9-step zero-trust `executeAgentTurn` pipeline, plus unified `"SDK1"` Zstd `hibernateTenant` / `restoreTenant` bundling for Capdux 0B-RAM Actor hibernation (see [AGENT_PLATFORM_QUICKSTART.md](./AGENT_PLATFORM_QUICKSTART.md)).
- **Inbound, Proactive Wakeup & Human-in-the-Loop Approval Path**: External webhooks & IM/Web channels (Telegram/Discord/Slack/WhatsApp/WebChat/Email/HTTP) enter `@cap/agent-gateway` (constant-time HMAC-SHA256 verification, token-bucket rate limit, idempotency ring) and `@cap/agent-channel-router` (multi-tenant DM Pairing/Allowlist isolation, zero-allocation slash commands & `/reset` session rotation, sliding-window dedup, UTF-8 + Markdown ``` code-fence smart chunking, exponential backoff outbound queue & DLQ replay), while `@cap/agent-cron-scheduler` drives proactive multi-tenant 5-field POSIX Cron (`0 9 * * *`), Interval heartbeat, and OneShot reminder wakeups with deterministic anti-thundering-herd jitter, `CoalesceOne`/`FireAll` misfire compensation, exclusive run leases, timeout reclaim, and `CircuitOpen` DLQ replay -> `@cap/agent-tenant-quota` 5D admission gate -> `@cap/agent-guardrail-kit` prompt-injection scoring & reversible PII masking -> high-risk code patch, treasury, or shell actions pass through `@cap/agent-approval-gate` (wildcard policy router, 2-of-3 Quorum voting, anti-self-approval/role allowlist/single-veto safety, one-time `apg_grant_*` payload-bound execution verification, Markdown IM approval cards & `"APG1"` 0B wait-state hibernation).
- **Reasoning, Swarm Collaboration, Tool Cache & Context Path**: `@cap/agent-handoff-bus` coordinates multi-agent coding swarms (`Planner -> Coder -> Reviewer -> SecurityAuditor`) via capability-based load-aware routing, cycle-safe hop chains (`HandoffCycleDetected`/`MaxHopsExceeded`), lease timeout reclamation, optimistic-CAS shared blackboards (`VersionConflict`), weighted `SuperMajority`/`Unanimous` consensus voting with deadlock early-stop, and `"HNB1"` 0B hibernation; `@cap/harness-orchestrator` executes multi-step DAGs with Critique/HITL loops, pulling shared/private context via `@cap/agent-rag-index` (BM25 + Int8 vector RRF), optimizing prompt prefixes & semantic cache via `@cap/agent-context-router`, accelerating deterministic MCP/external tool calls via `@cap/agent-tool-cache` (Singleflight N-to-1 request coalescing, `GlobalReadOnly`/`TenantPrivate` dual-scope isolation, hard byte-budget LRU eviction, SWR `StaleHit`, short-TTL `NegativeHit` 404-storm shield, tag invalidation & `"TLC1"` warm-start archives), and governing tools/skills via `@cap/agent-mcp-hub` and `@cap/agent-skill-sandbox`.
- **Zero-Trust Egress & Anti-429 Path**: `@cap/agent-rate-shield` enforces dual-dimension fixed-point RPM/TPM limits, BYOK/shared multi-key failover, `Retry-After`/`x-ratelimit-*` cooldown calibration, AIMD concurrency control, and retry-storm budgets; `@cap/agent-secrets-broker` issues short-lived HMAC-SHA256 scoped capability tokens; `@cap/oauth-vault` isolates per-tenant OAuth tokens; `@cap/agent-egress-relay` encapsulates upstream LLM calls in `"CRLY"` ChaCha20-Poly1305 AEAD frames routed over tenant BYO-Edge relays.
- **CapSurf Browser-Use Path**: `@cap/agent-browser-kit` powers headless Browser-Use Agents with extreme DOM/Accessibility tree compression (>=85% token reduction, stripping `display:none`/`aria-hidden`/`hidden` indirect prompt directives), zero-trust SSRF/scheme blocking (`169.254.169.254`, `[::ffff:169.254.169.254]`, `file://`, `javascript:`), sensitive form (`password`/`cvv`) HITL escalation via `@cap/agent-approval-gate`, multi-tab & navigation history state machines, `ActionLoopDetected`/`ActionBudgetExceeded` guards, and `"BRK1"` Zstd cold archives (**17.05× / -94.14%**).
- **CapRead Verifiable Grounded RAG Path**: `@cap/agent-doc-chunker` parses Markdown (6-level ATX heading breadcrumbs, atomic fenced code blocks & tables), Code (function/struct/class/def symbol & exact `line_start..line_end` boundaries), Prose (UTF-8 CJK/Emoji-safe sliding-window overlap), and JsonLines into anchored chunks, computes content-hash `diffDocumentChunks` diffs (reusing 80–95% unchanged chunks to cut embedding costs in `@cap/agent-billing-ledger`), enforces anti-hallucination citation verification (`verifyCitationQuoteWithHeading` rejecting `QuoteNotFound`/`HeadingPathMismatch`/`HashMismatch`), feeds `@cap/agent-rag-index` (BM25 + Int8 RRF) & `@cap/agent-context-router`, and hibernates into `"DCK1"` Zstd cold archives (**8.65× / -88.44%**).
- **LLM Structured-Output Self-Healing & Schema Guard Path**: `@cap/agent-schema-guard` deterministically extracts and repairs dirty LLM outputs (Markdown fences, leading/trailing chatter, trailing commas, single quotes, unquoted keys, comments, Python literals, and streamed truncation missing `}`/`]`) into strict RFC 8259 JSON, enforces recursive JSON Schema validation (`type`, `required`, `properties`, `additionalProperties`, `enum`, UTF-8 `minLength`, `minimum`, `minItems`) with exact JSONPath diagnostics (e.g. `$.steps[1].action`), generates single-turn retry prompts via `renderRepairPrompt`, integrates with `@cap/agent-guardrail-kit`, `@cap/agent-mcp-hub`, `@cap/agent-session-replay`, `@cap/agent-billing-ledger`, and `@cap/agent-audit-trail`, and hibernates into `"SCG1"` Zstd cold archives (**10.78× / -90.73%**).
- **Canary Rollout, Kill-Switch & A/B Experiment Governance Path**: `@cap/agent-feature-flags` orchestrates multi-tenant progressive canary rollouts (1% -> 10% -> 50% -> 100% monotonic expansion without bucket drift) via deterministic FNV-1a64 + SplitMix64 sticky bucketing, hierarchical targeting rules with strict precedence, prerequisite DAG cycle detection (`CyclicPrerequisite`), millisecond-level global/tenant/hub-wide emergency kill-switches (`emergencyKillFlag`/`emergencyKillAll`), exposure & Markdown ops reporting, and `"FFL1"` Zstd cold archives (**6.98× / -85.67%**), wiring seamlessly with `@cap/agent-prompt-registry`, `@cap/agent-eval-suite` (`Pass@k`), `@cap/agent-telemetry-hub`, SSRF-hardened `@cap/agent-webhook-sink`, and `@cap/agent-audit-trail`.
- **Event-Driven Multi-Tenant Pub/Sub Bus & Replay Path**: `@cap/agent-event-bus` provides an in-process zero-FFI AMQP/NATS wildcard topic broker (`*` single-segment / `#` multi-segment) with strictly isolated per-tenant logs, independent consumer-group cursors (`billing_sink`, `webhook_sink`, `telemetry_sink`), sliding-window `idempotency_key` deduplication, hard per-tenant backpressure guards (`TenantQueueFull`/`TenantMemoryExceeded`), safe minimum-acked log compaction (`compactAcknowledged`), poison-pill DLQ isolation (`nackToDlq` / `replayDeadLetter`), `seekGroupOffset` historical replay, and `"EVB1"` Zstd cold archives (**8.18× / -87.78%**), decoupling `@cap/agent-cron-scheduler`, `@cap/agent-billing-ledger`, SSRF-hardened `@cap/agent-webhook-sink`, `@cap/agent-telemetry-hub`, and `@cap/agent-audit-trail`.
- **Multi-Region Data-Residency Compliance & Cascading LLM Model Routing Path**: `@cap/agent-model-router` enforces per-tenant `DataResidency` bitmask compliance (`EU` GDPR / `US` / `CN` / `APAC` / `Local` — strictly fail-closed returning `NoQualifiedModel` rather than leaking across borders even during outages), capability bitmask filtering (`CAP_TOOL_CALL | CAP_JSON_SCHEMA | CAP_REASONING | CAP_VISION | CAP_PROMPT_CACHE`), multi-objective routing strategies (`BalancedPareto`, `CheapestQualified`, `LowestLatency`, `HighestQuality`), ordered cascading fallback chains, EMA latency tracking, 3-state circuit breakers (`Healthy`/`Degraded`/`CircuitOpen` with cooldown recovery), and `"MRT1"` Zstd cold archives (**6.06× / -83.52%**), integrating seamlessly with `@cap/agent-feature-flags`, `@cap/agent-rate-shield`, `@cap/agent-billing-ledger`, `@cap/agent-telemetry-hub`, and `@cap/agent-audit-trail`.
- **Zero-Trust RBAC/ABAC & Least-Privilege Agent Delegation Path**: `@cap/agent-rbac-policy` enforces multi-tenant hierarchical RBAC (`Owner > Admin > Dev > Viewer` with DFS `CyclicRoleInheritance` guard), ABAC `PolicyCondition` evaluation with `ExplicitDeny` overriding `Allow` (e.g., `off_hours == "true"`) and explainable `DecisionTrace`, time-bounded least-privilege agent delegation (`issueDelegatedGrant`/`verifyDelegatedAction` preventing escalation via `PrivilegeEscalationDenied`, clamping sub-delegation TTL/depth, and cascading instant revocation via `revokeDelegatedGrant` -> `DeniedGrantRevoked`), and `"RBP1"` Zstd cold archives (**5.12× / -80.47%**), integrating seamlessly with `@cap/agent-approval-gate`, `@cap/agent-secrets-broker`, `@cap/agent-mcp-hub`, `@cap/agent-guardrail-kit`, `@cap/agent-audit-trail`, and `@cap/agent-memory-sync`.
- **Durable Execution & Strict LIFO Saga Workflow Path**: `@cap/agent-state-machine` powers crash-resumable multi-tenant long-running Agent workflows with deterministic step memoization (`beginStep` returning `ReplayedHit` on restart with 0ms zero-duplicate side effects and `StepInputMismatch` determinism guard), strict LIFO Saga compensating transactions (`registerCompensation` -> `beginSagaRollback` -> `completeCompensation` enforcing `CompensationOrderViolation` and bounded retries to `Compensated`/`CompensationFailed`), external signal suspension/delivery with early-arrival FIFO buffering (`awaitSignal`/`deliverSignal`), durable timer batch wakeup (`awaitTimer`/`wakeDueTimers`), `max_steps` runaway-loop protection, Markdown diagnostics, and `"STM1"` Zstd cold archives (**5.84× / -82.88%**), orchestrating `@cap/agent-billing-ledger`, `@cap/agent-approval-gate`, `@cap/agent-event-bus`, `@cap/agent-cron-scheduler`, `@cap/agent-audit-trail`, and `@cap/agent-memory-sync`.
- **Bi-Temporal Knowledge Graph & Hybrid GraphRAG Path**: `@cap/agent-memory-graph` adds multi-tenant bi-temporal entity/relation episodic memory (`valid_from_ms`/`valid_until_ms` + `recorded_at_ms`), automatic functional fact conflict supersession (`assertFunctionalFact` closing prior `valid_until_ms` and writing `superseded_by_edge_id` lineage for `as_of_ms` time-travel queries), cycle-safe multi-hop BFS neighborhood traversal (`traverseNeighborhood`), shortest-path reasoning (`findShortestPath`), token-budgeted `renderSubgraphContext` LLM prompt rendering, and `"MGR1"` Zstd cold archives (**13.5× / -92.6%**), integrating seamlessly with `@cap/agent-doc-chunker`, `@cap/agent-rag-index`, `@cap/agent-context-router`, `@cap/agent-session-replay`, `@cap/agent-audit-trail`, and `@cap/agent-memory-sync`.
- **Observability, Replay, Billing, Artifacts & Hibernation Path**: `@cap/agent-artifact-vault` stores binary agent deliverables (code patches, HTML/PDF reports, screenshots, audio, IM attachments) with SHA-256 CAS cross-object dedup, Auto RFC 8878 Zstd compression, out-of-order multipart uploads, byte-range reads, WORM immutability, HMAC-SHA256 pre-signed access tokens & `"AVT1"` cold archives (~3.3% compressed size); `@cap/usage-ledger` meters 128-bit micro-USD costs while `@cap/agent-billing-ledger` powers full SaaS double-entry prepaid accounting, Prompt Cache 90% discount catalogs, pre-authorization Hold/Settle anti-overselling, LowBalance/Overdraft/CreditExhausted webhook alerts, Markdown/JSON invoicing, and `"BLG1"` Zstd ledger archives; `@cap/agent-session-replay` captures deterministic flight trajectories, time-travel cursors, counterfactual forks, offline tool stubs, and DP LCS trajectory diffs (`"SRP1"` Zstd archives) feeding directly into `@cap/agent-eval-suite` `Pass@k` regression gates; `@cap/agent-telemetry-hub` tracks OTLP spans and exact P50/P95/P99 SLAs, dispatching Critical alerts through SSRF-hardened `@cap/agent-webhook-sink`; `@cap/agent-audit-trail` seals every security event into a tamper-evident SHA-256 hash chain; `@cap/agent-memory-sync` compresses idle tenant state from Hot RAM to Warm Zstd and Cold `"AMS1"` frames.

---

## 3. Complete Package Inventory & Code Scale (40 Packages)

All line counts below are measured directly from `packages/@cap/*/src/index.cp` and `cap/test/testCap*.cp` via `wc -l`.

### 3.0 Top Facade Layer: Unified SDK & Starter Kit (2,309 LOC)

| Package | LOC | Positioning | Core Capabilities | Zstd Archive Magic & Measured Ratio | Unit Test Suite |
| :--- | :---: | :--- | :--- | :--- | :--- |
| `@cap/agent-sdk` | 2,309 | Multi-tenant AI Agent Platform unified facade SDK & starter kit | Single-import `AgentPlatformRuntime` orchestrating 8 core engines (`channel-router`, `guardrail-kit`, `tenant-quota`, `billing-ledger`, `rate-shield`, `tool-cache`, `audit-trail`, `memory-sync`), one-call `provisionTenant`, 9-step zero-trust `executeAgentTurn` (PII mask/unmask, Singleflight tool cache, exact micro-USD settle, SHA-256 audit), unified `hibernateTenant`/`restoreTenant` & `renderPlatformHealthMarkdown` | `"SDK1"` (40B dual FNV-1a64 self-verifying unified bundle encapsulating `"CHR1"`+`"BLG1"`+`"RSH1"`+`"TLC1"`+`"AUD1"`+`"GRD1"`+`"QTA1"`+`SdkMeta`, single-bit tamper check) | `cap/test/testCapAgentSdk.cp` (560 LOC, **4/4 PASS**, 0B leaked) |

### 3.1 Layer 1: Ingress, Omnichannel Routing, Event Bus, Scheduling & Webhooks (14,042 LOC)

| Package | LOC | Positioning | Core Capabilities | Zstd Archive Magic & Measured Ratio | Unit Test Suite |
| :--- | :---: | :--- | :--- | :--- | :--- |
| `@cap/agent-event-bus` | 2,945 | Multi-tenant event-driven pub/sub bus, consumer-group cursor & backpressure replay engine | AMQP/NATS wildcard topic matching (`*` single-segment / `#` multi-segment) & strict topic validation, strictly isolated per-tenant append-only logs, independent consumer-group cursors (`subscribeGroup`/`pollGroup`/`ackGroup`/`seekGroupOffset`), sliding-window `idempotency_key` dedup, hard per-tenant backpressure guards (`TenantQueueFull`/`TenantMemoryExceeded`), safe minimum-acked `compactAcknowledged` log reclamation, poison-pill DLQ (`nackToDlq`/`listDeadLetters`/`replayDeadLetter`) & Markdown ops report | `"EVB1"`: **8.18×** (**-87.78%** size reduction, 36B dual FNV-1a64 single-bit tamper check, full & single-tenant cold restore) | `cap/test/testCapAgentEventBus.cp` (569 LOC, 5/5 PASS) |
| `@cap/agent-gateway` | 919 | Multi-tenant channel ingress & sticky router | UTF-8 safe channel chunking (Slack/Discord/Telegram), constant-time HMAC-SHA256 & Slack v0 signing, per-tenant token bucket, idempotency ring, sticky Actor routing, offline Zstd DLQ | Zstd DLQ (`cap:pack`): **12.44x** unit (11,888B -> 956B), **20.22x** E2E | `cap/test/testCapAgentGateway.cp` (506 LOC, 5/5 PASS) |
| `@cap/agent-channel-router` | 3,392 | Multi-tenant omnichannel IM/Web gateway router & session binding engine | 7-channel normalization (Telegram/Discord/Slack/WhatsApp/WebChat/Email/Webhook), zero-alloc slash commands (`/new`/`/reset`/`/model`/`/stop`/`/status`/`@bot`), DM Pairing codes & allowlist/denylist isolation, sliding-window dedup, sticky session routing & rotation, UTF-8 + Markdown ``` fence-aware smart chunking (Discord 2000B / Telegram 4096B), chunked outbound queue, exponential backoff retry & DLQ replay | `"CHR1"`: **5.33x** (**-81.25%** size reduction, dual FNV-1a64 single-bit tamper check) | `cap/test/testCapAgentChannelRouter.cp` (706 LOC, 5/5 PASS) |
| `@cap/agent-cron-scheduler` | 3,355 | Multi-tenant proactive heartbeat, 5-field POSIX Cron wakeup & anti-thundering-herd engine | Howard Hinnant O(1) Gregorian calendar (leap-year Feb 29, per-job `tz_offset_minutes`), full 5-field POSIX Cron & `@hourly`/`@daily`/`@weekly`/`@monthly`/`@yearly` macros, FNV-1a64 + SplitMix64 deterministic jitter, `Cron`/`Interval`/`OneShot` jobs, `Skip`/`CoalesceOne`/`FireAll` misfire policies, exclusive run leases & `reclaimExpiredLeases`, exponential backoff, `CircuitOpen` breaker & DLQ replay | `"CRN1"`: **19.5x** (**-94.87%** size reduction, dual FNV-1a64 single-bit tamper check) | `cap/test/testCapAgentCronScheduler.cp` (686 LOC, 5/5 PASS) |
| `@cap/agent-scheduler` | 1,160 | Multi-tenant Cron & heartbeat scheduler | 16B bitmask Cron parser, FNV-1a deterministic anti-thundering-herd jitter, missed-window coalescing, Interval/OneShot jobs, zero-RAM sleep checkpoints | `"CPS1"`: **15.86x** unit (60 jobs: 13,928B -> 878B), **8.32x** E2E | `cap/test/testCapAgentScheduler.cp` (356 LOC, 5/5 PASS) |
| `@cap/agent-webhook-sink` | 2,271 | SSRF-hardened outbound webhook delivery engine | Pure-CP SSRF URL guard (blocks private CIDRs, `169.254.169.254` cloud metadata, obfuscated IPs, IPv6-mapped IPv4), HMAC-SHA256 replay-proof signing, wildcard event fan-out, exponential backoff, circuit breaker & DLQ replay | `"WHK1"`: **16.45x** (40 DLQ items, **-93.92%** size) | `cap/test/testCapAgentWebhookSink.cp` (540 LOC, 5/5 PASS) |

### 3.2 Layer 2: Security, Zero-Trust, Compliance & Model Routing (23,725 LOC)

| Package | LOC | Positioning | Core Capabilities | Zstd Archive Magic & Measured Ratio | Unit Test Suite |
| :--- | :---: | :--- | :--- | :--- | :--- |
| `@cap/agent-rbac-policy` | 3,926 | Multi-tenant hierarchical RBAC/ABAC policy engine & least-privilege agent delegation hub | Multi-tenant hierarchical RBAC (`Owner > Admin > Dev > Viewer`) with wildcard permission matching, DFS `CyclicRoleInheritance` guard & strict cross-tenant isolation (`DeniedCrossTenant`), ABAC `PolicyCondition` evaluation (`Subject`/`Resource`/`Environment` scopes, `ExplicitDeny` overriding `Allow`) with explainable `DecisionTrace`, time-bounded least-privilege agent delegation (`issueDelegatedGrant`/`verifyDelegatedAction` enforcing `PrivilegeEscalationDenied`, sub-delegation depth/TTL clamping & cascading `revokeDelegatedGrant` -> `DeniedGrantRevoked`), effective permission resolution & Markdown ops report | `"RBP1"`: **5.12×** (**-80.47%** size reduction, 36B dual FNV-1a64 single-bit tamper check, full & single-tenant privacy-isolated cold restore) | `cap/test/testCapAgentRbacPolicy.cp` (789 LOC, 5/5 PASS) |
| `@cap/agent-model-router` | 2,487 | Multi-tenant multi-region data-residency compliant LLM router & cascading fallback engine | Multi-region `DataResidency` bitmask compliance (`US`/`EU`/`CN`/`APAC`/`Local` fail-closed `NoQualifiedModel` enforcement), 8-bit capability mask filtering (`CAP_TOOL_CALL`/`CAP_JSON_SCHEMA`/`CAP_REASONING`/`CAP_VISION`/`CAP_PROMPT_CACHE`), 4 strategies (`BalancedPareto`/`CheapestQualified`/`LowestLatency`/`HighestQuality`) with customizable `ParetoWeights`, ordered cascading fallback plans (`routeAndPlanFallback`) with full `ExclusionReason` auditability, EMA latency tracking (`recordOutcome`), 3-state circuit breaker (`Healthy`/`Degraded`/`CircuitOpen` + cooldown), per-tenant allow/block lists & Markdown ops report | `"MRT1"`: **6.06×** (**-83.52%** size reduction, 36B dual FNV-1a64 single-bit tamper check, full & single-tenant cold restore) | `cap/test/testCapAgentModelRouter.cp` (792 LOC, 5/5 PASS) |
| `@cap/agent-schema-guard` | 3,842 | Multi-tenant LLM structured-output auto-repair, recursive JSON Schema validator & self-healing retry engine | Deterministic dirty LLM JSON extraction & auto-repair (Markdown fences, leading/trailing chatter, trailing commas, single quotes, unquoted keys, comments, Python literals, streamed truncation auto-closing `}`/`]` with strict RFC 8259 re-validation), recursive JSON Schema validator (`type`/unions, `required`/`properties`/`additionalProperties: false`, `enum`, UTF-8 codepoint `minLength`/`maxLength`, `minimum`/`maximum`, `minItems`/`maxItems`), exact JSONPath violation diagnostics (`$.steps[1].action`) & `renderRepairPrompt` single-turn recovery prompt generator, multi-tenant versioned `SchemaGuardHub` (`Strict` vs `AutoRepair`) & Markdown telemetry report | `"SCG1"`: **10.78×** (**-90.73%** size reduction, 36B dual FNV-1a64 single-bit tamper check, full & per-tenant cold restore) | `cap/test/testCapAgentSchemaGuard.cp` (506 LOC, 5/5 PASS) |
| `@cap/agent-approval-gate` | 3,345 | Multi-tenant human-in-the-loop approval gate & Quorum sign-off workflow engine | Linear-time O(N+M) wildcard policy router (`AutoAllow`/`AutoDeny`/`RequireApproval` with deterministic safety precedence), M-of-N Quorum voting (`SelfApprovalForbidden`, `ApproverNotAuthorized`, `DuplicateVote`, single-veto rejection), constant-time one-time execution grant verification (`apg_grant_<32hex>` with `PayloadHashMismatch` & `GrantAlreadyConsumed` anti-replay), timeout expiry sweeper & IM/WebChat Markdown approval card renderer | `"APG1"`: **8.39x** (**-88.1%** size reduction, dual FNV-1a64 single-bit tamper check, 0B wait-state hibernation) | `cap/test/testCapAgentApprovalGate.cp` (721 LOC, 5/5 PASS) |
| `@cap/agent-guardrail-kit` | 1,771 | Multi-tenant LLM input/output safety guardrail | 26 zero-FFI prompt-injection/jailbreak rules with risk scoring, reversible `PiiMaskSession` (Luhn cards, emails, phones, IPv4, one-way API keys, `secureZero` wipe), output DLP & system-prompt canary leak defense | `"GRD1"`: **-62.76%** policy & telemetry archive reduction | `cap/test/testCapAgentGuardrailKit.cp` (424 LOC, 5/5 PASS) |
| `@cap/agent-rate-shield` | 2,526 | Multi-tenant LLM rate-limit shield & anti-429 failover router | Dual-dimension u128 fixed-point RPM/TPM limiter with pre-reserve & exact reconcile, BYOK/shared weighted multi-key failover, zero-FFI `Retry-After` / `x-ratelimit-*` compound duration parser & bucket calibration, AIMD concurrency control, 3-state circuit breaker & sliding-window retry budget | `"RSH1"`: **-94.71%** full-state archive reduction (unit) | `cap/test/testCapAgentRateShield.cp` (656 LOC, 5/5 PASS) |
| `@cap/agent-secrets-broker` | 1,810 | Zero-trust secrets envelope & capability token broker | HKDF-SHA256 per-tenant DEK derivation, ChaCha20-Poly1305 AEAD envelope encryption (`AAD = tenant:name:vN`), zero-downtime dual-version rotation, short-lived least-privilege HMAC-SHA256 tokens, O(1) tenant-epoch revocation | `"SEC1"`: 36B header dual FNV-1a ciphertext-only Zstd vault (zero plaintext bytes) | `cap/test/testCapAgentSecretsBroker.cp` (532 LOC, 5/5 PASS) |
| `@cap/oauth-vault` | 1,355 | Multi-tenant OAuth2 PKCE & encrypted token vault | RFC 3986 percent encoding, S256 PKCE generation, provider presets, per-tenant HKDF-SHA256 + ChaCha20-Poly1305 encrypted token store with strict cross-tenant isolation | Encrypted in-memory vault (pairs with `"AMS1"` for cold hibernation) | `cap/test/testCapOAuthVault.cp` (420 LOC, PASS) |
| `@cap/agent-egress-relay` | 983 | Multi-tenant BYO-Edge anti-ban LLM egress relay | ChaCha20-Poly1305 AEAD `"CRLY"` tunnel framing with replay protection, strict per-tenant edge isolation, EWMA latency scoring, 3-strike circuit breaker & failover chain | `"CRLY"` tunnel frame + `"CRA1"` audit Zstd: **3.85x** unit, **4.35x** E2E | `cap/test/testCapAgentEgressRelay.cp` (375 LOC, 5/5 PASS) |
| `@cap/agent-audit-trail` | 1,680 | Tamper-evident SHA-256 audit chain & auto-redactor | Per-tenant independent SHA-256 hash chain with `TamperDetected` verification, automatic secret redaction (`sk-`/`Bearer`/`ghp_`/`AKIA`), multi-dimensional query & NDJSON export | `"AUD1"`: **4.65x** (100 events, **-78.5%** size) | `cap/test/testCapAgentAuditTrail.cp` (521 LOC, 5/5 PASS) |

### 3.3 Layer 3: Cost, Billing, Artifact Vault, Tool Cache, Tiered Memory, Knowledge Graph, Doc Chunker & Hybrid RAG (22,605 LOC)

| Package | LOC | Positioning | Core Capabilities | Zstd Archive Magic & Measured Ratio | Unit Test Suite |
| :--- | :---: | :--- | :--- | :--- | :--- |
| `@cap/agent-memory-graph` | 3,086 | Multi-tenant bi-temporal knowledge graph, episodic memory & GraphRAG reasoning engine | Strict multi-tenant entity/relation CRUD & cascade removal, `assertFunctionalFact` automatic conflict supersession (`valid_until_ms` closure + `superseded_by_edge_id` lineage) & `as_of_ms` time-travel slice queries (`listEntityEdges`/`getFactHistory`), cycle-safe multi-hop BFS `traverseNeighborhood`, `findShortestPath` across time slices, compact token-budgeted `renderSubgraphContext` LLM prompt renderer & Markdown operations report | `"MGR1"`: **13.5×** (**-92.6%** size reduction, 36B dual FNV-1a64 single-bit tamper check, full & single-tenant privacy-isolated cold restore) | `cap/test/testCapAgentMemoryGraph.cp` (694 LOC, 5/5 PASS) |
| `@cap/agent-doc-chunker` | 3,066 | Multi-tenant CapRead structured document chunker, incremental diff & anti-hallucination citation anchor engine | 4 format-aware chunkers (`Markdown` 6-level ATX breadcrumbs + atomic fenced code/tables, `Code` symbol & exact `line_start..line_end`, `Prose` UTF-8 CJK/Emoji-safe sliding overlap, `JsonLines` strict record boundaries), FNV-1a64 + SHA-256 `diffDocumentChunks` incremental dedup (80–95% embedding compute saved), `verifyCitationQuote` / `verifyCitationQuoteWithHeading` anti-hallucination verifier (`QuoteNotFound`/`HeadingPathMismatch`/`HashMismatch`) & Markdown operational report | `"DCK1"`: **8.65×** (**-88.44%** size reduction, 36B dual FNV-1a64 single-bit tamper check, full & per-tenant cold restore) | `cap/test/testCapAgentDocChunker.cp` (591 LOC, 5/5 PASS) |
| `@cap/agent-artifact-vault` | 2,594 | Multi-tenant SHA-256 CAS artifact vault, multipart uploader, byte-range reader & pre-signed token engine | 64-char SHA-256 CAS cross-object/cross-tenant dedup with ref-counted blobs, Auto RFC 8878 Zstd compression (keeps incompressible media `Raw`), hard tenant byte/object quotas (`TenantQuotaExceeded`), WORM `immutable` protection (`ArtifactImmutable`), TTL expiry sweep & explicit zero-refcount `gcUnreferencedBlobs`, out-of-order multipart upload (`beginMultipart`/`uploadPart`/`completeMultipart`/`abortMultipart`), zero-whole-alloc `Raw` & `Zstd` `readRange`, constant-time HMAC-SHA256 pre-signed tokens with `secureZero` key rotation & Markdown diagnostic report | `"AVT1"`: **~30x** (**~3.3%** of raw size, **-96.7%** reduction, dual FNV-1a64 single-bit tamper check) | `cap/test/testCapAgentArtifactVault.cp` (688 LOC, 5/5 PASS) |
| `@cap/agent-tool-cache` | 3,408 | Multi-tenant deterministic tool-call cache, Singleflight coalescer & hard byte-budget LRU engine | Whitespace-insensitive JSON canonical keys (`TenantPrivate` strict isolation vs `GlobalReadOnly` cross-tenant share), exact byte-budget LRU eviction (`EntryTooLarge`, per-tenant & global caps), TTL + SWR `StaleHit` (`needs_background_refresh`), short-TTL `NegativeHit` 404-storm shield, bulk `invalidateTag`/`invalidateTool`/`invalidateTenant`, Singleflight `beginInFlight`/`completeInFlight`/`failInFlight` N-to-1 coalescing & Markdown diagnostic report | `"TLC1"`: **5.55x** (**-81.98%** size reduction, dual FNV-1a64 single-bit tamper check, skips expired entries on cold restore) | `cap/test/testCapAgentToolCache.cp` (758 LOC, 5/5 PASS) |
| `@cap/agent-memory-sync` | 1,907 | Cross-platform Hot/Warm/Cold Zstd tiered memory pool | Application-layer RFC 8878 Zstd tiering across Linux/macOS/Windows, priority-aware LRU watermark eviction, transparent read hydration, dual-checksum cold archive frames | `"AMS1"`: **5.75x** composite ratio (1,000 sessions: 2.61 MiB -> 470.25 KiB, **82.43%–95.67%** RAM saved) | `cap/test/testCapAgentMemorySync.cp` (475 LOC, 5/5 PASS) |
| `@cap/agent-context-router` | 1,736 | Prefix/semantic cache & adaptive context compactor | SHA-256 Prefix Cache alignment & drift detection, `(tenant_id, model_id)`-isolated exact + 3-gram Jaccard semantic cache with TTL/LRU, head/tail tool-output truncation compactor | `"CTX1"`: **11.1x** (20 cache entries, **-91.01%** size) | `cap/test/testCapAgentContextRouter.cp` (611 LOC, 5/5 PASS) |
| `@cap/agent-rag-index` | 1,941 | Zero-DB multi-tenant hybrid RAG retrieval engine | UTF-8 safe chunking, Okapi BM25 lexical index, Int8 symmetric quantized vectors (**4x** RAM compression, cosine error `< 0.02`), RRF hybrid fusion, locked global read-only knowledge pool | `"RAG1"`: **6.37x** (24 docs + 64-dim vectors, **-84.29%** size) | `cap/test/testCapAgentRagIndex.cp` (554 LOC, 5/5 PASS) |
| `@cap/usage-ledger` | 1,368 | 128-bit micro-USD token metering & budget circuit breaker | Overflow-safe 128-bit micro-USD arithmetic, per-tenant & per-model rollups, sliding-window/monthly quota enforcement, RFC 4180 CSV & JSON invoice export | Zstd `exportZstdSnapshot` (XXH64): **>= 5.00x** verified on structured ledger telemetry | `cap/test/testCapUsageLedger.cp` (393 LOC, PASS) |
| `@cap/agent-billing-ledger` | 3,499 | Commercial SaaS double-entry micro-USD billing ledger & invoicing engine | Exact 64-bit integer micro-USD metering (`i128` half-up rounding), Prompt Cache 90% discount `PricingCatalog`, idempotent `topUp`/`holdEstimate`/`settleHold`/`releaseHold`/`refund`, `LowBalance`/`OverdraftActive`/`CreditExhausted` alerts, FNV-1a64 tamper-evident chain, period `BillingStatement` + Markdown/RFC 8259 JSON invoices | `"BLG1"`: **6.02x** (**-83.4%** size reduction, dual FNV-1a64 single-bit tamper check) | `cap/test/testCapAgentBillingLedger.cp` (675 LOC, 5/5 PASS) |

### 3.4 Layer 4: Orchestration, Durable Workflows, Coding, Browser-Use & Platform Governance (34,335 LOC)

| Package | LOC | Positioning | Core Capabilities | Zstd Archive Magic & Measured Ratio | Unit Test Suite |
| :--- | :---: | :--- | :--- | :--- | :--- |
| `@cap/agent-state-machine` | 3,506 | Multi-tenant durable execution state machine, Saga compensation & signal/timer workflow engine | Idempotent multi-tenant workflow lifecycle (`startWorkflow`/`completeWorkflow`/`cancelWorkflow`), deterministic step memoization (`beginStep`/`completeStep`/`failStep` returning `ReplayedHit` on crash recovery with `StepInputMismatch` determinism check), strict LIFO Saga compensating transactions (`registerCompensation`/`beginSagaRollback`/`completeCompensation`/`failCompensation` with `CompensationOrderViolation` enforcement & bounded retry), external signal suspension/delivery with early-arrival FIFO buffering (`awaitSignal`/`deliverSignal`), durable timer suspension & batch wakeup (`awaitTimer`/`wakeDueTimers`), `max_steps` runaway-loop protection & Markdown operations report | `"STM1"`: **5.84×** (**-82.88%** size reduction, 36B dual FNV-1a64 single-bit tamper check, full & single-tenant privacy-isolated cold restore) | `cap/test/testCapAgentStateMachine.cp` (699 LOC, 5/5 PASS) |
| `@cap/agent-feature-flags` | 3,206 | Multi-tenant feature flags, monotonic canary rollout, A/B experimentation & millisecond kill-switch engine | Deterministic FNV-1a64 + SplitMix64 sticky bucketing (50/30/20 & 1%->10%->50%->100% monotonic zero-drift rollout), strict precedence evaluation (`KillSwitchGlobal > KillSwitchTenant > FlagDisabled > Denylist > TenantOverride > TargetingRule > PercentageRollout > DefaultFallback`), prerequisite flag DAG & DFS `CyclicPrerequisite` guard, millisecond global/tenant/hub-wide `emergencyKillFlag`/`restoreFlag`/`emergencyKillAll`, exposure audit log & Markdown ops report | `"FFL1"`: **6.98×** (**-85.67%** size reduction, 36B dual FNV-1a64 single-bit tamper check, full & single-tenant cold restore) | `cap/test/testCapAgentFeatureFlags.cp` (745 LOC, 5/5 PASS) |
| `@cap/agent-browser-kit` | 3,856 | Multi-tenant CapSurf Browser-Use DOM/AX compressor, zero-trust action policy & session hub | Extreme DOM/AX tree compression (`[1] <button>`, >=85% token reduction, visibility propagation stripping `display:none`/`aria-hidden`/`hidden` indirect prompt directives), zero-trust URL SSRF/scheme guard (`169.254.169.254`, `[::ffff:169.254.169.254]`, `file://`, `javascript:`, wildcard domain allow/denylists), sensitive form field (`password`/`cvv`/`ssn`/`credit-card`) protection, `ActionLoopDetected` & `ActionBudgetExceeded` guards, multi-tab & forward/back history state machine, `resolveElementRef(ref_id)` lookup & Markdown operational report | `"BRK1"`: **17.05×** (**-94.14%** size reduction, 36B dual FNV-1a64 single-bit tamper check, 0B browser-session hibernation) | `cap/test/testCapAgentBrowserKit.cp` (748 LOC, 5/5 PASS) |
| `@cap/agent-handoff-bus` | 4,261 | Multi-tenant AI Agent swarm handoff bus, CAS shared blackboard & weighted consensus voting engine | Capability directory & load/weight-aware routing, cycle-safe hop chains (`HandoffCycleDetected`, `MaxHopsExceeded`), lease lifecycle & timeout reclamation (`reclaimExpiredHandoffs`), optimistic-CAS `(tenant_id, namespace, key)` blackboard (`VersionConflict`, TTL sweep & FNV-1a64 history log), `Majority`/`SuperMajority`/`Unanimous`/`WeightedQuorum` voting with deadlock early-stop & swarm Markdown summary renderer | `"HNB1"`: **5.10x** (**-80.4%** size reduction, dual FNV-1a64 single-bit tamper check, 0B swarm hibernation) | `cap/test/testCapAgentHandoffBus.cp` (686 LOC, 5/5 PASS) |
| `@cap/harness-orchestrator` | 1,972 | Multi-tenant DAG/Critique/Verify orchestration engine | DAG topology & live cycle detection, parallel Fan-Out dispatch, Critique review loop with HITL auto-escalation, hard step/token/cost budget circuit breakers, crash-resumable checkpoints | `"HRN1"`: **4.90x** (**-79.6%** size) | `cap/test/testCapHarnessOrchestrator.cp` (780 LOC, 5/5 PASS) |
| `@cap/code-workspace` | 1,784 | Multi-tenant coding agent workspace & RepoMap engine | `TenantPathJail` traversal & sensitive-file defense, per-tenant file/byte quotas, Unified Diff & `SEARCH-REPLACE` atomic rollback patching, zero-FFI multi-language RepoMap extraction | `"CWK1"`: **6.56x** unit, **6.12x** E2E | `cap/test/testCapCodeWorkspace.cp` (492 LOC, 5/5 PASS) |
| `@cap/code-session` | 1,745 | Multi-tenant session tree, LSP cache & model router | Tree-structured conversation `fork`/`rewind` with token-budget pruning, content-hash invalidated LSP diagnostic cache, multi-provider model router with 3-strike circuit breaker | `"CSN1"`: **5.43x** unit, **4.29x** E2E | `cap/test/testCapCodeSession.cp` (593 LOC, 5/5 PASS) |
| `@cap/agent-mcp-hub` | 2,235 | Multi-tenant MCP tool governance & schema hub | Global read-only MCP schema pool (zero-copy sharing for 1,000+ tenants), 3-tier risk/HITL/rate-limit authorization gate, JSON-RPC 2.0 `tools/list` & `tools/call` codec | `"MCP1"`: **14.59x** (**-93.15%** size) | `cap/test/testCapAgentMcpHub.cp` (591 LOC, 5/5 PASS) |
| `@cap/agent-prompt-registry` | 1,748 | Versioned prompt registry & deterministic A/B engine | Global read-only base pool, tenant immutable SHA-256 version chain & rollback, injection-safe delimited variable interpolation, FNV-1a deterministic A/B bucketing & stats | `"PRM1"`: **3.13x** | `cap/test/testCapAgentPromptRegistry.cp` (378 LOC, 5/5 PASS) |
| `@cap/agent-skill-sandbox` | 1,530 | Multi-tenant skill plugin capability sandbox | Global read-only skill catalog, least-privilege permission intersection & wildcard domain allowlist, Kahn deterministic topological dependency resolver & cycle detection | `"SKL1"`: **6.34x** (**-84.2%** size) | `cap/test/testCapAgentSkillSandbox.cp` (532 LOC, 5/5 PASS) |
| `@cap/agent-eval-suite` | 2,158 | Multi-tenant Agent eval & Pass@k release gate | Global/tenant benchmark suites, 6 deterministic assertion kinds + tool-sequence matching, log-space unbiased `Pass@k` estimator, `Pass`/`Warn`/`BlockRelease` regression gate, Markdown scorecard | `"EVL1"`: **8.30x** (90 trials, **-87.95%** size) | `cap/test/testCapAgentEvalSuite.cp` (800 LOC, 5/5 PASS) |
| `@cap/agent-session-replay` | 3,022 | Multi-tenant deterministic flight recorder, time-travel debugger & trajectory diff engine | 9 typed execution event kinds with chained FNV-1a64 integrity hashes, `ReplayCursor` time-travel (`seekTo`/`stepBackward`/`snapshotState`), `forkFromStep` counterfactual branching, `DeterministicStub` (`Strict`/`RelaxedByName`) zero-network tool replay, DP LCS `diffTrajectories` & Markdown report renderer | `"SRP1"`: **-84.0%** flight archive reduction (**84.1%** in E2E: 6,213B -> 987B) | `cap/test/testCapAgentSessionReplay.cp` (658 LOC, 5/5 PASS) |
| `@cap/agent-telemetry-hub` | 1,809 | Multi-tenant OTLP trace, SLA & alerting engine | Bounded ring distributed Trace/Span trees, pure-CP in-place heapsort exact P50/P95/P99 percentiles, global/tenant SLA alert rules, OTLP/JSON export | `"TEL1"`: **-82.24%** (100 spans) | `cap/test/testCapAgentTelemetryHub.cp` (653 LOC, 5/5 PASS) |
| `@cap/agent-tenant-quota` | 1,503 | Multi-tenant 5-dimensional hard quota admission gate | Concurrent run leases with zombie reaper, 60s RPM sliding window, hot/warm memory & storage quotas, UTC daily budget reset, cluster overload `Enterprise > Pro > Free` shedding | `"QTA1"`: **7.03x** (50 tenants, **-85.78%** size) | `cap/test/testCapAgentTenantQuota.cp` (494 LOC, 5/5 PASS) |

**Totals**: **40 packages** | **97,016 LOC** production source | **23,947 LOC** unit tests | **100% Pure CP, Zero FFI, Zero GC**.

---

## 4. End-to-End Zero-Leak E2E Integration Matrix

Every E2E suite below binds 4–10 `@cap/*` packages together inside a **single `std.heap.DebugAllocator(.{})`** instance and strictly asserts `gpa.deinit() == .ok` (**0 bytes leaked**), including cross-instance Zstd hibernation and lossless restore.

### 4.1 The 28 Core Platform & Capstone E2E Acceptance Suites

| # | E2E Suite & LOC | Integrated Packages | Verified End-to-End Closed Loop | Verified Result & Command |
| :-: | :--- | :--- | :--- | :--- |
| **1** | `testCapMultiTenantAgentE2E.cp` (911 LOC) | `agent-gateway`, `oauth-vault`, `agent-egress-relay`, `agent-scheduler`, `usage-ledger` | Inbound HMAC/rate-limit/DLQ -> OAuth tenant isolation -> BYO-Edge `"CRLY"` tunnel & 3-strike failover -> Cron heartbeat & Zstd sleep -> Token billing & budget cutoff (DLQ **20.22x**, Audit **4.35x**, Scheduler **8.32x**) | **4/4 PASS** (1,030ms, **0B leaked**) `cap test -m cap/test/testCapMultiTenantAgentE2E.cp` |
| **2** | `testCapAgentGovernanceE2E.cp` (783 LOC) | `agent-mcp-hub`, `agent-audit-trail`, `harness-orchestrator`, `agent-memory-sync`, `usage-ledger` | 3-tier MCP risk/HITL gate -> Auto-redacted SHA-256 audit chain -> Budget/HITL linkage -> `"MCP1"`/`"AUD1"`/`"AMS1"` cross-instance hibernation & tamper verification | **3/3 PASS** (1,116ms, **0B leaked**) `cap test -m cap/test/testCapAgentGovernanceE2E.cp` |
| **3** | `testCapAgentPlatformReleaseGateE2E.cp` (1,024 LOC) | `agent-eval-suite`, `agent-prompt-registry`, `agent-audit-trail`, `agent-memory-sync` | Online Canary `Pass@k` evaluation -> `BlockRelease` verdict triggers automatic prompt rollback -> Redacted SHA-256 audit -> `"EVL1"`/`"PRM1"`/`"AUD1"` cross-instance restore | **3/3 PASS** (1,326ms, **0B leaked**) `cap test -m cap/test/testCapAgentPlatformReleaseGateE2E.cp` |
| **4** | `testCapAgentCostOptimizationE2E.cp` (696 LOC) | `agent-context-router`, `usage-ledger`, `agent-memory-sync`, `agent-audit-trail` | Long-context tool truncation -> Prefix Cache alignment -> Exact & 3-gram semantic cache cost savings -> Tenant isolation -> `"CTX1"`/`"AUD1"` hibernation & continued cache hits | **3/3 PASS** (1,282ms, **0B leaked**) `cap test -m cap/test/testCapAgentCostOptimizationE2E.cp` |
| **5** | `testCapAgentRagContextE2E.cp` (1,023 LOC) | `agent-rag-index`, `agent-context-router`, `agent-memory-sync`, `agent-audit-trail` | Global read-only + tenant-private BM25/Int8 RRF recall -> Adaptive context compaction -> Prefix/semantic cache hit -> Redacted audit -> `"RAG1"`/`"CTX1"`/`"AUD1"` lossless restore | **3/3 PASS** (2,580ms, **0B leaked**) `cap test -m cap/test/testCapAgentRagContextE2E.cp` |
| **6** | `testCapAgentPlatformTelemetryE2E.cp` (920 LOC) | `agent-telemetry-hub`, `agent-gateway`, `agent-rag-index`, `agent-context-router`, `agent-memory-sync`, `usage-ledger` | Gateway -> RAG -> ContextRouter -> LLM distributed Trace tree reconstruction & OTLP/JSON export -> Exact P50/P95/P99 & `Warning`/`Critical` alerts -> `"TEL1"`/`"AMS1"` wakeup | **3/3 PASS** (1,206ms, **0B leaked**) `cap test -m cap/test/testCapAgentPlatformTelemetryE2E.cp` |
| **7** | `testCapAgentQuotaMemoryTelemetryE2E.cp` (781 LOC) | `agent-tenant-quota`, `agent-memory-sync`, `agent-telemetry-hub`, `agent-audit-trail` | Memory quota rejection -> Zstd Hot->Warm releases **95.67% RAM** -> Admission succeeds -> Cluster overload `Enterprise > Pro > Free` shedding + zombie lease reap -> `"QTA1"`/`"TEL1"`/`"AUD1"` restore | **3/3 PASS** (1,397ms, **0B leaked**) `cap test -m cap/test/testCapAgentQuotaMemoryTelemetryE2E.cp` |
| **8** | `testCapAgentAlertWebhookE2E.cp` (972 LOC) | `agent-telemetry-hub`, `agent-webhook-sink`, `agent-audit-trail`, `agent-memory-sync` | SLA `Critical` alert wildcard fan-out -> HMAC-SHA256 signing & verify -> Cloud metadata (`169.254.169.254`) & IPv6 SSRF interception + audit -> Backoff/circuit breaker/DLQ replay -> `"WHK1"`/`"AUD1"` restore | **3/3 PASS** (1,259ms, **0B leaked**) `cap test -m cap/test/testCapAgentAlertWebhookE2E.cp` |
| **9** | `testCapAgentZeroTrustE2E.cp` (901 LOC) + `testCapAgentGuardrailPipelineE2E.cp` (809 LOC) | `agent-secrets-broker`, `agent-guardrail-kit`, `agent-egress-relay`, `agent-webhook-sink`, `agent-prompt-registry`, `agent-telemetry-hub`, `agent-audit-trail`, `agent-memory-sync` | **Zero-Trust & Guardrail Dual Closed Loops**: (a) Scoped HMAC token unsealing -> `"CRLY"` tunnel + zero-downtime dual-version rotation + O(1) revocation + zero-plaintext `"SEC1"` restore; (b) Reversible PII mask/unmask + one-way API key protection + injection/Canary block + `"GRD1"`/`"AUD1"` restore | **3/3 PASS** (1,224ms) & **3/3 PASS** (1,235ms, **0B leaked**) `cap test -m cap/test/testCapAgentZeroTrustE2E.cp` & `cap test -m cap/test/testCapAgentGuardrailPipelineE2E.cp` |
| **10** | `testCapAgentRateShieldE2E.cp` (920 LOC) | `agent-rate-shield`, `agent-tenant-quota`, `agent-egress-relay`, `agent-telemetry-hub`, `agent-audit-trail`, `agent-memory-sync` | Quota admission -> BYOK/shared multi-key TPM pre-reserve -> `"CRLY"` AEAD egress tunnel -> exact token reconcile & OTLP export; HTTP 429 burst (`Retry-After` + `1m30s`) -> auto-cooldown failover + AIMD contraction + circuit breaker/retry-budget storm guard + redacted SHA-256 audit; `"RSH1"`/`"QTA1"`/`"AUD1"` cold hibernation & lossless wakeup | **3/3 PASS** (1,132ms, **0B leaked**) `cap test -m cap/test/testCapAgentRateShieldE2E.cp` |
| **11** | `testCapAgentReplayEvalE2E.cp` (980 LOC) | `agent-session-replay`, `agent-eval-suite`, `agent-guardrail-kit`, `agent-prompt-registry`, `agent-telemetry-hub`, `agent-memory-sync` | `PromptRegistry` v1 vs v2 + `GuardrailHub` canary interception + `FlightRecorder` -> `diffTrajectories` & `renderDiffMarkdown` -> `EvalSuiteHub` `Pass@k` `BlockRelease` & auto-rollback; `ReplayCursor` (`seekTo`/`stepBackward`) + `forkFromStep` + `DeterministicStub` (`Strict`/`RelaxedByName`) + `TelemetryHub` OTLP/JSON; `"SRP1"` (**84.1%** saved) + `"EVL1"` via `"AMS1"` cold hibernation, cross-tenant isolation & `verifySessionChain` restore | **3/3 PASS** (1,690ms, **0B leaked**) `cap test -m cap/test/testCapAgentReplayEvalE2E.cp` |
| **12** | `testCapAgentCommercialBillingE2E.cp` (1,037 LOC) | `agent-billing-ledger`, `agent-context-router`, `agent-rate-shield`, `agent-tenant-quota`, `agent-webhook-sink`, `agent-audit-trail`, `agent-memory-sync` | Multi-tenant idempotent `topUp` -> `TenantQuotaHub` admission -> `PrefixCachePlanner` 90% cached input discount -> `holdEstimate` + `RateShieldHub.acquire` -> `settleHold` exact micro-USD settlement & cache savings -> `generateStatement` + Markdown/JSON invoice; `LowBalance`/`OverdraftActive`/`CreditExhausted` alerts -> SSRF-safe HMAC-SHA256 `WebhookSinkHub` + SHA-256 `AuditTrailHub` + partial `refund` & ledger chain verify; `"BLG1"` + `"QTA1"` + `"RSH1"` + `"AUD1"` via `"AMS1"` cold hibernation, cross-tenant isolation & single-bit `ChecksumMismatch` tamper check | **3/3 PASS** (1,375ms, **0B leaked**) `cap test -m cap/test/testCapAgentCommercialBillingE2E.cp` |
| **13** | `testCapClawOmnichannelE2E.cp` (1,188 LOC) | `agent-channel-router`, `agent-guardrail-kit`, `agent-billing-ledger`, `agent-rate-shield`, `agent-session-replay`, `agent-audit-trail`, `agent-memory-sync` | Multi-tenant Telegram/Discord inbound -> `Pairing` code issue/redeem & cross-tenant isolation -> `GuardrailHub` reversible PII masking & injection defense -> `holdEstimate` + `RateShieldHub.acquire` -> `FlightRecorder` trajectory -> UTF-8 Chinese + Markdown ``` fence-aware smart chunking (Discord 2000B / Telegram 4096B) -> `enqueueChunkedOutbound` + `pollDueDeliveries` + `ackDelivery` + exact micro-USD `settleHold`; `/reset` session rotation + sliding-window `DuplicateMessage` guard + exponential backoff -> DLQ -> `replayDeadLetter` + SHA-256 `AuditTrailHub` auto-redaction; `"CHR1"` + `"BLG1"` + `"SRP1"` + `"AUD1"` via `"AMS1"` cold hibernation, cross-tenant guard & single-bit `ChecksumMismatch` tamper check | **3/3 PASS** (12,475ms, **0B leaked**) `cap test -m cap/test/testCapClawOmnichannelE2E.cp` |
| **14** | `testCapClawProactiveCronE2E.cp` (1,132 LOC) | `agent-cron-scheduler`, `agent-channel-router`, `agent-billing-ledger`, `agent-rate-shield`, `agent-telemetry-hub`, `agent-audit-trail`, `agent-memory-sync` | Multi-tenant `0 9 * * *` morning briefing registration with deterministic anti-thundering-herd jitter spread -> `pollDueRuns` exclusive leases -> `BillingLedgerHub.holdEstimate` + `RateShieldHub.acquire` -> `ChannelRouterHub.enqueueChunkedOutbound` (Telegram/Discord proactive push) + `pollDueDeliveries`/`ackDelivery` -> `completeRun` + `settleHold` + `TelemetryHub` latency spans & OTLP/JSON export; node offline `CoalesceOne` misfire catch-up + `reclaimExpiredLeases` timeout recovery + consecutive failure `CircuitOpen` DLQ -> `listDeadLetters` + `replayDeadLetter` recovery + SHA-256 `AuditTrailHub` auto-redaction; `"CRN1"` + `"CHR1"` + `"BLG1"` + `"AUD1"` via `"AMS1"` cold hibernation, cross-tenant guard & single-bit `ChecksumMismatch` tamper check | **3/3 PASS** (1,359ms, **0B leaked**) `cap test -m cap/test/testCapClawProactiveCronE2E.cp` |
| **15** | `testCapAgentApprovalPipelineE2E.cp` (1,060 LOC) | `agent-approval-gate`, `agent-channel-router`, `agent-guardrail-kit`, `code-workspace`, `agent-session-replay`, `agent-audit-trail`, `agent-memory-sync` | CapCode high-risk patch/release -> `GuardrailHub` injection scan -> `ApprovalGateHub.evaluateAction` hits `RequireApproval` (2-of-3 Quorum) -> `submitApproval` + `renderTicketCardMarkdown` -> `ChannelRouterHub.enqueueChunkedOutbound` to Slack/Telegram -> blocks `SelfApprovalForbidden`/`ApproverNotAuthorized`/`DuplicateVote`, then 2 authorized approvers sign off -> `consumeExecutionGrant` (enforces `PayloadHashMismatch` & `GrantAlreadyConsumed` anti-replay) -> `CodeWorkspaceHub` PathJail patch + `FlightRecorder` chain; `rm -rf /` `AutoDeny` + single-veto treasury rejection + `expireDueTickets` sweep + `AuditTrailHub` SHA-256 auto-redacted chain; 1/2-quorum wait-state 0B hibernation (`"APG1"` + `"CHR1"` + `"SRP1"` + `"AUD1"` via `"AMS1"`), cross-tenant guard & single-bit `ChecksumMismatch` check -> cold restore -> 2nd approver casts final vote & consumes execution grant | **3/3 PASS** (1,422ms, **0B leaked**) `cap test -m cap/test/testCapAgentApprovalPipelineE2E.cp` |
| **16** | `testCapSwarmCollaborationE2E.cp` (1,303 LOC) | `agent-handoff-bus`, `harness-orchestrator`, `agent-approval-gate`, `code-workspace`, `agent-session-replay`, `agent-audit-trail`, `agent-memory-sync` | 4-role coding swarm (`Planner -> Coder -> Reviewer -> SecurityAuditor`) via `HandoffBusHub` capability routing + `HarnessOrchestrator` DAG + `Blackboard` CAS (`VersionConflict` guard & retry) + weighted `SuperMajority` consensus (`SecurityAuditor` weight=2 casts decisive vote) -> `ApprovalGateHub` execution grant -> `CodeWorkspaceHub` PathJail patch + `FlightRecorder` chain; swarm safety guardrails: `A -> B -> A` `HandoffCycleDetected` + `MaxHopsExceeded` + `reclaimExpiredHandoffs` capacity recovery + `Unanimous` `Deadlocked` early-stop + `AuditTrailHub` SHA-256 redacted chain; multi-tenant `"HNB1"` + `"HRN1"` + `"APG1"` + `"AUD1"` via `TieredMemoryPool` (`"AMS1"`) -> cross-tenant `TenantMismatch` & single-bit `ChecksumMismatch` -> lossless cold restore to fresh instances | **3/3 PASS** (1,536ms, **0B leaked**) `cap test -m cap/test/testCapSwarmCollaborationE2E.cp` |
| **17** | `testCapAgentToolCacheE2E.cp` (1,046 LOC) | `agent-tool-cache`, `agent-mcp-hub`, `agent-context-router`, `agent-billing-ledger`, `agent-telemetry-hub`, `agent-audit-trail`, `agent-memory-sync` | Multi-tenant `McpHub` schema & auth + `PrefixCachePlanner` reuse -> `ToolCacheEngine` Singleflight 5-to-1 coalescing (1 `Leader` + 4 `CoalescedWaiter` saving 4x upstream latency & cost) -> `GlobalReadOnly` cross-tenant share & `TenantPrivate` strict isolation -> `BillingLedgerHub` real vs $0 cache metering + `TelemetryHub` OTLP/JSON export; hard byte-budget LRU precise eviction + SWR `StaleHit` (`needs_background_refresh = true`) + short-TTL `NegativeHit` 404-storm shield + `invalidateTag("repo:cp")` + `AuditTrailHub` SHA-256 chain; multi-tenant `"TLC1"` + `"MCP1"` + `"BLG1"` + `"AUD1"` via `TieredMemoryPool` (`"AMS1"`) -> cross-tenant `TenantMismatch` & single-bit `ChecksumMismatch` -> lossless cold restore verifying immediate warmup hit & ledger/audit consistency | **3/3 PASS** (1,370ms, **0B leaked**) `cap test -m cap/test/testCapAgentToolCacheE2E.cp` |
| **18** | `testCapAgentArtifactPipelineE2E.cp` (1,073 LOC) | `agent-artifact-vault`, `code-workspace`, `agent-channel-router`, `agent-secrets-broker`, `agent-billing-ledger`, `agent-audit-trail`, `agent-memory-sync` | CapCode patch artifact (`CodeWorkspaceHub`) + CapSurf out-of-order multipart report (`beginMultipart`/`uploadPart`/`completeMultipart`) -> SHA-256 CAS cross-object dedup & Auto Zstd compression -> `SecretsBroker` envelope-derived signing secret -> `signAccessToken` + `ChannelRouterHub.enqueueChunkedOutbound` push to Telegram/Slack -> `getArtifactWithToken` + `readRange` byte-range verify + `BillingLedgerHub` metering; security & lifecycle governance: `TenantQuotaExceeded` + `ArtifactImmutable` WORM + `InvalidTokenSignature`/`TokenExpired`/`TokenTenantMismatch` + `rotateSigningSecret` legacy token invalidation + `sweepExpired` & `gcUnreferencedBlobs` + `AuditTrailHub` redacted SHA-256 chain; multi-tenant `"AVT1"` + `"CWK1"` + `"BLG1"` + `"AUD1"` via `TieredMemoryPool` (`"AMS1"`) -> cross-tenant `TenantMismatch` & single-bit `ChecksumMismatch` -> lossless cold restore to fresh instances | **3/3 PASS** (1,080ms, **0B leaked**) `cap test -m cap/test/testCapAgentArtifactPipelineE2E.cp` |
| **19** | `testCapAgentPlatform30PkgCapstoneE2E.cp` (1,402 LOC) | 10-package flagship capstone (`agent-channel-router`, `agent-guardrail-kit`, `agent-tenant-quota`, `agent-billing-ledger`, `agent-rate-shield`, `agent-tool-cache`, `agent-approval-gate`, `agent-artifact-vault`, `agent-audit-trail`, `agent-memory-sync` + `agent-cron-scheduler`, `agent-handoff-bus`) | **Flagship Capstone & Hardware Benchmark Suite** (full report in [AGENT_PLATFORM_BENCHMARK.md](./AGENT_PLATFORM_BENCHMARK.md)): (1) 10-package unified FinOps enterprise pipeline in **7.22ms**; (2) 50-tenant 10-magic RFC 8878 Zstd cold archive (**266,097 B -> 71,032 B**, **3.74x**, **1,420 B/tenant** -> **756,156 hibernated tenants per 1 GB RAM**, **1.42ms/tenant** export, **1.61ms/tenant** lossless restore); (3) 6-boundary Zero-Trust security regression (`TokenTenantMismatch`, `TenantMismatch`, prompt/canary block, 4-engine single-bit `ChecksumMismatch`, anti-self-approval/replay, HMAC forgery & key rotation) in **3.96ms** | **3/3 PASS** (2,411ms, **0B leaked**) `cap test -m cap/test/testCapAgentPlatform30PkgCapstoneE2E.cp` |
| **20** | `testCapSurfBrowserUseE2E.cp` (1,354 LOC) | `agent-browser-kit`, `agent-guardrail-kit`, `agent-approval-gate`, `agent-artifact-vault`, `agent-billing-ledger`, `agent-audit-trail`, `agent-memory-sync` | CapSurf Browser-Use E2E flow: `BrowserSessionHub` navigates `https://docs.capdux.org` -> `ingestDomSnapshot` (>=85% AX compression & hidden `display:none` directive stripping) -> `GuardrailHub` secondary check -> `resolveElementRef` & `executeAction` -> `ArtifactVault` put + `signAccessToken` download -> `BillingLedgerHub` metering -> `AuditTrailHub` redacted SHA-256 chain; zero-trust security: SSRF/scheme blocking (`169.254.169.254`, `[::ffff:169.254.169.254]`, `file:///etc/passwd`, `javascript:alert(1)`) + sensitive form (`password`/`cvv`) `ApprovalGateHub` 2-of-2 HITL sign-off & grant consumption + `ActionLoopDetected` & `ActionBudgetExceeded` guards; multi-tenant `"BRK1"` + `"AVT1"` + `"APG1"` + `"AUD1"` via `TieredMemoryPool` (`"AMS1"`) -> cross-tenant `TenantMismatch` & single-bit `ChecksumMismatch` -> lossless cold restore of tabs/history/refs/artifacts/approvals/audit | **3/3 PASS** (2,266ms, **0B leaked**) `cap test -m cap/test/testCapSurfBrowserUseE2E.cp` |
| **21** | `testCapReadGroundedRagE2E.cp` (1,214 LOC) | `agent-doc-chunker`, `agent-rag-index`, `agent-context-router`, `agent-artifact-vault`, `agent-billing-ledger`, `agent-audit-trail`, `agent-memory-sync` | CapRead Grounded Knowledge-Base RAG E2E: Markdown/Code persisted in `ArtifactVault` -> `DocChunkerHub.ingestDocument` (heading breadcrumbs + exact source line spans) -> `RagIndexHub` BM25 + Int8 vector RRF hybrid search -> `ContextRouter` prefix-cache reuse & exact semantic hit -> `verifyCitationQuoteWithHeading` (authentic quotes verified, fabricated/mismatched blocked via `QuoteNotFound`/`HeadingPathMismatch`) -> `BillingLedgerHub` metering; 1-of-5 section edit -> `diffDocumentChunks` 80% chunk reuse proven as exact **80.00%** embedding cost savings (`8000 bps`) in `BillingLedgerHub` -> `RagIndexHub` incremental sync + `AuditTrailHub` SHA-256 chain; multi-tenant `"DCK1"` + `"RAG1"` + `"AVT1"` + `"AUD1"` via `TieredMemoryPool` (`"AMS1"`) -> cross-tenant `TenantMismatch` & single-bit `ChecksumMismatch` -> lossless cold restore to brand-new instances | **3/3 PASS** (1,503ms, **0B leaked**) `cap test -m cap/test/testCapReadGroundedRagE2E.cp` |
| **22** | `testCapAgentSchemaGuardE2E.cp` (955 LOC) | `agent-schema-guard`, `agent-mcp-hub`, `agent-guardrail-kit`, `agent-session-replay`, `agent-billing-ledger`, `agent-audit-trail`, `agent-memory-sync` | LLM Structured-Output Self-Healing & Tool Security E2E: dirty LLM outputs (Markdown fences + chatter + trailing commas + single quotes + truncated missing `}`) -> `SchemaGuardHub.guardOutput` (`AutoRepair`) repairs to strict RFC 8259 JSON & validates against registered v1 tool schema -> `GuardrailHub` output safety & canary leak check -> `McpHub` tool route authorization -> `FlightRecorder` trajectory capture + `BillingLedgerHub` exact micro-USD metering; semantic violations (`$.steps[1].action` enum out-of-range + missing required `$.plan_id`) -> `Strict` rejection + `renderRepairPrompt` self-healing retry prompt -> single-turn LLM retry passes + `AuditTrailHub` SHA-256 tamper-evident audit chain; multi-tenant `"SCG1"` + `"MCP1"` + `"SRP1"` + `"AUD1"` via `TieredMemoryPool` (`"AMS1"`) -> cross-tenant `TenantMismatch` & single-bit `ChecksumMismatch` -> lossless cold restore & continuation on brand-new instances | **3/3 PASS** (1,406ms, **0B leaked**) `cap test -m cap/test/testCapAgentSchemaGuardE2E.cp` |
| **23** | `testCapAgentCanaryRolloutE2E.cp` (1,195 LOC) | `agent-feature-flags`, `agent-prompt-registry`, `agent-eval-suite`, `agent-telemetry-hub`, `agent-webhook-sink`, `agent-audit-trail`, `agent-memory-sync` | Multi-Tenant Canary Rollout, Kill-Switch Circuit Breaker & A/B Governance E2E: `PromptRegistry` v1 vs v2 via `FeatureFlagEngine` 1% -> 50% monotonic zero-drift sticky bucketing -> `TelemetryHub` per-variant P50/P95/P99 latency & error-rate SLA -> `EvalSuiteHub` `Pass@k` regression gate (`BlockRelease`); SLA/Eval degradation triggers millisecond `emergencyKillFlag` full fallback to safe default `v1_control` + `PromptRegistry` canary rollback + SSRF-hardened HMAC-SHA256 `WebhookSinkHub` incident alert (blocking `169.254.169.254` & `[::ffff:127.0.0.1]`) + `AuditTrailHub` SHA-256 redacted governance chain; multi-tenant `"FFL1"` + `"PRM1"` + `"EVL1"` + `"AUD1"` via `TieredMemoryPool` (`"AMS1"`) -> cross-tenant `TenantMismatch` & single-bit `ChecksumMismatch` -> lossless cold restore verifying killed state, overrides, prompts, evals & audit continuation | **3/3 PASS** (1,555ms, **0B leaked**) `cap test -m cap/test/testCapAgentCanaryRolloutE2E.cp` |
| **24** | `testCapAgentEventBusE2E.cp` (1,055 LOC) | `agent-event-bus`, `agent-cron-scheduler`, `agent-billing-ledger`, `agent-webhook-sink`, `agent-telemetry-hub`, `agent-audit-trail`, `agent-memory-sync` | Event-Driven Multi-Tenant Agent Bus, Backpressure & Replay E2E: `CronSchedulerHub` fires scheduled job -> publishes `cron.job.fired` & `billing.usage.settled` to `EventBusHub` -> 3 independent consumer groups (`billing_sink` `billing.#`, `webhook_sink` `*.job.*`, `telemetry_sink` `#`) drive `BillingLedgerHub` + anti-SSRF HMAC-SHA256 `WebhookSinkHub` + `TelemetryHub` OTLP/JSON export -> `compactAcknowledged` safe log reclamation; `TenantQueueFull` backpressure + `idempotency_key` dedup + `nackToDlq`/`replayDeadLetter` recovery + `seekGroupOffset` historical replay + `AuditTrailHub` SHA-256 redacted trail; multi-tenant `"EVB1"` + `"CRN1"` + `"BLG1"` + `"AUD1"` via `TieredMemoryPool` (`"AMS1"`) -> cross-tenant `TenantMismatch` & single-bit `ChecksumMismatch` -> lossless cold restore verifying cursors, DLQ, cron jobs, ledger & audit continuation | **3/3 PASS** (1,623ms, **0B leaked**) `cap test -m cap/test/testCapAgentEventBusE2E.cp` |
| **25** | `testCapAgentModelRouterE2E.cp` (1,162 LOC) | `agent-model-router`, `agent-feature-flags`, `agent-rate-shield`, `agent-billing-ledger`, `agent-telemetry-hub`, `agent-audit-trail`, `agent-memory-sync` | Multi-Region Data-Residency Compliant LLM Routing & Cascading Fallback E2E: `FeatureFlagEngine` grayscale rollout selects `BalancedPareto` vs `CheapestQualified` -> `ModelRouter.routeAndPlanFallback` enforces `CAP_TOOL_CALL \| CAP_JSON_SCHEMA` + `EU` GDPR residency -> `BillingLedgerHub.holdEstimate` + `RateShieldHub.acquire` -> `recordOutcome` EMA latency update + `TelemetryHub` OTLP/JSON export + `settleHold` exact micro-USD settlement; primary EU model consecutive failures trip `CircuitOpen` -> automatic cascading failover to secondary EU model (verifying US models remain `ResidencyViolation`-excluded and all-EU-tripped returns `NoQualifiedModel` fail-closed zero-OOB) + `AuditTrailHub` SHA-256 redacted compliance chain; multi-tenant `"MRT1"` + `"RSH1"` + `"BLG1"` + `"AUD1"` via `TieredMemoryPool` (`"AMS1"`) -> cross-tenant `TenantMismatch` & single-bit `ChecksumMismatch` -> lossless cold restore verifying model health/EMA/residency/rate-limit/ledger/audit continuation | **3/3 PASS** (1,474ms, **0B leaked**) `cap test -m cap/test/testCapAgentModelRouterE2E.cp` |
| **26** | `testCapAgentZeroTrustRbacE2E.cp` (1,272 LOC) | `agent-rbac-policy`, `agent-approval-gate`, `agent-secrets-broker`, `agent-mcp-hub`, `agent-guardrail-kit`, `agent-audit-trail`, `agent-memory-sync` | Enterprise Zero-Trust RBAC/ABAC & Least-Privilege Agent Delegation E2E: Human `Dev` issues strict-subset 5-min grant (`workspace:read`, `tool:run_tests`) -> `verifyDelegatedAction` allow -> `SecretsBroker` scoped token unseal (blocking `InsufficientScope`) -> `McpHub` tool execution auth -> `GuardrailHub` output safety & canary leak defense -> `AuditTrailHub` SHA-256 auto-redacted trail; zero-trust boundary verification: `prod:deploy` escalation blocked (`PrivilegeEscalationDenied`) + ABAC `ExplicitDeny` (`off_hours == "true"`) overriding role `Allow` + `revokeDelegatedGrant` cascading child revocation (`DeniedGrantRevoked`) + high-risk action escalated to `ApprovalGateHub` 2-of-2 Quorum sign-off & one-time grant consumption; multi-tenant `"RBP1"` + `"APG1"` + `"MCP1"` + `"AUD1"` via `TieredMemoryPool` (`"AMS1"`) -> cross-tenant isolation & single-bit `ChecksumMismatch` -> lossless cold restore verifying 4-level role inheritance, ABAC rules, delegation/revocation state, pending approval continuation & audit chain parity | **3/3 PASS** (1,462ms, **0B leaked**) `cap test -m cap/test/testCapAgentZeroTrustRbacE2E.cp` |
| **27** | `testCapAgentDurableSagaE2E.cp` (1,379 LOC) | `agent-state-machine`, `agent-billing-ledger`, `agent-approval-gate`, `agent-event-bus`, `agent-cron-scheduler`, `agent-audit-trail`, `agent-memory-sync` | Multi-Tenant Durable Saga Workflow, Human Approval, Billing Pre-Auth & Cold Hibernation E2E: `CronSchedulerHub` release window triggers `startWorkflow` -> Step 1 `BillingLedgerHub.holdEstimate` + `registerCompensation` -> Step 2 `awaitSignal("human_approval")` approved via `ApprovalGateHub` 2-of-2 quorum -> `deliverSignal` wakeup -> simulated node restart re-running `beginStep` hits `ReplayedHit` (0ms, zero duplicate billing, enforcing `StepInputMismatch`) -> `settleHold` settlement & `EventBusHub` `workflow.completed`; Step 3 deploy failure -> `beginSagaRollback` strict LIFO compensation (`comp-2` -> `comp-1`, blocking `CompensationOrderViolation`, transient retry, `releaseHold`) -> `Compensated` + `saga.compensated` + `AuditTrailHub` SHA-256 auto-redacted trail; `SuspendedSignal` & `SuspendedTimer` cold hibernation (`"STM1"` + `"BLG1"` + `"APG1"` + `"AUD1"` -> `"AMS1"`) -> cross-tenant `TenantMismatch` & single-bit `ChecksumMismatch` -> cold restore -> `wakeDueTimers` & final quorum `deliverSignal` wakeup & lossless settlement | **3/3 PASS** (1,683ms, **0B leaked**) `cap test -m cap/test/testCapAgentDurableSagaE2E.cp` |
| **28** | `testCapAgentMemoryGraphE2E.cp` (1,162 LOC) | `agent-memory-graph`, `agent-rag-index`, `agent-doc-chunker`, `agent-context-router`, `agent-session-replay`, `agent-audit-trail`, `agent-memory-sync` | 7-Package Hybrid Knowledge Graph + Vector RAG + Bi-Temporal Memory Capstone E2E: `DocChunkerHub` Markdown chunking -> `RagIndexHub` BM25+Int8 RRF index + `MemoryGraphHub` entity/relation graph -> `traverseNeighborhood` + `findShortestPath` + `renderSubgraphContext` -> `ContextRouter` compaction, prefix cache & semantic hit -> `FlightRecorder` trajectory chain; `assertFunctionalFact` service ownership & model preference supersession (`valid_until_ms` closure + `superseded_by_edge_id` lineage, `as_of_ms = T1` vs `T2` vs `T3`) + `AuditTrailHub` SHA-256 auto-redacted trail; multi-tenant `"MGR1"` + `"RAG1"` + `"DCK1"` + `"AUD1"` via `TieredMemoryPool` (`"AMS1"`) -> cross-tenant `TenantMismatch` & single-bit `ChecksumMismatch` -> lossless cold restore verifying time-travel lineage, shortest path, RAG RRF parity, citation anchor & audit chain continuity | **3/3 PASS** (1,506ms, **0B leaked**) `cap test -m cap/test/testCapAgentMemoryGraphE2E.cp` |

### 4.2 Additional Pillar E2E Suites (CapCode, Harness & CapClaw Skills)

In addition to the 28 core & capstone suites above, 3 pillar-specific E2E suites bring the documented full-stack E2E matrix to **32 suites (33,468 LOC, 100% PASS, 0 bytes leaked)** — and **35 suites (35,032 LOC)** when including the 3 foundational E2E suites (`testCapAgentPlatformE2E.cp`, `testCapCodeStackE2E.cp`, `testCapHarnessE2E.cp`):

| Pillar Suite & LOC | Integrated Packages | Verified Closed Loop | Verification Command |
| :--- | :--- | :--- | :--- |
| `testCapCodeE2E.cp` (945 LOC) | `code-workspace`, `code-session`, `oauth-vault`, `agent-egress-relay`, `usage-ledger` | Path jail + RepoMap -> Multi-model 3-strike failover & `"CRLY"` tunnel -> Session `fork` + Unified Diff atomic rollback + LSP cache invalidation -> `"CWK1"` (**6.12x**) + `"CSN1"` (**4.29x**) hibernation | **4/4 PASS** (1,324ms, 0B leaked) `cap test -m cap/test/testCapCodeE2E.cp` |
| `testCapHarnessFullStackE2E.cp` (1,006 LOC) | `harness-orchestrator`, `code-workspace`, `code-session`, `agent-memory-sync`, `usage-ledger` | Three-pillar integration: DAG Fan-Out + Code Patch + Critique rewrite + Hot/Warm/Cold sleep/wakeup + Hard budget/HITL cross-tenant isolation | **3/3 PASS** (1,133ms, 0B leaked) `cap test -m cap/test/testCapHarnessFullStackE2E.cp` |
| `testCapClawSkillsPromptsE2E.cp` (808 LOC) | `agent-skill-sandbox`, `agent-prompt-registry`, `agent-audit-trail`, `agent-memory-sync` | Kahn topological skill loading + permission/domain enforcement + A/B safe interpolation + SHA-256 audit + `"SKL1"`/`"PRM1"`/`"AUD1"` wakeup | **3/3 PASS** (1,079ms, 0B leaked) `cap test -m cap/test/testCapClawSkillsPromptsE2E.cp` |

### 4.3 One-Command Full Matrix Verification

```bash
cap test -m \
  cap/test/testCapMultiTenantAgentE2E.cp \
  cap/test/testCapCodeE2E.cp \
  cap/test/testCapHarnessFullStackE2E.cp \
  cap/test/testCapAgentGovernanceE2E.cp \
  cap/test/testCapClawSkillsPromptsE2E.cp \
  cap/test/testCapAgentPlatformReleaseGateE2E.cp \
  cap/test/testCapAgentCostOptimizationE2E.cp \
  cap/test/testCapAgentRagContextE2E.cp \
  cap/test/testCapAgentPlatformTelemetryE2E.cp \
  cap/test/testCapAgentQuotaMemoryTelemetryE2E.cp \
  cap/test/testCapAgentAlertWebhookE2E.cp \
  cap/test/testCapAgentZeroTrustE2E.cp \
  cap/test/testCapAgentGuardrailPipelineE2E.cp \
  cap/test/testCapAgentRateShieldE2E.cp \
  cap/test/testCapAgentReplayEvalE2E.cp \
  cap/test/testCapAgentCommercialBillingE2E.cp \
  cap/test/testCapClawOmnichannelE2E.cp \
  cap/test/testCapClawProactiveCronE2E.cp \
  cap/test/testCapAgentApprovalPipelineE2E.cp \
  cap/test/testCapSwarmCollaborationE2E.cp \
  cap/test/testCapAgentToolCacheE2E.cp \
  cap/test/testCapAgentArtifactPipelineE2E.cp \
  cap/test/testCapAgentPlatform30PkgCapstoneE2E.cp \
  cap/test/testCapSurfBrowserUseE2E.cp \
  cap/test/testCapReadGroundedRagE2E.cp \
  cap/test/testCapAgentSchemaGuardE2E.cp \
  cap/test/testCapAgentCanaryRolloutE2E.cp \
  cap/test/testCapAgentEventBusE2E.cp \
  cap/test/testCapAgentModelRouterE2E.cp \
  cap/test/testCapAgentZeroTrustRbacE2E.cp \
  cap/test/testCapAgentDurableSagaE2E.cp \
  cap/test/testCapAgentMemoryGraphE2E.cp \
  cap/test/testCapAgentSdk.cp
```

---

## 5. Single-Node 10,000-Tenant Ultra-Low-Memory Architecture

Running 10,000+ concurrent AI agent tenants on a single Linux/macOS/Windows host without OOM or upstream IP bans is achieved through four compounding architectural techniques:

### 5.1 Application-Layer Hot / Warm / Cold Tiered Memory (`TieredMemoryPool`)
Instead of relying on OS swap (high tail latency, unpredictable eviction) or external Redis clusters, `@cap/agent-memory-sync` implements deterministic 3-tier RAM management in pure CP:
- **Hot Tier**: Uncompressed active working set for tenants currently mid-turn.
- **Warm Tier**: Idle sessions are compressed in-place with RFC 8878 Zstd (`cap:pack`). On a 1,000-tenant realistic multi-turn session benchmark (`testCapAgentMemorySync.cp`), resident heap drops from **2.61 MiB to 470.25 KiB** (**82.43% RAM saved**, **5.75x** composite ratio). Under quota-driven backpressure (`testCapAgentQuotaMemoryTelemetryE2E.cp`), Hot->Warm compaction releases up to **95.67% RAM** on structured session checkpoints, immediately unblocking `TenantQuotaHub.acquireRunLease`.
- **Cold Tier (`"AMS1"`)**: Long-idle tenants are flushed out of RAM completely (**0B resident**) into self-verifying `"AMS1"` frames with dual FNV-1a checksums for disk/object-store persistence, and transparently re-hydrated on the next inbound message.

### 5.2 Int8 Symmetric Vector Quantization (4x RAM Compression)
`@cap/agent-rag-index` eliminates external vector databases by quantizing `f32` embeddings into symmetric `i8` vectors (`QuantizedVec`) with per-vector scale factors:
- **4x exact memory reduction** compared to raw `f32` arrays, while keeping cosine similarity error **`< 0.02`** across benchmarks.
- Combined with Okapi BM25 inverted indices and Reciprocal Rank Fusion (RRF), tenant knowledge bases serialize into `"RAG1"` Zstd archives at **6.37x** compression (**-84.29%** size).

### 5.3 Global Read-Only Shared Pools (Zero-Copy Multi-Tenant Sharing)
Duplicating standard MCP tool schemas, base system prompts, official skills, or shared company documentation across 10,000 tenants wastes gigabytes of RAM. Four packages implement **immutable global shared pools** referenced zero-copy by all tenants:
- `@cap/agent-mcp-hub`: Global read-only MCP tool schema registry; per-tenant state stores only compact risk/rate-limit overrides (`"MCP1"` **14.59x**).
- `@cap/agent-prompt-registry`: Global read-only base prompts; tenants store only versioned diffs/overrides (`"PRM1"` **3.13x**).
- `@cap/agent-skill-sandbox`: Global read-only skill catalog; tenants hold only permission intersections and allowlists (`"SKL1"` **6.34x**).
- `@cap/agent-rag-index`: Locked global read-only knowledge base merged at query time with each tenant's private index.

### 5.4 BYO-Edge Anti-Ban Egress Relay (`@cap/agent-egress-relay`)
When 10,000 tenants share one Capdux host and call upstream LLM providers from a single datacenter IP, providers aggressively throttle or ban the shared IP/account.
- `@cap/agent-egress-relay` routes outbound LLM traffic through **tenant-owned BYO-Edge nodes** (user residential/office edge daemons or dedicated tenant proxies) over `"CRLY"` ChaCha20-Poly1305 AEAD encrypted frames with strict nonce replay protection.
- Built-in **EWMA latency scoring** and a **3-strike circuit breaker** automatically fail over across a tenant's backup edge nodes without ever leaking traffic across tenant boundaries.

---

## 6. Quick-Start Integration: Local Standalone vs. Capdux Multi-Tenant Hosted

> **Want copy-pasteable 5-minute recipes?** See the dedicated [5-Minute Developer Quickstart Guide](./AGENT_PLATFORM_QUICKSTART.md) covering `@cap/agent-sdk` local multi-tenant runtime, Capdux `"SDK1"` 0B-RAM Actor hibernation, CapClaw proactive morning-briefing Cron bots, and CapCode multi-agent coding swarms, plus the [Performance & Hibernation Benchmark Report](./AGENT_PLATFORM_BENCHMARK.md).

### 6.1 Local Standalone Mode (Single-User CapClaw / CapCode)

For local CLI or desktop agents, bind a single `tenant_id = "local"` and skip cluster quota shedding while keeping deterministic RAII, PII guardrails, local RAG, and zero-leak cleanup:

```cp
const std = @import("std");
import { GuardrailConfig, GuardrailHub, PiiMaskSession } from "@cap/agent-guardrail-kit";
import { RagHubConfig, RagIndexHub } from "@cap/agent-rag-index";
import { HubConfig, ContextRouterHub } from "@cap/agent-context-router";
import { UsageLedger } from "@cap/usage-ledger";

pub fn runLocalAgentTurn(alloc: std.mem.Allocator, user_prompt: []const u8): void! {
    let guard = GuardrailHub.init(alloc, GuardrailConfig{})?;
    defer guard.deinit();

    let rag = RagIndexHub.init(alloc, RagHubConfig{})?;
    defer rag.deinit();

    let ctx_router = ContextRouterHub.init(alloc, HubConfig{})?;
    defer ctx_router.deinit();

    let ledger = UsageLedger.init(alloc);
    defer ledger.deinit();

    // 1. Inspect inbound prompt & reversibly mask PII before sending to upstream LLM
    let session = PiiMaskSession.init(alloc);
    defer session.deinit(); // wipes token vault via secureZero

    let verdict = guard.inspectInput("local", user_prompt, 1_700_000_000_000)?;
    if (verdict.decision == .Block) return;

    let masked = session.maskText(user_prompt, .{})?;
    defer masked.deinit(alloc);

    // 2. Retrieve local hybrid RAG context & route through prefix/semantic cache
    // 3. After LLM response, call session.unmaskText(...) and record tokens in ledger
}
```

### 6.2 Capdux Multi-Tenant Hosted Mode (10,000+ Tenants on One Host)

In Capdux hosted mode, compose the full control plane so every request passes through 5D quota admission, memory-tier backpressure, zero-trust secrets/egress, observability, and tamper-evident audit:

```cp
const std = @import("std");
import { GatewayRouter } from "@cap/agent-gateway";
import { TenantQuotaHubConfig, TenantQuotaHub, TenantTier } from "@cap/agent-tenant-quota";
import { PoolConfig, TieredMemoryPool } from "@cap/agent-memory-sync";
import { SecretsBrokerConfig, SecretsBroker } from "@cap/agent-secrets-broker";
import { RelayConfig, EgressRelayHub } from "@cap/agent-egress-relay";
import { TelemetryHub } from "@cap/agent-telemetry-hub";
import { AuditTrailHub } from "@cap/agent-audit-trail";

pub class CapduxControlPlane {
    alloc: std.mem.Allocator,
    gateway: GatewayRouter,
    quota: TenantQuotaHub,
    memory: TieredMemoryPool,
    secrets: SecretsBroker,
    egress: EgressRelayHub,
    telemetry: TelemetryHub,
    audit: AuditTrailHub,

    pub static fn init(alloc: std.mem.Allocator, master_key: [32]u8): CapduxControlPlane! {
        let gateway = GatewayRouter.init(alloc);
        errdefer gateway.deinit();

        let quota = TenantQuotaHub.init(alloc, TenantQuotaHubConfig{})?;
        errdefer quota.deinit();

        let memory = TieredMemoryPool.init(alloc, PoolConfig{})?;
        errdefer memory.deinit();

        let secrets = SecretsBroker.init(alloc, master_key, SecretsBrokerConfig{})?;
        errdefer secrets.deinit();

        let egress = EgressRelayHub.init(alloc, RelayConfig{});
        errdefer egress.deinit();

        let telemetry = TelemetryHub.init(alloc, .{})?;
        errdefer telemetry.deinit();

        let audit = AuditTrailHub.init(alloc, .{})?;
        errdefer audit.deinit();

        return CapduxControlPlane{
            alloc: alloc,
            gateway: gateway,
            quota: quota,
            memory: memory,
            secrets: secrets,
            egress: egress,
            telemetry: telemetry,
            audit: audit,
        };
    }

    pub fn deinit(): void {
        _.audit.deinit();
        _.telemetry.deinit();
        _.egress.deinit();
        _.secrets.deinit();
        _.memory.deinit();
        _.quota.deinit();
        _.gateway.deinit();
    }
}
```

### 6.3 Deployment Checklist for Capdux Operators
1. **Register Tenant Tier & Quotas**: Assign `Enterprise` / `Pro` / `Free` tiers in `TenantQuotaHub` so cluster overload sheds `Free` traffic first while protecting `Enterprise` SLAs.
2. **Enable Periodic Memory Compaction**: Call `TieredMemoryPool.tick(now_ms)` on a background heartbeat to demote idle Hot sessions to Warm Zstd and flush Cold `"AMS1"` frames to object storage.
3. **Bind BYO-Edge Relay Keys**: Provision per-tenant `"CRLY"` AEAD keys in `SecretsBroker` + `EgressRelayHub` to isolate upstream LLM IP reputation per tenant.
4. **Wire Critical SLA Alerts to Webhook Sink**: Connect `TelemetryHub` `Critical` alerts to `WebhookSinkHub` (with SSRF guard enabled by default) and persist audit trails into `"AUD1"` Zstd archives.
