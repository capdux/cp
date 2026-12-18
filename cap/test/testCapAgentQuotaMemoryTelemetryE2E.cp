// Multi-Tenant Quota Governance + Tiered Memory Compression + Telemetry & Audit E2E Test (Batch 88a)
// Exercises 4 pure-CP, zero-FFI packages in a unified resource governance & observability workflow
// under `std.heap.DebugAllocator(.{})` with strict 0-bytes-leaked verification:
//   1. @cap/agent-tenant-quota  — 5D multi-tenant quota gate, cluster Enterprise > Pro > Free guard,
//                                 zombie-lease TTL reclamation & "QTA1" Zstd archive
//   2. @cap/agent-memory-sync   — Hot -> Warm Zstd compression backpressure & RAM savings telemetry
//   3. @cap/agent-telemetry-hub — Distributed Trace/Span recording, exact P50/P95/P99 SLA,
//                                 alert evaluation & "TEL1" Zstd archive
//   4. @cap/agent-audit-trail   — Tamper-evident SHA-256 hash chain, auto-redaction & "AUD1" archive
//
// Scenarios:
//   1. Memory Quota Full -> TieredMemoryPool Hot->Warm Zstd Compression -> Re-Admission + Telemetry Spans
//   2. Cluster Overload Enterprise > Pro > Free Protection + Zombie Lease Reclamation + Auto-Redacted Audit
//   3. "QTA1" + "TEL1" + "AUD1" Three-Package Archive Export & Cross-Instance Lossless Restore

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    QTA_MAGIC,
    BPS_SCALE,
    QuotaError,
    TenantTier,
    QuotaLimits,
    ClusterAdmissionPolicy,
    TenantQuotaHubConfig,
    LeaseAcquireOptions,
    TenantQuotaHub,
    inspectArchiveHeader as inspectQtaArchiveHeader,
} from "@cap/agent-tenant-quota";

import {
    MemoryTier,
    EntryPriority,
    PoolConfig,
    TieredMemoryPool,
} from "@cap/agent-memory-sync";

import {
    TEL_MAGIC,
    SpanKind,
    SpanStatus,
    AlertSeverity,
    AlertMetric,
    SpanInput,
    SlaQuery,
    AlertRule,
    TelemetryHub,
    inspectArchiveHeader as inspectTelArchiveHeader,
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

fn buildSessionPayload(alloc: std.mem.Allocator, session_idx: usize, repeats: usize): []u8! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);

    let r: usize = 0;
    while (r < repeats) {
        let line_buf: [256]u8 = undefined;
        const line = std.fmt.bufPrint(
            &line_buf,
            "{{\"session\":\"sess-{d:0>2}\",\"turn\":{d},\"role\":\"assistant\",\"tool\":\"rag.search_hybrid\",\"status\":\"ok\",\"summary\":\"Multi-tenant agent context window checkpoint for Capdux memory tiering and Zstd compression.\"}}\n",
            .{ session_idx, r },
        ) catch unreachable;
        buf.appendSlice(alloc, line) catch return error.OutOfMemory;
        r += 1;
    }

    return buf.toOwnedSlice(alloc) catch return error.OutOfMemory;
}

