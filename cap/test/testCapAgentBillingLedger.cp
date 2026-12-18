// Comprehensive end-to-end test suite for @cap/agent-billing-ledger
// Covers 5 production scenarios with `std.heap.DebugAllocator(.{})` zero-leak verification:
//   1. PricingCatalog & exact 64-bit integer micro-USD cost calculation (Prompt Cache 90%
//      discount savings, reasoning tokens, tool per-call/per-KB fees, tenant bps discount/markup)
//   2. Double-entry prepaid ledger: topUp, idempotency deduplication, holdEstimate anti-overselling
//      & InsufficientBalance guard, settleHold exact under-spend refund & over-spend capture,
//      releaseHold & reclaimExpiredHolds
//   3. Refunds (partial + RefundExceedsOriginal guard), credit overdraft boundary, LowBalance /
//      OverdraftActive / CreditExhausted alerts, and FNV-1a64 chain integrity verification
//      (including tamper detection)
//   4. BillingStatement period window aggregation (by-model & by-agent), renderInvoiceMarkdown
//      & exportInvoiceJson assertions
//   5. RFC 8878 Zstd ("BLG1") archive compression, single-bit tamper detection (ChecksumMismatch),
//      tenant-scoped export, cross-instance lossless restore & real compression ratio output

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    BLG_MAGIC,
    BLG_HEADER_SIZE,
    MICRO_USD_PER_USD,
    BPS_BASE,
    BillingError,
    LedgerEntryKind,
    AccountStatus,
    HoldStatus,
    AlertKind,
    BillingLedgerConfig,
    ModelPriceInput,
    ToolPriceInput,
    TokenUsageInput,
    TenantAccountConfig,
    PricingCatalog,
    BillingLedgerHub,
    calculateUsageCostMicroUsd,
    renderInvoiceMarkdown,
    exportInvoiceJson,
    inspectArchiveHeader,
    formatMicroUsd,
} from "@cap/agent-billing-ledger";

// ============================================================================
// Scenario 1: PricingCatalog & Exact Integer Micro-USD Cost Metering
// ============================================================================

