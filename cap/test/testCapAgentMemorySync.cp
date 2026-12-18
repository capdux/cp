// End-to-end test suite for @cap/agent-memory-sync
// Covers 5 deep scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. Core 3-tier lifecycle (`Hot -> Warm -> Hot`) lossless read/write & transparent promotion
//   2. Strict multi-tenant isolation, per-tenant Zstd policies & `deleteTenant` cleanup
//   3. Watermark pressure & priority-aware LRU demotion (`Hot -> Warm -> Cold`) + `Pinned` protection
//   4. `"AMS1"` Cold archive frame corruption detection (magic/version/bit-flip/tenant mismatch)
//      & cross-instance transparent hydration
//   5. 1,000 multi-tenant agent sessions stress benchmark measuring real RAM savings & compression
//      ratio with strict 0-byte leak assertion

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    AMS_MAGIC,
    MemorySyncError,
    MemoryTier,
    EntryPriority,
    PoolConfig,
    TenantPolicy,
    TieredMemoryPool,
    inspectColdFrameHeader,
    decodeColdFramePayload,
} from "@cap/agent-memory-sync";

fn buildRealisticAgentContext(alloc: std.mem.Allocator, tenant_idx: usize, turns: usize): []u8! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);

    const header = std.fmt.allocPrint(
        alloc,
        "{{\"tenant\":\"tenant-{d:0>4}\",\"model\":\"claude-sonnet-4\",\"system\":\"You are CapClaw on Capdux multi-tenant runtime. Follow strict sandbox, budget, and verification policies.\",\"messages\":[",
        .{tenant_idx},
    ) catch return error.OutOfMemory;
    defer alloc.free(header);
    buf.appendSlice(alloc, header) catch return error.OutOfMemory;

    let t: usize = 0;
    while (t < turns) {
        if (t > 0) {
            buf.append(alloc, ',') catch return error.OutOfMemory;
        }
        const turn_json = std.fmt.allocPrint(
            alloc,
            "{{\"turn\":{d},\"role\":\"user\",\"content\":\"Inspect workspace module_{d} and verify memory safety, error handling, and Zstd serialization invariants for tenant-{d:0>4}.\"}},{{\"turn\":{d},\"role\":\"assistant\",\"tool\":\"read_file\",\"content\":\"Verified module_{d}: all RAII destructors, errdefer guards, and checksum checks passed with zero leaks.\"}}",
            .{ t, t % 4, tenant_idx, t, t % 4 },
        ) catch return error.OutOfMemory;
        defer alloc.free(turn_json);
        buf.appendSlice(alloc, turn_json) catch return error.OutOfMemory;
        t += 1;
    }

    buf.appendSlice(alloc, "]}") catch return error.OutOfMemory;
    return buf.toOwnedSlice(alloc) catch return error.OutOfMemory;
}