// ============================================================================
// Scenario 1:
// Memory Quota Full Interception -> TieredMemoryPool Hot->Warm Zstd Compression
// -> Watermark Write-Back -> Re-Admission + TelemetryHub Spans
// ============================================================================
test("Scenario 1: Memory Quota Full -> TieredMemoryPool Zstd Demotion -> Re-Admission + Telemetry", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-pro";
        const t0_ms: u64 = 1_700_100_000_000;
        const t0_i64: i64 = 1_700_100_000_000;

        let quota = TenantQuotaHub.init(alloc);
        defer quota.deinit();

        let pool = TieredMemoryPool.initWithConfig(alloc, PoolConfig {
            hot_budget_bytes: 256 * 1024,
            warm_budget_bytes: 256 * 1024,
            hot_idle_ttl_ms: 2_000,
            warm_idle_ttl_ms: 60_000,
            zstd_level: 3,
            cold_zstd_level: 6,
        })?;
        defer pool.deinit();

        let tel = TelemetryHub.init(alloc);
        defer tel.deinit();

        // Populate 4 idle Hot agent sessions (~8 KiB each, ~32 KiB total)
        let total_raw_bytes: usize = 0;
        let si: usize = 0;
        while (si < 4) {
            const payload = buildSessionPayload(alloc, si, 44)?;
            defer alloc.free(payload);
            total_raw_bytes += payload.len;

            let key_buf: [32]u8 = undefined;
            const key = std.fmt.bufPrint(&key_buf, "session-ctx-{d:0>2}", .{si}) catch unreachable;
            * = pool.put(tenant, key, payload, t0_i64, EntryPriority.Normal)?;
            expect(pool.peekTier(tenant, key).? == MemoryTier.Hot);
            si += 1;
        }

        const stats_hot = pool.tenantStats(tenant);
        expect_eq(stats_hot.hot_entries, 4 as usize);
        expect_eq(stats_hot.warm_entries, 0 as usize);
        expect_eq(stats_hot.hot_bytes, total_raw_bytes);
        expect(total_raw_bytes > 30 * 1024);

        // Set tenant-pro max_memory_bytes right at current Hot footprint + 2 KiB headroom
        const max_mem_limit: u64 = (total_raw_bytes as u64) + 2048;
        quota.registerTenant(tenant, TenantTier.Pro, QuotaLimits {
            max_concurrent_runs: 8,
            lease_ttl_ms: 30_000,
            max_rpm: 120,
            max_memory_bytes: max_mem_limit,
            max_storage_bytes: 1024 * 1024,
            max_daily_cost_micros: 20_000_000,
        })?;

        // Sync Hot memory footprint into TenantQuotaHub
        quota.updateMemoryUsage(tenant, stats_hot.hot_bytes as u64)?;
        const snap_full = quota.getTenantSnapshot(tenant, t0_ms)?;
        expect(snap_full.memory_util_bps > 9000);

        // Step A: New run requests 8 KiB -> exceeds max_memory_bytes -> MemoryQuotaExceeded
        const new_run_mem: u64 = 8 * 1024;
        let hit_mem_quota = false;
        * = quota.acquireRunLease(tenant, t0_ms + 100, LeaseAcquireOptions {
            requested_memory_bytes: new_run_mem,
        }) catch |e| {
            if (e == QuotaError.MemoryQuotaExceeded) hit_mem_quota = true;
        };
        expect(hit_mem_quota);

        // Record intercepted admission span in TelemetryHub
        * = tel.recordSpan(SpanInput {
            tenant_id: tenant,
            trace_id: "trace-quota-mem-001",
            span_id: "span-admit-denied",
            kind: SpanKind.GatewayIngress,
            name: "quota.acquire_run_lease",
            start_ms: t0_ms + 100,
            duration_ms: 3,
            status: SpanStatus.Error,
            error_msg: "MemoryQuotaExceeded",
        })?;

        // Step B: Backpressure tick demotes all 4 idle sessions from Hot -> Warm (Zstd compressed)
        const tick_rep = pool.tick(t0_i64 + 3_000)?;
        expect_eq(tick_rep.demoted_hot_to_warm, 4 as usize);
        expect_eq(tick_rep.evicted_warm_to_cold, 0 as usize);

        const stats_warm = pool.tenantStats(tenant);
        expect_eq(stats_warm.hot_entries, 0 as usize);
        expect_eq(stats_warm.warm_entries, 4 as usize);
        expect_eq(stats_warm.hot_bytes, 0 as usize);
        expect_eq(stats_warm.warm_raw_bytes, total_raw_bytes);
        expect(stats_warm.warm_compressed_bytes < stats_warm.warm_raw_bytes / 5);
        expect(stats_warm.ram_saved_bytes > (total_raw_bytes * 4) / 5);

        const resident_after: u64 = (stats_warm.hot_bytes + stats_warm.warm_compressed_bytes) as u64;
        quota.updateMemoryUsage(tenant, resident_after)?;

        const snap_relieved = quota.getTenantSnapshot(tenant, t0_ms + 3_000)?;
        expect(snap_relieved.memory_util_bps < 1500);

        // Step C: Retry acquireRunLease with the same 8 KiB request -> SUCCEEDS!
        const lease = quota.acquireRunLease(tenant, t0_ms + 3_050, LeaseAcquireOptions {
            requested_memory_bytes: new_run_mem,
            estimated_cost_micros: 5_000,
        })?;
        expect(lease.lease_id > 0);
        expect_eq(lease.active_runs_after, 1 as u32);

        // Record succeeded admission + LLM execution child span in TelemetryHub
        * = tel.recordSpan(SpanInput {
            tenant_id: tenant,
            trace_id: "trace-quota-mem-002",
            span_id: "span-admit-ok",
            kind: SpanKind.GatewayIngress,
            name: "quota.acquire_run_lease",
            start_ms: t0_ms + 3_050,
            duration_ms: 48,
            status: SpanStatus.Ok,
        })?;
        * = tel.recordSpan(SpanInput {
            tenant_id: tenant,
            trace_id: "trace-quota-mem-002",
            span_id: "span-llm-exec",
            parent_span_id: "span-admit-ok",
            kind: SpanKind.LlmCall,
            name: "llm.claude_sonnet_4",
            start_ms: t0_ms + 3_055,
            duration_ms: 40,
            ttft_ms: 12,
            input_tokens: 720,
            output_tokens: 180,
            cost_micros: 4_860,
            status: SpanStatus.Ok,
        })?;

        // Verify TelemetryHub captured both the intercepted and succeeded spans
        const sla = tel.computeTenantSla(tenant, SlaQuery {
            from_ms: t0_ms,
            to_ms: t0_ms + 10_000,
        })?;
        expect_eq(sla.total_spans, 3 as usize);
        expect_eq(sla.error_spans, 1 as usize);
        expect_eq(sla.ok_spans, 2 as usize);
        expect_eq(sla.total_cost_micros, 4_860 as u64);

        let tree = tel.getTraceSpans(tenant, "trace-quota-mem-002", alloc)?;
        defer tree.deinit(alloc);
        expect_eq(tree.items.len, 2 as usize);
        expect(tree.items[0].kind == SpanKind.GatewayIngress);
        expect(tree.items[1].kind == SpanKind.LlmCall);

        quota.releaseRunLease(lease.lease_id)?;

        const pool_metrics = pool.metrics();
        std.debug.print(
            "[Batch 88a S1] TieredMemoryPool Hot->Warm: raw={d}B -> warm={d}B (saved={d}B, {d:.2}% RAM saved)\n",
            .{
                stats_warm.warm_raw_bytes,
                stats_warm.warm_compressed_bytes,
                stats_warm.ram_saved_bytes,
                pool_metrics.ram_savings_percent,
            },
        );
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2:
// Cluster Overload Enterprise > Pro > Free Priority Protection
// + Zombie Lease TTL Reclamation + Auto-Redacted Audit Trail Verification
// ============================================================================
test("Scenario 2: Cluster Overload Enterprise > Pro > Free + Zombie Reclamation + Audit Chain", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const t0: u64 = 1_700_200_000_000;
        const t0_i64: i64 = 1_700_200_000_000;

        let quota = TenantQuotaHub.initWithConfig(alloc, TenantQuotaHubConfig {
            cluster_policy: ClusterAdmissionPolicy {
                max_total_concurrent_runs: 10,
                max_total_memory_bytes: 0,
                pro_reserve_bps: 7000,        // >= 70%: shed Free
                enterprise_reserve_bps: 9000, // >= 90%: shed Free & Pro; only Enterprise admitted
            },
        })?;
        defer quota.deinit();

        let audit = AuditTrailHub.init(alloc);
        defer audit.deinit();
        expect(audit.isAutoRedact());

        quota.registerTenant("tenant-free", TenantTier.Free, QuotaLimits {
            max_concurrent_runs: 10,
            lease_ttl_ms: 5_000,
            max_rpm: 100,
            max_memory_bytes: 128 * 1024 * 1024,
            max_storage_bytes: 1024 * 1024 * 1024,
            max_daily_cost_micros: 10_000_000,
        })?;
        quota.registerTenant("tenant-pro", TenantTier.Pro, QuotaLimits {
            max_concurrent_runs: 10,
            lease_ttl_ms: 10_000,
            max_rpm: 300,
            max_memory_bytes: 512 * 1024 * 1024,
            max_storage_bytes: 10 * 1024 * 1024 * 1024,
            max_daily_cost_micros: 50_000_000,
        })?;
        quota.registerTenant("tenant-ent", TenantTier.Enterprise, QuotaLimits {
            max_concurrent_runs: 10,
            lease_ttl_ms: 20_000,
            max_rpm: 3000,
            max_memory_bytes: 4 * 1024 * 1024 * 1024,
            max_storage_bytes: 100 * 1024 * 1024 * 1024,
            max_daily_cost_micros: 500_000_000,
        })?;

        // Saturate cluster to 7/10 (7000 bps >= pro_reserve_bps) with short-lived zombie leases (TTL 4000ms)
        let k: usize = 0;
        while (k < 7) {
            * = quota.acquireRunLease("tenant-pro", t0 + (k as u64) * 10, LeaseAcquireOptions {
                ttl_override_ms: 4_000,
            })?;
            k += 1;
        }

        // At 70% cluster load: Free tier must be shed with ClusterOverloaded
        let free_shed_70 = false;
        * = quota.acquireRunLease("tenant-free", t0 + 100, LeaseAcquireOptions {}) catch |e| {
            if (e == QuotaError.ClusterOverloaded) free_shed_70 = true;
        };
        expect(free_shed_70);

        // Log overload rejection with embedded secret credential -> AuditTrailHub auto-redacts
        * = audit.recordEvent("tenant-free", AuditEventInput {
            ts_ms: t0_i64 + 100,
            category: AuditCategory.BudgetEvent,
            actor_id: "quota-gate",
            action: "quota.cluster_overloaded",
            summary: "Free tier shed at 7000 bps cluster load; caller token sk-ant-api03-live99887766554433221100",
        })?;

        // Pro tier still admitted at 70% and 80% -> pushes cluster to 9/10 (9000 bps >= enterprise_reserve_bps)
        * = quota.acquireRunLease("tenant-pro", t0 + 110, LeaseAcquireOptions { ttl_override_ms: 4_000 })?;
        * = quota.acquireRunLease("tenant-pro", t0 + 120, LeaseAcquireOptions { ttl_override_ms: 4_000 })?;

        // At 90% cluster load: both Free and Pro are shed, while Enterprise is still admitted!
        let pro_shed_90 = false;
        * = quota.acquireRunLease("tenant-pro", t0 + 150, LeaseAcquireOptions {}) catch |e| {
            if (e == QuotaError.ClusterOverloaded) pro_shed_90 = true;
        };
        expect(pro_shed_90);

        * = audit.recordEvent("tenant-pro", AuditEventInput {
            ts_ms: t0_i64 + 150,
            category: AuditCategory.BudgetEvent,
            actor_id: "quota-gate",
            action: "quota.cluster_overloaded",
            summary: "Pro tier shed at 9000 bps cluster load; header Authorization: Bearer eyJhbGciOiJIUzI1NiJ9.secretpayload",
        })?;

        const ent_lease = quota.acquireRunLease("tenant-ent", t0 + 160, LeaseAcquireOptions {})?;
        expect(ent_lease.lease_id > 0);
        expect_eq(ent_lease.active_runs_after, 1 as u32);

        * = audit.recordEvent("tenant-ent", AuditEventInput {
            ts_ms: t0_i64 + 160,
            category: AuditCategory.BudgetEvent,
            actor_id: "quota-gate",
            action: "quota.enterprise_admitted",
            summary: "Enterprise tier priority-admitted at 9000 bps cluster load",
        })?;

        // Suspend tenant-free and log suspension with sensitive key -> auto-redacted
        quota.suspendTenant("tenant-free", "overload_flood_protection")?;
        let free_suspended = false;
        * = quota.acquireRunLease("tenant-free", t0 + 200, LeaseAcquireOptions {}) catch |e| {
            if (e == QuotaError.TenantSuspended) free_suspended = true;
        };
        expect(free_suspended);

        * = audit.recordEvent("tenant-free", AuditEventInput {
            ts_ms: t0_i64 + 200,
            category: AuditCategory.AuthEvent,
            actor_id: "admin-ops",
            action: "tenant.suspended",
            summary: "Suspended tenant-free for overload protection; api_key=ghp_AbCdEfGhIjKlMnOpQrStUvWxYz0123456789",
        })?;

        // Resume tenant-free before zombie lease reclamation
        quota.resumeTenant("tenant-free")?;
        * = audit.recordEvent("tenant-free", AuditEventInput {
            ts_ms: t0_i64 + 4_900,
            category: AuditCategory.AuthEvent,
            actor_id: "admin-ops",
            action: "tenant.resumed",
            summary: "Resumed tenant-free after cooldown",
        })?;

        // Advance clock to t0 + 5_000 -> all 9 zombie leases on tenant-pro (TTL 4000ms) expire!
        const reclaimed = quota.reclaimExpiredLeases(t0 + 5_000);
        expect_eq(reclaimed, 9 as u32);

        const csnap = quota.getClusterSnapshot(t0 + 5_000);
        expect_eq(csnap.total_active_runs, 1 as u32); // only tenant-ent lease remains alive
        expect_eq(csnap.cluster_concurrency_util_bps, 1000 as u32);
        expect_eq(csnap.total_cluster_rejections, 2 as u64);

        // Cluster capacity restored -> tenant-free now acquires a lease cleanly
        const free_lease = quota.acquireRunLease("tenant-free", t0 + 5_100, LeaseAcquireOptions {})?;
        expect(free_lease.lease_id > 0);
        quota.releaseRunLease(free_lease.lease_id)?;
        quota.releaseRunLease(ent_lease.lease_id)?;

        // Verify SHA-256 audit chains and automatic credential redaction
        const ver_free = audit.verifyTenantChain("tenant-free")?;
        expect(ver_free.ok);
        expect_eq(ver_free.verified_events, 3 as usize);

        const ver_pro = audit.verifyTenantChain("tenant-pro")?;
        expect(ver_pro.ok);
        expect_eq(ver_pro.verified_events, 1 as usize);

        const ver_ent = audit.verifyTenantChain("tenant-ent")?;
        expect(ver_ent.ok);
        expect_eq(ver_ent.verified_events, 1 as usize);

        const ev_free_0 = audit.getEvent("tenant-free", 0)?;
        expect(ev_free_0.redacted_count >= 1);
        expect(containsSubstr(ev_free_0.summary, REDACTED_MARKER));
        expect(!containsSubstr(ev_free_0.summary, "sk-ant-api03-live"));

        const ev_free_1 = audit.getEvent("tenant-free", 1)?;
        expect(ev_free_1.redacted_count >= 1);
        expect(containsSubstr(ev_free_1.summary, REDACTED_MARKER));
        expect(!containsSubstr(ev_free_1.summary, "ghp_AbCdEf"));

        const ev_pro_0 = audit.getEvent("tenant-pro", 0)?;
        expect(ev_pro_0.redacted_count >= 1);
        expect(containsSubstr(ev_pro_0.summary, REDACTED_MARKER));
        expect(!containsSubstr(ev_pro_0.summary, "secretpayload"));
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3:
// "QTA1" + "TEL1" + "AUD1" Three-Package Archive Export & Cross-Instance
// Lossless Restore with 100% Quota/SLA/Audit-Chain Parity
// ============================================================================
test("Scenario 3: QTA1 + TEL1 + AUD1 Three-Package Archive Cross-Instance Lossless Restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-pro";
        const suspended_tenant = "tenant-suspended";
        const t0_ms: u64 = 1_700_300_000_000;
        const t0_i64: i64 = 1_700_300_000_000;

        // Baselines captured from Instance A before teardown
        let pre_pro_limits: QuotaLimits = QuotaLimits {};
        let pre_pro_mem: u64 = 0;
        let pre_pro_storage: u64 = 0;
        let pre_pro_cost: u64 = 0;
        let pre_pro_granted: u64 = 0;
        let pre_cluster_policy: ClusterAdmissionPolicy = ClusterAdmissionPolicy.unlimited();

        let pre_sla_spans: usize = 0;
        let pre_sla_err_bps: u32 = 0;
        let pre_sla_p50: u64 = 0;
        let pre_sla_p95: u64 = 0;
        let pre_sla_p99: u64 = 0;
        let pre_sla_tokens: u64 = 0;
        let pre_sla_cost: u64 = 0;
        let pre_alert_count: usize = 0;

        let pre_aud_head: [32]u8 = undefined;
        let pre_aud_events: usize = 0;
        let pre_aud_redacted: u64 = 0;

        let qta_archive: []u8 = undefined;
        let has_qta_archive = false;
        let tel_archive: []u8 = undefined;
        let has_tel_archive = false;
        let aud_archive: AuditArchive = undefined;
        let has_aud_archive = false;

        defer if (has_qta_archive) alloc.free(qta_archive);
        defer if (has_tel_archive) alloc.free(tel_archive);
        defer if (has_aud_archive) aud_archive.deinit(alloc);

        // --------------------------------------------------------------------
        // Phase A: Populate Instance A and export "QTA1", "TEL1", "AUD1"
        // --------------------------------------------------------------------
        {
            const policy = ClusterAdmissionPolicy {
                max_total_concurrent_runs: 64,
                max_total_memory_bytes: 16 * 1024 * 1024 * 1024,
                pro_reserve_bps: 8000,
                enterprise_reserve_bps: 9200,
            };
            pre_cluster_policy = policy;

            let quota_a = TenantQuotaHub.initWithConfig(alloc, TenantQuotaHubConfig {
                cluster_policy: policy,
                zstd_level: 3,
            })?;
            defer quota_a.deinit();

            const pro_limits = QuotaLimits {
                max_concurrent_runs: 16,
                lease_ttl_ms: 45_000,
                max_rpm: 240,
                max_memory_bytes: 512 * 1024 * 1024,
                max_storage_bytes: 8 * 1024 * 1024 * 1024,
                max_daily_cost_micros: 25_000_000,
            };
            pre_pro_limits = pro_limits;

            quota_a.registerTenant(tenant, TenantTier.Pro, pro_limits)?;
            quota_a.registerTenant("tenant-ent", TenantTier.Enterprise, null)?;
            quota_a.registerTenant(suspended_tenant, TenantTier.Free, null)?;

            // Populate 12 additional tenants to make QTA1 archive representative & compressible
            let ti: usize = 0;
            while (ti < 12) {
                let id_buf: [32]u8 = undefined;
                const tid = std.fmt.bufPrint(&id_buf, "tenant-batch-{d:0>2}", .{ti}) catch unreachable;
                quota_a.registerTenant(tid, TenantTier.Pro, null)?;
                quota_a.updateMemoryUsage(tid, 64 * 1024 * 1024)?;
                * = quota_a.recordCost(tid, 125_000, t0_ms)?;
                ti += 1;
            }

            quota_a.updateMemoryUsage(tenant, 128 * 1024 * 1024)?;
            quota_a.updateStorageUsage(tenant, 2 * 1024 * 1024 * 1024)?;
            * = quota_a.recordCost(tenant, 4_250_000, t0_ms)?;
            const l1 = quota_a.acquireRunLease(tenant, t0_ms + 100, LeaseAcquireOptions {})?;
            quota_a.releaseRunLease(l1.lease_id)?;

            quota_a.suspendTenant(suspended_tenant, "billing_overdue_2026")?;

            const qsnap_a = quota_a.getTenantSnapshot(tenant, t0_ms + 200)?;
            pre_pro_mem = qsnap_a.memory_bytes;
            pre_pro_storage = qsnap_a.storage_bytes;
            pre_pro_cost = qsnap_a.daily_cost_micros;
            pre_pro_granted = qsnap_a.total_leases_granted;

            // Populate TelemetryHub with 24 spans + 2 alert rules
            let tel_a = TelemetryHub.init(alloc);
            defer tel_a.deinit();

            tel_a.upsertAlertRule(AlertRule {
                rule_id: "rule-p99-warn",
                tenant_id: tenant,
                kind_filter: SpanKind.LlmCall,
                severity: AlertSeverity.Warning,
                max_p99_ms: 350,
                min_sample_count: 5,
            })?;
            tel_a.upsertAlertRule(AlertRule {
                rule_id: "rule-err-crit",
                tenant_id: tenant,
                kind_filter: SpanKind.LlmCall,
                severity: AlertSeverity.Critical,
                max_error_rate_bps: 1000,
                min_sample_count: 5,
            })?;

            let si: usize = 0;
            while (si < 24) {
                let tr_buf: [32]u8 = undefined;
                let sp_buf: [32]u8 = undefined;
                const tr_id = std.fmt.bufPrint(&tr_buf, "trace-s3-{d:0>2}", .{si}) catch unreachable;
                const sp_id = std.fmt.bufPrint(&sp_buf, "span-llm-{d:0>2}", .{si}) catch unreachable;
                const is_err = (si == 5 || si == 11 || si == 17);
                const is_to = (si == 23);

                * = tel_a.recordSpan(SpanInput {
                    tenant_id: tenant,
                    trace_id: tr_id,
                    span_id: sp_id,
                    kind: SpanKind.LlmCall,
                    name: "llm.claude_sonnet_4",
                    start_ms: t0_ms + ((si as u64) * 500),
                    duration_ms: 100 + ((si as u64) * 18),
                    ttft_ms: 40 + ((si as u64) * 2),
                    input_tokens: 900,
                    output_tokens: 250,
                    cost_micros: 6_450,
                    status: if (is_err) SpanStatus.Error else if (is_to) SpanStatus.Timeout else SpanStatus.Ok,
                    error_msg: if (is_err) "quota_throttle" else if (is_to) "upstream_timeout" else "",
                })?;
                si += 1;
            }

            const sla_a = tel_a.computeTenantSla(tenant, SlaQuery {
                kind_filter: SpanKind.LlmCall,
                from_ms: t0_ms,
                to_ms: t0_ms + 30_000,
            })?;
            pre_sla_spans = sla_a.total_spans;
            pre_sla_err_bps = sla_a.error_rate_bps;
            pre_sla_p50 = sla_a.p50_ms;
            pre_sla_p95 = sla_a.p95_ms;
            pre_sla_p99 = sla_a.p99_ms;
            pre_sla_tokens = sla_a.total_tokens;
            pre_sla_cost = sla_a.total_cost_micros;
            expect_eq(pre_sla_spans, 24 as usize);
            expect(pre_sla_p99 >= 450);

            let alerts_a = tel_a.evaluateAlerts(tenant, t0_ms, t0_ms + 30_000, alloc)?;
            defer alerts_a.deinit(alloc);
            pre_alert_count = alerts_a.items.len;
            expect_eq(pre_alert_count, 2 as usize);

            // Populate AuditTrailHub with 12 chained events (with auto-redacted secrets)
            let aud_a = AuditTrailHub.init(alloc);
            defer aud_a.deinit();

            let ai: usize = 0;
            while (ai < 12) {
                let sum_buf: [160]u8 = undefined;
                const summary = if (ai % 3 == 0)
                    (std.fmt.bufPrint(
                        &sum_buf,
                        "Quota gate event #{d}: verified tenant-pro budget; redacted token sk-proj-secret00001111222233334444",
                        .{ai},
                    ) catch unreachable)
                else
                    (std.fmt.bufPrint(
                        &sum_buf,
                        "Quota gate event #{d}: lease granted and reconciled for tenant-pro",
                        .{ai},
                    ) catch unreachable);

                * = aud_a.recordEvent(tenant, AuditEventInput {
                    ts_ms: t0_i64 + ((ai as i64) * 1_000),
                    category: if (ai % 2 == 0) AuditCategory.BudgetEvent else AuditCategory.AuthEvent,
                    actor_id: "quota-controller",
                    action: if (ai % 2 == 0) "quota.reconcile" else "quota.lease_audit",
                    summary: summary,
                })?;
                ai += 1;
            }

            const aud_ver_a = aud_a.verifyTenantChain(tenant)?;
            expect(aud_ver_a.ok);
            const aud_stats_a = aud_a.tenantStats(tenant)?;
            pre_aud_head = aud_stats_a.head_hash;
            pre_aud_events = aud_stats_a.total_events;
            pre_aud_redacted = aud_stats_a.total_redacted;
            expect_eq(pre_aud_events, 12 as usize);
            expect_eq(pre_aud_redacted, 4 as u64);

            // Export all 3 RFC 8878 Zstd archives
            qta_archive = quota_a.exportArchive(alloc)?;
            has_qta_archive = true;
            tel_archive = tel_a.exportTenantArchive(tenant, alloc)?;
            has_tel_archive = true;
            aud_archive = aud_a.exportArchive(alloc, tenant)?;
            has_aud_archive = true;

            expect(std.mem.eql(u8, qta_archive[0..4], QTA_MAGIC));
            expect(std.mem.eql(u8, tel_archive[0..4], TEL_MAGIC));
            expect(std.mem.eql(u8, aud_archive.bytes[0..4], AUD_MAGIC));

            const qta_hdr = inspectQtaArchiveHeader(qta_archive)?;
            const tel_hdr = inspectTelArchiveHeader(tel_archive)?;
            const aud_hdr = inspectAudArchiveHeader(aud_archive.bytes)?;

            expect(qta_archive.len < (qta_hdr.raw_size as usize));
            expect(tel_archive.len < (tel_hdr.raw_size as usize));
            expect(aud_archive.bytes.len < (aud_hdr.raw_size as usize));

            std.debug.print(
                "[Batch 88a S3] QTA1: raw={d}B -> frame={d}B (ratio={d} bps) | TEL1: raw={d}B -> frame={d}B (ratio={d} bps) | AUD1: raw={d}B -> frame={d}B (ratio={d:.2}x)\n",
                .{
                    qta_hdr.raw_size,
                    qta_archive.len,
                    qta_hdr.compressionRatioBps(),
                    tel_hdr.raw_size,
                    tel_archive.len,
                    tel_hdr.compressionRatioBps(),
                    aud_hdr.raw_size,
                    aud_archive.bytes.len,
                    aud_archive.compression_ratio,
                },
            );
        }

        // --------------------------------------------------------------------
        // Phase B: Brand-new Instance B losslessly restores all 3 archives
        // --------------------------------------------------------------------
        {
            let quota_b = TenantQuotaHub.init(alloc);
            defer quota_b.deinit();

            let tel_b = TelemetryHub.init(alloc);
            defer tel_b.deinit();

            let aud_b = AuditTrailHub.init(alloc);
            defer aud_b.deinit();

            // 1. Restore QTA1 & verify 5D quota + suspension parity
            const qta_rep = quota_b.importArchive(qta_archive)?;
            expect_eq(qta_rep.tenants_restored, 15 as usize);
            expect_eq(qta_rep.suspended_tenants, 1 as usize);
            expect(quota_b.getClusterPolicy().equals(pre_cluster_policy));

            const qsnap_b = quota_b.getTenantSnapshot(tenant, t0_ms + 500)?;
            expect(qsnap_b.limits.equals(pre_pro_limits));
            expect_eq(qsnap_b.memory_bytes, pre_pro_mem);
            expect_eq(qsnap_b.storage_bytes, pre_pro_storage);
            expect_eq(qsnap_b.daily_cost_micros, pre_pro_cost);
            expect_eq(qsnap_b.total_leases_granted, pre_pro_granted);

            const susp_snap = quota_b.getTenantSnapshot(suspended_tenant, t0_ms + 500)?;
            expect(susp_snap.suspended);
            const susp_reason = quota_b.getSuspendReason(suspended_tenant)?;
            expect(std.mem.eql(u8, susp_reason, "billing_overdue_2026"));

            let still_suspended = false;
            * = quota_b.acquireRunLease(suspended_tenant, t0_ms + 600, LeaseAcquireOptions {}) catch |e| {
                if (e == QuotaError.TenantSuspended) still_suspended = true;
            };
            expect(still_suspended);

            // 2. Restore TEL1 & verify exact P50/P95/P99 SLA + alert parity
            const tel_rep = tel_b.importTenantArchive(tenant, tel_archive)?;
            expect_eq(tel_rep.spans_restored, 24 as usize);
            expect_eq(tel_rep.rules_restored, 2 as usize);

            const sla_b = tel_b.computeTenantSla(tenant, SlaQuery {
                kind_filter: SpanKind.LlmCall,
                from_ms: t0_ms,
                to_ms: t0_ms + 30_000,
            })?;
            expect_eq(sla_b.total_spans, pre_sla_spans);
            expect_eq(sla_b.error_rate_bps, pre_sla_err_bps);
            expect_eq(sla_b.p50_ms, pre_sla_p50);
            expect_eq(sla_b.p95_ms, pre_sla_p95);
            expect_eq(sla_b.p99_ms, pre_sla_p99);
            expect_eq(sla_b.total_tokens, pre_sla_tokens);
            expect_eq(sla_b.total_cost_micros, pre_sla_cost);

            let alerts_b = tel_b.evaluateAlerts(tenant, t0_ms, t0_ms + 30_000, alloc)?;
            defer alerts_b.deinit(alloc);
            expect_eq(alerts_b.items.len, pre_alert_count);

            // 3. Restore AUD1 & verify SHA-256 hash chain + redaction parity
            const aud_rep = aud_b.importArchive(tenant, aud_archive.bytes, false)?;
            expect(aud_rep.ok);
            expect_eq(aud_rep.verified_events, pre_aud_events);
            expect(hashEql(aud_rep.head_hash, pre_aud_head));

            const aud_ver_b = aud_b.verifyTenantChain(tenant)?;
            expect(aud_ver_b.ok);
            expect(hashEql(aud_ver_b.head_hash, pre_aud_head));

            const aud_stats_b = aud_b.tenantStats(tenant)?;
            expect_eq(aud_stats_b.total_events, pre_aud_events);
            expect_eq(aud_stats_b.total_redacted, pre_aud_redacted);

            const ev0_b = aud_b.getEvent(tenant, 0)?;
            expect(containsSubstr(ev0_b.summary, REDACTED_MARKER));
            expect(!containsSubstr(ev0_b.summary, "sk-proj-secret"));
        }
    }

    expect(gpa.deinit() == .ok);
});
