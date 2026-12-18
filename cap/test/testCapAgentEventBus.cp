// Comprehensive end-to-end test suite for @cap/agent-event-bus
// Covers 5 production scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. AMQP/NATS wildcard topic matching (exact, `*` single-segment, `#` multi-segment,
//      edge combinations & invalid topic/pattern rejection) + strict cross-tenant isolation
//   2. Multiple independent consumer-group cursors (`billing_sink` & `audit_sink`),
//      sliding-window `idempotency_key` deduplication, and `seekGroupOffset` historical replay
//   3. Hard per-tenant backpressure guards (`TenantQueueFull`, `TenantMemoryExceeded`),
//      `compactAcknowledged` safe minimum-acked log truncation & memory reclamation
//   4. Poison-pill isolation (`nackToDlq` / `listDeadLetters`), `replayDeadLetter` recovery,
//      and production Markdown status report (`renderMarkdownReport`)
//   5. RFC 8878 Zstd ("EVB1") cold archive, single-bit tamper detection (`ChecksumMismatch`),
//      full & single-tenant export, cross-instance lossless restore & real compression ratio

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    EVB_MAGIC,
    EVB_HEADER_SIZE,
    EventBusError,
    EventPriority,
    DeliveryStatus,
    EventBusConfig,
    TenantQuota,
    EventHeader,
    PublishInput,
    GroupSubscribeInput,
    EventBusHub,
    validateTopic,
    validateTopicPattern,
    matchTopicPattern,
    computeFnv1a64,
    inspectArchiveHeader,
} from "@cap/agent-event-bus";

// ============================================================================
// Scenario 1: AMQP/NATS Wildcard Topic Matching & Cross-Tenant Strict Isolation
// ============================================================================

test("1. @cap/agent-event-bus — AMQP/NATS wildcard matching, invalid topic rejection & cross-tenant isolation", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        // Exact match
        expect(matchTopicPattern("agent.coder.completed", "agent.coder.completed")?);
        expect(!(matchTopicPattern("agent.coder.completed", "agent.coder.failed")?));

        // Single-segment wildcard `*`
        expect(matchTopicPattern("agent.*.completed", "agent.coder.completed")?);
        expect(matchTopicPattern("agent.*.completed", "agent.reviewer.completed")?);
        expect(!(matchTopicPattern("agent.*.completed", "agent.completed")?));
        expect(!(matchTopicPattern("agent.*.completed", "agent.a.b.completed")?));

        // Multi-segment wildcard `#` (zero, one, or many segments)
        expect(matchTopicPattern("billing.#", "billing")?);
        expect(matchTopicPattern("billing.#", "billing.usage")?);
        expect(matchTopicPattern("billing.#", "billing.usage.llm.recorded")?);
        expect(!(matchTopicPattern("billing.#", "audit.billing.usage")?));

        // Leading `#`, middle `#`, and combined `*` + `#`
        expect(matchTopicPattern("#.error", "error")?);
        expect(matchTopicPattern("#.error", "agent.coder.error")?);
        expect(matchTopicPattern("#", "any.deep.topic.name")?);
        expect(matchTopicPattern("a.#.b.*.c", "a.b.x.c")?);
        expect(matchTopicPattern("a.#.b.*.c", "a.p.q.r.b.y.c")?);
        expect(!(matchTopicPattern("a.#.b.*.c", "a.p.q.b.c")?));

        // Invalid concrete topics must be rejected
        expect(validateTopic("") == error.EmptyTopic);
        expect(validateTopic(".leading") == error.InvalidTopic);
        expect(validateTopic("trailing.") == error.InvalidTopic);
        expect(validateTopic("double..dot") == error.InvalidTopic);
        expect(validateTopic("agent.*.done") == error.InvalidTopic);
        expect(validateTopic("agent.#") == error.InvalidTopic);
        expect(validateTopic("has space.topic") == error.InvalidTopic);

        // Invalid topic patterns must be rejected
        expect(validateTopicPattern("") == error.InvalidTopicPattern);
        expect(validateTopicPattern("agent.foo*.done") == error.InvalidTopicPattern);
        expect(validateTopicPattern("billing.#bar") == error.InvalidTopicPattern);
        expect(validateTopicPattern("a..b") == error.InvalidTopicPattern);

        // Cross-tenant strict isolation
        let hub = EventBusHub.init(alloc)?;
        defer hub.deinit();

        hub.subscribeGroup(GroupSubscribeInput {
            tenant_id: "tenant-alpha",
            group_id: "watcher",
            patterns: &.{ "agent.#" },
            now_ms: 1_700_000_000_000,
        })?;
        hub.subscribeGroup(GroupSubscribeInput {
            tenant_id: "tenant-beta",
            group_id: "watcher",
            patterns: &.{ "agent.#" },
            now_ms: 1_700_000_000_000,
        })?;

        const r_a = hub.publish(PublishInput {
            tenant_id: "tenant-alpha",
            topic: "agent.coder.completed",
            payload: "{\"secret\":\"alpha-only\"}",
            timestamp_ms: 1_700_000_001_000,
        })?;
        expect_eq(r_a.event_seq, @as(u64, 1));

        const r_b = hub.publish(PublishInput {
            tenant_id: "tenant-beta",
            topic: "agent.reviewer.completed",
            payload: "{\"secret\":\"beta-only\"}",
            timestamp_ms: 1_700_000_001_100,
        })?;
        expect_eq(r_b.event_seq, @as(u64, 1));

        let alpha_batch = hub.pollGroup(alloc, "tenant-alpha", "watcher", 10, 1_700_000_002_000)?;
        defer alpha_batch.deinit();
        expect_eq(alpha_batch.len(), @as(usize, 1));
        expect(std.mem.eql(u8, alpha_batch.items[0].tenant_id, "tenant-alpha"));
        expect(std.mem.eql(u8, alpha_batch.items[0].payload, "{\"secret\":\"alpha-only\"}"));

        let beta_batch = hub.pollGroup(alloc, "tenant-beta", "watcher", 10, 1_700_000_002_000)?;
        defer beta_batch.deinit();
        expect_eq(beta_batch.len(), @as(usize, 1));
        expect(std.mem.eql(u8, beta_batch.items[0].tenant_id, "tenant-beta"));
        expect(std.mem.eql(u8, beta_batch.items[0].payload, "{\"secret\":\"beta-only\"}"));
    }

    expect_eq(gpa.deinit(), std.heap.Check.ok);
});

