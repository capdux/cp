// End-to-end test suite for @cap/agent-tenant-quota
// Covers 5 deep scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. 5-dimensional hard quota admission & rejection (concurrency, sliding RPM, memory,
//      storage, daily cost) + real-time utilization snapshot (bps)
//   2. Run lease release, heartbeat renewal & TTL zombie-slot automatic reclamation
//   3. UTC midnight rollover auto-reset for daily cost budget & tenant suspend/resume gate
//   4. Cluster-wide overload admission guard enforcing Enterprise > Pro > Free priority
//   5. RFC 8878 Zstd ("QTA1") 50-tenant archive compression, tamper rejection & lossless
//      cross-instance state restore

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    QTA_MAGIC,
    QTA_HEADER_SIZE,
    MS_PER_MINUTE,
    MS_PER_DAY,
    BPS_SCALE,
    QuotaError,
    TenantTier,
    QuotaLimits,
    ClusterAdmissionPolicy,
    TenantQuotaHubConfig,
    LeaseAcquireOptions,
    TenantQuotaHub,
    inspectArchiveHeader,
} from "@cap/agent-tenant-quota";

// ============================================================================
// Scenario 1: 5-Dimensional Hard Quotas & Basis-Point Utilization Snapshots
// ============================================================================

test("1. @cap/agent-tenant-quota — 5D hard quota admission, rejection & utilization snapshots", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = TenantQuotaHub.init(alloc);
        defer hub.deinit();

        const limits = QuotaLimits {
            max_concurrent_runs: 2,
            lease_ttl_ms: 30_000,
            max_rpm: 3,
            max_memory_bytes: 1000,
            max_storage_bytes: 2000,
            max_daily_cost_micros: 500,
        };
        hub.registerTenant("tenant-alpha", .Custom, limits)?;
        expect(hub.hasTenant("tenant-alpha"));
        expect_eq(hub.tenantCount(), 1);

        const t0: u64 = 1_700_000_000_000;

        // 1) Concurrency limit (max = 2)
        const l1 = hub.acquireRunLease("tenant-alpha", t0, LeaseAcquireOptions {})?;
        const l2 = hub.acquireRunLease("tenant-alpha", t0 + 100, LeaseAcquireOptions {})?;
        expect_eq(l1.active_runs_after, 1);
        expect_eq(l2.active_runs_after, 2);

        let concurrency_err = false;
        * = hub.acquireRunLease("tenant-alpha", t0 + 200, LeaseAcquireOptions {}) catch |e| {
            if (e == QuotaError.ConcurrencyLimitExceeded) concurrency_err = true;
        };
        expect(concurrency_err);

        // Release both slots so we can test RPM (max = 3; 2 already consumed)
        hub.releaseRunLease(l1.lease_id)?;
        hub.releaseRunLease(l2.lease_id)?;

        // 2) Sliding RPM limit (3rd hit succeeds, 4th within 60s fails)
        const l3 = hub.acquireRunLease("tenant-alpha", t0 + 1_000, LeaseAcquireOptions {})?;
        expect_eq(l3.rpm_used_after, 3);
        hub.releaseRunLease(l3.lease_id)?;

        let rpm_err = false;
        * = hub.acquireRunLease("tenant-alpha", t0 + 2_000, LeaseAcquireOptions {}) catch |e| {
            if (e == QuotaError.RateLimitExceeded) rpm_err = true;
        };
        expect(rpm_err);

        // Advance past 60s sliding window -> RPM resets
        const t1: u64 = t0 + MS_PER_MINUTE + 5_000;

        // 3) Memory quota (max = 1000)
        hub.updateMemoryUsage("tenant-alpha", 800)?;
        let mem_update_err = false;
        hub.updateMemoryUsage("tenant-alpha", 1200) catch |e| {
            if (e == QuotaError.MemoryQuotaExceeded) mem_update_err = true;
        };
        expect(mem_update_err);

        // Admission pre-check with requested_memory_bytes exceeding remaining 200 bytes
        let mem_admit_err = false;
        * = hub.acquireRunLease("tenant-alpha", t1, LeaseAcquireOptions {
            requested_memory_bytes: 250,
        }) catch |e| {
            if (e == QuotaError.MemoryQuotaExceeded) mem_admit_err = true;
        };
        expect(mem_admit_err);

        // 4) Storage quota (max = 2000)
        hub.updateStorageUsage("tenant-alpha", 1500)?;
        let storage_err = false;
        hub.updateStorageUsage("tenant-alpha", 2500) catch |e| {
            if (e == QuotaError.StorageQuotaExceeded) storage_err = true;
        };
        expect(storage_err);

        // 5) Daily cost quota (max = 500 micros)
        const spent1 = hub.recordCost("tenant-alpha", 400, t1)?;
        expect_eq(spent1, 400);

        // Estimated cost 150 would exceed 500 -> rejected
        let est_cost_err = false;
        * = hub.acquireRunLease("tenant-alpha", t1 + 100, LeaseAcquireOptions {
            estimated_cost_micros: 150,
        }) catch |e| {
            if (e == QuotaError.DailyCostQuotaExceeded) est_cost_err = true;
        };
        expect(est_cost_err);

        // Record remaining 100 micros -> hits 500/500 hard cap -> even 0 estimated cost rejected
        const spent2 = hub.recordCost("tenant-alpha", 100, t1 + 200)?;
        expect_eq(spent2, 500);
        let cap_cost_err = false;
        * = hub.acquireRunLease("tenant-alpha", t1 + 300, LeaseAcquireOptions {}) catch |e| {
            if (e == QuotaError.DailyCostQuotaExceeded) cap_cost_err = true;
        };
        expect(cap_cost_err);

        // Verify real-time snapshot utilization in basis points (bps)
        const snap = hub.getTenantSnapshot("tenant-alpha", t1 + 300)?;
        expect_eq(snap.active_runs, 0);
        expect_eq(snap.rpm_used, 0);
        expect_eq(snap.memory_util_bps, 8000);   // 800 / 1000 = 80.00%
        expect_eq(snap.storage_util_bps, 7500);  // 1500 / 2000 = 75.00%
        expect_eq(snap.daily_cost_util_bps, BPS_SCALE); // 500 / 500 = 100.00%
        expect_eq(snap.peakUtilBps(), BPS_SCALE);
        expect_eq(snap.total_leases_granted, 3);
        expect_eq(snap.total_rejections, 7);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2: Lease Release, Heartbeat Renewal & Zombie-Slot TTL Reclamation
// ============================================================================

test("2. @cap/agent-tenant-quota — Lease release, renewal & expired zombie-slot reclamation", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = TenantQuotaHub.init(alloc);
        defer hub.deinit();

        hub.registerTenant("tenant-zombie", .Custom, QuotaLimits {
            max_concurrent_runs: 2,
            lease_ttl_ms: 10_000,
            max_rpm: 100,
            max_memory_bytes: 1024 * 1024,
            max_storage_bytes: 1024 * 1024,
            max_daily_cost_micros: 10_000_000,
        })?;

        const t0: u64 = 1_700_000_100_000;
        const l1 = hub.acquireRunLease("tenant-zombie", t0, LeaseAcquireOptions {})?;
        const l2 = hub.acquireRunLease("tenant-zombie", t0 + 1_000, LeaseAcquireOptions {
            ttl_override_ms: 5_000,
        })?;
        expect_eq(l1.expires_at_ms, t0 + 10_000);
        expect_eq(l2.expires_at_ms, t0 + 6_000);

        // Renew l1 at t0 + 5_000 for another 15_000 ms -> expires at t0 + 20_000
        const new_exp = hub.renewRunLease(l1.lease_id, t0 + 5_000, 15_000)?;
        expect_eq(new_exp, t0 + 20_000);

        // At t0 + 6_500: l2 has expired (zombie slot), l1 is still alive
        const reclaimed1 = hub.reclaimExpiredLeases(t0 + 6_500);
        expect_eq(reclaimed1, 1);

        const snap1 = hub.getTenantSnapshot("tenant-zombie", t0 + 6_500)?;
        expect_eq(snap1.active_runs, 1);
        expect_eq(snap1.total_leases_expired, 1);

        // Releasing already-reclaimed l2 returns LeaseNotFound
        let not_found = false;
        hub.releaseRunLease(l2.lease_id) catch |e| {
            if (e == QuotaError.LeaseNotFound) not_found = true;
        };
        expect(not_found);

        // Acquire a new lease l3 into the reclaimed slot
        const l3 = hub.acquireRunLease("tenant-zombie", t0 + 7_000, LeaseAcquireOptions {})?;
        expect_eq(l3.active_runs_after, 2);

        // At t0 + 25_000: both l1 (exp +20_000) and l3 (exp +17_000) are expired.
        // Acquiring l4 automatically triggers lazy zombie reclamation without manual sweep!
        const l4 = hub.acquireRunLease("tenant-zombie", t0 + 25_000, LeaseAcquireOptions {})?;
        expect_eq(l4.active_runs_after, 1);

        const snap2 = hub.getTenantSnapshot("tenant-zombie", t0 + 25_000)?;
        expect_eq(snap2.total_leases_expired, 3);
        expect_eq(snap2.total_leases_granted, 4);

        hub.releaseRunLease(l4.lease_id)?;
        const cluster = hub.getClusterSnapshot(t0 + 25_100);
        expect_eq(cluster.total_active_runs, 0);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3: UTC Midnight Daily Budget Rollover & Tenant Suspend/Resume
// ============================================================================

test("3. @cap/agent-tenant-quota — UTC daily budget auto-reset & suspend/resume gate", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = TenantQuotaHub.init(alloc);
        defer hub.deinit();

        hub.registerTenant("tenant-billing", .Free, null)?;
        const free_limits = TenantTier.Free.defaultLimits();

        // Day N: 2026-01-01 23:55:00 UTC (exact multiple of MS_PER_DAY + 23h55m)
        const day_n_start: u64 = 20_454 * MS_PER_DAY;
        const t_before_midnight: u64 = day_n_start + MS_PER_DAY - 300_000;
        const t_after_midnight: u64 = day_n_start + MS_PER_DAY + 1_000;

        // Exhaust 100% of Free daily cost budget ($1.00 = 1_000_000 micros)
        const spent = hub.recordCost("tenant-billing", free_limits.max_daily_cost_micros, t_before_midnight)?;
        expect_eq(spent, free_limits.max_daily_cost_micros);
        expect(!hub.canAdmit("tenant-billing", t_before_midnight + 100, LeaseAcquireOptions {}));

        let blocked_before = false;
        * = hub.acquireRunLease("tenant-billing", t_before_midnight + 100, LeaseAcquireOptions {}) catch |e| {
            if (e == QuotaError.DailyCostQuotaExceeded) blocked_before = true;
        };
        expect(blocked_before);

        // Cross UTC midnight -> daily budget automatically resets to 0!
        expect(hub.canAdmit("tenant-billing", t_after_midnight, LeaseAcquireOptions {}));
        const lease_day2 = hub.acquireRunLease("tenant-billing", t_after_midnight, LeaseAcquireOptions {})?;
        hub.releaseRunLease(lease_day2.lease_id)?;

        const snap_day2 = hub.getTenantSnapshot("tenant-billing", t_after_midnight + 10)?;
        expect_eq(snap_day2.daily_cost_micros, 0);
        expect_eq(snap_day2.cost_utc_day, 20_455);
        expect_eq(snap_day2.daily_cost_util_bps, 0);

        // Suspend tenant -> immediately blocked with TenantSuspended
        hub.suspendTenant("tenant-billing", "billing_overdue")?;
        expect_eq(hub.getSuspendReason("tenant-billing")?, "billing_overdue");
        expect(!hub.canAdmit("tenant-billing", t_after_midnight + 20, LeaseAcquireOptions {}));

        let suspended_err = false;
        * = hub.acquireRunLease("tenant-billing", t_after_midnight + 20, LeaseAcquireOptions {}) catch |e| {
            if (e == QuotaError.TenantSuspended) suspended_err = true;
        };
        expect(suspended_err);

        // Resume tenant -> immediately admitted again
        hub.resumeTenant("tenant-billing")?;
        expect_eq(hub.getSuspendReason("tenant-billing")?, "");
        const lease_resumed = hub.acquireRunLease("tenant-billing", t_after_midnight + 30, LeaseAcquireOptions {})?;
        hub.releaseRunLease(lease_resumed.lease_id)?;
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 4: Cluster Overload Priority Guard (Enterprise > Pro > Free)
// ============================================================================

test("4. @cap/agent-tenant-quota — Cluster overload guard protects Enterprise > Pro > Free", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // Global cluster cap = 10 concurrent runs, 10_000 bytes memory
        // >= 70% (7 runs): Free shed; Pro & Enterprise admitted
        // >= 90% (9 runs): Free & Pro shed; only Enterprise admitted
        // == 100% (10 runs): all tiers shed
        let hub = TenantQuotaHub.initWithConfig(alloc, TenantQuotaHubConfig {
            cluster_policy: ClusterAdmissionPolicy {
                max_total_concurrent_runs: 10,
                max_total_memory_bytes: 10_000,
                pro_reserve_bps: 7000,
                enterprise_reserve_bps: 9000,
            },
        })?;
        defer hub.deinit();

        hub.registerTenant("t-free", .Free, QuotaLimits {
            max_concurrent_runs: 10,
            lease_ttl_ms: 60_000,
            max_rpm: 100,
            max_memory_bytes: 10_000,
            max_storage_bytes: 10_000,
            max_daily_cost_micros: 10_000_000,
        })?;
        hub.registerTenant("t-pro", .Pro, null)?;
        hub.registerTenant("t-ent", .Enterprise, null)?;

        const t0: u64 = 1_700_000_200_000;
        let leases: std.ArrayListUnmanaged(u64) = .empty;
        defer leases.deinit(alloc);

        // Fill 7/10 slots (70% utilization = pro_reserve_bps)
        let i: u64 = 0;
        while (i < 7) {
            const l = hub.acquireRunLease("t-pro", t0 + i * 10, LeaseAcquireOptions {})?;
            leases.append(alloc, l.lease_id) catch unreachable;
            i += 1;
        }

        // At 70% load: Free must be rejected with ClusterOverloaded
        let free_shed = false;
        * = hub.acquireRunLease("t-free", t0 + 100, LeaseAcquireOptions {}) catch |e| {
            if (e == QuotaError.ClusterOverloaded) free_shed = true;
        };
        expect(free_shed);

        // At 70% & 80% load: Pro is still admitted (slots 8 and 9)
        const pro8 = hub.acquireRunLease("t-pro", t0 + 110, LeaseAcquireOptions {})?;
        leases.append(alloc, pro8.lease_id) catch unreachable;
        const pro9 = hub.acquireRunLease("t-pro", t0 + 120, LeaseAcquireOptions {})?;
        leases.append(alloc, pro9.lease_id) catch unreachable;

        // At 90% load (9/10 = enterprise_reserve_bps): both Free and Pro are shed
        let pro_shed = false;
        * = hub.acquireRunLease("t-pro", t0 + 130, LeaseAcquireOptions {}) catch |e| {
            if (e == QuotaError.ClusterOverloaded) pro_shed = true;
        };
        expect(pro_shed);

        // At 90% load: Enterprise is still admitted into the final reserved slot (10/10)!
        const ent10 = hub.acquireRunLease("t-ent", t0 + 140, LeaseAcquireOptions {})?;
        leases.append(alloc, ent10.lease_id) catch unreachable;

        // At 100% load (10/10): even Enterprise is rejected with ClusterOverloaded
        let ent_shed = false;
        * = hub.acquireRunLease("t-ent", t0 + 150, LeaseAcquireOptions {}) catch |e| {
            if (e == QuotaError.ClusterOverloaded) ent_shed = true;
        };
        expect(ent_shed);

        const csnap = hub.getClusterSnapshot(t0 + 160);
        expect_eq(csnap.total_active_runs, 10);
        expect_eq(csnap.cluster_concurrency_util_bps, BPS_SCALE);
        expect_eq(csnap.total_cluster_rejections, 3);

        // Verify hot tenant ranking
        let hot = hub.listHotTenants(5000, t0 + 160, alloc)?;
        defer hot.deinit(alloc);
        expect(hot.items.len >= 1);
        expect_eq(hot.items[0].tenant_id, "t-pro");

        // Release all leases cleanly
        let ri: usize = 0;
        while (ri < leases.items.len) {
            hub.releaseRunLease(leases.items[ri])?;
            ri += 1;
        }
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 5: RFC 8878 Zstd ("QTA1") 50-Tenant Archive & Cross-Instance Restore
// ============================================================================

test("5. @cap/agent-tenant-quota — RFC 8878 Zstd (QTA1) 50-tenant archive & cross-instance restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const cluster_pol = ClusterAdmissionPolicy {
            max_total_concurrent_runs: 5000,
            max_total_memory_bytes: 512 * 1024 * 1024 * 1024,
            pro_reserve_bps: 8200,
            enterprise_reserve_bps: 9400,
        };

        let src = TenantQuotaHub.initWithConfig(alloc, TenantQuotaHubConfig {
            cluster_policy: cluster_pol,
            zstd_level: 3,
        })?;
        defer src.deinit();

        const day_ts: u64 = 20_500 * MS_PER_DAY + 43_200_000;

        // Populate 50 realistic tenants across Free / Pro / Enterprise / Custom tiers
        let i: usize = 0;
        while (i < 50) {
            let id_buf: [48]u8 = undefined;
            const tid = std.fmt.bufPrint(&id_buf, "capdux-tenant-{d:0>4}", .{i}) catch unreachable;

            const tier: TenantTier = if (i % 10 == 0)
                TenantTier.Enterprise
            else if (i % 3 == 0)
                TenantTier.Pro
            else if (i % 7 == 0)
                TenantTier.Custom
            else
                TenantTier.Free;

            src.registerTenant(tid, tier, null)?;
            src.updateMemoryUsage(tid, ((i as u64) + 1) * 1024 * 1024)?;
            src.updateStorageUsage(tid, ((i as u64) + 1) * 8 * 1024 * 1024)?;
            * = src.recordCost(tid, ((i as u64) + 1) * 12_500, day_ts)?;

            if (i % 10 == 9) {
                src.suspendTenant(tid, "risk_control_hold")?;
            }
            i += 1;
        }

        expect_eq(src.tenantCount(), 50);

        // Export RFC 8878 Zstd ("QTA1") archive
        const archive = src.exportArchive(alloc)?;
        defer alloc.free(archive);

        const hdr = inspectArchiveHeader(archive)?;
        expect_eq(hdr.version, 1);
        expect_eq(hdr.tenant_count, 50);
        expect(archive.len == QTA_HEADER_SIZE + (hdr.compressed_size as usize));
        expect(hdr.compressed_size < hdr.raw_size);

        const ratio_bps = hdr.compressionRatioBps();
        std.debug.print(
            "\n[QTA1 Zstd 50-tenant archive] raw={d}B compressed={d}B frame={d}B ratio={d}.{d:0>2}%\n",
            .{ hdr.raw_size, hdr.compressed_size, archive.len, ratio_bps / 100, ratio_bps % 100 },
        );

        // Tamper detection: flipping a byte in compressed payload must fail ChecksumMismatch
        let tampered = alloc.alloc(u8, archive.len) catch unreachable;
        defer alloc.free(tampered);
        @memcpy(tampered, archive);
        tampered[QTA_HEADER_SIZE + 2] ^= 0x5A;

        let tamper_rejected = false;
        * = inspectArchiveHeader(tampered) catch |e| {
            if (e == QuotaError.ChecksumMismatch) tamper_rejected = true;
        };
        expect(tamper_rejected);

        // Cross-instance lossless restore into a brand-new TenantQuotaHub
        let dst = TenantQuotaHub.init(alloc);
        defer dst.deinit();

        const report = dst.importArchive(archive)?;
        expect_eq(report.tenants_restored, 50);
        expect_eq(report.suspended_tenants, 5);
        expect_eq(report.raw_size, hdr.raw_size as usize);
        expect_eq(report.compressed_size, hdr.compressed_size as usize);
        expect(dst.getClusterPolicy().equals(cluster_pol));
        expect_eq(dst.tenantCount(), 50);

        // Verify field-by-field parity across all 50 tenants
        let k: usize = 0;
        while (k < 50) {
            let id_buf: [48]u8 = undefined;
            const tid = std.fmt.bufPrint(&id_buf, "capdux-tenant-{d:0>4}", .{k}) catch unreachable;

            const s_snap = src.getTenantSnapshot(tid, day_ts)?;
            const d_snap = dst.getTenantSnapshot(tid, day_ts)?;

            expect_eq(d_snap.tier.toU8(), s_snap.tier.toU8());
            expect_eq(d_snap.suspended, s_snap.suspended);
            expect(d_snap.limits.equals(s_snap.limits));
            expect_eq(d_snap.memory_bytes, s_snap.memory_bytes);
            expect_eq(d_snap.storage_bytes, s_snap.storage_bytes);
            expect_eq(d_snap.daily_cost_micros, s_snap.daily_cost_micros);
            expect_eq(d_snap.cost_utc_day, s_snap.cost_utc_day);

            if (k % 10 == 9) {
                expect_eq(dst.getSuspendReason(tid)?, "risk_control_hold");
            }
            k += 1;
        }
    }

    expect(gpa.deinit() == .ok);
});
