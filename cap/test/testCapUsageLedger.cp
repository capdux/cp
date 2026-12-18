// End-to-end test suite for @agent/usageLedger
// Covers:
//   1. Exact 128-bit micro-USD pricing (including cached input discount & 64-bit-intermediate overflow safety)
//      and strict multi-tenant isolation
//   2. Time-window rollupTenant, rollupByModel, checkMonthlyLimit & checkWindowLimit
//   3. RFC 4180 CSV (CRLF + quoting/escaping) & structured JSON invoice export formatting
//   4. Lossless Zstd 0B-hibernation snapshot round-trip + compression ratio verification
//   5. Zero-leak std.heap.DebugAllocator RAII (~init() / deinit()) verification

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    USAGE_LEDGER_SCHEMA_VERSION,
    MICRO_USD_PER_USD,
    UsageLedgerError,
    ModelPrice,
    UsageEntry,
    TenantRollup,
    ModelRollup,
    computeUsageCostMicroUsd,
    UsageLedger,
} from "@agent/usageLedger";

test("1. @agent/usageLedger — Exact 128-bit micro-USD pricing (cached discount & overflow safety) and multi-tenant isolation", () => {
    const alloc = std.heap.page_allocator;
    expect_eq(USAGE_LEDGER_SCHEMA_VERSION, 1 as u32);
    expect_eq(MICRO_USD_PER_USD, 1_000_000 as u64);

    // Example pricing: $3.00 / 1M input (3000 micro-USD / 1k),
    // $0.30 / 1M cached input (300 micro-USD / 1k — 90% cache discount),
    // $15.00 / 1M output (15000 micro-USD / 1k)
    const claude_price = ModelPrice {
        model: "claude-sonnet-4",
        input_micro_usd_per_1k: 3000,
        cached_input_micro_usd_per_1k: 300,
        output_micro_usd_per_1k: 15000,
    };

    // 2,500 input -> 7,500 micro-USD
    // 10,000 cached -> 3,000 micro-USD (vs 30,000 uncached!)
    // 1,200 output -> 18,000 micro-USD
    // Total = 28,500 micro-USD ($0.028500 exact)
    const exact_cost = computeUsageCostMicroUsd(2500, 10000, 1200, claude_price)?;
    expect_eq(exact_cost, 28500 as u64);

    // Verify 128-bit intermediate math does NOT overflow u64 when tokens * rate > max(u64):
    // 50,000,000,000,000 (5e13) tokens * 1,000,000 micro-USD/1k = 5e19 > u64::MAX (~1.84e19),
    // but divided by 1000 = 5e16 which fits cleanly in u64!
    const huge_price = ModelPrice {
        model: "enterprise-ultra",
        input_micro_usd_per_1k: 1_000_000,
        cached_input_micro_usd_per_1k: 100_000,
        output_micro_usd_per_1k: 2_000_000,
    };
    const huge_cost = computeUsageCostMicroUsd(50_000_000_000_000, 0, 0, huge_price)?;
    expect_eq(huge_cost, 50_000_000_000_000_000 as u64);

    // Verify genuine u64 final overflow returns UsageLedgerError.Overflow cleanly
    let overflowed = false;
    * = computeUsageCostMicroUsd(std.math.maxInt(u64), 0, 0, huge_price) catch |e| {
        if (e == UsageLedgerError.Overflow) {
            overflowed = true;
        }
    };
    expect(overflowed).toBe(true);

    // Multi-tenant ledger isolation
    let ledger = UsageLedger.init(alloc);
    defer ledger.deinit();

    ledger.setModelPrice(claude_price)?;
    ledger.setModelPrice(ModelPrice {
        model: "gpt-4o-mini",
        input_micro_usd_per_1k: 150,
        cached_input_micro_usd_per_1k: 75,
        output_micro_usd_per_1k: 600,
    })?;
    expect_eq(ledger.priceCount(), 2 as usize);

    const id1 = ledger.recordUsage("tenant_alpha", "agent_coder", "claude-sonnet-4", 2500, 10000, 1200, 1700000100)?;
    const id2 = ledger.recordUsage("tenant_beta", "agent_support", "claude-sonnet-4", 50000, 0, 20000, 1700000150)?;
    const id3 = ledger.recordUsageWithCost("tenant_alpha", "agent_custom", "custom-finetune", 1000, 0, 500, 4200, 1700000200)?;

    expect_eq(id1, 1 as u64);
    expect_eq(id2, 2 as u64);
    expect_eq(id3, 3 as u64);
    expect_eq(ledger.entryCount(), 3 as usize);
    expect_eq(ledger.tenantEntryCount("tenant_alpha"), 2 as usize);
    expect_eq(ledger.tenantEntryCount("tenant_beta"), 1 as usize);

    const e1 = ledger.getEntry(id1) orelse return UsageLedgerError.InvalidSnapshot;
    expect_eq(e1.cost_micro_usd, 28500 as u64);
    expect(std.mem.eql(u8, e1.tenant_id, "tenant_alpha")).toBe(true);

    // Tenant Alpha rollup must NEVER include Tenant Beta's massive usage
    const alpha_rollup = ledger.rollupTenant("tenant_alpha", 1700000000, 1700001000);
    expect_eq(alpha_rollup.total_requests, 2 as u64);
    expect_eq(alpha_rollup.total_input_tokens, 3500 as u64);
    expect_eq(alpha_rollup.total_cached_tokens, 10000 as u64);
    expect_eq(alpha_rollup.total_output_tokens, 1700 as u64);
    expect_eq(alpha_rollup.total_cost_micro_usd, 32700 as u64); // 28500 + 4200

    // Tenant Beta rollup sees only its own entry: 50k*3000/1k + 20k*15000/1k = 150k + 300k = 450,000
    const beta_rollup = ledger.rollupTenant("tenant_beta", 1700000000, 1700001000);
    expect_eq(beta_rollup.total_requests, 1 as u64);
    expect_eq(beta_rollup.total_cost_micro_usd, 450000 as u64);
});