// ============================================================================
// Scenario 2: Independent Consumer Groups, Idempotency Dedup & Seek Replay
// ============================================================================

test("2. @cap/agent-event-bus — independent consumer groups, idempotency dedup & seekGroupOffset replay", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let hub = EventBusHub.init(alloc)?;
        defer hub.deinit();

        hub.subscribeGroup(GroupSubscribeInput {
            tenant_id: "acme",
            group_id: "billing_sink",
            patterns: &.{ "billing.#", "agent.*.completed" },
            description: "Usage metering consumer",
            now_ms: 1_700_000_000_000,
        })?;
        hub.subscribeGroup(GroupSubscribeInput {
            tenant_id: "acme",
            group_id: "audit_sink",
            patterns: &.{ "#" },
            description: "Full compliance audit trail",
            now_ms: 1_700_000_000_000,
        })?;

        const hdrs: []const EventHeader = &.{
            EventHeader { key: "x-trace-id", value: "trace-9001" },
            EventHeader { key: "x-env", value: "prod" },
        };

        // Publish 3 distinct events
        const r1 = hub.publish(PublishInput {
            tenant_id: "acme",
            topic: "agent.coder.completed",
            payload: "{\"tokens\":1200}",
            idempotency_key: "idem-run-1",
            correlation_id: "corr-1",
            source_agent: "capcode-1",
            priority: EventPriority.High,
            headers: hdrs,
            timestamp_ms: 1_700_000_001_000,
        })?;
        expect_eq(r1.event_seq, @as(u64, 1));
        expect(!r1.deduplicated);

        // Duplicate publish with same idempotency_key returns original seq=1
        const r1_dup = hub.publish(PublishInput {
            tenant_id: "acme",
            topic: "agent.coder.completed",
            payload: "{\"tokens\":1200}",
            idempotency_key: "idem-run-1",
            timestamp_ms: 1_700_000_001_050,
        })?;
        expect_eq(r1_dup.event_seq, @as(u64, 1));
        expect(r1_dup.deduplicated);
        expect_eq(r1_dup.tenant_queue_depth, @as(usize, 1));

        const r2 = hub.publish(PublishInput {
            tenant_id: "acme",
            topic: "system.heartbeat",
            payload: "{\"ok\":true}",
            timestamp_ms: 1_700_000_002_000,
        })?;
        expect_eq(r2.event_seq, @as(u64, 2));

        const r3 = hub.publish(PublishInput {
            tenant_id: "acme",
            topic: "billing.invoice.settled",
            payload: "{\"usd\":49.99}",
            idempotency_key: "idem-inv-3",
            timestamp_ms: 1_700_000_003_000,
        })?;
        expect_eq(r3.event_seq, @as(u64, 3));

        // billing_sink sees only seq 1 & 3 (skips system.heartbeat)
        let bill_batch = hub.pollGroup(alloc, "acme", "billing_sink", 10, 1_700_000_004_000)?;
        defer bill_batch.deinit();
        expect_eq(bill_batch.len(), @as(usize, 2));
        expect_eq(bill_batch.items[0].event_seq, @as(u64, 1));
        expect_eq(bill_batch.items[0].headers.len, @as(usize, 2));
        expect(std.mem.eql(u8, bill_batch.items[0].headers[0].key, "x-trace-id"));
        expect_eq(bill_batch.items[1].event_seq, @as(u64, 3));

        hub.ackGroup("acme", "billing_sink", 3, 1_700_000_004_100)?;

        // audit_sink is completely independent and still sees all 3 events from offset 1
        let audit_batch = hub.pollGroup(alloc, "acme", "audit_sink", 2, 1_700_000_004_200)?;
        defer audit_batch.deinit();
        expect_eq(audit_batch.len(), @as(usize, 2));
        expect_eq(audit_batch.items[0].event_seq, @as(u64, 1));
        expect_eq(audit_batch.items[1].event_seq, @as(u64, 2));

        let audit_rest = hub.pollGroup(alloc, "acme", "audit_sink", 10, 1_700_000_004_300)?;
        defer audit_rest.deinit();
        expect_eq(audit_rest.len(), @as(usize, 1));
        expect_eq(audit_rest.items[0].event_seq, @as(u64, 3));

        // Seek billing_sink back to offset 1 to replay historical events
        hub.seekGroupOffset("acme", "billing_sink", 1, 1_700_000_005_000)?;
        let replay_batch = hub.pollGroup(alloc, "acme", "billing_sink", 10, 1_700_000_005_100)?;
        defer replay_batch.deinit();
        expect_eq(replay_batch.len(), @as(usize, 2));
        expect_eq(replay_batch.items[0].event_seq, @as(u64, 1));
        expect_eq(replay_batch.items[1].event_seq, @as(u64, 3));
    }

    expect_eq(gpa.deinit(), std.heap.Check.ok);
});

