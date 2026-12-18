// CapClaw Multi-Tenant Proactive Cron Wakeup Full-Stack Zero-Leak E2E Test (Batch 107a)
//
// Exercises 7 pure-CP, zero-FFI packages in a unified proactive AI Agent scheduling &
// omnichannel delivery pipeline under a single `std.heap.DebugAllocator(.{})` with
// strict 0-bytes-leaked verification:
//   1. @cap/agent-cron-scheduler — 5-field POSIX Cron (`0 9 * * *`), deterministic
//                                  anti-thundering-herd jitter, exclusive run leases,
//                                  CoalesceOne misfire compensation, lease timeout reclaim,
//                                  CircuitOpen DLQ replay & RFC 8878 Zstd ("CRN1") archive
//   2. @cap/agent-channel-router — Multi-tenant Telegram/Discord channel registry, UTF-8 +
//                                  Markdown ``` fence-aware chunked outbound delivery,
//                                  pollDueDeliveries/ackDelivery & "CHR1" Zstd archive
//   3. @cap/agent-billing-ledger — 64-bit integer micro-USD double-entry ledger, holdEstimate /
//                                  settleHold anti-overselling & "BLG1" Zstd archive
//   4. @cap/agent-rate-shield    — Dual-dimension RPM/TPM pre-reserve, BYOK/shared routing &
//                                  post-call token reconcile
//   5. @cap/agent-telemetry-hub  — Distributed Trace/Span recording, exact P50/P95/P99 SLA &
//                                  OTLP/JSON export
//   6. @cap/agent-audit-trail    — Tamper-evident SHA-256 audit hash chain, secret auto-redaction
//                                  & "AUD1" Zstd archive
//   7. @cap/agent-memory-sync    — Hot -> Warm -> Cold tiered compression & "AMS1" cold hydration
//
// Scenarios:
//   1. Multi-Tenant `0 9 * * *` Morning Briefing Registration (Deterministic Anti-Thundering-Herd
//      Jitter Spread) -> pollDueRuns Lease -> BillingLedgerHub.holdEstimate + RateShieldHub.acquire
//      -> ChannelRouterHub.enqueueChunkedOutbound (Telegram/Discord) + pollDueDeliveries/ackDelivery
//      -> completeRun + settleHold + TelemetryHub Latency Spans & OTLP/JSON Export
//   2. Node Offline Recovery CoalesceOne Misfire Catch-up -> Lease Timeout Auto-Reclaim
//      (reclaimExpiredLeases) -> Consecutive Failure CircuitOpen DLQ -> listDeadLetters +
//      replayDeadLetter Recovery + AuditTrailHub SHA-256 Tamper-Evident Audit & Auto-Redaction
//   3. Multi-Tenant "CRN1" + "CHR1" + "BLG1" + "AUD1" Zstd Archives via TieredMemoryPool ("AMS1")
//      -> Cross-Tenant Isolation Rejection -> Lossless Cold Restore to Brand-New Instances
//      (Jobs/next_fire_at_ms/Jitter/DLQ/Channels/Ledger/AuditChain) & Single-Bit ChecksumMismatch

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    CRN_MAGIC,
    CRN_HEADER_SIZE,
    CronSchedulerError,
    ScheduleKind,
    MisfirePolicy,
    JobStatus,
    DeadLetterReason,
    CronSchedulerConfig,
    CronJobConfig,
    IntervalJobConfig,
    OneShotJobConfig,
    CronSchedulerHub,
    computeDeterministicJitterMs,
    dateTimeToEpochSec,
    inspectArchiveHeader as inspectCrnArchiveHeader,
} from "@cap/agent-cron-scheduler";

import {
    CHR_MAGIC,
    CHR_HEADER_SIZE,
    ChannelRouterError,
    ChannelKind,
    DmPolicy,
    ChannelEndpointConfig,
    OutboundMessageInput,
    ChannelRouterHub,
    inspectArchiveHeader as inspectChrArchiveHeader,
} from "@cap/agent-channel-router";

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
    PROVIDER_ANTHROPIC,
    KeyTier,
    RateLimitHeaders,
    KeyPoolConfig,
    TenantLimitConfig,
    AcquireRequest,
    RateShieldHub,
} from "@cap/agent-rate-shield";

import {
    SpanKind,
    SpanStatus,
    SpanInput,
    SlaQuery,
    TelemetryHub,
} from "@cap/agent-telemetry-hub";

import {
    AUD_MAGIC,
    REDACTED_MARKER,
    AuditCategory,
    AuditEventInput,
    AuditQuery,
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

fn buildMorningBriefingMarkdown(alloc: std.mem.Allocator, tenant_id: []const u8): []u8! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);

    let hdr_buf: [256]u8 = undefined;
    const hdr = std.fmt.bufPrint(
        &hdr_buf,
        "### CapClaw 每日 09:00 主动晨报 [{s}]\n\n今日多租户巡检摘要与自动化指标如下：\n\n```json\n",
        .{tenant_id},
    ) catch unreachable;
    buf.appendSlice(alloc, hdr) catch return error.OutOfMemory;

    let i: usize = 0;
    while (i < 35) {
        let line_buf: [192]u8 = undefined;
        const line = std.fmt.bufPrint(
            &line_buf,
            "  \"task_{d:0>2}\": {{\"tenant\": \"{s}\", \"status\": \"healthy\", \"latency_ms\": {d}}},\n",
            .{ i, tenant_id, 42 + i * 3 },
        ) catch unreachable;
        buf.appendSlice(alloc, line) catch return error.OutOfMemory;
        i += 1;
    }

    buf.appendSlice(
        alloc,
        "  \"summary\": \"all_checks_passed\"\n```\n\n祝工作顺利，随时回复 `/status` 查看实时运行状态。\n",
    ) catch return error.OutOfMemory;

    return buf.toOwnedSlice(alloc) catch return error.OutOfMemory;
}

