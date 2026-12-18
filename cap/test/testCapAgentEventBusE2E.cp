// Multi-Tenant Event-Driven Agent Bus, Backpressure, DLQ Replay & Cold Hibernation Full-Stack E2E Test (Batch 130a)
//
// Exercises 7 pure-CP, zero-FFI packages in a unified event-driven multi-tenant Agent platform pipeline
// under a single `std.heap.DebugAllocator(.{})` per test with strict 0-bytes-leaked verification:
//   1. @cap/agent-event-bus      — AMQP/NATS wildcard topic routing (`*`/`#`), independent consumer-group
//                                  cursors, sliding-window idempotency dedup, per-tenant backpressure
//                                  (`TenantQueueFull`), `compactAcknowledged` log reclamation, DLQ
//                                  (`nackToDlq` / `replayDeadLetter`), `seekGroupOffset` replay & "EVB1" Zstd archive
//   2. @cap/agent-cron-scheduler — 5-field POSIX Cron scheduling, anti-thundering-herd jitter & "CRN1" Zstd archive
//   3. @cap/agent-billing-ledger — 64-bit integer micro-USD double-entry prepaid ledger & "BLG1" Zstd archive
//   4. @cap/agent-webhook-sink   — Outbound SSRF URL firewall & HMAC-SHA256 replay-resistant signing
//   5. @cap/agent-telemetry-hub  — Multi-tenant Trace/Span recording & OTLP/JSON export
//   6. @cap/agent-audit-trail    — Tamper-evident SHA-256 hash chain, secret auto-redaction & "AUD1" Zstd archive
//   7. @cap/agent-memory-sync    — Hot -> Warm -> Cold tiered compression & "AMS1" cold hydration
//
// Scenarios:
//   1. CronSchedulerHub Fire -> EventBusHub (`cron.job.fired` + `billing.usage.settled`) -> 3 Independent
//      Consumer Groups (`billing_sink` `billing.#`, `webhook_sink` `*.job.*`, `telemetry_sink` `#`)
//      -> BillingLedgerHub + SSRF-Safe HMAC-SHA256 WebhookSinkHub + TelemetryHub OTLP/JSON Export
//      -> `compactAcknowledged` Safe Log Truncation & Memory Reclamation
//   2. `TenantQueueFull` Backpressure Guard + Idempotency Key Dedup + `nackToDlq` / `replayDeadLetter`
//      Recovery + `seekGroupOffset` Historical Replay + `AuditTrailHub` SHA-256 Tamper-Evident Trail
//   3. Multi-Tenant "EVB1" + "CRN1" + "BLG1" + "AUD1" Zstd Archives via TieredMemoryPool ("AMS1")
//      -> Cross-Tenant Isolation (`TenantMismatch`) + Single-Bit Tamper Detection (`ChecksumMismatch`)
//      -> Lossless Cold Restore to Brand-New Instances & Continuation (0 bytes leaked)

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    EVB_MAGIC,
    EVB_HEADER_SIZE,
    EventBusError,
    EventPriority,
    TenantQuota,
    EventHeader,
    PublishInput,
    GroupSubscribeInput,
    EventBusHub,
    inspectArchiveHeader as inspectEvbArchiveHeader,
} from "@cap/agent-event-bus";

import {
    CRN_MAGIC,
    CRN_HEADER_SIZE,
    CronSchedulerError,
    CronJobConfig,
    IntervalJobConfig,
    CronSchedulerHub,
    dateTimeToEpochSec,
    inspectArchiveHeader as inspectCrnArchiveHeader,
} from "@cap/agent-cron-scheduler";

import {
    BLG_MAGIC,
    BLG_HEADER_SIZE,
    MICRO_USD_PER_USD,
    BPS_BASE,
    BillingError,
    TokenUsageInput,
    TenantAccountConfig,
    BillingLedgerHub,
    inspectArchiveHeader as inspectBlgArchiveHeader,
} from "@cap/agent-billing-ledger";

import {
    WebhookError,
    EndpointStatus,
    UrlValidationOptions,
    EndpointConfig,
    WebhookSinkHub,
    validateWebhookUrl,
    verifyWebhookSignature,
} from "@cap/agent-webhook-sink";

import {
    SpanKind,
    SpanStatus,
    SpanInput,
    TelemetryHub,
} from "@cap/agent-telemetry-hub";

import {
    AUD_MAGIC,
    REDACTED_MARKER,
    AuditCategory,
    AuditEventInput,
    AuditArchive,
    AuditTrailHub,
    hashEql,
    inspectArchiveHeader as inspectAudArchiveHeader,
} from "@cap/agent-audit-trail";

import {
    AMS_MAGIC,
    MemorySyncError,
    MemoryTier,
    EntryPriority,
    PoolConfig,
    ColdFrameBatch,
    TieredMemoryPool,
    inspectColdFrameHeader,
} from "@cap/agent-memory-sync";

fn containsSubstr(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) {
        if (std.mem.eql(u8, haystack[i .. i + needle.len], needle)) {
            return true;
        }
        i += 1;
    }
    return false;
}

// ============================================================================
// Scenario 1:
// CronSchedulerHub -> EventBusHub (`cron.job.fired` & `billing.usage.settled`)
// -> 3 Independent Consumer Groups (`billing_sink`, `webhook_sink`, `telemetry_sink`)
// -> BillingLedgerHub + Anti-SSRF HMAC-SHA256 WebhookSinkHub + TelemetryHub OTLP/JSON
// -> `compactAcknowledged` Safe Log Truncation
// ============================================================================