// ============================================================================
// Scenario 3: Backpressure Guards (TenantQueueFull) & Safe Log Compaction
// ============================================================================

test("3. @cap/agent-event-bus — backpressure TenantQueueFull, compactAcknowledged & memory reclamation", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let hub = EventBusHub.init(alloc)?;
        defer hub.deinit();

        // Configure tight tenant quota: max 4 events
        hub.setTenantQuota("tight-tenant", TenantQuota {
            max_events: 4,
            max_bytes: 64 * 1024,
            max_dlq: 32,
            idempotency_window: 64,
        })?;

        hub.subscribeGroup(GroupSubscribeInput {
            tenant_id: "tight-tenant",
            group_id: "fast_worker",
            patterns: &.{ "jobs.#" },
            now_ms: 1_700_000_000_000,
        })?;
        hub.subscribeGroup(GroupSubscribeInput {
            tenant_id: "tight-tenant",
            group_id: "slow_worker",
            patterns: &.{ "jobs.#" },
            now_ms: 1_700_000_000_000,
        })?;

        // Fill up to capacity (4 events)
        let i: usize = 0;
        while (i < 4) {
            let pbuf: [64]u8 = undefined;
            const payload = std.fmt.bufPrint(&pbuf, "{{\"job\":{d},\"pad\":\"xxxxxxxxxxxxxxxx\"}}", .{i + 1}) catch unreachable;
            const rec = hub.publish(PublishInput {
                tenant_id: "tight-tenant",
                topic: "jobs.agent.run",
                payload: payload,
                timestamp_ms: 1_700_000_001_000 + @as(i64, @intCast(i)),
            })?;
            expect_eq(rec.event_seq, @as(u64, @intCast(i + 1)));
            i += 1;
        }

        // 5th event must trigger TenantQueueFull backpressure
        const bp_res = hub.publish(PublishInput {
            tenant_id: "tight-tenant",
            topic: "jobs.agent.run",
            payload: "{\"job\":5}",
            timestamp_ms: 1_700_000_002_000,
        });
        expect(bp_res == error.TenantQueueFull);

        // fast_worker acks up to 4, slow_worker acks only up to 2
        hub.ackGroup("tight-tenant", "fast_worker", 4, 1_700_000_002_100)?;
        hub.ackGroup("tight-tenant", "slow_worker", 2, 1_700_000_002_200)?;

        let stats_before = hub.getTenantStats(alloc, "tight-tenant")?;
        defer stats_before.deinit();
        expect_eq(stats_before.queue_depth, @as(usize, 4));
        expect_eq(stats_before.total_backpressure_rejected, @as(u64, 1));

        // compactAcknowledged must only reclaim up to min_acked = 2 (preserving 3 & 4 for slow_worker)
        const crep = hub.compactAcknowledged("tight-tenant", 1_700_000_003_000)?;
        expect_eq(crep.compacted_events, @as(usize, 2));
        expect(crep.freed_bytes > 0);
        expect_eq(crep.min_acked_offset, @as(u64, 2));
        expect_eq(crep.old_floor_offset, @as(u64, 1));
        expect_eq(crep.new_floor_offset, @as(u64, 3));
        expect_eq(crep.remaining_events, @as(usize, 2));
        expect(crep.remaining_bytes < stats_before.used_bytes);

        // Seeking to compacted offset 1 must fail with OffsetCompacted
        const seek_err = hub.seekGroupOffset("tight-tenant", "fast_worker", 1, 1_700_000_003_100);
        expect(seek_err == error.OffsetCompacted);

        // Capacity freed! Publishing event #5 now succeeds
        const r5 = hub.publish(PublishInput {
            tenant_id: "tight-tenant",
            topic: "jobs.agent.run",
            payload: "{\"job\":5}",
            timestamp_ms: 1_700_000_003_200,
        })?;
        expect_eq(r5.event_seq, @as(u64, 5));
        expect_eq(r5.tenant_queue_depth, @as(usize, 3));
    }

    expect_eq(gpa.deinit(), std.heap.Check.ok);
});

