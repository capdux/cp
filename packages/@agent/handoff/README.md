# `@agent/handoff`

Pure-CP, zero-FFI multi-tenant AI Agent **swarm handoff bus, cycle-safe capability router, optimistic-CAS shared blackboard, weighted consensus voting engine, and RFC 8878 Zstd (`"HNB1"`) hibernation archive**.

Designed for multi-agent orchestration pipelines (e.g., `Planner -> Coder -> Reviewer -> Security Auditor` in Capdux or `Support Router -> Billing Expert -> Tech Expert` in CapClaw), with explicit `std.mem.Allocator` ownership and idempotent `~init()` / `deinit()` RAII guaranteeing **0 bytes leaked**.

## Core Capabilities

1. **Multi-Tenant Capability Directory & Load-Aware Router (`HandoffBusHub`)**
   - Register per-tenant Agents with capability tags (`capabilities`), expert voting `weight`, `max_inflight` concurrency limits, and availability status (`Online` / `Draining` / `Offline`).
   - Deterministic best-candidate selection when routing by `target_capability`: filters `Online` agents with available capacity not already in the current `hop_chain`, ranking by headroom ratio -> lower inflight count -> higher expert weight -> lexicographical `agent_id`.
   - Strict tenant isolation across all operations.

2. **Cycle-Safe Handoff Bus & Lease Reclamation**
   - Explicit (`to_agent_id`) or capability-based (`target_capability`) handoffs with full `hop_chain` inheritance across `parent_handoff_id` and `escalateHandoff`.
   - Built-in cycle detection (`HandoffCycleDetected` on `A -> A` or `A -> B -> A`) and hop limit enforcement (`MaxHopsExceeded`).
   - Lease-governed lifecycle (`acceptHandoff`, `completeHandoff`, `escalateHandoff`, `cancelHandoff`) and deterministic timeout sweeper (`reclaimExpiredHandoffs`) that automatically releases stuck inflight slots.

3. **Optimistic-CAS Shared Blackboard**
   - Stores shared artifacts and intermediate conclusions keyed by `(tenant_id, namespace, key)`.
   - Optimistic concurrency control via `expected_version` (`VersionConflict` on stale writes/deletes) with strictly monotonic versioning.
   - Optional per-key TTL (`ttl_ms`), active expiration sweeping (`sweepExpiredBlackboard`), and an append-only monotonic change log (`listBlackboardHistory`) with FNV-1a64 digests.

4. **Weighted Multi-Agent Consensus Voting**
   - Supports `Majority` (> 50%), `SuperMajority` (>= 2/3), `Unanimous` (100%), and `WeightedQuorum` (custom weight threshold) policies.
   - Enforces registered voter verification (`VoterNotRegistered`), eligibility filtering (`VoterNotEligible`), anti-duplicate voting (`DuplicateVote`), expert weight tallying, and automatic early deadlock detection (`Deadlocked`).

5. **RFC 8878 Zstd (`"HNB1"`) Hibernation Archive & Atomic Cold Restore**
   - Uses `cap:pack` (`zstdCompressWithLevel` / `zstdDecompress`) wrapped in a 36-byte dual FNV-1a64 self-verifying `"HNB1"` frame.
   - Supports full-hub (`exportArchive`) and single-tenant (`exportTenantArchive`) export, single-bit tamper detection (`ChecksumMismatch`), and atomic staged cold restore (`importArchive`).

6. **Zero-Allocation Fan-Out Quorum & Borda Consensus (`src/fanOut.cp`, `src/borda.cp`)**
   - `FanOutAggregator` (`FanOutSlot`, `FanOutStatus`, `FanOutTaskState`, `FanOutSummary`): zero-heap parallel fan-out / fan-in quorum tracking.
   - `resolveConsensus` & `resolveBordaRanking` (`AgentVote`, `VoteConsensusStatus`, `ConsensusResult`, `BordaResult`): pure zero-alloc self-consistency voting and Borda count ranking arbiter.

## Quick Start