test("Scenario 1: Cron -> EventBus 3-Group Fan-Out -> Billing + SSRF-Safe Webhook + OTLP/JSON -> Compaction", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-evb-prod";
        const whk_secret = "whsec_evb_prod_130a_hmac_key";
        const base_ms: i64 = dateTimeToEpochSec(2026, 8, 10, 8, 0, 0, 0) * 1000;
        const nine_am_ms: i64 = dateTimeToEpochSec(2026, 8, 10, 9, 0, 0, 0) * 1000;
        const nine_am_u64: u64 = @intCast(nine_am_ms);

        let cron = CronSchedulerHub.init(alloc);
        defer cron.deinit();

        let bus = EventBusHub.init(alloc)?;
        defer bus.deinit();

        let billing = BillingLedgerHub.init(alloc);
        defer billing.deinit();
        billing.registerDefaultPresets()?;

        let whk = WebhookSinkHub.init(alloc);
        defer whk.deinit();

        let tel = TelemetryHub.init(alloc);
        defer tel.deinit();

        // 1. Provision billing account for tenant-evb-prod ($10.00 prepaid)
        billing.createTenant(TenantAccountConfig {
            tenant_id: tenant,
            initial_balance_micro_usd: 10 * MICRO_USD_PER_USD,
            credit_limit_micro_usd: 1 * MICRO_USD_PER_USD,
            rate_bps: BPS_BASE,
            low_balance_threshold_micro_usd: 1 * MICRO_USD_PER_USD,
            created_at_ms: @intCast(base_ms),
        })?;

        // 2. Register 3 independent consumer groups on EventBusHub
        bus.subscribeGroup(GroupSubscribeInput {
            tenant_id: tenant,
            group_id: "billing_sink",
            patterns: &.{ "billing.#" },
            description: "Usage settlement consumer",
            now_ms: base_ms,
        })?;
        bus.subscribeGroup(GroupSubscribeInput {
            tenant_id: tenant,
            group_id: "webhook_sink",
            patterns: &.{ "*.job.*" },
            description: "Outbound cron job webhook dispatcher",
            now_ms: base_ms,
        })?;
        bus.subscribeGroup(GroupSubscribeInput {
            tenant_id: tenant,
            group_id: "telemetry_sink",
            patterns: &.{ "#" },
            description: "Full-firehose OTLP trace exporter",
            now_ms: base_ms,
        })?;

        // 3. Register a daily Cron job & fire it at 09:01:00 UTC
        cron.registerCronJob(CronJobConfig {
            tenant_id: tenant,
            job_id: "daily-usage-rollup",
            agent_id: "finops-cron-agent",
            cron_expr: "0 9 * * *",
            payload: "{\"job\":\"daily-usage-rollup\",\"model\":\"claude-sonnet-4\"}",
            tz_offset_minutes: 0,
            jitter_max_ms: 30_000,
            misfire_policy: .CoalesceOne,
            now_ms: base_ms,
        })?;

        let due_runs = cron.pollTenantDueRuns(alloc, tenant, nine_am_ms + 60_000, 10)?;
        defer due_runs.deinit();
        expect_eq(due_runs.len(), 1 as usize);
        const run = &due_runs.items[0];
        expect(std.mem.eql(u8, run.job_id, "daily-usage-rollup"));

        // Publish `cron.job.fired` (seq 1)
        const trace_hdrs: [2]EventHeader = [
            EventHeader { key: "x-trace-id", value: "trace-evb-130a-001" },
            EventHeader { key: "x-cron-job", value: "daily-usage-rollup" },
        ];
        const pub1 = bus.publish(PublishInput {
            tenant_id: tenant,
            topic: "cron.job.fired",
            payload: run.payload,
            idempotency_key: "idem-cron-fire-001",
            correlation_id: "trace-evb-130a-001",
            source_agent: "agent-cron-scheduler",
            priority: EventPriority.High,
            headers: &trace_hdrs,
            timestamp_ms: nine_am_ms + 60_050,
        })?;
        expect_eq(pub1.event_seq, 1 as u64);

        // Complete the cron run & publish `billing.usage.settled` (seq 2) and `cron.job.completed` (seq 3)
        cron.completeRun(tenant, run.run_id, run.lease_token, nine_am_ms + 61_000)?;

        const pub2 = bus.publish(PublishInput {
            tenant_id: tenant,
            topic: "billing.usage.settled",
            payload: "{\"model\":\"claude-sonnet-4\",\"input_tokens\":50000,\"cached_input_tokens\":100000,\"output_tokens\":4000}",
            idempotency_key: "idem-bill-settle-001",
            correlation_id: "trace-evb-130a-001",
            source_agent: "finops-cron-agent",
            priority: EventPriority.Normal,
            headers: &trace_hdrs,
            timestamp_ms: nine_am_ms + 61_100,
        })?;
        expect_eq(pub2.event_seq, 2 as u64);

        const pub3 = bus.publish(PublishInput {
            tenant_id: tenant,
            topic: "cron.job.completed",
            payload: "{\"job\":\"daily-usage-rollup\",\"status\":\"succeeded\"}",
            idempotency_key: "idem-cron-done-001",
            correlation_id: "trace-evb-130a-001",
            source_agent: "agent-cron-scheduler",
            priority: EventPriority.Normal,
            headers: &trace_hdrs,
            timestamp_ms: nine_am_ms + 61_200,
        })?;
        expect_eq(pub3.event_seq, 3 as u64);

        // 4. Consumer Group A (`billing_sink` -> `billing.#`): sees ONLY seq 2 -> settles BillingLedgerHub
        let bill_batch = bus.pollGroup(alloc, tenant, "billing_sink", 10, nine_am_ms + 62_000)?;
        defer bill_batch.deinit();
        expect_eq(bill_batch.len(), 1 as usize);
        expect_eq(bill_batch.items[0].event_seq, 2 as u64);
        expect(std.mem.eql(u8, bill_batch.items[0].topic, "billing.usage.settled"));

        const usage_rec = billing.recordUsage(
            tenant,
            "idem-evb-bill-seq-2",
            TokenUsageInput {
                model_id: "claude-sonnet-4",
                agent_id: "finops-cron-agent",
                input_tokens: 50_000,
                cached_input_tokens: 100_000,
                output_tokens: 4_000,
            },
            nine_am_u64 + 62_050,
            "EventBus billing.usage.settled seq=2",
        )?;
        expect(!usage_rec.idempotent_replay);
        expect(usage_rec.balance_after_micro_usd < 10 * MICRO_USD_PER_USD);
        const chain_ok = billing.verifyTenantLedgerChain(tenant)?;
        expect(chain_ok.valid);
        expect(chain_ok.balance_invariant_ok);

        // billing_sink acks seq 2
        bus.ackGroup(tenant, "billing_sink", 2, nine_am_ms + 62_100)?;

        // 5. Consumer Group B (`webhook_sink` -> `*.job.*`): sees seq 1 & seq 3 -> SSRF-safe HMAC-SHA256 WebhookSinkHub
        const cron_filters: [1][]const u8 = ["cron.*"];
        // Verify SSRF firewall blocks metadata IP & IPv4-mapped IPv6 loopback
        let ssrf_meta_blocked = false;
        * = validateWebhookUrl("http://169.254.169.254/latest/meta-data", UrlValidationOptions {
            allow_insecure_http_for_test: true,
        }) catch |e| {
            if (e == WebhookError.SsrfBlocked) ssrf_meta_blocked = true;
        };
        expect(ssrf_meta_blocked);

        let ssrf_v6_blocked = false;
        whk.registerEndpoint(EndpointConfig {
            endpoint_id: "ep-bad-v6",
            tenant_id: tenant,
            url: "https://[::ffff:127.0.0.1]/hook",
            secret: "whsec_blocked",
            event_filters: &cron_filters,
        }) catch |e| {
            if (e == WebhookError.SsrfBlocked) ssrf_v6_blocked = true;
        };
        expect(ssrf_v6_blocked);

        // Register legitimate HTTPS webhook endpoint
        whk.registerEndpoint(EndpointConfig {
            endpoint_id: "ep-cron-ops",
            tenant_id: tenant,
            url: "https://ops.evb-prod.example.com/webhooks/cron",
            secret: whk_secret,
            event_filters: &cron_filters,
        })?;

        let whk_events = bus.pollGroup(alloc, tenant, "webhook_sink", 10, nine_am_ms + 62_200)?;
        defer whk_events.deinit();
        expect_eq(whk_events.len(), 2 as usize);
        expect_eq(whk_events.items[0].event_seq, 1 as u64);
        expect_eq(whk_events.items[1].event_seq, 3 as u64);

        let wi: usize = 0;
        while (wi < whk_events.len()) {
            const ev = &whk_events.items[wi];
            const fanned = whk.enqueueEvent(tenant, ev.topic, ev.payload, nine_am_u64 + 62_300 + ((wi as u64) * 10))?;
            expect_eq(fanned, 1 as usize);
            wi += 1;
        }

        let deliveries = whk.claimDueDeliveries(alloc, nine_am_u64 + 62_400, 10)?;
        defer deliveries.deinit();
        expect_eq(deliveries.len(), 2 as usize);

        const receiver_sec: u64 = ((nine_am_u64 + 62_400) / 1000) + 2;
        let di: usize = 0;
        while (di < deliveries.len()) {
            const d = &deliveries.items.items[di];
            verifyWebhookSignature(whk_secret, d.payload, d.signature_header, receiver_sec, 300)?;

            let bad_sig_rejected = false;
            verifyWebhookSignature("whsec_wrong_secret", d.payload, d.signature_header, receiver_sec, 300) catch |e| {
                if (e == WebhookError.SignatureMismatch) bad_sig_rejected = true;
            };
            expect(bad_sig_rejected);

            whk.recordDeliverySuccess(d.delivery_id, nine_am_u64 + 62_500 + ((di as u64) * 10))?;
            di += 1;
        }
        const ep_snap = whk.getEndpointSnapshot(tenant, "ep-cron-ops")?;
        expect(ep_snap.status == EndpointStatus.Active);
        expect_eq(ep_snap.total_succeeded, 2 as u64);

        bus.ackGroup(tenant, "webhook_sink", 3, nine_am_ms + 62_600)?;

        // 6. Consumer Group C (`telemetry_sink` -> `#`): sees ALL 3 events -> TelemetryHub OTLP/JSON export
        let tel_events = bus.pollGroup(alloc, tenant, "telemetry_sink", 10, nine_am_ms + 62_700)?;
        defer tel_events.deinit();
        expect_eq(tel_events.len(), 3 as usize);
        expect_eq(tel_events.items[0].event_seq, 1 as u64);
        expect_eq(tel_events.items[1].event_seq, 2 as u64);
        expect_eq(tel_events.items[2].event_seq, 3 as u64);

        let ti: usize = 0;
        while (ti < tel_events.len()) {
            const ev = &tel_events.items[ti];
            let sbuf: [32]u8 = undefined;
            const span_id = std.fmt.bufPrint(&sbuf, "span-evb-{d}", .{ev.event_seq}) catch unreachable;
            * = tel.recordSpan(SpanInput {
                tenant_id: tenant,
                trace_id: ev.correlation_id,
                span_id: span_id,
                kind: if (ev.event_seq == 2) SpanKind.LlmCall else SpanKind.ToolExec,
                name: ev.topic,
                start_ms: nine_am_u64 + 60_000 + ((ti as u64) * 200),
                duration_ms: 85 + ((ti as u64) * 25),
                input_tokens: if (ev.event_seq == 2) 50_000 else 0,
                output_tokens: if (ev.event_seq == 2) 4_000 else 0,
                status: SpanStatus.Ok,
            })?;
            ti += 1;
        }

        const otlp_json = tel.exportTraceOtlpJson(tenant, "trace-evb-130a-001", alloc)?;
        defer alloc.free(otlp_json);
        expect(containsSubstr(otlp_json, "\"resourceSpans\""));
        expect(containsSubstr(otlp_json, "trace-evb-130a-001"));
        expect(containsSubstr(otlp_json, "cron.job.fired"));
        expect(containsSubstr(otlp_json, "billing.usage.settled"));
        expect(containsSubstr(otlp_json, "cron.job.completed"));

        bus.ackGroup(tenant, "telemetry_sink", 3, nine_am_ms + 62_800)?;

        // 7. Safe Log Compaction: min_acked across the 3 groups is 2 (billing_sink=2, webhook_sink=3, telemetry_sink=3)
        let stats_before = bus.getTenantStats(alloc, tenant)?;
        defer stats_before.deinit();
        expect_eq(stats_before.queue_depth, 3 as usize);

        const compact1 = bus.compactAcknowledged(tenant, nine_am_ms + 63_000)?;
        expect_eq(compact1.min_acked_offset, 2 as u64);
        expect_eq(compact1.compacted_events, 2 as usize);
        expect_eq(compact1.new_floor_offset, 3 as u64);
        expect_eq(compact1.remaining_events, 1 as usize);
        expect(compact1.freed_bytes > 0);
        expect(compact1.remaining_bytes < stats_before.used_bytes);

        // Once billing_sink advances past seq 3, remaining event 3 is reclaimed cleanly
        bus.ackGroup(tenant, "billing_sink", 3, nine_am_ms + 63_100)?;
        const compact2 = bus.compactAcknowledged(tenant, nine_am_ms + 63_200)?;
        expect_eq(compact2.compacted_events, 1 as usize);
        expect_eq(compact2.remaining_events, 0 as usize);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2:
// `TenantQueueFull` Backpressure Guard + Idempotency Dedup + `nackToDlq` /
// `replayDeadLetter` Recovery + `seekGroupOffset` Replay + `AuditTrailHub`
// ============================================================================

test("Scenario 2: Backpressure TenantQueueFull + Idempotency + DLQ Replay + Seek + SHA-256 AuditTrail", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-evb-ops";
        const t0: i64 = 1_780_000_000_000;

        let bus = EventBusHub.init(alloc)?;
        defer bus.deinit();

        let aud = AuditTrailHub.init(alloc);
        defer aud.deinit();

        // 1. Configure tight per-tenant backpressure quota (max 4 events)
        bus.setTenantQuota(tenant, TenantQuota {
            max_events: 4,
            max_bytes: 64 * 1024,
            max_dlq: 16,
            idempotency_window: 64,
        })?;

        bus.subscribeGroup(GroupSubscribeInput {
            tenant_id: tenant,
            group_id: "dispatch_worker",
            patterns: &.{ "ops.#", "billing.#" },
            now_ms: t0,
        })?;

        // 2. Publish event #1 with idempotency_key + verify exact deduplication on retry
        const r1 = bus.publish(PublishInput {
            tenant_id: tenant,
            topic: "ops.alert.triggered",
            payload: "{\"alert\":\"cpu_high\",\"node\":\"worker-01\"}",
            idempotency_key: "idem-ops-001",
            correlation_id: "corr-ops-1",
            source_agent: "ops-monitor",
            priority: EventPriority.High,
            timestamp_ms: t0 + 100,
        })?;
        expect_eq(r1.event_seq, 1 as u64);
        expect(!r1.deduplicated);

        const r1_dup = bus.publish(PublishInput {
            tenant_id: tenant,
            topic: "ops.alert.triggered",
            payload: "{\"alert\":\"cpu_high\",\"node\":\"worker-01\"}",
            idempotency_key: "idem-ops-001",
            timestamp_ms: t0 + 150,
        })?;
        expect(r1_dup.deduplicated);
        expect_eq(r1_dup.event_seq, 1 as u64);
        expect_eq(r1_dup.tenant_queue_depth, 1 as usize);

        // Fill remaining 3 slots (seq 2, 3, 4)
        const r2 = bus.publish(PublishInput {
            tenant_id: tenant,
            topic: "ops.webhook.dispatch",
            payload: "{\"target\":\"pagerduty\",\"incident\":42}",
            idempotency_key: "idem-ops-002",
            correlation_id: "corr-ops-2",
            source_agent: "ops-router",
            priority: EventPriority.Critical,
            timestamp_ms: t0 + 200,
        })?;
        expect_eq(r2.event_seq, 2 as u64);

        const r3 = bus.publish(PublishInput {
            tenant_id: tenant,
            topic: "billing.usage.recorded",
            payload: "{\"tokens\":8500}",
            idempotency_key: "idem-ops-003",
            timestamp_ms: t0 + 300,
        })?;
        expect_eq(r3.event_seq, 3 as u64);

        const r4 = bus.publish(PublishInput {
            tenant_id: tenant,
            topic: "ops.health.ok",
            payload: "{\"healthy\":true}",
            idempotency_key: "idem-ops-004",
            timestamp_ms: t0 + 400,
        })?;
        expect_eq(r4.event_seq, 4 as u64);

        // 3. 5th publish must hit hard TenantQueueFull backpressure guard
        let bp_triggered = false;
        * = bus.publish(PublishInput {
            tenant_id: tenant,
            topic: "ops.overflow.drop",
            payload: "{\"overflow\":true}",
            timestamp_ms: t0 + 500,
        }) catch |e| {
            if (e == EventBusError.TenantQueueFull) bp_triggered = true;
        };
        expect(bp_triggered);

        // Record backpressure rejection in AuditTrailHub (also verifying secret auto-redaction)
        * = aud.recordEvent(tenant, AuditEventInput {
            ts_ms: t0 + 510,
            category: AuditCategory.BudgetEvent,
            actor_id: "agent-event-bus",
            action: "event_bus.backpressure_rejected",
            summary: "TenantQueueFull (4/4) rejected ops.overflow.drop; token sk-proj-evbsecret1111222233334444 redacted",
        })?;

        // 4. Consumer polls batch, fails on seq 2 -> nackToDlq -> audit trail records DLQ isolation
        let batch = bus.pollGroup(alloc, tenant, "dispatch_worker", 10, t0 + 600)?;
        defer batch.deinit();
        expect_eq(batch.len(), 4 as usize);

        const dlq_id = bus.nackToDlq(
            tenant,
            "dispatch_worker",
            2,
            "HTTP 503 downstream timeout",
            t0 + 650,
        )?;
        expect_eq(dlq_id, 1 as u64);

        let active_dlq = bus.listDeadLetters(alloc, tenant, "dispatch_worker", false)?;
        defer active_dlq.deinit();
        expect_eq(active_dlq.len(), 1 as usize);
        expect_eq(active_dlq.items[0].event_seq, 2 as u64);
        expect(!active_dlq.items[0].replayed);

        * = aud.recordEvent(tenant, AuditEventInput {
            ts_ms: t0 + 660,
            category: AuditCategory.ToolExec,
            actor_id: "dispatch_worker",
            action: "event_bus.dlq_enqueued",
            summary: "Moved seq=2 ops.webhook.dispatch to DLQ #1 due to HTTP 503 downstream timeout",
        })?;

        // nackToDlq advanced acked_offset past poison-pill seq 2 -> compactAcknowledged reclaims seq 1 & 2
        const crep = bus.compactAcknowledged(tenant, t0 + 750)?;
        expect_eq(crep.compacted_events, 2 as usize);
        expect_eq(crep.new_floor_offset, 3 as u64);

        // 5. Replay dead-letter after downstream recovery -> appends as seq 5
        const replayed_seq = bus.replayDeadLetter(tenant, dlq_id, t0 + 1_000)?;
        expect_eq(replayed_seq, 5 as u64);

        let active_dlq_after = bus.listDeadLetters(alloc, tenant, "dispatch_worker", false)?;
        defer active_dlq_after.deinit();
        expect_eq(active_dlq_after.len(), 0 as usize);

        let replay_poll = bus.pollGroup(alloc, tenant, "dispatch_worker", 10, t0 + 1_100)?;
        defer replay_poll.deinit();
        expect_eq(replay_poll.len(), 1 as usize);
        expect_eq(replay_poll.items[0].event_seq, 5 as u64);
        expect_eq(replay_poll.items[0].replay_of_dlq_id, dlq_id);
        expect(std.mem.eql(u8, replay_poll.items[0].correlation_id, "corr-ops-2"));
        bus.ackGroup(tenant, "dispatch_worker", 5, t0 + 1_150)?;

        * = aud.recordEvent(tenant, AuditEventInput {
            ts_ms: t0 + 1_160,
            category: AuditCategory.ToolExec,
            actor_id: "dispatch_worker",
            action: "event_bus.dlq_replayed",
            summary: "Replayed DLQ #1 as seq=5 and acknowledged delivery",
        })?;

        // 6. Historical replay via seekGroupOffset:
        //    - compacted offset 2 must fail with OffsetCompacted
        let seek_compacted = false;
        bus.seekGroupOffset(tenant, "dispatch_worker", 2, t0 + 1_200) catch |e| {
            if (e == EventBusError.OffsetCompacted) seek_compacted = true;
        };
        expect(seek_compacted);

        //    - uncompacted offset 3 replays events 3, 4, 5 deterministically
        bus.seekGroupOffset(tenant, "dispatch_worker", 3, t0 + 1_250)?;
        let hist_batch = bus.pollGroup(alloc, tenant, "dispatch_worker", 10, t0 + 1_300)?;
        defer hist_batch.deinit();
        expect_eq(hist_batch.len(), 3 as usize);
        expect_eq(hist_batch.items[0].event_seq, 3 as u64);
        expect_eq(hist_batch.items[1].event_seq, 4 as u64);
        expect_eq(hist_batch.items[2].event_seq, 5 as u64);

        // 7. Verify tamper-evident SHA-256 audit chain & secret redaction
        const aud_ver = aud.verifyTenantChain(tenant)?;
        expect(aud_ver.ok);
        expect_eq(aud_ver.verified_events, 3 as usize);
        const ev0 = aud.getEvent(tenant, 0)?;
        expect(containsSubstr(ev0.summary, REDACTED_MARKER));
        expect(!containsSubstr(ev0.summary, "sk-proj-evbsecret"));
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3:
// Multi-Tenant "EVB1" + "CRN1" + "BLG1" + "AUD1" Zstd Archives -> TieredMemoryPool
// ("AMS1") Cold Frames -> Cross-Tenant Isolation + Single-Bit Tamper Detection
// (`ChecksumMismatch`) -> Brand-New Instance Lossless Restore & Continuation
// ============================================================================

test("Scenario 3: EVB1 + CRN1 + BLG1 + AUD1 -> AMS1 Cold Hibernation, Tamper Detection & Lossless Restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant_a = "tenant-cold-alpha";
        const tenant_b = "tenant-cold-beta";
        const t0_i64: i64 = dateTimeToEpochSec(2026, 9, 1, 8, 0, 0, 0) * 1000;
        const t0_u64: u64 = @intCast(t0_i64);

        let cold_frames: ColdFrameBatch = undefined;

        let pre_evb_acked_a: u64 = 0;
        let pre_crn_next_fire_a: i64 = 0;
        let pre_blg_balance_a: i64 = 0;
        let pre_blg_head_a: u64 = 0;
        let pre_blg_entries_a: usize = 0;
        let pre_blg_balance_b: i64 = 0;
        let pre_aud_head_a: [32]u8 = undefined;
        let pre_aud_events_a: usize = 0;

        // --------------------------------------------------------------------
        // Phase A: Populate all 4 stateful hubs, export "EVB1"+"CRN1"+"BLG1"+"AUD1"
        //          Zstd archives, drive Hot -> Warm -> Cold ("AMS1") in TieredMemoryPool
        // --------------------------------------------------------------------
        {
            let evb_a = EventBusHub.init(alloc)?;
            defer evb_a.deinit();

            let crn_a = CronSchedulerHub.init(alloc);
            defer crn_a.deinit();

            let blg_a = BillingLedgerHub.init(alloc);
            defer blg_a.deinit();
            blg_a.registerDefaultPresets()?;

            let aud_a = AuditTrailHub.init(alloc);
            defer aud_a.deinit();

            // 1. Populate EventBusHub across 2 tenants with consumer groups, idempotency keys & 1 DLQ
            evb_a.subscribeGroup(GroupSubscribeInput {
                tenant_id: tenant_a,
                group_id: "billing_sink",
                patterns: &.{ "billing.#", "cron.#" },
                now_ms: t0_i64,
            })?;
            evb_a.subscribeGroup(GroupSubscribeInput {
                tenant_id: tenant_b,
                group_id: "audit_sink",
                patterns: &.{ "#" },
                now_ms: t0_i64,
            })?;

            let ei: usize = 0;
            while (ei < 16) {
                let pbuf: [224]u8 = undefined;
                let kbuf: [48]u8 = undefined;
                const payload = std.fmt.bufPrint(
                    &pbuf,
                    "{{\"tenant\":\"{s}\",\"step\":{d},\"model\":\"claude-sonnet-4\",\"tokens\":1800,\"status\":\"settled\"}}",
                    .{ tenant_a, ei + 1 },
                ) catch unreachable;
                const ikey = std.fmt.bufPrint(&kbuf, "evb-alpha-idem-{d}", .{ei + 1}) catch unreachable;
                * = evb_a.publish(PublishInput {
                    tenant_id: tenant_a,
                    topic: "billing.usage.settled",
                    payload: payload,
                    idempotency_key: ikey,
                    correlation_id: "corr-cold-alpha",
                    source_agent: "capcode-worker",
                    timestamp_ms: t0_i64 + @as(i64, @intCast(ei * 100)),
                })?;
                ei += 1;
            }

            let ej: usize = 0;
            while (ej < 6) {
                let pbuf: [160]u8 = undefined;
                const payload = std.fmt.bufPrint(
                    &pbuf,
                    "{{\"tenant\":\"{s}\",\"cron_run\":{d},\"ok\":true}}",
                    .{ tenant_b, ej + 1 },
                ) catch unreachable;
                * = evb_a.publish(PublishInput {
                    tenant_id: tenant_b,
                    topic: "cron.job.fired",
                    payload: payload,
                    source_agent: "cron-hub",
                    timestamp_ms: t0_i64 + 5_000 + @as(i64, @intCast(ej * 100)),
                })?;
                ej += 1;
            }

            evb_a.ackGroup(tenant_a, "billing_sink", 8, t0_i64 + 10_000)?;
            pre_evb_acked_a = 8;
            * = evb_a.nackToDlq(tenant_b, "audit_sink", 2, "cold-archive pending retry", t0_i64 + 10_500)?;

            // 2. Populate CronSchedulerHub across 2 tenants + 1 DLQ entry
            crn_a.registerCronJob(CronJobConfig {
                tenant_id: tenant_a,
                job_id: "alpha-daily-digest",
                agent_id: "agent-digest",
                cron_expr: "0 9 * * *",
                payload: "{\"report\":\"daily_executive_digest\",\"format\":\"markdown\"}",
                tz_offset_minutes: 480,
                jitter_max_ms: 30_000,
                misfire_policy: .CoalesceOne,
                max_retries: 0,
                now_ms: t0_i64,
            })?;
            crn_a.registerIntervalJob(IntervalJobConfig {
                tenant_id: tenant_b,
                job_id: "beta-heartbeat",
                agent_id: "agent-watchdog",
                interval_ms: 60_000,
                payload: "{\"probe\":\"liveness\"}",
                jitter_max_ms: 5_000,
                max_retries: 0,
                now_ms: t0_i64,
            })?;

            // Create 1 Cron DLQ entry on tenant_a
            let trig = crn_a.triggerNow(alloc, tenant_a, "alpha-daily-digest", t0_i64 + 1_000)?;
            defer trig.deinit();
            crn_a.failRun(tenant_a, trig.run_id, trig.lease_token, "upstream 502 before hibernation", t0_i64 + 2_000)?;

            let crn_snap_a = crn_a.getJobSnapshot(alloc, tenant_a, "alpha-daily-digest")?;
            defer crn_snap_a.deinit();
            pre_crn_next_fire_a = crn_snap_a.next_fire_at_ms;

            // 3. Populate BillingLedgerHub across 2 tenants
            blg_a.createTenant(TenantAccountConfig {
                tenant_id: tenant_a,
                initial_balance_micro_usd: 15 * MICRO_USD_PER_USD,
                credit_limit_micro_usd: 2 * MICRO_USD_PER_USD,
                rate_bps: 9_500,
                low_balance_threshold_micro_usd: 1 * MICRO_USD_PER_USD,
                created_at_ms: t0_u64,
            })?;
            blg_a.createTenant(TenantAccountConfig {
                tenant_id: tenant_b,
                initial_balance_micro_usd: 8 * MICRO_USD_PER_USD,
                credit_limit_micro_usd: 0,
                rate_bps: BPS_BASE,
                low_balance_threshold_micro_usd: 500_000,
                created_at_ms: t0_u64,
            })?;

            let bi: usize = 0;
            while (bi < 8) {
                let kbuf_a: [48]u8 = undefined;
                let kbuf_b: [48]u8 = undefined;
                const ka = std.fmt.bufPrint(&kbuf_a, "idem-blg-a-{d}", .{bi}) catch unreachable;
                const kb = std.fmt.bufPrint(&kbuf_b, "idem-blg-b-{d}", .{bi}) catch unreachable;
                * = blg_a.recordUsage(
                    tenant_a,
                    ka,
                    TokenUsageInput {
                        model_id: "claude-sonnet-4",
                        agent_id: "capcode-worker",
                        input_tokens: 30_000,
                        cached_input_tokens: 90_000,
                        output_tokens: 5_000,
                    },
                    t0_u64 + 1_000 + ((bi as u64) * 200),
                    "EventBus cold archive usage alpha",
                )?;
                * = blg_a.recordUsage(
                    tenant_b,
                    kb,
                    TokenUsageInput {
                        model_id: "gpt-4.1",
                        agent_id: "ops-agent",
                        input_tokens: 20_000,
                        cached_input_tokens: 10_000,
                        output_tokens: 3_000,
                    },
                    t0_u64 + 1_100 + ((bi as u64) * 200),
                    "EventBus cold archive usage beta",
                )?;
                bi += 1;
            }

            const blg_snap_a = blg_a.getTenantSnapshot(tenant_a)?;
            const blg_snap_b = blg_a.getTenantSnapshot(tenant_b)?;
            pre_blg_balance_a = blg_snap_a.balance_micro_usd;
            pre_blg_head_a = blg_snap_a.chain_head_hash;
            pre_blg_entries_a = blg_snap_a.entry_count;
            pre_blg_balance_b = blg_snap_b.balance_micro_usd;

            // 4. Populate AuditTrailHub for tenant_a
            let ai: usize = 0;
            while (ai < 5) {
                let sbuf: [160]u8 = undefined;
                const sum = std.fmt.bufPrint(&sbuf, "EventBus hibernation checkpoint #{d} for {s}", .{ ai, tenant_a }) catch unreachable;
                * = aud_a.recordEvent(tenant_a, AuditEventInput {
                    ts_ms: t0_i64 + @as(i64, @intCast(ai * 100)),
                    category: AuditCategory.BudgetEvent,
                    actor_id: "agent-event-bus",
                    action: "event_bus.checkpoint",
                    summary: sum,
                })?;
                ai += 1;
            }
            const aud_ver_a = aud_a.verifyTenantChain(tenant_a)?;
            expect(aud_ver_a.ok);
            pre_aud_head_a = aud_ver_a.head_hash;
            pre_aud_events_a = aud_ver_a.verified_events;

            // 5. Export all 4 Zstd archives: "EVB1", "CRN1", "BLG1", "AUD1"
            const evb_archive = evb_a.exportArchive(alloc)?;
            defer alloc.free(evb_archive);
            expect(std.mem.eql(u8, evb_archive[0..4], EVB_MAGIC));
            const evb_hdr = inspectEvbArchiveHeader(evb_archive)?;
            expect_eq(evb_hdr.tenant_count, 2 as u32);
            expect(evb_hdr.compressed_len < evb_hdr.raw_len);

            const crn_archive = crn_a.exportArchive(alloc)?;
            defer alloc.free(crn_archive);
            expect(std.mem.eql(u8, crn_archive[0..4], CRN_MAGIC));
            const crn_hdr = inspectCrnArchiveHeader(crn_archive)?;
            expect_eq(crn_hdr.tenant_count, 2 as u32);
            expect(crn_hdr.compressed_size < crn_hdr.raw_size);

            const blg_archive = blg_a.exportArchive(alloc)?;
            defer alloc.free(blg_archive);
            expect(std.mem.eql(u8, blg_archive[0..4], BLG_MAGIC));
            const blg_hdr = inspectBlgArchiveHeader(blg_archive)?;
            expect_eq(blg_hdr.tenant_count, 2 as u16);
            expect(blg_hdr.compressed_size < blg_hdr.raw_size);

            let aud_arch: AuditArchive = aud_a.exportArchive(alloc, tenant_a)?;
            defer aud_arch.deinit(alloc);
            expect(std.mem.eql(u8, aud_arch.bytes[0..4], AUD_MAGIC));
            * = inspectAudArchiveHeader(aud_arch.bytes)?;

            // 6. Store all 4 archives into TieredMemoryPool -> Hot -> Warm -> Cold ("AMS1")
            let pool_a = TieredMemoryPool.initWithConfig(alloc, PoolConfig {
                hot_budget_bytes: 512 * 1024,
                warm_budget_bytes: 512 * 1024,
                hot_idle_ttl_ms: 1_000,
                warm_idle_ttl_ms: 5_000,
                zstd_level: 3,
                cold_zstd_level: 6,
            })?;
            defer pool_a.deinit();

            const t_put: i64 = 3_000_000;
            * = pool_a.put(tenant_a, "evb_archive", evb_archive, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_a, "crn_archive", crn_archive, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_a, "blg_archive", blg_archive, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_a, "aud_archive", aud_arch.bytes, t_put, EntryPriority.Normal)?;

            expect(pool_a.peekTier(tenant_a, "evb_archive").? == MemoryTier.Hot);
            const tick_warm = pool_a.tick(t_put + 2_000)?;
            expect_eq(tick_warm.demoted_hot_to_warm, 4 as usize);

            const tick_cold = pool_a.tick(t_put + 10_000)?;
            expect_eq(tick_cold.evicted_warm_to_cold, 4 as usize);
            expect_eq(pool_a.pendingColdFrameCount(tenant_a), 4 as usize);

            cold_frames = pool_a.exportColdFrames(alloc, tenant_a)?;
        }
        defer cold_frames.deinit(alloc);

        expect_eq(cold_frames.len(), 4 as usize);
        let fi: usize = 0;
        while (fi < cold_frames.len()) {
            const fb = cold_frames.frames.items[fi].frame_bytes;
            expect(std.mem.eql(u8, fb[0..4], AMS_MAGIC));
            const ams_hdr = inspectColdFrameHeader(fb)?;
            expect(std.mem.eql(u8, ams_hdr.tenant_id, tenant_a));
            fi += 1;
        }

        // --------------------------------------------------------------------
        // Phase B: Brand-New Instances enforce Cross-Tenant Isolation, catch
        //          Single-Bit Tampering (`ChecksumMismatch`), and Restore
        //          EVB1 + CRN1 + BLG1 + AUD1 Losslessly with Live Continuation
        // --------------------------------------------------------------------
        {
            let pool_b = TieredMemoryPool.init(alloc);
            defer pool_b.deinit();

            // 1. Cross-tenant cold hydration must be rejected with TenantMismatch
            let cross_rejected = false;
            * = pool_b.hydrateColdFrameForTenant(
                alloc,
                tenant_b,
                cold_frames.frames.items[0].frame_bytes,
                3_100_000,
            ) catch |e| {
                if (e == MemorySyncError.TenantMismatch) cross_rejected = true;
            };
            expect(cross_rejected);

            // 2. Authorized tenant_a hydrates all 4 AMS1 frames
            let hi: usize = 0;
            while (hi < cold_frames.len()) {
                let hsum = pool_b.hydrateColdFrameForTenant(
                    alloc,
                    tenant_a,
                    cold_frames.frames.items[hi].frame_bytes,
                    3_100_000 + @as(i64, @intCast(hi * 10)),
                )?;
                hsum.deinit(alloc);
                hi += 1;
            }

            let evb_get = pool_b.get(alloc, tenant_a, "evb_archive", 3_100_100)?;
            defer evb_get.deinit(alloc);
            let crn_get = pool_b.get(alloc, tenant_a, "crn_archive", 3_100_110)?;
            defer crn_get.deinit(alloc);
            let blg_get = pool_b.get(alloc, tenant_a, "blg_archive", 3_100_120)?;
            defer blg_get.deinit(alloc);
            let aud_get = pool_b.get(alloc, tenant_a, "aud_archive", 3_100_130)?;
            defer aud_get.deinit(alloc);

            // 3. Single-bit tamper detection across EVB1, CRN1 & BLG1 -> ChecksumMismatch
            let tampered_evb = alloc.dupe(u8, evb_get.payload) catch return error.OutOfMemory;
            defer alloc.free(tampered_evb);
            expect(tampered_evb.len > EVB_HEADER_SIZE + 4);
            tampered_evb[EVB_HEADER_SIZE + 4] ^= 0x01;
            let evb_tamper_caught = false;
            * = inspectEvbArchiveHeader(tampered_evb) catch |e| {
                if (e == EventBusError.ChecksumMismatch) evb_tamper_caught = true;
            };
            expect(evb_tamper_caught);

            let tampered_crn = alloc.dupe(u8, crn_get.payload) catch return error.OutOfMemory;
            defer alloc.free(tampered_crn);
            expect(tampered_crn.len > CRN_HEADER_SIZE + 2);
            tampered_crn[CRN_HEADER_SIZE + 2] ^= 0x01;
            let crn_tamper_caught = false;
            * = inspectCrnArchiveHeader(tampered_crn) catch |e| {
                if (e == CronSchedulerError.ChecksumMismatch) crn_tamper_caught = true;
            };
            expect(crn_tamper_caught);

            let tampered_blg = alloc.dupe(u8, blg_get.payload) catch return error.OutOfMemory;
            defer alloc.free(tampered_blg);
            expect(tampered_blg.len > BLG_HEADER_SIZE);
            tampered_blg[BLG_HEADER_SIZE] ^= 0x01;
            let blg_tamper_caught = false;
            * = inspectBlgArchiveHeader(tampered_blg) catch |e| {
                if (e == BillingError.ChecksumMismatch) blg_tamper_caught = true;
            };
            expect(blg_tamper_caught);

            // 4. Lossless restore of EVB1 into brand-new EventBusHub & verify live continuation
            let evb_b = EventBusHub.init(alloc)?;
            defer evb_b.deinit();
            const evb_rep = evb_b.importArchive(evb_get.payload)?;
            expect_eq(evb_rep.tenants_restored, 2 as usize);
            expect_eq(evb_rep.events_restored, 22 as usize);
            expect_eq(evb_rep.groups_restored, 2 as usize);
            expect_eq(evb_rep.dlq_entries_restored, 1 as usize);
            expect_eq(evb_rep.idempotency_entries_restored, 16 as usize);

            // Consumer group cursor survived restore
            let groups_a = evb_b.listGroups(alloc, tenant_a)?;
            defer groups_a.deinit();
            expect_eq(groups_a.len(), 1 as usize);
            expect_eq(groups_a.items[0].acked_offset, pre_evb_acked_a);

            // DLQ entry on tenant_b survived restore
            let dlq_b = evb_b.listDeadLetters(alloc, tenant_b, "audit_sink", false)?;
            defer dlq_b.deinit();
            expect_eq(dlq_b.len(), 1 as usize);
            expect_eq(dlq_b.items[0].event_seq, 2 as u64);

            // Idempotency dedup & monotonic sequence continuation survived restore
            const dup_after = evb_b.publish(PublishInput {
                tenant_id: tenant_a,
                topic: "billing.usage.settled",
                payload: "{}",
                idempotency_key: "evb-alpha-idem-10",
                timestamp_ms: t0_i64 + 50_000,
            })?;
            expect(dup_after.deduplicated);
            expect_eq(dup_after.event_seq, 10 as u64);

            const next_pub = evb_b.publish(PublishInput {
                tenant_id: tenant_a,
                topic: "billing.usage.settled",
                payload: "{\"resumed\":true}",
                idempotency_key: "evb-alpha-idem-17",
                timestamp_ms: t0_i64 + 50_100,
            })?;
            expect(!next_pub.deduplicated);
            expect_eq(next_pub.event_seq, 17 as u64);

            // 5. Lossless restore of CRN1 into brand-new CronSchedulerHub
            let crn_b = CronSchedulerHub.init(alloc);
            defer crn_b.deinit();
            const crn_rep = crn_b.importArchive(crn_get.payload)?;
            expect_eq(crn_rep.tenants_restored, 2 as usize);
            expect_eq(crn_rep.jobs_restored, 2 as usize);
            expect_eq(crn_rep.dlq_restored, 1 as usize);

            let crn_snap_b = crn_b.getJobSnapshot(alloc, tenant_a, "alpha-daily-digest")?;
            defer crn_snap_b.deinit();
            expect_eq(crn_snap_b.next_fire_at_ms, pre_crn_next_fire_a);

            let crn_dlq_b = crn_b.listDeadLetters(alloc, tenant_a)?;
            defer crn_dlq_b.deinit();
            expect_eq(crn_dlq_b.len(), 1 as usize);

            // 6. Lossless restore of BLG1 into brand-new BillingLedgerHub
            let blg_b = BillingLedgerHub.init(alloc);
            defer blg_b.deinit();
            const blg_rep = blg_b.importArchive(blg_get.payload)?;
            expect_eq(blg_rep.tenants_restored, 2 as usize);

            const snap_a2 = blg_b.getTenantSnapshot(tenant_a)?;
            const snap_b2 = blg_b.getTenantSnapshot(tenant_b)?;
            expect_eq(snap_a2.balance_micro_usd, pre_blg_balance_a);
            expect_eq(snap_a2.chain_head_hash, pre_blg_head_a);
            expect_eq(snap_a2.entry_count, pre_blg_entries_a);
            expect_eq(snap_b2.balance_micro_usd, pre_blg_balance_b);
            const ch_a2 = blg_b.verifyTenantLedgerChain(tenant_a)?;
            expect(ch_a2.valid);
            const ch_b2 = blg_b.verifyTenantLedgerChain(tenant_b)?;
            expect(ch_b2.valid);

            // 7. Lossless restore of AUD1 into brand-new AuditTrailHub
            let aud_b = AuditTrailHub.init(alloc);
            defer aud_b.deinit();
            const aud_ver_b = aud_b.importArchive(tenant_a, aud_get.payload, true)?;
            expect(aud_ver_b.ok);
            expect_eq(aud_ver_b.verified_events, pre_aud_events_a);
            expect(hashEql(aud_ver_b.head_hash, pre_aud_head_a));
        }
    }

    expect(gpa.deinit() == .ok);
});