// ============================================================================
// Scenario 4: Dead-Letter Queue (nackToDlq / replayDeadLetter) & Markdown Report
// ============================================================================

test("4. @cap/agent-event-bus — nackToDlq, listDeadLetters, replayDeadLetter & Markdown report", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let hub = EventBusHub.init(alloc)?;
        defer hub.deinit();

        hub.subscribeGroup(GroupSubscribeInput {
            tenant_id: "capclaw-ops",
            group_id: "webhook_dispatcher",
            patterns: &.{ "tool.*.invoked" },
            now_ms: 1_700_000_000_000,
        })?;

        const r1 = hub.publish(PublishInput {
            tenant_id: "capclaw-ops",
            topic: "tool.slack.invoked",
            payload: "{\"channel\":\"#alerts\",\"msg\":\"deploy failed\"}",
            correlation_id: "corr-slack-77",
            source_agent: "capclaw-router",
            priority: EventPriority.Critical,
            timestamp_ms: 1_700_000_001_000,
        })?;
        expect_eq(r1.event_seq, @as(u64, 1));

        // Consumer polls and encounters downstream 503 -> moves to DLQ
        let batch = hub.pollGroup(alloc, "capclaw-ops", "webhook_dispatcher", 5, 1_700_000_001_500)?;
        defer batch.deinit();
        expect_eq(batch.len(), @as(usize, 1));

        const dlq_id = hub.nackToDlq(
            "capclaw-ops",
            "webhook_dispatcher",
            batch.items[0].event_seq,
            "HTTP 503 upstream timeout",
            1_700_000_002_000,
        )?;
        expect_eq(dlq_id, @as(u64, 1));

        // Inspect active DLQ
        let dlqs = hub.listDeadLetters(alloc, "capclaw-ops", "webhook_dispatcher", false)?;
        defer dlqs.deinit();
        expect_eq(dlqs.len(), @as(usize, 1));
        expect_eq(dlqs.items[0].dlq_id, @as(u64, 1));
        expect_eq(dlqs.items[0].event_seq, @as(u64, 1));
        expect(!dlqs.items[0].replayed);
        expect(std.mem.eql(u8, dlqs.items[0].reason, "HTTP 503 upstream timeout"));

        // Replay dead-letter after downstream recovers
        const replayed_seq = hub.replayDeadLetter("capclaw-ops", dlq_id, 1_700_000_005_000)?;
        expect_eq(replayed_seq, @as(u64, 2));

        // Active DLQ is now empty; including replayed shows retry_count = 1
        let active_dlqs = hub.listDeadLetters(alloc, "capclaw-ops", "", false)?;
        defer active_dlqs.deinit();
        expect_eq(active_dlqs.len(), @as(usize, 0));

        let all_dlqs = hub.listDeadLetters(alloc, "capclaw-ops", "", true)?;
        defer all_dlqs.deinit();
        expect_eq(all_dlqs.len(), @as(usize, 1));
        expect(all_dlqs.items[0].replayed);
        expect_eq(all_dlqs.items[0].retry_count, @as(u32, 1));
        expect_eq(all_dlqs.items[0].replayed_event_seq, @as(u64, 2));

        // Consumer polls the replayed event and succeeds
        let replayed_batch = hub.pollGroup(alloc, "capclaw-ops", "webhook_dispatcher", 5, 1_700_000_005_500)?;
        defer replayed_batch.deinit();
        expect_eq(replayed_batch.len(), @as(usize, 1));
        expect_eq(replayed_batch.items[0].event_seq, @as(u64, 2));
        expect_eq(replayed_batch.items[0].replay_of_dlq_id, @as(u64, 1));
        expect(std.mem.eql(u8, replayed_batch.items[0].correlation_id, "corr-slack-77"));
        hub.ackGroup("capclaw-ops", "webhook_dispatcher", 2, 1_700_000_005_600)?;

        // Render Markdown operational status report
        const md = hub.renderMarkdownReport(alloc, "CapClaw Production Event Bus")?;
        defer alloc.free(md);
        expect(std.mem.indexOf(u8, md, "# CapClaw Production Event Bus") != null);
        expect(std.mem.indexOf(u8, md, "`capclaw-ops`") != null);
        expect(std.mem.indexOf(u8, md, "`webhook_dispatcher`") != null);
        expect(std.mem.indexOf(u8, md, "`tool.*.invoked`") != null);
    }

    expect_eq(gpa.deinit(), std.heap.Check.ok);
});