```cp
const std = @import("std");
import {
    HandoffBusHub,
    AgentRegistrationInput,
    HandoffRequestInput,
    EscalateHandoffInput,
    BlackboardPutInput,
    ConsensusRoundInput,
    ConsensusVoteInput,
} from "@agent/handoff";

pub fn run(alloc: std.mem.Allocator): void! {
    let hub = HandoffBusHub.init(alloc);
    defer hub.deinit();

    // 1. Register swarm agents
    hub.registerAgent("acme", AgentRegistrationInput {
        agent_id: "planner",
        role: "Planner",
        capabilities: &.{ "plan", "review" },
        weight: 3,
        max_inflight: 4,
        now_ms: 1_000,
    })?;
    hub.registerAgent("acme", AgentRegistrationInput {
        agent_id: "coder",
        role: "Coder",
        capabilities: &.{ "code", "review" },
        weight: 4,
        max_inflight: 2,
        now_ms: 1_000,
    })?;

    // 2. Route handoff by capability
    let receipt = hub.handoff("acme", HandoffRequestInput {
        from_agent_id: "planner",
        target_capability: "code",
        context_summary: "Implement parser module",
        payload_json: "{\"target\":\"parser\"}",
        now_ms: 1_100,
    }, alloc)?;
    defer receipt.deinit();

    hub.acceptHandoff("acme", receipt.handoff_id, receipt.to_agent_id, 1_150, 30_000)?;
    hub.completeHandoff("acme", receipt.handoff_id, receipt.to_agent_id, "Done", "{\"ok\":true}", 1_500)?;

    // 3. Optimistic-CAS shared blackboard
    const w1 = hub.putBlackboard("acme", BlackboardPutInput {
        namespace: "task-1",
        key: "spec",
        value: "v1-spec",
        author_agent_id: "planner",
        expected_version: 0,
        now_ms: 1_600,
    })?;
    * = w1;

    // 4. Weighted consensus vote
    let round = hub.openConsensusRound("acme", ConsensusRoundInput {
        round_id: "rnd-1",
        topic: "Approve release",
        policy: .Majority,
        options: &.{ "ship", "hold" },
        required_capability: "review",
        now_ms: 1_700,
    }, alloc)?;
    defer round.deinit();

    let tally = hub.castConsensusVote("acme", ConsensusVoteInput {
        round_id: "rnd-1",
        voter_agent_id: "coder", // weight 4 of 7 > 50%
        option_id: "ship",
        now_ms: 1_750,
    }, alloc)?;
    defer tally.deinit();

    // 5. Hibernation archive & cold restore
    const archive = hub.exportArchive(alloc)?;
    defer alloc.free(archive);
}
```

## Key Exported Symbols

- **Constants**: `HNB_MAGIC` (`"HNB1"`), `HNB_VERSION`, `HNB_HEADER_SIZE` (`36`), `HNB_FLAG_ZSTD`, `DEFAULT_*`
- **Errors**: `HandoffBusError` (`HandoffCycleDetected`, `MaxHopsExceeded`, `VersionConflict`, `DuplicateVote`, `VoterNotRegistered`, `ChecksumMismatch`, ...)
- **Enums**: `AgentStatus`, `HandoffStatus`, `HandoffPriority`, `BlackboardOp`, `ConsensusPolicy`, `ConsensusStatus`, `AuditEventKind`
- **Engine**: `HandoffBusHub` (`init`, `initWithConfig`, `registerAgent`, `updateAgentStatus`, `unregisterAgent`, `getAgent`, `listAgentsByCapability`, `handoff`, `acceptHandoff`, `completeHandoff`, `escalateHandoff`, `cancelHandoff`, `reclaimExpiredHandoffs`, `getHandoff`, `listHandoffs`, `putBlackboard`, `getBlackboard`, `deleteBlackboard`, `sweepExpiredBlackboard`, `listBlackboardNamespace`, `listBlackboardHistory`, `openConsensusRound`, `castConsensusVote`, `getConsensusRound`, `expireDueConsensusRounds`, `listAuditEvents`, `tenantStats`, `stats`, `renderSwarmSummaryMarkdown`, `exportArchive`, `exportTenantArchive`, `importArchive`)
- **Utilities**: `computePayloadHash`, `inspectArchiveHeader`

## License

MIT