test("2. @agent/usageLedger — Time-window rollupTenant, rollupByModel & checkMonthlyLimit", () => {
    const alloc = std.heap.page_allocator;
    let ledger = UsageLedger.init(alloc);
    defer ledger.deinit();

    ledger.setModelPrice(ModelPrice {
        model: "gemini-2.5-pro",
        input_micro_usd_per_1k: 1250,
        cached_input_micro_usd_per_1k: 312,
        output_micro_usd_per_1k: 10000,
    })?;
    ledger.setModelPrice(ModelPrice {
        model: "gemini-2.5-flash",
        input_micro_usd_per_1k: 150,
        cached_input_micro_usd_per_1k: 38,
        output_micro_usd_per_1k: 600,
    })?;

    const month_start: i64 = 1704067200; // 2024-01-01T00:00:00Z

    // Previous month entry (must be excluded from month_start rollup & monthly limit)
    * = ledger.recordUsage("acme", "a1", "gemini-2.5-pro", 100_000, 0, 50_000, month_start - 3600)?;

    // Current month entries for "acme"
    // Entry A: ts = month_start + 100 -> 4000*1250/1k + 2000*10000/1k = 5000 + 20000 = 25000
    * = ledger.recordUsage("acme", "a1", "gemini-2.5-pro", 4000, 0, 2000, month_start + 100)?;
    // Entry B: ts = month_start + 500 -> 10000*150/1k + 5000*38/1k + 3000*600/1k = 1500 + 190 + 1800 = 3490
    * = ledger.recordUsage("acme", "a2", "gemini-2.5-flash", 10000, 5000, 3000, month_start + 500)?;
    // Entry C: ts = month_start + 900 -> 2000*1250/1k + 1000*10000/1k = 2500 + 10000 = 12500
    * = ledger.recordUsage("acme", "a1", "gemini-2.5-pro", 2000, 0, 1000, month_start + 900)?;

    // Another tenant in the same window (must be isolated)
    * = ledger.recordUsage("other_corp", "b1", "gemini-2.5-pro", 80_000, 0, 40_000, month_start + 200)?;

    // Sliding window [month_start, month_start + 600] includes Entry A + Entry B only
    const win_rollup = ledger.rollupTenant("acme", month_start, month_start + 600);
    expect_eq(win_rollup.total_requests, 2 as u64);
    expect_eq(win_rollup.total_input_tokens, 14000 as u64);
    expect_eq(win_rollup.total_cached_tokens, 5000 as u64);
    expect_eq(win_rollup.total_output_tokens, 5000 as u64);
    expect_eq(win_rollup.total_cost_micro_usd, 28490 as u64); // 25000 + 3490

    // Full month per-model breakdown for "acme"
    const by_model = ledger.rollupByModel(alloc, "acme", month_start, month_start + 3600)?;
    defer alloc.free(by_model);
    expect_eq(by_model.len, 2 as usize);

    // Sorted by total_cost_micro_usd descending: gemini-2.5-pro (37500) before gemini-2.5-flash (3490)
    expect(std.mem.eql(u8, by_model[0].model, "gemini-2.5-pro")).toBe(true);
    expect_eq(by_model[0].total_requests, 2 as u64);
    expect_eq(by_model[0].total_input_tokens, 6000 as u64);
    expect_eq(by_model[0].total_output_tokens, 3000 as u64);
    expect_eq(by_model[0].total_cost_micro_usd, 37500 as u64);

    expect(std.mem.eql(u8, by_model[1].model, "gemini-2.5-flash")).toBe(true);
    expect_eq(by_model[1].total_requests, 1 as u64);
    expect_eq(by_model[1].total_cached_tokens, 5000 as u64);
    expect_eq(by_model[1].total_cost_micro_usd, 3490 as u64);

    // Monthly limit check: total current month spend for "acme" = 37500 + 3490 = 40990 micro-USD
    const remaining = ledger.checkMonthlyLimit("acme", month_start, 50000)?;
    expect_eq(remaining, 9010 as u64);

    // Exact boundary (spend == limit) is still within quota with 0 remaining
    const zero_rem = ledger.checkMonthlyLimit("acme", month_start, 40990)?;
    expect_eq(zero_rem, 0 as u64);

    // Below spend -> UsageLedgerError.Exceeded
    let exceeded = false;
    * = ledger.checkMonthlyLimit("acme", month_start, 40000) catch |e| {
        if (e == UsageLedgerError.Exceeded) {
            exceeded = true;
        }
    };
    expect(exceeded).toBe(true);

    // Sliding window limit check
    const win_rem = ledger.checkWindowLimit("acme", month_start, month_start + 600, 30000)?;
    expect_eq(win_rem, 1510 as u64);
});