test("1. @cap/agent-memory-sync — Hot -> Warm -> Hot lossless lifecycle & transparent promotion", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let pool = TieredMemoryPool.initWithConfig(alloc, PoolConfig {
            hot_budget_bytes: 1024 * 1024,
            warm_budget_bytes: 4 * 1024 * 1024,
            hot_idle_ttl_ms: 10_000,
            warm_idle_ttl_ms: 120_000,
            zstd_level: 3,
            cold_zstd_level: 6,
        })?;
        defer pool.deinit();

        const payload = buildRealisticAgentContext(alloc, 1, 10)?;
        defer alloc.free(payload);

        // Initial put lands in Hot tier
        const v1 = pool.put("tenant-001", "ctx:main", payload, 1_000, .Normal)?;
        expect_eq(v1, 1);
        expect(pool.peekTier("tenant-001", "ctx:main").? == .Hot).toBe(true);

        // Hot hit does not promote
        let hit1 = pool.get(alloc, "tenant-001", "ctx:main", 2_000)?;
        defer hit1.deinit(alloc);
        expect(hit1.previous_tier == .Hot).toBe(true);
        expect(hit1.promoted_from_warm).toBe(false);
        expect_eq(hit1.version, 1);
        expect(std.mem.eql(u8, hit1.payload, payload)).toBe(true);

        // Advance time beyond hot_idle_ttl_ms -> Hot -> Warm compression
        const rep = pool.tick(15_000)?;
        expect_eq(rep.demoted_hot_to_warm, 1);
        expect_eq(rep.evicted_warm_to_cold, 0);
        expect(rep.bytes_saved_in_warm > 0).toBe(true);
        expect(pool.peekTier("tenant-001", "ctx:main").? == .Warm).toBe(true);

        const m_warm = pool.metrics();
        expect_eq(m_warm.hot_entries, 0);
        expect_eq(m_warm.warm_entries, 1);
        expect_eq(m_warm.hot_bytes, 0);
        expect_eq(m_warm.warm_raw_bytes, payload.len);
        expect(m_warm.warm_compressed_bytes > 0 && m_warm.warm_compressed_bytes < payload.len).toBe(true);
        expect(m_warm.ram_saved_bytes > 0).toBe(true);
        expect(m_warm.effective_compression_ratio > 2.0).toBe(true);

        // Read from Warm transparently decompresses & promotes back to Hot
        let hit2 = pool.get(alloc, "tenant-001", "ctx:main", 16_000)?;
        defer hit2.deinit(alloc);
        expect(hit2.previous_tier == .Warm).toBe(true);
        expect(hit2.promoted_from_warm).toBe(true);
        expect(std.mem.eql(u8, hit2.payload, payload)).toBe(true);
        expect(pool.peekTier("tenant-001", "ctx:main").? == .Hot).toBe(true);

        const m_hot = pool.metrics();
        expect_eq(m_hot.hot_entries, 1);
        expect_eq(m_hot.warm_entries, 0);
        expect_eq(m_hot.hot_bytes, payload.len);
        expect_eq(m_hot.total_warm_promotions, 1);

        // Overwrite increments version
        const v2 = pool.put("tenant-001", "ctx:main", "updated-state", 17_000, .High)?;
        expect_eq(v2, 2);
        let hit3 = pool.get(alloc, "tenant-001", "ctx:main", 17_500)?;
        defer hit3.deinit(alloc);
        expect(std.mem.eql(u8, hit3.payload, "updated-state")).toBe(true);
        expect(hit3.priority == .High).toBe(true);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("2. @cap/agent-memory-sync — Strict multi-tenant isolation, per-tenant policy & deleteTenant", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let pool = TieredMemoryPool.init(alloc);
        defer pool.deinit();

        // Configure distinct Zstd levels per tenant
        pool.setTenantPolicy("tenant-alpha", TenantPolicy {
            warm_zstd_level: 1,
            cold_zstd_level: 5,
            hot_idle_ttl_ms: 5_000,
            warm_idle_ttl_ms: 20_000,
        })?;
        pool.setTenantPolicy("tenant-beta", TenantPolicy {
            warm_zstd_level: 6,
            cold_zstd_level: 9,
            hot_idle_ttl_ms: 60_000,
            warm_idle_ttl_ms: 120_000,
        })?;

        const alpha_ctx = buildRealisticAgentContext(alloc, 10, 6)?;
        defer alloc.free(alpha_ctx);
        const beta_ctx = buildRealisticAgentContext(alloc, 20, 6)?;
        defer alloc.free(beta_ctx);

        // Identical key names across different tenants must never collide
        * = pool.put("tenant-alpha", "session:default", alpha_ctx, 1_000, .Normal)?;
        * = pool.put("tenant-alpha", "tools:cache", "alpha-tool-cache-payload", 1_000, .Low)?;
        * = pool.put("tenant-beta", "session:default", beta_ctx, 1_000, .Normal)?;
        * = pool.put("tenant-gamma", "session:default", "gamma-isolated-data", 1_000, .High)?;

        // Tick at t=8,000: alpha (5s TTL) demotes to Warm, beta (60s TTL) stays Hot
        const rep1 = pool.tick(8_000)?;
        expect_eq(rep1.demoted_hot_to_warm, 2);
        expect(pool.peekTier("tenant-alpha", "session:default").? == .Warm).toBe(true);
        expect(pool.peekTier("tenant-beta", "session:default").? == .Hot).toBe(true);
        expect(pool.peekTier("tenant-gamma", "session:default").? == .Hot).toBe(true);

        // Evict one alpha entry to Cold
        expect(pool.evictEntryToCold("tenant-alpha", "tools:cache")?).toBe(true);
        expect_eq(pool.pendingColdFrameCount("tenant-alpha"), 1);
        expect_eq(pool.pendingColdFrameCount("tenant-beta"), 0);

        const alpha_stats = pool.tenantStats("tenant-alpha");
        expect_eq(alpha_stats.hot_entries, 0);
        expect_eq(alpha_stats.warm_entries, 1);
        expect_eq(alpha_stats.cold_evicted_entries, 1);

        const beta_stats = pool.tenantStats("tenant-beta");
        expect_eq(beta_stats.hot_entries, 1);
        expect_eq(beta_stats.warm_entries, 0);
        expect_eq(beta_stats.cold_evicted_entries, 0);

        // Purge tenant-alpha completely
        const removed = pool.deleteTenant("tenant-alpha");
        expect_eq(removed, 2); // 1 Warm entry + 1 pending Cold frame
        expect(pool.exists("tenant-alpha", "session:default")).toBe(false);
        expect_eq(pool.pendingColdFrameCount("tenant-alpha"), 0);

        // Beta and Gamma remain completely intact
        let beta_hit = pool.get(alloc, "tenant-beta", "session:default", 9_000)?;
        defer beta_hit.deinit(alloc);
        expect(std.mem.eql(u8, beta_hit.payload, beta_ctx)).toBe(true);

        let gamma_hit = pool.get(alloc, "tenant-gamma", "session:default", 9_000)?;
        defer gamma_hit.deinit(alloc);
        expect(std.mem.eql(u8, gamma_hit.payload, "gamma-isolated-data")).toBe(true);

        let beta_keys = pool.listTenantKeys(alloc, "tenant-beta")?;
        defer beta_keys.deinit(alloc);
        expect_eq(beta_keys.len(), 1);
        expect(std.mem.eql(u8, beta_keys.keys.items[0], "session:default")).toBe(true);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("3. @cap/agent-memory-sync — Watermark pressure Hot -> Warm -> Cold & Pinned protection", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const payload = buildRealisticAgentContext(alloc, 42, 8)?;
        defer alloc.free(payload);

        // Tight budgets: Hot holds ~2 entries, Warm holds ~1-2 compressed entries
        let pool = TieredMemoryPool.initWithConfig(alloc, PoolConfig {
            hot_budget_bytes: payload.len * 2 + 64,
            warm_budget_bytes: 700,
            hot_idle_ttl_ms: 999_999,
            warm_idle_ttl_ms: 999_999,
            zstd_level: 3,
            cold_zstd_level: 6,
            auto_enforce_budgets_on_put: false,
        })?;
        defer pool.deinit();

        // Insert 5 entries with distinct priorities & access times
        * = pool.put("tenant-p", "k-pinned", payload, 1_000, .Pinned)?;
        * = pool.put("tenant-p", "k-low-old", payload, 1_100, .Low)?;
        * = pool.put("tenant-p", "k-low-new", payload, 1_200, .Low)?;
        * = pool.put("tenant-p", "k-normal", payload, 1_300, .Normal)?;
        * = pool.put("tenant-p", "k-high", payload, 1_400, .High)?;

        // First tick enforces Hot budget -> Low + Normal demoted; Pinned & High stay Hot
        const rep = pool.tick(2_000)?;
        expect(rep.demoted_hot_to_warm >= 3).toBe(true);
        expect(pool.peekTier("tenant-p", "k-pinned").? == .Hot).toBe(true);
        expect(pool.peekTier("tenant-p", "k-high").? == .Hot).toBe(true);

        // Warm budget pressure should also have evicted oldest Low Warm entry to Cold
        expect(rep.evicted_warm_to_cold >= 1).toBe(true);
        expect(pool.exists("tenant-p", "k-low-old")).toBe(false);
        expect(pool.pendingColdFrameCount("tenant-p") >= 1).toBe(true);

        const m_before_export = pool.metrics();
        expect(m_before_export.hot_bytes <= pool.config.hot_budget_bytes).toBe(true);
        expect(m_before_export.warm_compressed_bytes <= pool.config.warm_budget_bytes).toBe(true);
        expect(m_before_export.cold_evicted_entries >= 1).toBe(true);

        // Export Cold frames and verify heap eviction from pool pending queue
        let exported = pool.exportColdFrames(alloc, "tenant-p")?;
        defer exported.deinit(alloc);
        expect(exported.len() >= 1).toBe(true);
        expect_eq(pool.pendingColdFrameCount("tenant-p"), 0);
        expect(exported.totalRawBytes() >= payload.len).toBe(true);
        expect(exported.totalFrameBytes() < exported.totalRawBytes()).toBe(true);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("4. @cap/agent-memory-sync — AMS1 Cold frame corruption detection & cross-instance hydration", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const payload = buildRealisticAgentContext(alloc, 77, 12)?;
        defer alloc.free(payload);

        // Pool 1 writes and evicts to Cold
        let pool1 = TieredMemoryPool.init(alloc);
        defer pool1.deinit();

        const v1 = pool1.put("tenant-cold", "agent:memory", payload, 10_000, .High)?;
        expect_eq(v1, 1);
        const v2 = pool1.put("tenant-cold", "agent:memory", payload, 11_000, .High)?;
        expect_eq(v2, 2);
        expect(pool1.evictEntryToCold("tenant-cold", "agent:memory")?).toBe(true);

        let batch = pool1.exportColdFrames(alloc, "tenant-cold")?;
        defer batch.deinit(alloc);
        expect_eq(batch.len(), 1);

        const frame = &batch.frames.items[0];
        expect(std.mem.eql(u8, frame.frame_bytes[0..4], AMS_MAGIC)).toBe(true);
        expect(frame.compressionRatio() >= 3.0).toBe(true);

        // Inspect header without decompressing
        const hdr = inspectColdFrameHeader(frame.frame_bytes)?;
        expect(std.mem.eql(u8, hdr.tenant_id, "tenant-cold")).toBe(true);
        expect(std.mem.eql(u8, hdr.entry_key, "agent:memory")).toBe(true);
        expect_eq(hdr.entry_version, 2);
        expect_eq(hdr.raw_len, payload.len);
        expect(hdr.priority == .High).toBe(true);

        // Corruption test A: truncated frame
        let trunc_failed = false;
        * = inspectColdFrameHeader(frame.frame_bytes[0..20]) catch |e| {
            if (e == MemorySyncError.InvalidColdFrame) trunc_failed = true;
        };
        expect(trunc_failed).toBe(true);

        // Corruption test B: invalid magic
        let bad_magic = alloc.dupe(u8, frame.frame_bytes) catch return error.OutOfMemory;
        defer alloc.free(bad_magic);
        bad_magic[0] = 'X';
        let magic_failed = false;
        * = inspectColdFrameHeader(bad_magic) catch |e| {
            if (e == MemorySyncError.InvalidColdFrame) magic_failed = true;
        };
        expect(magic_failed).toBe(true);

        // Corruption test C: unsupported version
        let bad_ver = alloc.dupe(u8, frame.frame_bytes) catch return error.OutOfMemory;
        defer alloc.free(bad_ver);
        bad_ver[4] = 99;
        let ver_failed = false;
        * = inspectColdFrameHeader(bad_ver) catch |e| {
            if (e == MemorySyncError.UnsupportedFrameVersion) ver_failed = true;
        };
        expect(ver_failed).toBe(true);

        // Corruption test D: single-bit flip in compressed payload -> ChecksumMismatch
        let bit_flip = alloc.dupe(u8, frame.frame_bytes) catch return error.OutOfMemory;
        defer alloc.free(bit_flip);
        bit_flip[bit_flip.len - 1] ^= 0x01;
        let csum_failed = false;
        * = decodeColdFramePayload(alloc, bit_flip, 64 * 1024 * 1024) catch |e| {
            if (e == MemorySyncError.ChecksumMismatch) csum_failed = true;
        };
        expect(csum_failed).toBe(true);

        // Pool 2 (fresh instance): tenant mismatch must be rejected
        let pool2 = TieredMemoryPool.init(alloc);
        defer pool2.deinit();

        let mismatch_failed = false;
        * = pool2.hydrateColdFrameForTenant(alloc, "tenant-other", frame.frame_bytes, 20_000) catch |e| {
            if (e == MemorySyncError.TenantMismatch) mismatch_failed = true;
        };
        expect(mismatch_failed).toBe(true);
        expect_eq(pool2.metrics().hot_entries, 0);

        // Valid cross-instance hydration restores lossless state into Hot tier
        let summary = pool2.hydrateColdFrameForTenant(alloc, "tenant-cold", frame.frame_bytes, 21_000)?;
        defer summary.deinit(alloc);
        expect(std.mem.eql(u8, summary.tenant_id, "tenant-cold")).toBe(true);
        expect(std.mem.eql(u8, summary.entry_key, "agent:memory")).toBe(true);
        expect_eq(summary.version, 2);
        expect_eq(summary.raw_bytes, payload.len);
        expect(pool2.peekTier("tenant-cold", "agent:memory").? == .Hot).toBe(true);

        let woke = pool2.get(alloc, "tenant-cold", "agent:memory", 22_000)?;
        defer woke.deinit(alloc);
        expect(std.mem.eql(u8, woke.payload, payload)).toBe(true);
        expect_eq(woke.version, 2);
        expect(woke.priority == .High).toBe(true);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});

test("5. @cap/agent-memory-sync — 1,000 multi-tenant sessions stress benchmark & RAM savings", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const total_tenants: usize = 1000;
        const hot_count: usize = 50;
        const warm_count: usize = 750;
        const cold_count: usize = 200;

        let pool = TieredMemoryPool.initWithConfig(alloc, PoolConfig {
            hot_budget_bytes: 64 * 1024 * 1024,
            warm_budget_bytes: 64 * 1024 * 1024,
            hot_idle_ttl_ms: 30_000,
            warm_idle_ttl_ms: 300_000,
            zstd_level: 3,
            cold_zstd_level: 6,
            auto_enforce_budgets_on_put: false,
        })?;
        defer pool.deinit();

        let total_raw_bytes: usize = 0;

        // Populate 1,000 isolated tenant sessions with realistic ~2.4KB JSON contexts:
        //   [0..200)     -> idle 400s (will transition Hot -> Warm -> Cold)
        //   [200..950)   -> idle 60s  (will transition Hot -> Warm)
        //   [950..1000)  -> active 5s (stay Hot)
        let i: usize = 0;
        while (i < total_tenants) {
            const tid = std.fmt.allocPrint(alloc, "tenant-{d:0>4}", .{i}) catch return error.OutOfMemory;
            defer alloc.free(tid);

            const ctx = buildRealisticAgentContext(alloc, i, 8)?;
            defer alloc.free(ctx);
            total_raw_bytes += ctx.len;

            let ts: i64 = 495_000;
            if (i < cold_count) {
                ts = 100_000;
            } else if (i < cold_count + warm_count) {
                ts = 440_000;
            }

            * = pool.put(tid, "session:ctx", ctx, ts, .Normal)?;
            i += 1;
        }

        // First tick at t=475,000 demotes [0..200) and [200..950) to Warm
        const rep1 = pool.tick(475_000)?;
        expect_eq(rep1.demoted_hot_to_warm, warm_count + cold_count);
        expect_eq(rep1.evicted_warm_to_cold, 0);

        // Second tick at t=500,000 evicts [0..200) from Warm -> Cold (idle 400s >= 300s)
        const rep2 = pool.tick(500_000)?;
        expect_eq(rep2.evicted_warm_to_cold, cold_count);

        // Export all 200 Cold frames to external storage, freeing them from RAM completely
        let cold_batch = pool.exportAllColdFrames(alloc)?;
        defer cold_batch.deinit(alloc);
        expect_eq(cold_batch.len(), cold_count);
        expect_eq(pool.pendingColdFrameCount(""), 0);

        const m = pool.metrics();
        expect_eq(m.total_tenants, total_tenants);
        expect_eq(m.hot_entries, hot_count);
        expect_eq(m.warm_entries, warm_count);
        expect_eq(m.cold_evicted_entries, cold_count);
        expect_eq(m.hot_bytes + m.warm_raw_bytes + m.cold_raw_bytes, total_raw_bytes);

        const resident_ram = m.hot_bytes + m.warm_compressed_bytes;
        const warm_ratio = (m.warm_raw_bytes as f64) / (m.warm_compressed_bytes as f64);
        const cold_ratio = (cold_batch.totalRawBytes() as f64) / (cold_batch.totalFrameBytes() as f64);

        std.debug.print(
            "[1000-Tenant Benchmark] raw={d}B resident={d}B saved={d}B ({d:.2}%) | hot={d} warm={d} cold={d} | warm_ratio={d:.2}x cold_ratio={d:.2}x eff_ratio={d:.2}x\n",
            .{
                total_raw_bytes,
                resident_ram,
                m.ram_saved_bytes,
                m.ram_savings_percent,
                m.hot_entries,
                m.warm_entries,
                m.cold_evicted_entries,
                warm_ratio,
                cold_ratio,
                m.effective_compression_ratio,
            },
        );

        expect(m.ram_savings_percent >= 70.0).toBe(true);
        expect(m.effective_compression_ratio >= 4.0).toBe(true);

        // Spot-check lossless Warm promotion (tenant-0500)
        const expected_500 = buildRealisticAgentContext(alloc, 500, 8)?;
        defer alloc.free(expected_500);
        let hit_500 = pool.get(alloc, "tenant-0500", "session:ctx", 501_000)?;
        defer hit_500.deinit(alloc);
        expect(hit_500.promoted_from_warm).toBe(true);
        expect(std.mem.eql(u8, hit_500.payload, expected_500)).toBe(true);

        // Spot-check lossless Cold cross-instance hydration (first exported frame)
        let fresh_pool = TieredMemoryPool.init(alloc);
        defer fresh_pool.deinit();
        let hyd = fresh_pool.hydrateColdFrame(alloc, cold_batch.frames.items[0].frame_bytes, 502_000)?;
        defer hyd.deinit(alloc);
        let woke = fresh_pool.get(alloc, hyd.tenant_id, hyd.entry_key, 502_500)?;
        defer woke.deinit(alloc);
        expect_eq(woke.payload.len, cold_batch.frames.items[0].raw_bytes);
    }

    expect(gpa.deinit() == .ok).toBe(true);
});