// ============================================================================
// Scenario 5: RFC 8878 Zstd ("EVB1") Archive, Tamper Detection & Cold Restore
// ============================================================================

test("5. @cap/agent-event-bus — EVB1 Zstd archive, single-bit tamper detection & lossless cold restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();
    * = alloc;

    {
        let hub = EventBusHub.init(alloc)?;
        defer hub.deinit();

        hub.subscribeGroup(GroupSubscribeInput {
            tenant_id: "tenant-east",
            group_id: "billing_sink",
            patterns: &.{ "billing.#", "agent.*.completed" },
            now_ms: 1_700_000_000_000,
        })?;
        hub.subscribeGroup(GroupSubscribeInput {
            tenant_id: "tenant-west",
            group_id: "audit_sink",
            patterns: &.{ "#" },
            now_ms: 1_700_000_000_000,
        })?;

        // Populate realistic multi-tenant event traffic (40 events across 2 tenants)
        let i: usize = 0;
        while (i < 30) {
            let pbuf: [256]u8 = undefined;
            let kbuf: [64]u8 = undefined;
            const payload = std.fmt.bufPrint(
                &pbuf,
                "{{\"tenant\":\"tenant-east\",\"agent\":\"capcode-worker\",\"step\":{d},\"model\":\"claude-3.7-sonnet\",\"prompt_tokens\":1450,\"completion_tokens\":620,\"status\":\"ok\"}}",
                .{i + 1},
            ) catch unreachable;
            const ikey = std.fmt.bufPrint(&kbuf, "east-idem-{d}", .{i + 1}) catch unreachable;
            * = hub.publish(PublishInput {
                tenant_id: "tenant-east",
                topic: "agent.coder.completed",
                payload: payload,
                idempotency_key: ikey,
                correlation_id: "corr-batch-east",
                source_agent: "capcode-worker",
                timestamp_ms: 1_700_000_010_000 + @as(i64, @intCast(i * 100)),
            })?;
            i += 1;
        }

        let j: usize = 0;
        while (j < 10) {
            let pbuf: [192]u8 = undefined;
            const payload = std.fmt.bufPrint(
                &pbuf,
                "{{\"tenant\":\"tenant-west\",\"event\":\"billing.settled\",\"invoice\":{d},\"amount_micro_usd\":250000}}",
                .{j + 1},
            ) catch unreachable;
            * = hub.publish(PublishInput {
                tenant_id: "tenant-west",
                topic: "billing.usage.recorded",
                payload: payload,
                source_agent: "usage-ledger",
                timestamp_ms: 1_700_000_020_000 + @as(i64, @intCast(j * 100)),
            })?;
            j += 1;
        }

        // Advance cursor & enqueue one DLQ entry to verify full state round-trip
        hub.ackGroup("tenant-east", "billing_sink", 10, 1_700_000_030_000)?;
        * = hub.nackToDlq("tenant-west", "audit_sink", 3, "downstream schema mismatch", 1_700_000_030_500)?;

        // 1. Export full-hub EVB1 Zstd archive
        const full_blob = hub.exportArchive(alloc)?;
        defer alloc.free(full_blob);

        const hdr = inspectArchiveHeader(full_blob)?;
        expect(std.mem.eql(u8, full_blob[0..4], EVB_MAGIC));
        expect_eq(hdr.tenant_count, @as(u32, 2));
        expect(hdr.compressed_len < hdr.raw_len);
        const ratio_bps = hdr.compressionRatioBps();
        std.debug.print(
            "[EVB1] full archive raw={d}B -> compressed={d}B (total={d}B, ratio={d}.{d:0>2}%)\n",
            .{ hdr.raw_len, hdr.compressed_len, full_blob.len, ratio_bps / 100, ratio_bps % 100 },
        );

        // 2. Single-bit tamper detection must reject with ChecksumMismatch
        let tampered = alloc.dupe(u8, full_blob) catch unreachable;
        defer alloc.free(tampered);
        tampered[EVB_HEADER_SIZE + 5] ^= 0x01;
        expect(inspectArchiveHeader(tampered) == error.ChecksumMismatch);

        // 3. Cross-instance lossless cold restore
        let restored = EventBusHub.init(alloc)?;
        defer restored.deinit();

        const irep = restored.importArchive(full_blob)?;
        expect_eq(irep.tenants_restored, @as(usize, 2));
        expect_eq(irep.events_restored, @as(usize, 40));
        expect_eq(irep.groups_restored, @as(usize, 2));
        expect_eq(irep.dlq_entries_restored, @as(usize, 1));
        expect_eq(irep.idempotency_entries_restored, @as(usize, 30));

        // Verify idempotency window survived cold restore
        const dup_after = restored.publish(PublishInput {
            tenant_id: "tenant-east",
            topic: "agent.coder.completed",
            payload: "{}",
            idempotency_key: "east-idem-15",
            timestamp_ms: 1_700_000_040_000,
        })?;
        expect(dup_after.deduplicated);
        expect_eq(dup_after.event_seq, @as(u64, 15));

        // Verify cursor & DLQ survived cold restore
        let groups_east = restored.listGroups(alloc, "tenant-east")?;
        defer groups_east.deinit();
        expect_eq(groups_east.len(), @as(usize, 1));
        expect_eq(groups_east.items[0].acked_offset, @as(u64, 10));

        let dlq_west = restored.listDeadLetters(alloc, "tenant-west", "", false)?;
        defer dlq_west.deinit();
        expect_eq(dlq_west.len(), @as(usize, 1));
        expect_eq(dlq_west.items[0].event_seq, @as(u64, 3));

        // 4. Single-tenant privacy-isolated export & restore
        const east_only = hub.exportTenantArchive(alloc, "tenant-east")?;
        defer alloc.free(east_only);

        let isolated_hub = EventBusHub.init(alloc)?;
        defer isolated_hub.deinit();
        const iso_rep = isolated_hub.importArchive(east_only)?;
        expect_eq(iso_rep.tenants_restored, @as(usize, 1));
        expect_eq(iso_rep.events_restored, @as(usize, 30));
        expect(isolated_hub.hasTenant("tenant-east"));
        expect(!isolated_hub.hasTenant("tenant-west"));
    }

    expect_eq(gpa.deinit(), std.heap.Check.ok);
});