test("3. @agent/usageLedger — RFC 4180 CSV & structured JSON invoice export formatting", () => {
    const alloc = std.heap.page_allocator;
    let ledger = UsageLedger.init(alloc);
    defer ledger.deinit();

    ledger.setModelPrice(ModelPrice {
        model: "claude-sonnet-4",
        input_micro_usd_per_1k: 3000,
        cached_input_micro_usd_per_1k: 300,
        output_micro_usd_per_1k: 15000,
    })?;

    // Include special characters (comma and double quotes) in agent_id to test RFC 4180 & JSON escaping
    * = ledger.recordUsage("tenant_csv", "agent, \"alpha\"", "claude-sonnet-4", 1000, 2000, 500, 2000)?;
    * = ledger.recordUsage("tenant_csv", "agent_plain", "claude-sonnet-4", 2000, 0, 1000, 2500)?;
    // Out-of-window entry & other-tenant entry must NOT appear in export
    * = ledger.recordUsage("tenant_csv", "agent_old", "claude-sonnet-4", 9000, 0, 9000, 1000)?;
    * = ledger.recordUsage("tenant_other", "agent_secret", "claude-sonnet-4", 9000, 0, 9000, 2200)?;

    const csv = ledger.exportTenantCsv(alloc, "tenant_csv", 2000, 3000)?;
    defer alloc.free(csv);

    const expected_csv = "id,tenant_id,agent_id,model,input_tokens,cached_input_tokens,output_tokens,cost_micro_usd,ts_sec\r\n1,tenant_csv,\"agent, \"\"alpha\"\"\",claude-sonnet-4,1000,2000,500,11100,2000\r\n2,tenant_csv,agent_plain,claude-sonnet-4,2000,0,1000,21000,2500\r\n";
    expect(std.mem.eql(u8, csv, expected_csv)).toBe(true);
    expect(std.mem.indexOf(u8, csv, "agent_secret") == null).toBe(true);
    expect(std.mem.indexOf(u8, csv, "agent_old") == null).toBe(true);

    const json = ledger.exportTenantJson(alloc, "tenant_csv", 2000, 3000)?;
    defer alloc.free(json);

    expect(std.mem.indexOf(u8, json, "\"schema_version\":1") != null).toBe(true);
    expect(std.mem.indexOf(u8, json, "\"tenant_id\":\"tenant_csv\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, json, "\"total_requests\":2") != null).toBe(true);
    expect(std.mem.indexOf(u8, json, "\"total_cost_micro_usd\":32100") != null).toBe(true);
    expect(std.mem.indexOf(u8, json, "\"agent_id\":\"agent, \\\"alpha\\\"\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, json, "\"by_model\":[{\"model\":\"claude-sonnet-4\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, json, "agent_secret") == null).toBe(true);
    expect(std.mem.indexOf(u8, json, "agent_old") == null).toBe(true);
});

test("4. @agent/usageLedger — Lossless Zstd 0B-hibernation snapshot round-trip & compression ratio", () => {
    const alloc = std.heap.page_allocator;
    let ledger = UsageLedger.init(alloc);
    defer ledger.deinit();

    ledger.setModelPrice(ModelPrice {
        model: "claude-sonnet-4",
        input_micro_usd_per_1k: 3000,
        cached_input_micro_usd_per_1k: 300,
        output_micro_usd_per_1k: 15000,
    })?;
    ledger.setModelPrice(ModelPrice {
        model: "gemini-2.5-flash",
        input_micro_usd_per_1k: 150,
        cached_input_micro_usd_per_1k: 38,
        output_micro_usd_per_1k: 600,
    })?;

    // Populate 60 realistic multi-tenant usage entries for hibernation compression benchmark
    let i: u64 = 0;
    while (i < 60) {
        let tenant: []const u8 = "tenant_startup_west";
        if ((i % 3) == 0) {
            tenant = "tenant_enterprise_north";
        } else if ((i % 3) == 1) {
            tenant = "tenant_enterprise_south";
        }
        const agent = if ((i % 2) == 0) "agent_research_v2" else "agent_codegen_v3";
        const model = if ((i % 2) == 0) "claude-sonnet-4" else "gemini-2.5-flash";
        * = ledger.recordUsage(
            tenant,
            agent,
            model,
            1000 + (i * 100),
            4000 + (i * 50),
            500 + (i * 25),
            1700000000 + ((i as i64) * 60),
        )?;
        i += 1;
    }

    const raw_json = ledger.exportJson(alloc)?;
    defer alloc.free(raw_json);

    const compressed = ledger.exportZstdSnapshot(alloc, 3)?;
    defer alloc.free(compressed);

    // Verify strong Zstd compression ratio on repetitive structured ledger telemetry (>= 5x)
    expect(compressed.len < raw_json.len).toBe(true);
    const ratio_x100: usize = (raw_json.len * 100) / compressed.len;
    std.debug.print(
        "[usage-ledger Zstd] raw={d}B compressed={d}B ratio={d}.{d:0>2}x\n",
        .{ raw_json.len, compressed.len, ratio_x100 / 100, ratio_x100 % 100 },
    );
    expect(ratio_x100 >= 500).toBe(true); // >= 5.00x compression

    // Lossless round-trip restore
    let restored = UsageLedger.importZstdSnapshot(alloc, compressed)?;
    defer restored.deinit();

    expect_eq(restored.priceCount(), ledger.priceCount());
    expect_eq(restored.entryCount(), ledger.entryCount());

    const orig_rollup = ledger.rollupTenant("tenant_enterprise_north", 1700000000, 1700010000);
    const rest_rollup = restored.rollupTenant("tenant_enterprise_north", 1700000000, 1700010000);
    expect_eq(rest_rollup.total_requests, orig_rollup.total_requests);
    expect_eq(rest_rollup.total_input_tokens, orig_rollup.total_input_tokens);
    expect_eq(rest_rollup.total_cached_tokens, orig_rollup.total_cached_tokens);
    expect_eq(rest_rollup.total_output_tokens, orig_rollup.total_output_tokens);
    expect_eq(rest_rollup.total_cost_micro_usd, orig_rollup.total_cost_micro_usd);

    // Monotonic next_id continues cleanly after restore (next entry must be ID 61)
    const next_id = restored.recordUsage("tenant_enterprise_north", "agent_post_restore", "claude-sonnet-4", 1000, 0, 500, 1700020000)?;
    expect_eq(next_id, 61 as u64);
});

test("5. @agent/usageLedger — Zero-leak std.heap.DebugAllocator RAII (~init() / deinit()) verification", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        // 5a. Automatic scope-exit `~init()` without explicit `deinit()`
        let auto_ledger = UsageLedger.init(alloc);
        auto_ledger.setModelPrice(ModelPrice {
            model: "claude-sonnet-4",
            input_micro_usd_per_1k: 3000,
            cached_input_micro_usd_per_1k: 300,
            output_micro_usd_per_1k: 15000,
        })?;
        // Upsert price in place (must not leak old model string)
        auto_ledger.setModelPrice(ModelPrice {
            model: "claude-sonnet-4",
            input_micro_usd_per_1k: 2800,
            cached_input_micro_usd_per_1k: 280,
            output_micro_usd_per_1k: 14000,
        })?;
        * = auto_ledger.recordUsage("raii_tenant", "agent_1", "claude-sonnet-4", 2000, 1000, 500, 1000)?;
        * = auto_ledger.recordUsageWithCost("raii_tenant", "agent_2", "custom-model", 500, 0, 200, 999, 1100)?;

        const by_model = auto_ledger.rollupByModel(alloc, "raii_tenant", 0, 2000)?;
        expect_eq(by_model.len, 2 as usize);
        alloc.free(by_model);

        const csv = auto_ledger.exportTenantCsv(alloc, "raii_tenant", 0, 2000)?;
        alloc.free(csv);

        const json = auto_ledger.exportTenantJson(alloc, "raii_tenant", 0, 2000)?;
        alloc.free(json);

        expect(auto_ledger.removeModelPrice("claude-sonnet-4")).toBe(true);

        // 5b. Explicit `defer deinit()` + automatic `~init()` idempotency + Zstd round-trip
        let explicit_ledger = UsageLedger.init(alloc);
        defer explicit_ledger.deinit();
        explicit_ledger.setModelPrice(ModelPrice {
            model: "gpt-4o",
            input_micro_usd_per_1k: 2500,
            cached_input_micro_usd_per_1k: 1250,
            output_micro_usd_per_1k: 10000,
        })?;
        * = explicit_ledger.recordUsage("raii_t2", "agent \"quoted\"", "gpt-4o", 4000, 2000, 1000, 5000)?;

        const blob = explicit_ledger.exportZstdSnapshot(alloc, 3)?;
        defer alloc.free(blob);

        // Restored ledger relies purely on automatic `~init()` at scope exit
        let restored = UsageLedger.importZstdSnapshot(alloc, blob)?;
        expect_eq(restored.entryCount(), 1 as usize);

        // 5c. Error paths must leak zero bytes
        let empty_tenant_err = false;
        * = explicit_ledger.recordUsage("", "a", "gpt-4o", 100, 0, 100, 5001) catch |e| {
            if (e == UsageLedgerError.EmptyTenantId) {
                empty_tenant_err = true;
            }
        };
        expect(empty_tenant_err).toBe(true);

        let missing_model_err = false;
        * = explicit_ledger.recordUsage("raii_t2", "a", "unknown-model", 100, 0, 100, 5002) catch |e| {
            if (e == UsageLedgerError.ModelNotFound) {
                missing_model_err = true;
            }
        };
        expect(missing_model_err).toBe(true);

        let bad_range_err = false;
        * = explicit_ledger.exportTenantCsv(alloc, "raii_t2", 9000, 1000) catch |e| {
            if (e == UsageLedgerError.InvalidTimeRange) {
                bad_range_err = true;
            }
        };
        expect(bad_range_err).toBe(true);

        let bad_json_err = false;
        * = UsageLedger.importJson(alloc, "{\"version\":1,\"prices\":[{\"model\":\"m\"}],\"entries\":[{\"id\":1,\"tenant_id\":\"t\",\"model\":\"unterminated") catch {
            bad_json_err = true;
        };
        expect(bad_json_err).toBe(true);
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});