// ============================================================================
// Scenario 1: Multi-Tenant `0 9 * * *` Morning Briefing Anti-Thundering-Herd
// Jitter -> Lease -> Billing Hold + RateShield -> Telegram/Discord Chunked
// Outbound -> Complete/Settle & Telemetry OTLP/JSON
// ============================================================================
test("Scenario 1: Multi-Tenant 0 9 * * * Morning Briefing Jitter + Billing/RateShield + ChannelRouter Outbound + Telemetry OTLP", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // 2026-06-15 08:30:00 UTC+8 (00:30:00 UTC)
        const tz_utc8: i32 = 480;
        const t_reg_ms: i64 = dateTimeToEpochSec(2026, 6, 15, 8, 30, 0, tz_utc8) * 1_000;
        const t_nom_9am_ms: i64 = dateTimeToEpochSec(2026, 6, 15, 9, 0, 0, tz_utc8) * 1_000;
        const jitter_max_ms: u32 = 60_000;

        let cron = CronSchedulerHub.init(alloc);
        defer cron.deinit();

        let router = ChannelRouterHub.init(alloc);
        defer router.deinit();

        let billing = BillingLedgerHub.init(alloc);
        defer billing.deinit();
        billing.registerDefaultPresets()?;

        let shield = RateShieldHub.init(alloc);
        defer shield.deinit();

        let tel = TelemetryHub.init(alloc);
        defer tel.deinit();

        // Register shared Anthropic key pool in RateShieldHub
        shield.registerKey(KeyPoolConfig {
            key_id: "key-anth-shared-01",
            provider: PROVIDER_ANTHROPIC,
            weight: 100,
            rpm_limit: 1_000,
            tpm_limit: 500_000,
            initial_concurrency: 16,
            min_concurrency: 2,
            max_concurrency: 32,
        }, t_reg_ms as u64)?;

        const tenants: [3][]const u8 = .{ "tenant-alpha", "tenant-beta", "tenant-gamma" };
        let jitters: [3]i64 = .{ 0, 0, 0 };

        let ti: usize = 0;
        while (ti < tenants.len) {
            const tid = tenants[ti];
            const job_id = "morning-briefing";

            // 1. Register 0 9 * * * UTC+8 morning briefing with 60s anti-thundering-herd jitter
            cron.registerCronJob(CronJobConfig {
                tenant_id: tid,
                job_id: job_id,
                agent_id: "agent-briefing",
                cron_expr: "0 9 * * *",
                payload: "{\"kind\":\"morning_briefing\"}",
                tz_offset_minutes: tz_utc8,
                jitter_max_ms: jitter_max_ms,
                misfire_policy: .CoalesceOne,
                lease_ttl_ms: 30_000,
                now_ms: t_reg_ms,
            })?;

            let snap = cron.getJobSnapshot(alloc, tid, job_id)?;
            defer snap.deinit();
            expect_eq(snap.next_scheduled_ms, t_nom_9am_ms);
            const expected_jitter = computeDeterministicJitterMs(tid, job_id, t_nom_9am_ms, jitter_max_ms);
            expect_eq(snap.next_jitter_ms, expected_jitter);
            expect_eq(snap.next_fire_at_ms, t_nom_9am_ms + expected_jitter);
            expect(expected_jitter >= 0 && expected_jitter <= (jitter_max_ms as i64));
            jitters[ti] = expected_jitter;

            // 2. Register proactive delivery channel (Telegram for alpha/gamma, Discord for beta)
            if (ti == 1) {
                router.registerChannel(ChannelEndpointConfig {
                    tenant_id: tid,
                    channel: .Discord,
                    account_id: "dc-briefing-bot",
                    dm_policy: .Open,
                    default_agent_id: "agent-briefing",
                    created_at_ms: t_reg_ms,
                })?;
            } else {
                router.registerChannel(ChannelEndpointConfig {
                    tenant_id: tid,
                    channel: .Telegram,
                    account_id: "tg-briefing-bot",
                    dm_policy: .Open,
                    default_agent_id: "agent-briefing",
                    created_at_ms: t_reg_ms,
                })?;
            }

            // 3. Create prepaid billing account ($20.00) & tenant rate limit
            billing.createTenant(TenantAccountConfig {
                tenant_id: tid,
                initial_balance_micro_usd: 20 * MICRO_USD_PER_USD,
                credit_limit_micro_usd: 2 * MICRO_USD_PER_USD,
                rate_bps: BPS_BASE,
                low_balance_threshold_micro_usd: 1 * MICRO_USD_PER_USD,
                created_at_ms: t_reg_ms as u64,
            })?;

            shield.registerTenantLimit(TenantLimitConfig {
                tenant_id: tid,
                provider: PROVIDER_ANTHROPIC,
                rpm_limit: 120,
                tpm_limit: 100_000,
                allow_shared_fallback: true,
            }, t_reg_ms as u64)?;

            ti += 1;
        }

        // Verify anti-thundering-herd jitter spreads tenants across distinct wake times
        expect(!(jitters[0] == jitters[1] && jitters[1] == jitters[2]));

        // Before 09:00:00 UTC+8 -> no due runs
        {
            let early = cron.pollDueRuns(alloc, t_nom_9am_ms - 1, 16)?;
            defer early.deinit();
            expect_eq(early.len(), 0 as usize);
        }

        // At 09:01:00 UTC+8 (after max jitter window) -> all 3 tenants wake up with exclusive leases
        const t_poll_ms = t_nom_9am_ms + (jitter_max_ms as i64);
        let batch = cron.pollDueRuns(alloc, t_poll_ms, 16)?;
        defer batch.deinit();
        expect_eq(batch.len(), 3 as usize);

        // Re-entrancy guard: polling again while leases are held returns 0 runs
        {
            let dup_poll = cron.pollDueRuns(alloc, t_poll_ms + 100, 16)?;
            defer dup_poll.deinit();
            expect_eq(dup_poll.len(), 0 as usize);
        }

        // Execute each leased proactive briefing end-to-end
        let bi: usize = 0;
        while (bi < batch.len()) {
            const lease = batch.items[bi];
            const is_discord = std.mem.eql(u8, lease.tenant_id, "tenant-beta");

            // A. Pre-authorize micro-USD hold in BillingLedgerHub
            let hold_id_buf: [64]u8 = undefined;
            const hold_id = std.fmt.bufPrint(&hold_id_buf, "hold-cron-{d}", .{bi}) catch unreachable;
            let idem_hold_buf: [64]u8 = undefined;
            const idem_hold = std.fmt.bufPrint(&idem_hold_buf, "idem-hold-cron-{d}", .{bi}) catch unreachable;
            const hold_rcpt = billing.holdEstimate(
                lease.tenant_id,
                hold_id,
                idem_hold,
                lease.agent_id,
                "claude-sonnet-4",
                500_000, // $0.50 estimated hold
                (t_poll_ms + 50) as u64,
                60_000,
            )?;
            expect_eq(hold_rcpt.held_after_micro_usd, 500_000 as i64);

            // B. Acquire LLM rate-limit grant from RateShieldHub
            const grant = shield.acquire(AcquireRequest {
                tenant_id: lease.tenant_id,
                provider: PROVIDER_ANTHROPIC,
                estimated_tokens: 4_000,
                now_ms: (t_poll_ms + 60) as u64,
            })?;
            expect(grant.key_tier == KeyTier.Shared);
            expect(grant.lease_id > 0);

            // C. Generate rich UTF-8 + Markdown briefing & enqueue chunked outbound delivery
            const reply_md = buildMorningBriefingMarkdown(alloc, lease.tenant_id)?;
            defer alloc.free(reply_md);

            let dlv_prefix_buf: [64]u8 = undefined;
            const dlv_prefix = std.fmt.bufPrint(&dlv_prefix_buf, "dlv-brief-{d}", .{bi}) catch unreachable;

            const enqueued_chunks = router.enqueueChunkedOutbound(OutboundMessageInput {
                tenant_id: lease.tenant_id,
                delivery_id: dlv_prefix,
                channel: if (is_discord) .Discord else .Telegram,
                account_id: if (is_discord) "dc-briefing-bot" else "tg-briefing-bot",
                peer_id: "exec-user-01",
                thread_id: "daily-briefing",
                agent_session_id: lease.run_id,
                payload: reply_md,
                now_ms: t_poll_ms + 120,
            })?;
            // Discord 2000B limit splits ~3KB report into >= 2 chunks; Telegram 4096B fits in 1 chunk
            if (is_discord) {
                expect(enqueued_chunks >= 2);
            } else {
                expect(enqueued_chunks >= 1);
            }

            // Poll & ack all outbound deliveries for this tenant
            let out_batch = router.pollDueDeliveries(alloc, lease.tenant_id, t_poll_ms + 150, 16)?;
            defer out_batch.deinit();
            expect_eq(out_batch.count(), enqueued_chunks);

            let di: usize = 0;
            while (di < out_batch.count()) {
                const dv = out_batch.at(di);
                expect(dv.payload.len <= (if (is_discord) 2_000 else 4_096));
                router.ackDelivery(lease.tenant_id, dv.delivery_id, t_poll_ms + 180 + (di as i64) * 5)?;
                di += 1;
            }

            // D. Reconcile actual LLM tokens in RateShieldHub
            const rec = shield.reconcile(
                grant.lease_id,
                3_200,
                200,
                150,
                RateLimitHeaders {},
                (t_poll_ms + 210) as u64,
            )?;
            expect_eq(rec.tokens_refunded, 800 as u64);

            // E. Settle exact micro-USD cost in BillingLedgerHub & release unused hold
            let idem_settle_buf: [64]u8 = undefined;
            const idem_settle = std.fmt.bufPrint(&idem_settle_buf, "idem-settle-cron-{d}", .{bi}) catch unreachable;
            const settle_rcpt = billing.settleHold(
                lease.tenant_id,
                hold_id,
                idem_settle,
                TokenUsageInput {
                    model_id: "claude-sonnet-4",
                    agent_id: lease.agent_id,
                    input_tokens: 2_400,
                    cached_input_tokens: 0,
                    output_tokens: 800,
                    reasoning_tokens: 0,
                    tool_name: "",
                    tool_calls: 0,
                    tool_payload_kb: 0,
                },
                (t_poll_ms + 220) as u64,
                "Morning briefing exact settlement",
            )?;
            expect(settle_rcpt.actual_cost_micro_usd > 0);
            expect(settle_rcpt.actual_cost_micro_usd < 500_000);
            expect(settle_rcpt.released_excess_micro_usd > 0);
            expect_eq(settle_rcpt.held_after_micro_usd, 0 as i64);

            // F. Complete Cron run lease
            cron.completeRun(lease.tenant_id, lease.run_id, lease.lease_token, t_poll_ms + 250)?;

            // G. Record distributed latency spans in TelemetryHub
            let trace_buf: [64]u8 = undefined;
            const trace_id = std.fmt.bufPrint(&trace_buf, "trace-cron-{d}", .{bi}) catch unreachable;
            const t_poll_u64: u64 = t_poll_ms as u64;

            * = tel.recordSpan(SpanInput {
                tenant_id: lease.tenant_id,
                trace_id: trace_id,
                span_id: "span-cron-root",
                kind: SpanKind.HarnessNode,
                name: "cron.proactive_briefing",
                start_ms: t_poll_u64,
                duration_ms: 250 + (bi as u64) * 20,
                status: SpanStatus.Ok,
            })?;
            * = tel.recordSpan(SpanInput {
                tenant_id: lease.tenant_id,
                trace_id: trace_id,
                span_id: "span-llm-briefing",
                parent_span_id: "span-cron-root",
                kind: SpanKind.LlmCall,
                name: "anthropic.claude-sonnet-4",
                start_ms: t_poll_u64 + 60,
                duration_ms: 150 + (bi as u64) * 15,
                status: SpanStatus.Ok,
                input_tokens: 2_400,
                output_tokens: 800,
                cost_micros: settle_rcpt.actual_cost_micro_usd as u64,
            })?;
            * = tel.recordSpan(SpanInput {
                tenant_id: lease.tenant_id,
                trace_id: trace_id,
                span_id: "span-channel-push",
                parent_span_id: "span-cron-root",
                kind: SpanKind.ToolExec,
                name: if (is_discord) "channel.discord.push" else "channel.telegram.push",
                start_ms: t_poll_u64 + 120,
                duration_ms: 65,
                status: SpanStatus.Ok,
            })?;

            bi += 1;
        }

        // Verify global CronSchedulerHub stats
        const hub_st = cron.stats();
        expect_eq(hub_st.tenant_count, 3 as usize);
        expect_eq(hub_st.job_count, 3 as usize);
        expect_eq(hub_st.active_lease_count, 0 as usize);
        expect_eq(hub_st.total_runs, 3 as u64);
        expect_eq(hub_st.total_successes, 3 as u64);
        expect_eq(hub_st.total_failures, 0 as u64);

        // Verify TelemetryHub SLA & OTLP/JSON export for tenant-alpha
        const sla_alpha = tel.computeTenantSla("tenant-alpha", SlaQuery {
            kind_filter: SpanKind.LlmCall,
            from_ms: (t_poll_ms - 1_000) as u64,
            to_ms: (t_poll_ms + 10_000) as u64,
        })?;
        expect_eq(sla_alpha.total_spans, 1 as usize);
        expect_eq(sla_alpha.error_rate_bps, 0 as u32);
        expect_eq(sla_alpha.p95_ms, 150 as u64);

        const otlp_json = tel.exportTraceOtlpJson("tenant-alpha", "trace-cron-0", alloc)?;
        defer alloc.free(otlp_json);
        expect(containsSubstr(otlp_json, "cron.proactive_briefing"));
        expect(containsSubstr(otlp_json, "anthropic.claude-sonnet-4"));
        expect(containsSubstr(otlp_json, "channel.telegram.push"));

        // Verify BillingLedgerHub chain integrity for all 3 tenants
        ti = 0;
        while (ti < tenants.len) {
            const chain = billing.verifyTenantLedgerChain(tenants[ti])?;
            expect(chain.valid);
            expect(chain.balance_invariant_ok);
            expect(chain.held_invariant_ok);
            const bsnap = billing.getTenantSnapshot(tenants[ti])?;
            expect_eq(bsnap.held_micro_usd, 0 as i64);
            expect(bsnap.balance_micro_usd < 20 * MICRO_USD_PER_USD);
            ti += 1;
        }
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2: Node Offline Recovery CoalesceOne Misfire -> Lease Timeout
// Auto-Reclaim -> Consecutive Failures CircuitOpen DLQ -> Replay Recovery &
// AuditTrailHub SHA-256 Tamper-Evident Audit
// ============================================================================
test("Scenario 2: CoalesceOne Misfire Recovery + Lease Timeout Reclaim + CircuitOpen DLQ Replay + SHA-256 AuditTrail", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-ops-recovery";
        const t0: i64 = 1_780_000_000_000;

        let cron = CronSchedulerHub.init(alloc);
        defer cron.deinit();

        let audit = AuditTrailHub.init(alloc);
        defer audit.deinit();

        // 1. Register heartbeat job with CoalesceOne misfire policy (interval = 60s)
        cron.registerIntervalJob(IntervalJobConfig {
            tenant_id: tenant,
            job_id: "heartbeat-coalesce",
            agent_id: "agent-watchdog",
            interval_ms: 60_000,
            start_at_ms: t0 + 60_000,
            payload: "{\"kind\":\"heartbeat\"}",
            misfire_policy: .CoalesceOne,
            misfire_grace_ms: 10_000,
            lease_ttl_ms: 20_000,
            now_ms: t0,
        })?;

        // Simulate node offline for 6 minutes (missed triggers at t0+60s, +120s, +180s, +240s, +300s, +360s)
        const t_recover = t0 + 365_000;
        {
            let catchup = cron.pollTenantDueRuns(alloc, tenant, t_recover, 16)?;
            defer catchup.deinit();
            // CoalesceOne MUST coalesce all missed windows into a single catch-up lease
            expect_eq(catchup.len(), 1 as usize);
            expect(catchup.items[0].is_misfire_catchup);

            cron.completeRun(
                tenant,
                catchup.items[0].run_id,
                catchup.items[0].lease_token,
                t_recover + 200,
            )?;

            * = audit.recordEvent(tenant, AuditEventInput {
                ts_ms: t_recover + 210,
                category: AuditCategory.EgressRelay,
                actor_id: "cron-scheduler",
                action: "cron.misfire.coalesced",
                summary: "Coalesced missed heartbeat triggers after node recovery",
            })?;
        }

        {
            let hb_snap = cron.getJobSnapshot(alloc, tenant, "heartbeat-coalesce")?;
            defer hb_snap.deinit();
            expect_eq(hb_snap.total_successes, 1 as u64);
            expect(hb_snap.total_misfires_skipped >= 4);
            expect(hb_snap.next_fire_at_ms > t_recover);
        }

        // 2. Register flaky monitor job: max_retries = 0, circuit_breaker_threshold = 2, lease_ttl = 10s
        cron.registerIntervalJob(IntervalJobConfig {
            tenant_id: tenant,
            job_id: "flaky-monitor",
            agent_id: "agent-monitor",
            interval_ms: 30_000,
            start_at_ms: t_recover + 1_000,
            payload: "{\"kind\":\"upstream_health_check\"}",
            misfire_policy: .Skip,
            lease_ttl_ms: 10_000,
            max_retries: 0,
            circuit_breaker_threshold: 2,
            now_ms: t_recover,
        })?;

        // Run #1: Worker acquires lease, then hangs past lease_ttl_ms (10s)
        const t_run1 = t_recover + 1_000;
        let stale_run_id: []u8 = undefined;
        let stale_token: u64 = 0;
        {
            let b1 = cron.pollTenantDueRuns(alloc, tenant, t_run1, 16)?;
            defer b1.deinit();
            expect_eq(b1.len(), 1 as usize);
            expect(std.mem.eql(u8, b1.items[0].job_id, "flaky-monitor"));
            stale_run_id = alloc.dupe(u8, b1.items[0].run_id) catch return error.OutOfMemory;
            stale_token = b1.items[0].lease_token;
        }
        defer alloc.free(stale_run_id);

        // Reclaim expired lease after 12s -> moves to DLQ (LeaseTimeoutExhausted)
        const t_reclaim = t_run1 + 12_000;
        const reclaimed = cron.reclaimExpiredLeases(t_reclaim)?;
        expect_eq(reclaimed, 1 as usize);

        // Stale worker attempting to complete reclaimed lease MUST fail
        const stale_res = cron.completeRun(tenant, stale_run_id, stale_token, t_reclaim + 10);
        expect(stale_res == CronSchedulerError.RunNotFound);

        * = audit.recordEvent(tenant, AuditEventInput {
            ts_ms: t_reclaim + 20,
            category: AuditCategory.EgressRelay,
            actor_id: "cron-reaper",
            action: "cron.lease.reclaimed",
            summary: "Reclaimed timed-out lease for flaky-monitor with Bearer sk-secret-cron-token-99999999",
        })?;

        // Run #2: Next scheduled run fails explicitly -> consecutive_failures hits 2 -> CircuitOpen + DLQ
        const t_run2 = t_run1 + 31_000;
        {
            let b2 = cron.pollTenantDueRuns(alloc, tenant, t_run2, 16)?;
            defer b2.deinit();
            expect_eq(b2.len(), 1 as usize);
            cron.failRun(
                tenant,
                b2.items[0].run_id,
                b2.items[0].lease_token,
                "upstream 503 service unavailable",
                t_run2 + 300,
            )?;
        }

        // Verify job tripped CircuitOpen
        {
            let fm_snap = cron.getJobSnapshot(alloc, tenant, "flaky-monitor")?;
            defer fm_snap.deinit();
            expect(fm_snap.status == JobStatus.CircuitOpen);
            expect_eq(fm_snap.consecutive_failures, 2 as u32);
            expect_eq(fm_snap.total_failures, 2 as u64);
        }

        * = audit.recordEvent(tenant, AuditEventInput {
            ts_ms: t_run2 + 350,
            category: AuditCategory.EgressRelay,
            actor_id: "cron-scheduler",
            action: "cron.circuit.opened",
            summary: "CircuitOpen tripped for flaky-monitor after 2 consecutive failures",
        })?;

        // Verify CircuitOpen job is NOT polled even when time advances
        {
            let blocked = cron.pollTenantDueRuns(alloc, tenant, t_run2 + 35_000, 16)?;
            defer blocked.deinit();
            // Only heartbeat-coalesce may be due, never flaky-monitor
            let i: usize = 0;
            while (i < blocked.len()) {
                expect(!std.mem.eql(u8, blocked.items[i].job_id, "flaky-monitor"));
                cron.completeRun(tenant, blocked.items[i].run_id, blocked.items[i].lease_token, t_run2 + 35_100)?;
                i += 1;
            }
        }

        // 3. Inspect DLQ (2 entries: LeaseTimeoutExhausted + CircuitBreakerTripped) & replay CircuitBreakerTripped
        let dlq_list = cron.listDeadLetters(alloc, tenant)?;
        defer dlq_list.deinit();
        expect_eq(dlq_list.len(), 2 as usize);

        let replay_dlq_idx: usize = 0;
        let found_cb = false;
        let di: usize = 0;
        while (di < dlq_list.len()) {
            if (dlq_list.items[di].reason == DeadLetterReason.CircuitBreakerTripped) {
                replay_dlq_idx = di;
                found_cb = true;
            }
            di += 1;
        }
        expect(found_cb);

        const t_replay = t_run2 + 40_000;
        let replay_lease = cron.replayDeadLetter(
            alloc,
            tenant,
            dlq_list.items[replay_dlq_idx].dlq_id,
            t_replay,
        )?;
        defer replay_lease.deinit();
        expect(std.mem.eql(u8, replay_lease.job_id, "flaky-monitor"));
        expect(replay_lease.is_manual_trigger);

        // Complete replayed run -> job is back to Active with consecutive_failures == 0
        cron.completeRun(tenant, replay_lease.run_id, replay_lease.lease_token, t_replay + 150)?;

        {
            let recovered_snap = cron.getJobSnapshot(alloc, tenant, "flaky-monitor")?;
            defer recovered_snap.deinit();
            expect(recovered_snap.status == JobStatus.Active);
            expect_eq(recovered_snap.consecutive_failures, 0 as u32);
            expect_eq(recovered_snap.total_successes, 1 as u64);
        }

        * = audit.recordEvent(tenant, AuditEventInput {
            ts_ms: t_replay + 200,
            category: AuditCategory.EgressRelay,
            actor_id: "ops-admin",
            action: "cron.dlq.replayed",
            summary: "Replayed CircuitOpen DLQ entry and restored flaky-monitor to Active",
        })?;

        // Verify SHA-256 AuditTrailHub hash chain & automatic secret redaction
        const ver = audit.verifyTenantChain(tenant)?;
        expect(ver.ok);
        expect_eq(ver.verified_events, 4 as usize);

        let qres = audit.queryEvents(alloc, tenant, AuditQuery { limit: 16 })?;
        defer qres.deinit(alloc);
        expect_eq(qres.events.items.len, 4 as usize);
        let saw_redacted = false;
        let qi: usize = 0;
        while (qi < qres.events.items.len) {
            expect(!containsSubstr(qres.events.items[qi].summary, "sk-secret-cron-token-99999999"));
            if (containsSubstr(qres.events.items[qi].summary, REDACTED_MARKER)) {
                saw_redacted = true;
            }
            qi += 1;
        }
        expect(saw_redacted);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3: Multi-Tenant "CRN1" + "CHR1" + "BLG1" + "AUD1" Zstd Archives via
// TieredMemoryPool ("AMS1") -> Cross-Tenant Isolation -> Lossless Cold Restore
// to Brand-New Instances & Single-Bit ChecksumMismatch Tamper Detection
// ============================================================================
test("Scenario 3: Multi-Tenant CRN1+CHR1+BLG1+AUD1 Zstd via AMS1 Cold Restore & Single-Bit ChecksumMismatch", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant_a = "tenant-cron-alpha";
        const tenant_b = "tenant-cron-beta";
        const t0: i64 = 1_785_000_000_000;
        const t0_u64: u64 = t0 as u64;

        let cold_frames: ColdFrameBatch = undefined;

        let pre_cron_next_fire_a: i64 = 0;
        let pre_cron_jitter_a: i64 = 0;
        let pre_cron_next_fire_b: i64 = 0;
        let pre_crn_raw: usize = 0;
        let pre_crn_compressed: usize = 0;
        let pre_blg_balance_a: i64 = 0;
        let pre_blg_head_a: u64 = 0;
        let pre_aud_head_a: [32]u8 = undefined;
        let pre_aud_events_a: usize = 0;

        // --------------------------------------------------------------------
        // Phase A: Populate all 4 hubs, export "CRN1"/"CHR1"/"BLG1"/"AUD1"
        //          Zstd archives -> TieredMemoryPool -> Cold "AMS1" frames
        // --------------------------------------------------------------------
        {
            let crn_a = CronSchedulerHub.init(alloc);
            defer crn_a.deinit();

            let chr_a = ChannelRouterHub.init(alloc);
            defer chr_a.deinit();

            let blg_a = BillingLedgerHub.init(alloc);
            defer blg_a.deinit();
            blg_a.registerDefaultPresets()?;

            let aud_a = AuditTrailHub.init(alloc);
            defer aud_a.deinit();

            // 1. Populate CronSchedulerHub with multi-tenant Cron/Interval/OneShot jobs + 1 DLQ entry
            let ji: usize = 0;
            while (ji < 10) {
                let jid_buf: [64]u8 = undefined;
                const jid = std.fmt.bufPrint(&jid_buf, "cron-briefing-{d:0>2}", .{ji}) catch unreachable;
                crn_a.registerCronJob(CronJobConfig {
                    tenant_id: tenant_a,
                    job_id: jid,
                    agent_id: "agent-alpha-proactive",
                    cron_expr: "0 9 * * *",
                    payload: "{\"kind\":\"daily_briefing\",\"channel\":\"telegram\",\"lang\":\"zh-CN\"}",
                    tz_offset_minutes: 480,
                    jitter_max_ms: 45_000,
                    misfire_policy: .CoalesceOne,
                    now_ms: t0,
                })?;
                ji += 1;
            }

            // OneShot delayed reminder on tenant_a
            crn_a.registerOneShotJob(OneShotJobConfig {
                tenant_id: tenant_a,
                job_id: "oneshot-contract-reminder",
                agent_id: "agent-alpha-legal",
                fire_at_ms: t0 + 7_200_000,
                payload: "{\"kind\":\"contract_renewal\"}",
                now_ms: t0,
            })?;

            // Drive one Interval job into DLQ on tenant_a to verify DLQ survives cold restore
            crn_a.registerIntervalJob(IntervalJobConfig {
                tenant_id: tenant_a,
                job_id: "interval-dlq-job",
                agent_id: "agent-alpha-sync",
                interval_ms: 30_000,
                start_at_ms: t0 + 1_000,
                payload: "{\"kind\":\"sync_pull\"}",
                max_retries: 0,
                circuit_breaker_threshold: 2,
                now_ms: t0,
            })?;
            {
                let b_dlq = crn_a.pollTenantDueRuns(alloc, tenant_a, t0 + 1_500, 8)?;
                defer b_dlq.deinit();
                expect_eq(b_dlq.len(), 1 as usize);
                crn_a.failRun(
                    tenant_a,
                    b_dlq.items[0].run_id,
                    b_dlq.items[0].lease_token,
                    "temporary upstream timeout",
                    t0 + 1_700,
                )?;
            }

            // Register job for tenant_b to verify multi-tenant schedule preservation
            crn_a.registerCronJob(CronJobConfig {
                tenant_id: tenant_b,
                job_id: "beta-weekly-digest",
                agent_id: "agent-beta-digest",
                cron_expr: "30 8 * * 1",
                payload: "{\"kind\":\"weekly_digest\",\"channel\":\"discord\"}",
                tz_offset_minutes: 0,
                jitter_max_ms: 30_000,
                now_ms: t0,
            })?;

            {
                let snap_a0 = crn_a.getJobSnapshot(alloc, tenant_a, "cron-briefing-00")?;
                defer snap_a0.deinit();
                pre_cron_next_fire_a = snap_a0.next_fire_at_ms;
                pre_cron_jitter_a = snap_a0.next_jitter_ms;

                let snap_b0 = crn_a.getJobSnapshot(alloc, tenant_b, "beta-weekly-digest")?;
                defer snap_b0.deinit();
                pre_cron_next_fire_b = snap_b0.next_fire_at_ms;
            }

            // 2. Populate ChannelRouterHub
            chr_a.registerChannel(ChannelEndpointConfig {
                tenant_id: tenant_a,
                channel: .Telegram,
                account_id: "tg-alpha-cron",
                dm_policy: .Open,
                default_agent_id: "agent-alpha-proactive",
                created_at_ms: t0,
            })?;
            chr_a.registerChannel(ChannelEndpointConfig {
                tenant_id: tenant_b,
                channel: .Discord,
                account_id: "dc-beta-cron",
                dm_policy: .Open,
                default_agent_id: "agent-beta-digest",
                created_at_ms: t0,
            })?;
            * = chr_a.enqueueOutbound(OutboundMessageInput {
                tenant_id: tenant_a,
                delivery_id: "dlv-cron-persist-01",
                channel: .Telegram,
                account_id: "tg-alpha-cron",
                peer_id: "exec-alpha-01",
                thread_id: "briefings",
                agent_session_id: "cron-sess-alpha-01",
                payload: "Scheduled morning briefing queued before hibernation",
                now_ms: t0 + 500,
            })?;

            // 3. Populate BillingLedgerHub
            blg_a.createTenant(TenantAccountConfig {
                tenant_id: tenant_a,
                initial_balance_micro_usd: 15 * MICRO_USD_PER_USD,
                credit_limit_micro_usd: 1 * MICRO_USD_PER_USD,
                rate_bps: BPS_BASE,
                low_balance_threshold_micro_usd: 500_000,
                created_at_ms: t0_u64,
            })?;
            * = blg_a.recordUsage(
                tenant_a,
                "idem-cron-blg-01",
                TokenUsageInput {
                    model_id: "claude-sonnet-4",
                    agent_id: "agent-alpha-proactive",
                    input_tokens: 50_000,
                    cached_input_tokens: 0,
                    output_tokens: 10_000,
                    reasoning_tokens: 0,
                    tool_name: "",
                    tool_calls: 0,
                    tool_payload_kb: 0,
                },
                t0_u64 + 800,
                "Proactive cron briefing billing",
            )?;
            const b_snap = blg_a.getTenantSnapshot(tenant_a)?;
            pre_blg_balance_a = b_snap.balance_micro_usd;
            pre_blg_head_a = b_snap.chain_head_hash;

            // 4. Populate AuditTrailHub
            let ai: usize = 0;
            while (ai < 5) {
                let sbuf: [128]u8 = undefined;
                const summary = std.fmt.bufPrint(&sbuf, "Proactive cron checkpoint #{d} sealed for {s}", .{ ai, tenant_a }) catch unreachable;
                * = aud_a.recordEvent(tenant_a, AuditEventInput {
                    ts_ms: t0 + 2_000 + (ai as i64) * 50,
                    category: AuditCategory.EgressRelay,
                    actor_id: "cron-scheduler",
                    action: "cron.checkpoint.sealed",
                    summary: summary,
                })?;
                ai += 1;
            }
            const aud_ver = aud_a.verifyTenantChain(tenant_a)?;
            expect(aud_ver.ok);
            pre_aud_head_a = aud_ver.head_hash;
            pre_aud_events_a = aud_ver.verified_events;

            // Export all 4 Zstd archives: "CRN1", "CHR1", "BLG1", "AUD1"
            const crn_archive = crn_a.exportArchive(alloc)?;
            defer alloc.free(crn_archive);
            expect(std.mem.eql(u8, crn_archive[0..4], CRN_MAGIC));
            const crn_hdr = inspectCrnArchiveHeader(crn_archive)?;
            pre_crn_raw = crn_hdr.raw_size as usize;
            pre_crn_compressed = crn_archive.len;
            expect(crn_hdr.compressed_size < crn_hdr.raw_size);
            expect_eq(crn_hdr.tenant_count, 2 as u16);
            expect_eq(crn_hdr.job_count, 13 as u16);

            const chr_archive = chr_a.exportArchive(alloc)?;
            defer alloc.free(chr_archive);
            expect(std.mem.eql(u8, chr_archive[0..4], CHR_MAGIC));
            * = inspectChrArchiveHeader(chr_archive)?;

            const blg_archive = blg_a.exportArchive(alloc)?;
            defer alloc.free(blg_archive);
            expect(std.mem.eql(u8, blg_archive[0..4], BLG_MAGIC));
            * = inspectBlgArchiveHeader(blg_archive)?;

            let aud_arch: AuditArchive = aud_a.exportArchive(alloc, tenant_a)?;
            defer aud_arch.deinit(alloc);
            expect(std.mem.eql(u8, aud_arch.bytes[0..4], AUD_MAGIC));
            * = inspectAudArchiveHeader(aud_arch.bytes)?;

            // Store all 4 archives in TieredMemoryPool -> Hot -> Warm -> Cold ("AMS1")
            let pool_a = TieredMemoryPool.initWithConfig(alloc, PoolConfig {
                hot_budget_bytes: 512 * 1024,
                warm_budget_bytes: 512 * 1024,
                hot_idle_ttl_ms: 1_000,
                warm_idle_ttl_ms: 5_000,
                zstd_level: 3,
                cold_zstd_level: 6,
            })?;
            defer pool_a.deinit();

            const t_put: i64 = 4_000_000;
            * = pool_a.put(tenant_a, "crn_archive", crn_archive, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_a, "chr_archive", chr_archive, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_a, "blg_archive", blg_archive, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_a, "aud_archive", aud_arch.bytes, t_put, EntryPriority.Normal)?;

            expect(pool_a.peekTier(tenant_a, "crn_archive").? == MemoryTier.Hot);
            const t_warm = pool_a.tick(t_put + 2_000)?;
            expect_eq(t_warm.demoted_hot_to_warm, 4 as usize);

            const t_cold = pool_a.tick(t_put + 10_000)?;
            expect_eq(t_cold.evicted_warm_to_cold, 4 as usize);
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
        // Phase B: Brand-new Instance B enforces cross-tenant isolation, restores
        //          all 4 archives losslessly & catches single-bit tampering
        // --------------------------------------------------------------------
        {
            let pool_b = TieredMemoryPool.init(alloc);
            defer pool_b.deinit();

            // Cross-tenant cold hydration MUST be rejected with TenantMismatch
            let cross_rejected = false;
            * = pool_b.hydrateColdFrameForTenant(
                alloc,
                tenant_b,
                cold_frames.frames.items[0].frame_bytes,
                4_100_000,
            ) catch |e| {
                if (e == MemorySyncError.TenantMismatch) cross_rejected = true;
            };
            expect(cross_rejected);

            // Hydrate all 4 frames for authorized tenant_a
            let hi: usize = 0;
            while (hi < cold_frames.len()) {
                let hsum = pool_b.hydrateColdFrameForTenant(
                    alloc,
                    tenant_a,
                    cold_frames.frames.items[hi].frame_bytes,
                    4_100_000 + (hi as i64) * 10,
                )?;
                hsum.deinit(alloc);
                hi += 1;
            }

            let crn_get = pool_b.get(alloc, tenant_a, "crn_archive", 4_100_100)?;
            defer crn_get.deinit(alloc);
            let chr_get = pool_b.get(alloc, tenant_a, "chr_archive", 4_100_110)?;
            defer chr_get.deinit(alloc);
            let blg_get = pool_b.get(alloc, tenant_a, "blg_archive", 4_100_120)?;
            defer blg_get.deinit(alloc);
            let aud_get = pool_b.get(alloc, tenant_a, "aud_archive", 4_100_130)?;
            defer aud_get.deinit(alloc);

            // 1. Single-bit tamper detection on "CRN1", "CHR1", and "BLG1" -> ChecksumMismatch
            {
                let tampered_crn = alloc.dupe(u8, crn_get.payload) catch return error.OutOfMemory;
                defer alloc.free(tampered_crn);
                expect(tampered_crn.len > CRN_HEADER_SIZE);
                tampered_crn[CRN_HEADER_SIZE] ^= 0x01;
                expect(inspectCrnArchiveHeader(tampered_crn) == CronSchedulerError.ChecksumMismatch);
            }
            {
                let tampered_chr = alloc.dupe(u8, chr_get.payload) catch return error.OutOfMemory;
                defer alloc.free(tampered_chr);
                expect(tampered_chr.len > CHR_HEADER_SIZE);
                tampered_chr[CHR_HEADER_SIZE] ^= 0x01;
                expect(inspectChrArchiveHeader(tampered_chr) == ChannelRouterError.ChecksumMismatch);
            }
            {
                let tampered_blg = alloc.dupe(u8, blg_get.payload) catch return error.OutOfMemory;
                defer alloc.free(tampered_blg);
                expect(tampered_blg.len > BLG_HEADER_SIZE);
                tampered_blg[BLG_HEADER_SIZE] ^= 0x01;
                expect(inspectBlgArchiveHeader(tampered_blg) == BillingError.ChecksumMismatch);
            }

            // 2. Lossless cold restore of "CRN1" into brand-new CronSchedulerHub
            let crn_b = CronSchedulerHub.init(alloc);
            defer crn_b.deinit();
            const crn_rep = crn_b.importArchive(crn_get.payload)?;
            expect_eq(crn_rep.tenants_restored, 2 as usize);
            expect_eq(crn_rep.jobs_restored, 13 as usize);
            expect_eq(crn_rep.dlq_restored, 1 as usize);

            // Verify job table, next_fire_at_ms, jitter, OneShot & DLQ match 100%
            {
                let snap_a2 = crn_b.getJobSnapshot(alloc, tenant_a, "cron-briefing-00")?;
                defer snap_a2.deinit();
                expect_eq(snap_a2.next_fire_at_ms, pre_cron_next_fire_a);
                expect_eq(snap_a2.next_jitter_ms, pre_cron_jitter_a);
                expect(snap_a2.schedule_kind == ScheduleKind.Cron);
                expect(snap_a2.status == JobStatus.Active);

                let snap_os = crn_b.getJobSnapshot(alloc, tenant_a, "oneshot-contract-reminder")?;
                defer snap_os.deinit();
                expect(snap_os.schedule_kind == ScheduleKind.OneShot);
                expect_eq(snap_os.next_fire_at_ms, t0 + 7_200_000);

                let snap_b2 = crn_b.getJobSnapshot(alloc, tenant_b, "beta-weekly-digest")?;
                defer snap_b2.deinit();
                expect_eq(snap_b2.next_fire_at_ms, pre_cron_next_fire_b);
            }

            let dlq_b = crn_b.listDeadLetters(alloc, tenant_a)?;
            defer dlq_b.deinit();
            expect_eq(dlq_b.len(), 1 as usize);
            expect(std.mem.eql(u8, dlq_b.items[0].job_id, "interval-dlq-job"));
            expect(dlq_b.items[0].reason == DeadLetterReason.RetriesExhausted);

            // 3. Lossless cold restore of "CHR1" into brand-new ChannelRouterHub
            let chr_b = ChannelRouterHub.init(alloc);
            defer chr_b.deinit();
            const chr_rep = chr_b.importArchive(chr_get.payload)?;
            expect_eq(chr_rep.tenants_restored, 2 as usize);
            expect_eq(chr_rep.channels_restored, 2 as usize);

            let out_b = chr_b.pollDueDeliveries(alloc, tenant_a, t0 + 1_000, 8)?;
            defer out_b.deinit();
            expect_eq(out_b.count(), 1 as usize);
            expect(std.mem.eql(u8, out_b.at(0).delivery_id, "dlv-cron-persist-01"));

            // 4. Lossless cold restore of "BLG1" into brand-new BillingLedgerHub
            let blg_b = BillingLedgerHub.init(alloc);
            defer blg_b.deinit();
            const blg_rep = blg_b.importArchive(blg_get.payload)?;
            expect_eq(blg_rep.tenants_restored, 1 as usize);
            const b_snap2 = blg_b.getTenantSnapshot(tenant_a)?;
            expect_eq(b_snap2.balance_micro_usd, pre_blg_balance_a);
            expect_eq(b_snap2.chain_head_hash, pre_blg_head_a);
            const b_chain2 = blg_b.verifyTenantLedgerChain(tenant_a)?;
            expect(b_chain2.valid);
            expect(b_chain2.balance_invariant_ok);
            expect(b_chain2.held_invariant_ok);

            // 5. Lossless cold restore of "AUD1" into brand-new AuditTrailHub
            let aud_b = AuditTrailHub.init(alloc);
            defer aud_b.deinit();
            const aud_ver2 = aud_b.importArchive(tenant_a, aud_get.payload, true)?;
            expect(aud_ver2.ok);
            expect_eq(aud_ver2.verified_events, pre_aud_events_a);
            expect(hashEql(aud_ver2.head_hash, pre_aud_head_a));

            expect(pre_crn_raw > pre_crn_compressed);
        }
    }

    expect(gpa.deinit() == .ok);
});
