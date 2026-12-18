# @cap/agent-event-bus

100% Pure-CP, zero-FFI, deterministic `~init()`/`deinit()` RAII multi-tenant AI Agent **wildcard topic event bus, independent consumer-group cursors, backpressure & log compaction, dead-letter queue replay, and RFC 8878 Zstd (`"EVB1"`) cold archive engine**.

Designed as the internal asynchronous nervous system for **Capdux / CapClaw / CapCode**, enabling zero-coupling event-driven communication across autonomous agents, billing pipelines, audit sinks, and observability modules.

## Key Capabilities

1. **AMQP/NATS-Style Wildcard Topic Engine (`matchTopicPattern`, `validateTopic`, `validateTopicPattern`)**
   - Dot-delimited hierarchical topics (e.g., `agent.coder.completed`, `billing.usage.recorded`).
   - `*` matches exactly one segment (`agent.*.completed`); `#` matches zero or more segments (`billing.#`, `#.error`, `a.#.b.*.c`).
   - Strict validation rejecting empty topics, leading/trailing dots, `..`, whitespace/control chars, wildcards in concrete topics, and hybrid tokens like `foo*`.
   - Zero-allocation iterative backtracking matcher (immune to recursion stack overflow).

2. **Multi-Tenant Partitioned Event Log & Independent Consumer Groups (`EventBusHub`)**
   - Strict per-tenant isolation with monotonic 64-bit sequence offsets (`1, 2, 3, ...`) and customizable `TenantQuota`.
   - **`publish`**: sliding-window `idempotency_key` deduplication (returns original `event_seq` with `deduplicated = true`) and hard per-tenant backpressure guards (`TenantQueueFull`, `TenantMemoryExceeded`).
   - **Independent Consumer Groups**: `subscribeGroup`, `addGroupPattern`, `removeGroupPattern`, `unsubscribeGroup`, `pollGroup`, `ackGroup`, `seekGroupOffset` (historical replay), and `listGroups`.
   - **Safe Log Compaction**: `compactAcknowledged` / `compactAllTenants` computes the minimum acknowledged offset across all consumer groups in a tenant and safely reclaims older events, freeing heap memory and advancing `floor_offset`.
   - **Dead-Letter Queue (DLQ) & Replay**: `nackToDlq` isolates poison-pill events without head-of-line blocking, `listDeadLetters` inspects failures, and `replayDeadLetter` re-publishes recovered events onto the log.
   - **Observability**: `getTenantStats`, `getMetrics`, and `renderMarkdownReport`.

3. **RFC 8878 Zstd (`"EVB1"`) Cold Archive & Lossless Restore**
   - 36-byte dual FNV-1a64 self-verifying `"EVB1"` frame compressed with `cap:pack` (`zstdCompressWithLevel` / `zstdDecompress`).
   - Full-hub (`exportArchive`) and single-tenant privacy-isolated (`exportTenantArchive`) export, header inspection (`inspectArchiveHeader`), single-bit tamper detection (`ChecksumMismatch`), and atomic staged cross-instance restore (`importArchive`).

## Quick Start

```cp
const std = @import("std");
import {
    EventBusHub,
    PublishInput,
    GroupSubscribeInput,
    matchTopicPattern,
    inspectArchiveHeader,
} from "@cap/agent-event-bus";

pub fn run(alloc: std.mem.Allocator): void! {
    let hub = EventBusHub.init(alloc)?;
    defer hub.deinit();

    // 1. Register independent consumer groups with AMQP/NATS wildcard patterns
    hub.subscribeGroup(GroupSubscribeInput {
        tenant_id: "acme-prod",
        group_id: "billing_sink",
        patterns: &.{ "billing.#", "agent.*.completed" },
        now_ms: 1_700_000_000_000,
    })?;

    hub.subscribeGroup(GroupSubscribeInput {
        tenant_id: "acme-prod",
        group_id: "audit_sink",
        patterns: &.{ "#" },
        now_ms: 1_700_000_000_000,
    })?;

    // 2. Publish with idempotency_key deduplication
    const receipt = hub.publish(PublishInput {
        tenant_id: "acme-prod",
        topic: "agent.coder.completed",
        payload: "{\"tokens\":4200,\"cost_micro_usd\":18500}",
        idempotency_key: "run-001-done",
        source_agent: "capcode-worker-1",
        timestamp_ms: 1_700_000_001_000,
    })?;
    * = receipt;

    // 3. Poll & acknowledge independently
    let batch = hub.pollGroup(alloc, "acme-prod", "billing_sink", 10, 1_700_000_002_000)?;
    defer batch.deinit();
    if (batch.len() > 0) {
        hub.ackGroup("acme-prod", "billing_sink", batch.items[batch.len() - 1].event_seq, 1_700_000_002_100)?;
    }

    // 4. Cold archive with RFC 8878 Zstd ("EVB1")
    const blob = hub.exportArchive(alloc)?;
    defer alloc.free(blob);
    const hdr = inspectArchiveHeader(blob)?;
    * = hdr;
}
```

## License

MIT