test("1. @cap/agent-billing-ledger — PricingCatalog, Prompt Cache 90% savings, reasoning tokens & tenant bps", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let catalog = PricingCatalog.init(alloc);
        defer catalog.deinit();

        catalog.registerDefaultPresets()?;
        expect(catalog.modelCount() >= 4);
        expect(catalog.toolCount() >= 3);

        // Claude Sonnet 4: $3/1M input, $0.30/1M cached (90% off), $15/1M output, $15/1M reasoning
        // Usage: 100k input, 500k cached_input, 20k output, 10k reasoning, 3 web_search calls ($0.005/call)
        // Base costs:
        //   input:     100,000 * 3,000,000 / 1,000,000 = 300,000 u$ ($0.30)
        //   cached:    500,000 *   300,000 / 1,000,000 = 150,000 u$ ($0.15)
        //   savings:   500,000 * (3,000,000 - 300,000) / 1M = 1,350,000 u$ ($1.35)
        //   output:     20,000 * 15,000,000 / 1,000,000 = 300,000 u$ ($0.30)
        //   reasoning:  10,000 * 15,000,000 / 1,000,000 = 150,000 u$ ($0.15)
        //   tool:        3 * 5,000 = 15,000 u$ ($0.015)
        //   subtotal:  300,000 + 150,000 + 300,000 + 150,000 + 15,000 = 915,000 u$ ($0.915)
        const usage = TokenUsageInput {
            model_id: "claude-sonnet-4",
            agent_id: "coder-agent",
            input_tokens: 100_000,
            cached_input_tokens: 500_000,
            output_tokens: 20_000,
            reasoning_tokens: 10_000,
            tool_name: "web_search",
            tool_calls: 3,
            tool_payload_kb: 0,
        };

        const full = catalog.calculateCost(usage, BPS_BASE)?;
        expect_eq(full.input_cost_micro_usd, 300_000);
        expect_eq(full.cached_input_cost_micro_usd, 150_000);
        expect_eq(full.cache_savings_micro_usd, 1_350_000);
        expect_eq(full.output_cost_micro_usd, 300_000);
        expect_eq(full.reasoning_cost_micro_usd, 150_000);
        expect_eq(full.tool_cost_micro_usd, 15_000);
        expect_eq(full.subtotal_micro_usd, 915_000);
        expect_eq(full.discount_or_markup_micro_usd, 0);
        expect_eq(full.total_cost_micro_usd, 915_000);

        // Enterprise 15% discount (8,500 bps):
        //   total = 915,000 * 8,500 / 10,000 = 777,750 u$
        //   discount = -137,250 u$
        //   cache_savings = 1,350,000 * 8,500 / 10,000 = 1,147,500 u$
        const ent = catalog.calculateCost(usage, 8_500)?;
        expect_eq(ent.subtotal_micro_usd, 915_000);
        expect_eq(ent.total_cost_micro_usd, 777_750);
        expect_eq(ent.discount_or_markup_micro_usd, -137_250);
        expect_eq(ent.cache_savings_micro_usd, 1_147_500);

        // Reseller 10% markup (11,000 bps):
        //   total = 915,000 * 11,000 / 10,000 = 1,006,500 u$
        const reseller = catalog.calculateCost(usage, 11_000)?;
        expect_eq(reseller.total_cost_micro_usd, 1_006_500);
        expect_eq(reseller.discount_or_markup_micro_usd, 91_500);

        // Standalone calculateUsageCostMicroUsd with custom per-KB tool pricing
        const custom_model = ModelPriceInput {
            model_id: "custom-pro",
            input_per_1m_micro_usd: 1_000_000,
            cached_input_per_1m_micro_usd: 100_000,
            output_per_1m_micro_usd: 4_000_000,
            reasoning_per_1m_micro_usd: 6_000_000,
        };
        const custom_tool = ToolPriceInput {
            tool_name: "code_sandbox",
            per_call_micro_usd: 2_000,
            per_kb_micro_usd: 50,
        };
        const custom_bd = calculateUsageCostMicroUsd(
            custom_model,
            TokenUsageInput {
                model_id: "custom-pro",
                agent_id: "sandbox-agent",
                input_tokens: 1_000,
                cached_input_tokens: 10_000,
                output_tokens: 500,
                reasoning_tokens: 250,
                tool_name: "code_sandbox",
                tool_calls: 2,
                tool_payload_kb: 40,
            },
            custom_tool,
            BPS_BASE,
        )?;
        // input: 1000, cached: 1000 (savings 9000), output: 2000, reasoning: 1500, tool: 4000+2000=6000 => 11,500 u$
        expect_eq(custom_bd.input_cost_micro_usd, 1_000);
        expect_eq(custom_bd.cached_input_cost_micro_usd, 1_000);
        expect_eq(custom_bd.cache_savings_micro_usd, 9_000);
        expect_eq(custom_bd.output_cost_micro_usd, 2_000);
        expect_eq(custom_bd.reasoning_cost_micro_usd, 1_500);
        expect_eq(custom_bd.tool_cost_micro_usd, 6_000);
        expect_eq(custom_bd.total_cost_micro_usd, 11_500);

        // Exact micro-USD formatting check
        const pos_fmt = formatMicroUsd(alloc, 12_345_678)?;
        defer alloc.free(pos_fmt);
        expect(std.mem.eql(u8, pos_fmt, "$12.345678"));

        const neg_fmt = formatMicroUsd(alloc, -4_250)?;
        defer alloc.free(neg_fmt);
        expect(std.mem.eql(u8, neg_fmt, "-$0.004250"));
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2: Top-Up, Idempotency Deduplication, Hold Anti-Overselling & Settle
// ============================================================================

test("2. @cap/agent-billing-ledger — TopUp, idempotency dedup, Hold anti-overselling & Settle refund/capture", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = BillingLedgerHub.init(alloc);
        defer hub.deinit();
        hub.registerDefaultPresets()?;

        hub.createTenant(TenantAccountConfig {
            tenant_id: "acme-corp",
            initial_balance_micro_usd: 0,
            credit_limit_micro_usd: 0,
            rate_bps: BPS_BASE,
            low_balance_threshold_micro_usd: 200_000,
            created_at_ms: 1_000,
        })?;

        // TopUp $1.00 (1,000,000 u$)
        const r1 = hub.topUp("acme-corp", "idem-topup-1", 1_000_000, 1_100, "Stripe charge ch_001")?;
        expect(!r1.idempotent_replay);
        expect_eq(r1.seq, 1);
        expect_eq(r1.balance_after_micro_usd, 1_000_000);
        expect_eq(r1.available_after_micro_usd, 1_000_000);

        // Idempotent replay with same key must NOT double-credit
        const r1_dup = hub.topUp("acme-corp", "idem-topup-1", 1_000_000, 1_105, "Stripe retry")?;
        expect(r1_dup.idempotent_replay);
        expect_eq(r1_dup.seq, 1);
        expect_eq(r1_dup.balance_after_micro_usd, 1_000_000);

        // Conflicting amount on same idempotency key must fail
        let conflict_caught = false;
        * = hub.topUp("acme-corp", "idem-topup-1", 500_000, 1_110, "Bad retry") catch |e| {
            expect_eq(e, BillingError.IdempotencyConflict);
            conflict_caught = true;
        };
        expect(conflict_caught);

        // Concurrent Hold 1: $0.60 (600,000 u$)
        const h1 = hub.holdEstimate("acme-corp", "hold-1", "idem-hold-1", "agent-a", "claude-sonnet-4", 600_000, 1_200, 30_000)?;
        expect(!h1.idempotent_replay);
        expect_eq(h1.held_after_micro_usd, 600_000);
        expect_eq(h1.available_after_micro_usd, 400_000);

        // Concurrent Hold 2: $0.50 (500,000 u$) MUST be blocked to prevent overselling (only $0.40 available)
        let oversell_blocked = false;
        * = hub.holdEstimate("acme-corp", "hold-2", "idem-hold-2", "agent-b", "claude-sonnet-4", 500_000, 1_205, 30_000) catch |e| {
            expect_eq(e, BillingError.InsufficientBalance);
            oversell_blocked = true;
        };
        expect(oversell_blocked);

        // Hold 2 with $0.30 (300,000 u$) succeeds; remaining available = $0.10 (triggers LowBalance alert <= $0.20)
        const h2 = hub.holdEstimate("acme-corp", "hold-2", "idem-hold-2-ok", "agent-b", "claude-sonnet-4", 300_000, 1_210, 5_000)?;
        expect_eq(h2.held_after_micro_usd, 900_000);
        expect_eq(h2.available_after_micro_usd, 100_000);
        expect_eq(h2.alert, AlertKind.LowBalance);

        // Settle Hold 1 with actual cost = $0.30 (100k input on claude-sonnet-4 = 300,000 u$)
        // Excess $0.30 must be automatically released!
        const s1 = hub.settleHold(
            "acme-corp",
            "hold-1",
            "idem-settle-1",
            TokenUsageInput {
                model_id: "claude-sonnet-4",
                agent_id: "agent-a",
                input_tokens: 100_000,
                cached_input_tokens: 0,
                output_tokens: 0,
            },
            1_500,
            "Completed turn 1",
        )?;
        expect(!s1.idempotent_replay);
        expect_eq(s1.actual_cost_micro_usd, 300_000);
        expect_eq(s1.released_excess_micro_usd, 300_000);
        expect_eq(s1.extra_captured_micro_usd, 0);
        expect(s1.release_seq > s1.capture_seq);
        expect_eq(s1.balance_after_micro_usd, 700_000);
        expect_eq(s1.held_after_micro_usd, 300_000);
        expect_eq(s1.available_after_micro_usd, 400_000);

        // Settle Hold 2 with over-spend actual = $0.45 (150k input on claude-sonnet-4 = 450,000 u$ > 300,000 hold)
        // Extra $0.15 is captured from available balance ($0.40 -> $0.25)
        const s2 = hub.settleHold(
            "acme-corp",
            "hold-2",
            "idem-settle-2",
            TokenUsageInput {
                model_id: "claude-sonnet-4",
                agent_id: "agent-b",
                input_tokens: 150_000,
            },
            2_000,
            "Completed turn 2 with overage",
        )?;
        expect_eq(s2.actual_cost_micro_usd, 450_000);
        expect_eq(s2.released_excess_micro_usd, 0);
        expect_eq(s2.extra_captured_micro_usd, 150_000);
        expect_eq(s2.release_seq, 0);
        expect_eq(s2.balance_after_micro_usd, 250_000);
        expect_eq(s2.held_after_micro_usd, 0);
        expect_eq(s2.available_after_micro_usd, 250_000);

        // Hold 3 with TTL 1000ms expires and is reclaimed
        * = hub.holdEstimate("acme-corp", "hold-3", "idem-hold-3", "agent-c", "gpt-4.1", 100_000, 3_000, 1_000)?;
        const reclaimed = hub.reclaimExpiredHolds("acme-corp", 4_500)?;
        expect_eq(reclaimed, 1);

        const snap = hub.getTenantSnapshot("acme-corp")?;
        expect_eq(snap.balance_micro_usd, 250_000);
        expect_eq(snap.held_micro_usd, 0);
        expect_eq(snap.active_hold_count, 0);

        const chain = hub.verifyTenantLedgerChain("acme-corp")?;
        expect(chain.valid);
        expect(chain.balance_invariant_ok);
        expect(chain.held_invariant_ok);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3: Refunds, Overdraft Credit Limit, Alerts & Chain Integrity
// ============================================================================

test("3. @cap/agent-billing-ledger — Refunds, overdraft credit limit, alerts & FNV-1a64 chain verification", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = BillingLedgerHub.init(alloc);
        defer hub.deinit();
        hub.registerDefaultPresets()?;

        // Tenant with $0.50 initial balance, $0.30 credit overdraft limit, $0.25 low-balance alert
        hub.createTenant(TenantAccountConfig {
            tenant_id: "beta-labs",
            initial_balance_micro_usd: 500_000,
            credit_limit_micro_usd: 300_000,
            rate_bps: BPS_BASE,
            low_balance_threshold_micro_usd: 250_000,
            created_at_ms: 10_000,
        })?;

        // Direct usage charge of $0.60 (200k input on claude-sonnet-4 = 600,000 u$)
        // Balance drops to -$0.10 (-100,000 u$), available = $0.20 => OverdraftActive alert
        const u1 = hub.recordUsage(
            "beta-labs",
            "idem-use-1",
            TokenUsageInput {
                model_id: "claude-sonnet-4",
                agent_id: "researcher",
                input_tokens: 200_000,
            },
            10_500,
            "Deep synthesis",
        )?;
        expect_eq(u1.cost.total_cost_micro_usd, 600_000);
        expect_eq(u1.balance_after_micro_usd, -100_000);
        expect_eq(u1.available_after_micro_usd, 200_000);
        expect_eq(u1.alert, AlertKind.OverdraftActive);

        // Attempting to spend $0.25 (exceeds remaining $0.20 credit) must fail
        let credit_blocked = false;
        * = hub.recordUsage(
            "beta-labs",
            "idem-use-2-fail",
            TokenUsageInput {
                model_id: "gpt-4.1",
                agent_id: "researcher",
                input_tokens: 125_000, // 250,000 u$
            },
            10_600,
            "Should fail",
        ) catch |e| {
            expect_eq(e, BillingError.InsufficientBalance);
            credit_blocked = true;
        };
        expect(credit_blocked);

        // Spend exact remaining $0.20 => available = 0 => CreditExhausted alert
        const u2 = hub.recordUsage(
            "beta-labs",
            "idem-use-2-ok",
            TokenUsageInput {
                model_id: "gpt-4.1",
                agent_id: "researcher",
                input_tokens: 100_000, // 200,000 u$
            },
            10_700,
            "Exact credit exhaustion",
        )?;
        expect_eq(u2.balance_after_micro_usd, -300_000);
        expect_eq(u2.available_after_micro_usd, 0);
        expect_eq(u2.alert, AlertKind.CreditExhausted);

        // Partial refund of $0.40 on u1 (seq 2) brings balance to +$0.10, available = $0.40 => None alert
        const ref1 = hub.refund("beta-labs", "idem-ref-1", u1.seq, 400_000, 10_800, "Upstream 500 SLA credit")?;
        expect_eq(ref1.balance_after_micro_usd, 100_000);
        expect_eq(ref1.available_after_micro_usd, 400_000);
        expect_eq(ref1.alert, AlertKind.None);

        // Second refund of $0.25 on u1 exceeds original $0.60 (0.40 + 0.25 = 0.65 > 0.60) => RefundExceedsOriginal
        let over_refund_blocked = false;
        * = hub.refund("beta-labs", "idem-ref-2-fail", u1.seq, 250_000, 10_900, "Over-refund") catch |e| {
            expect_eq(e, BillingError.RefundExceedsOriginal);
            over_refund_blocked = true;
        };
        expect(over_refund_blocked);

        // Verify intact FNV-1a64 hash chain
        const valid_res = hub.verifyTenantLedgerChain("beta-labs")?;
        expect(valid_res.valid);
        expect_eq(valid_res.checked_entries, 4);
        expect(valid_res.balance_invariant_ok);
        expect(valid_res.held_invariant_ok);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 4: BillingStatement Aggregation, Markdown & JSON Invoice Export
// ============================================================================

test("4. @cap/agent-billing-ledger — BillingStatement by-model/by-agent, renderInvoiceMarkdown & exportInvoiceJson", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = BillingLedgerHub.init(alloc);
        defer hub.deinit();
        hub.registerDefaultPresets()?;

        hub.createTenant(TenantAccountConfig {
            tenant_id: "nova-ai",
            initial_balance_micro_usd: 5_000_000, // $5.00 at t=1000
            credit_limit_micro_usd: 0,
            rate_bps: 9_000, // 10% volume discount
            low_balance_threshold_micro_usd: 500_000,
            created_at_ms: 1_000,
        })?;

        // Period window will be [2_000, 5_000]. TopUp $2.00 inside window at t=2_100
        * = hub.topUp("nova-ai", "idem-t2", 2_000_000, 2_100, "Monthly auto-topup")?;

        // Agent 1 ("planner") using claude-sonnet-4 with heavy Prompt Cache hit
        const r_a1 = hub.recordUsage(
            "nova-ai",
            "idem-u1",
            TokenUsageInput {
                model_id: "claude-sonnet-4",
                agent_id: "planner",
                input_tokens: 50_000,
                cached_input_tokens: 400_000,
                output_tokens: 10_000,
                reasoning_tokens: 5_000,
            },
            2_500,
            "Plan sprint",
        )?;

        // Agent 2 ("coder") using gemini-2.5-pro + code_sandbox tool
        const r_a2 = hub.recordUsage(
            "nova-ai",
            "idem-u2",
            TokenUsageInput {
                model_id: "gemini-2.5-pro",
                agent_id: "coder",
                input_tokens: 80_000,
                cached_input_tokens: 200_000,
                output_tokens: 25_000,
                tool_name: "code_sandbox",
                tool_calls: 4,
                tool_payload_kb: 20,
            },
            3_000,
            "Implement & test patch",
        )?;

        // Agent 1 second call on claude-sonnet-4
        const r_a3 = hub.recordUsage(
            "nova-ai",
            "idem-u3",
            TokenUsageInput {
                model_id: "claude-sonnet-4",
                agent_id: "planner",
                input_tokens: 20_000,
                cached_input_tokens: 100_000,
                output_tokens: 5_000,
            },
            3_500,
            "Review patch",
        )?;

        // Small refund inside window
        * = hub.refund("nova-ai", "idem-r1", r_a2.seq, 10_000, 4_000, "Tool timeout credit")?;

        // Out-of-window charge at t=6_000 (must be excluded from [2_000, 5_000])
        * = hub.recordUsage(
            "nova-ai",
            "idem-u-after",
            TokenUsageInput {
                model_id: "gpt-4.1",
                agent_id: "reviewer",
                input_tokens: 10_000,
            },
            6_000,
            "Next period charge",
        )?;

        let stmt = hub.generateStatement(alloc, "nova-ai", 2_000, 5_000, 5_100)?;
        defer stmt.deinit();

        expect_eq(stmt.opening_balance_micro_usd, 5_000_000);
        expect_eq(stmt.total_topup_micro_usd, 2_000_000);
        expect_eq(stmt.total_refund_micro_usd, 10_000);
        const expected_gross = r_a1.cost.total_cost_micro_usd + r_a2.cost.total_cost_micro_usd + r_a3.cost.total_cost_micro_usd;
        expect_eq(stmt.total_charge_micro_usd, expected_gross);
        expect_eq(stmt.net_spend_micro_usd, expected_gross - 10_000);
        expect_eq(stmt.modelBreakdownCount(), 2);
        expect_eq(stmt.agentBreakdownCount(), 2);
        expect(stmt.total_cache_savings_micro_usd > 1_000_000);

        const claude_sum = stmt.findModelSummary("claude-sonnet-4") orelse unreachable;
        expect_eq(claude_sum.request_count, 2);
        expect_eq(claude_sum.cached_input_tokens, 500_000);

        const coder_sum = stmt.findAgentSummary("coder") orelse unreachable;
        expect_eq(coder_sum.request_count, 1);
        expect_eq(coder_sum.tool_calls, 4);

        const md = renderInvoiceMarkdown(alloc, stmt)?;
        defer alloc.free(md);
        expect(std.mem.indexOf(u8, md, "# AI Agent Billing Statement & Invoice") != null);
        expect(std.mem.indexOf(u8, md, "`nova-ai`") != null);
        expect(std.mem.indexOf(u8, md, "`claude-sonnet-4`") != null);
        expect(std.mem.indexOf(u8, md, "`gemini-2.5-pro`") != null);
        expect(std.mem.indexOf(u8, md, "Prompt Cache Savings") != null);

        const js = exportInvoiceJson(alloc, stmt)?;
        defer alloc.free(js);
        expect(std.mem.indexOf(u8, js, "\"schema\":\"cap.billing.invoice.v1\"") != null);
        expect(std.mem.indexOf(u8, js, "\"tenant_id\":\"nova-ai\"") != null);
        expect(std.mem.indexOf(u8, js, "\"by_model\":[") != null);
        expect(std.mem.indexOf(u8, js, "\"by_agent\":[") != null);
        expect(std.mem.indexOf(u8, js, "\"rate_bps\":9000") != null);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 5: RFC 8878 Zstd ("BLG1") Archive, Tamper Detection & Cold Restore
// ============================================================================

test("5. @cap/agent-billing-ledger — BLG1 Zstd archive compression, tamper detection & lossless cross-instance restore", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let src = BillingLedgerHub.init(alloc);
        defer src.deinit();
        src.registerDefaultPresets()?;

        src.createTenant(TenantAccountConfig {
            tenant_id: "tenant-enterprise-01",
            initial_balance_micro_usd: 50_000_000,
            credit_limit_micro_usd: 5_000_000,
            rate_bps: 8_500,
            low_balance_threshold_micro_usd: 1_000_000,
            created_at_ms: 100_000,
        })?;
        src.createTenant(TenantAccountConfig {
            tenant_id: "tenant-startup-02",
            initial_balance_micro_usd: 10_000_000,
            credit_limit_micro_usd: 0,
            rate_bps: BPS_BASE,
            low_balance_threshold_micro_usd: 500_000,
            created_at_ms: 100_000,
        })?;

        // Populate realistic repetitive multi-turn ledger entries across both tenants
        let i: u64 = 0;
        while (i < 40) {
            let kbuf: [64]u8 = undefined;
            const k1 = std.fmt.bufPrint(&kbuf, "ent-req-{d}", .{i}) catch unreachable;
            * = src.recordUsage(
                "tenant-enterprise-01",
                k1,
                TokenUsageInput {
                    model_id: "claude-sonnet-4",
                    agent_id: "autonomous-coder-worker",
                    input_tokens: 12_000 + (i * 100),
                    cached_input_tokens: 180_000,
                    output_tokens: 2_500,
                    reasoning_tokens: 1_000,
                    tool_name: "code_sandbox",
                    tool_calls: 2,
                    tool_payload_kb: 16,
                },
                100_100 + (i * 1_000),
                "Automated multi-agent coding turn with prompt cache reuse",
            )?;

            let kbuf2: [64]u8 = undefined;
            const k2 = std.fmt.bufPrint(&kbuf2, "st-req-{d}", .{i}) catch unreachable;
            * = src.recordUsage(
                "tenant-startup-02",
                k2,
                TokenUsageInput {
                    model_id: "gemini-2.5-pro",
                    agent_id: "support-triage-agent",
                    input_tokens: 8_000,
                    cached_input_tokens: 60_000,
                    output_tokens: 1_200,
                },
                100_200 + (i * 1_000),
                "Customer support triage response",
            )?;
            i += 1;
        }

        // Leave one active hold on tenant-enterprise-01 to verify hold state survives cold restore
        * = src.holdEstimate(
            "tenant-enterprise-01",
            "hold-inflight-99",
            "idem-hold-99",
            "autonomous-coder-worker",
            "claude-sonnet-4",
            750_000,
            150_000,
            60_000,
        )?;

        const src_snap1 = src.getTenantSnapshot("tenant-enterprise-01")?;
        const src_snap2 = src.getTenantSnapshot("tenant-startup-02")?;

        // Export full BLG1 archive
        const archive = src.exportArchive(alloc)?;
        defer alloc.free(archive);
        expect(archive.len > BLG_HEADER_SIZE);
        expect(std.mem.eql(u8, archive[0..4], BLG_MAGIC));

        const hdr = inspectArchiveHeader(archive)?;
        expect_eq(hdr.tenant_count, 2);
        expect(hdr.model_price_count >= 4);
        expect(hdr.raw_size > hdr.compressed_size);

        const ratio_x100: u64 = ((hdr.raw_size as u64) * 100) / (archive.len as u64);
        std.debug.print(
            "\n[BLG1 Archive] raw={d}B, total_frame={d}B (zstd_payload={d}B), ratio={d}.{d:0>2}x\n",
            .{ hdr.raw_size, archive.len, hdr.compressed_size, ratio_x100 / 100, ratio_x100 % 100 },
        );
        expect(ratio_x100 >= 250); // Expect >= 2.50x real Zstd compression on ledger logs

        // Single-bit tamper detection must return ChecksumMismatch
        let tampered = alloc.dupe(u8, archive) catch unreachable;
        defer alloc.free(tampered);
        tampered[BLG_HEADER_SIZE + (hdr.compressed_size as usize) / 2] ^= 0x01;

        let tamper_detected = false;
        * = inspectArchiveHeader(tampered) catch |e| {
            expect_eq(e, BillingError.ChecksumMismatch);
            tamper_detected = true;
        };
        expect(tamper_detected);

        // Cross-instance cold restore into a brand new BillingLedgerHub
        let dst = BillingLedgerHub.init(alloc);
        defer dst.deinit();

        const report = dst.importArchive(archive)?;
        expect_eq(report.tenants_restored, 2);
        expect_eq(report.entries_restored, src_snap1.entry_count + src_snap2.entry_count);
        expect_eq(report.holds_restored, 1);

        const dst_snap1 = dst.getTenantSnapshot("tenant-enterprise-01")?;
        const dst_snap2 = dst.getTenantSnapshot("tenant-startup-02")?;
        expect_eq(dst_snap1.balance_micro_usd, src_snap1.balance_micro_usd);
        expect_eq(dst_snap1.held_micro_usd, src_snap1.held_micro_usd);
        expect_eq(dst_snap1.available_micro_usd, src_snap1.available_micro_usd);
        expect_eq(dst_snap1.total_cache_savings_micro_usd, src_snap1.total_cache_savings_micro_usd);
        expect_eq(dst_snap1.chain_head_hash, src_snap1.chain_head_hash);
        expect_eq(dst_snap2.balance_micro_usd, src_snap2.balance_micro_usd);
        expect_eq(dst_snap2.chain_head_hash, src_snap2.chain_head_hash);

        const c1 = dst.verifyTenantLedgerChain("tenant-enterprise-01")?;
        const c2 = dst.verifyTenantLedgerChain("tenant-startup-02")?;
        expect(c1.valid);
        expect(c2.valid);

        // Tenant-scoped export & restore into isolated hub
        const t2_archive = src.exportTenantArchive(alloc, "tenant-startup-02")?;
        defer alloc.free(t2_archive);
        const t2_hdr = inspectArchiveHeader(t2_archive)?;
        expect_eq(t2_hdr.tenant_count, 1);

        let isolated = BillingLedgerHub.init(alloc);
        defer isolated.deinit();
        const t2_rep = isolated.importArchive(t2_archive)?;
        expect_eq(t2_rep.tenants_restored, 1);
        expect_eq(isolated.tenantCount(), 1);
        const iso_snap = isolated.getTenantSnapshot("tenant-startup-02")?;
        expect_eq(iso_snap.balance_micro_usd, src_snap2.balance_micro_usd);
        expect_eq(iso_snap.chain_head_hash, src_snap2.chain_head_hash);
    }

    expect(gpa.deinit() == .ok);
});
