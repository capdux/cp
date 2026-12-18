// Multi-Tenant Commercial SaaS AI Agent Billing Full-Stack E2E Test (Batch 103a)
//
// Exercises 7 pure-CP, zero-FFI packages in a unified commercial SaaS billing pipeline
// under a single `std.heap.DebugAllocator(.{})` with strict 0-bytes-leaked verification:
//   1. @cap/agent-billing-ledger — 64-bit integer micro-USD double-entry prepaid ledger,
//                                  Prompt Cache 90% discount PricingCatalog, holdEstimate /
//                                  settleHold anti-overselling, LowBalance/OverdraftActive/
//                                  CreditExhausted alerts, partial refunds, FNV-1a64 chain
//                                  verification, Markdown/JSON invoicing & "BLG1" Zstd archive
//   2. @cap/agent-context-router — SHA-256 PrefixCachePlanner & multi-turn prefix cache reuse
//   3. @cap/agent-rate-shield    — Dual-dimension RPM/TPM pre-reserve, BYOK/shared routing,
//                                  post-call reconcile & "RSH1" Zstd archive
//   4. @cap/agent-tenant-quota   — 5D multi-tenant admission gate, cost metering & "QTA1" archive
//   5. @cap/agent-webhook-sink   — SSRF-hardened outbound webhook & HMAC-SHA256 replay-proof sign
//   6. @cap/agent-audit-trail    — Tamper-evident SHA-256 financial audit chain, secret
//                                  auto-redaction & "AUD1" Zstd archive
//   7. @cap/agent-memory-sync    — Hot -> Warm -> Cold tiered compression & "AMS1" cold hydration
//
// Scenarios:
//   1. Multi-Tenant Top-Up & Idempotency -> TenantQuotaHub Admission -> ContextRouter Prefix-Cache
//      Hit (90% Cached Input Discount) -> BillingLedgerHub.holdEstimate + RateShieldHub.acquire
//      -> settleHold Exact Micro-USD Settlement & Cache Savings -> Statement / Markdown / JSON Invoice
//   2. LowBalance / OverdraftActive / CreditExhausted Alerts -> SSRF-Safe HMAC-SHA256 WebhookSinkHub
//      Billing Alert Delivery + AuditTrailHub SHA-256 Financial Audit + Partial Refund & Ledger Chain
//   3. Multi-Tenant "BLG1" + "QTA1" + "RSH1" + "AUD1" Zstd Archives via TieredMemoryPool ("AMS1")
//      -> Cross-Tenant Isolation -> Cold Wakeup Restore & Single-Bit Tamper Detection (ChecksumMismatch)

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
    AlertKind,
    TokenUsageInput,
    TenantAccountConfig,
    BillingLedgerHub,
    renderInvoiceMarkdown,
    exportInvoiceJson,
    inspectArchiveHeader as inspectBlgArchiveHeader,
} from "@cap/agent-billing-ledger";

import {
    MessageRole,
    ChatMessage,
    PrefixCachePlanner,
} from "@cap/agent-context-router";

import {
    RSH_MAGIC,
    PROVIDER_ANTHROPIC,
    KeyTier,
    RateLimitHeaders,
    KeyPoolConfig,
    TenantLimitConfig,
    AcquireRequest,
    RateShieldHub,
    inspectArchiveHeader as inspectRshArchiveHeader,
} from "@cap/agent-rate-shield";

import {
    QTA_MAGIC,
    TenantTier,
    QuotaLimits,
    LeaseAcquireOptions,
    TenantQuotaHub,
    inspectArchiveHeader as inspectQtaArchiveHeader,
} from "@cap/agent-tenant-quota";

import {
    WebhookError,
    EndpointConfig,
    WebhookSinkHub,
    verifyWebhookSignature,
} from "@cap/agent-webhook-sink";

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

// ============================================================================
// Scenario 1:
// Multi-Tenant Top-Up & Idempotency -> TenantQuotaHub Admission
// -> ContextRouter Prefix-Cache Hit (90% Discount) -> holdEstimate + RateShield.acquire
// -> settleHold Exact Micro-USD Settlement & Cache Savings -> Invoice Markdown & JSON
// ============================================================================
test("Scenario 1: TopUp Idempotency -> Quota -> Prefix-Cache 90% Discount -> Hold/Settle -> Markdown & JSON Invoice", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant_ent = "tenant-saas-ent";
        const tenant_pro = "tenant-saas-pro";
        const t0_ms: u64 = 1_770_000_000_000;

        let billing = BillingLedgerHub.init(alloc);
        defer billing.deinit();
        billing.registerDefaultPresets()?;

        let quota = TenantQuotaHub.init(alloc);
        defer quota.deinit();

        let planner = PrefixCachePlanner.init(alloc);
        defer planner.deinit();

        let shield = RateShieldHub.init(alloc);
        defer shield.deinit();

        // 1. Provision two SaaS tenants:
        //    - tenant-saas-ent: Enterprise 10% contract discount (rate_bps = 9_000), $2.00 initial + $8.00 top-up
        //    - tenant-saas-pro: Standard list price (rate_bps = 10_000), $5.00 top-up
        billing.createTenant(TenantAccountConfig {
            tenant_id: tenant_ent,
            initial_balance_micro_usd: 2 * MICRO_USD_PER_USD,
            credit_limit_micro_usd: 1 * MICRO_USD_PER_USD,
            rate_bps: 9_000,
            low_balance_threshold_micro_usd: 1 * MICRO_USD_PER_USD,
            created_at_ms: t0_ms,
        })?;
        billing.createTenant(TenantAccountConfig {
            tenant_id: tenant_pro,
            initial_balance_micro_usd: 0,
            credit_limit_micro_usd: 0,
            rate_bps: BPS_BASE,
            low_balance_threshold_micro_usd: 500_000,
            created_at_ms: t0_ms,
        })?;

        // Top-up with idempotency deduplication
        const top_ent_1 = billing.topUp(
            tenant_ent,
            "stripe_pi_ent_001",
            8 * MICRO_USD_PER_USD,
            t0_ms + 1_000,
            "Stripe Enterprise Top-Up $8.00",
        )?;
        expect(!top_ent_1.idempotent_replay);
        expect_eq(top_ent_1.balance_after_micro_usd, 10 * MICRO_USD_PER_USD);

        // Exact retry of the same idempotency_key must replay without double-crediting
        const top_ent_dup = billing.topUp(
            tenant_ent,
            "stripe_pi_ent_001",
            8 * MICRO_USD_PER_USD,
            t0_ms + 1_200,
            "Stripe Enterprise Top-Up $8.00",
        )?;
        expect(top_ent_dup.idempotent_replay);
        expect_eq(top_ent_dup.seq, top_ent_1.seq);
        expect_eq(top_ent_dup.balance_after_micro_usd, 10 * MICRO_USD_PER_USD);

        const top_pro_1 = billing.topUp(
            tenant_pro,
            "stripe_pi_pro_001",
            5 * MICRO_USD_PER_USD,
            t0_ms + 1_500,
            "Stripe Pro Top-Up $5.00",
        )?;
        expect(!top_pro_1.idempotent_replay);
        expect_eq(top_pro_1.balance_after_micro_usd, 5 * MICRO_USD_PER_USD);

        // 2. Register both tenants in TenantQuotaHub & RateShieldHub
        quota.registerTenant(tenant_ent, TenantTier.Enterprise, QuotaLimits {
            max_concurrent_runs: 16,
            lease_ttl_ms: 60_000,
            max_rpm: 300,
            max_memory_bytes: 512 * 1024 * 1024,
            max_storage_bytes: 1024 * 1024 * 1024,
            max_daily_cost_micros: 50 * MICRO_USD_PER_USD as u64,
        })?;
        quota.registerTenant(tenant_pro, TenantTier.Pro, QuotaLimits {
            max_concurrent_runs: 8,
            lease_ttl_ms: 60_000,
            max_rpm: 120,
            max_memory_bytes: 256 * 1024 * 1024,
            max_storage_bytes: 512 * 1024 * 1024,
            max_daily_cost_micros: 20 * MICRO_USD_PER_USD as u64,
        })?;

        shield.registerKey(KeyPoolConfig {
            key_id: "anth-byok-ent-1",
            provider: PROVIDER_ANTHROPIC,
            owner_tenant_id: tenant_ent,
            weight: 100,
            rpm_limit: 120,
            tpm_limit: 2_000_000,
            initial_concurrency: 12,
            min_concurrency: 2,
            max_concurrency: 64,
        }, t0_ms)?;
        shield.registerKey(KeyPoolConfig {
            key_id: "anth-shared-1",
            provider: PROVIDER_ANTHROPIC,
            owner_tenant_id: "",
            weight: 100,
            rpm_limit: 240,
            tpm_limit: 4_000_000,
            initial_concurrency: 16,
            min_concurrency: 2,
            max_concurrency: 64,
        }, t0_ms)?;

        shield.registerTenantLimit(TenantLimitConfig {
            tenant_id: tenant_ent,
            provider: PROVIDER_ANTHROPIC,
            rpm_limit: 120,
            tpm_limit: 1_500_000,
            allow_shared_fallback: true,
        }, t0_ms)?;
        shield.registerTenantLimit(TenantLimitConfig {
            tenant_id: tenant_pro,
            provider: PROVIDER_ANTHROPIC,
            rpm_limit: 60,
            tpm_limit: 800_000,
            allow_shared_fallback: true,
        }, t0_ms)?;

        // 3. ContextRouter PrefixCachePlanner: Turn 1 warms prefix, Turn 2 hits Prompt Cache!
        const sys_prompt = "You are a senior FinOps & code-review AI agent. Always cite exact metrics and keep reasoning concise.";
        const tool_schemas: [1][]const u8 = [
            "{\"name\":\"web_search\",\"parameters\":{\"type\":\"object\",\"properties\":{\"q\":{\"type\":\"string\"}}}}",
        ];
        const turn1_msgs: [2]ChatMessage = [
            ChatMessage { role: .User, content: "Summarize Q4 SaaS multi-tenant compute utilization.", name: "" },
            ChatMessage { role: .Assistant, content: "Q4 utilization averaged 74% with 99.98% SLA compliance.", name: "" },
        ];
        const plan1 = planner.plan("sess-ent-finops", sys_prompt, &tool_schemas, &turn1_msgs)?;
        expect(!plan1.prefix_reused);
        expect_eq(plan1.cached_prefix_tokens, 0 as u64);

        const turn2_msgs: [3]ChatMessage = [
            turn1_msgs[0],
            turn1_msgs[1],
            ChatMessage { role: .User, content: "Now produce the detailed Q4 FinOps margin breakdown by model.", name: "" },
        ];
        const plan2 = planner.plan("sess-ent-finops", sys_prompt, &tool_schemas, &turn2_msgs)?;
        expect(plan2.prefix_reused);
        expect(!plan2.prefix_busted);
        expect(plan2.cached_prefix_tokens > 0);
        expect(plan2.estimated_cache_hit_bps > 5000);

        // 4. Enterprise Turn 2 execution:
        //    TenantQuotaHub.acquireRunLease -> BillingLedgerHub.holdEstimate ($1.50)
        //    -> RateShieldHub.acquire (BYOK) -> settleHold with 90% Prompt Cache hit!
        const q_lease = quota.acquireRunLease(tenant_ent, t0_ms + 5_000, LeaseAcquireOptions {})?;

        const hold_rec = billing.holdEstimate(
            tenant_ent,
            "hold-ent-turn2",
            "idem-hold-ent-turn2",
            "finops-agent",
            "claude-sonnet-4",
            1_500_000, // $1.50 pre-authorization estimate
            t0_ms + 5_010,
            60_000,
        )?;
        expect(!hold_rec.idempotent_replay);
        expect_eq(hold_rec.held_after_micro_usd, 1_500_000);
        expect_eq(hold_rec.available_after_micro_usd, 9_500_000); // 10M balance + 1M credit - 1.5M held

        const grant = shield.acquire(AcquireRequest {
            tenant_id: tenant_ent,
            provider: PROVIDER_ANTHROPIC,
            estimated_tokens: 650_000,
            now_ms: t0_ms + 5_020,
            prefer_byok: true,
        })?;
        expect(grant.key_tier == KeyTier.Byok);
        expect(std.mem.eql(u8, grant.key_id, "anth-byok-ent-1"));

        // Actual usage on claude-sonnet-4 ($3/1M in, $0.30/1M cached [90% off], $15/1M out, $15/1M reasoning, web_search $0.005/call):
        //   input:     100,000 * 3,000,000 / 1M = 300,000 u$
        //   cached:    500,000 *   300,000 / 1M = 150,000 u$  (raw cache savings = 1,350,000 u$)
        //   output:     20,000 * 15,000,000 / 1M = 300,000 u$
        //   reasoning:  10,000 * 15,000,000 / 1M = 150,000 u$
        //   tool:        2 * 5,000 = 10,000 u$
        //   subtotal:  910,000 u$
        //   Enterprise rate_bps = 9,000 (10% discount):
        //     actual_cost   = 910,000 * 9,000 / 10,000 = 819,000 u$
        //     cache_savings = 1,350,000 * 9,000 / 10,000 = 1,215,000 u$
        //     released_excess = 1,500,000 - 819,000 = 681,000 u$
        const usage_ent = TokenUsageInput {
            model_id: "claude-sonnet-4",
            agent_id: "finops-agent",
            input_tokens: 100_000,
            cached_input_tokens: 500_000,
            output_tokens: 20_000,
            reasoning_tokens: 10_000,
            tool_name: "web_search",
            tool_calls: 2,
            tool_payload_kb: 0,
        };
        const settle_ent = billing.settleHold(
            tenant_ent,
            "hold-ent-turn2",
            "idem-settle-ent-turn2",
            usage_ent,
            t0_ms + 6_000,
            "Turn 2 Prompt-Cache 90% settlement",
        )?;
        expect(!settle_ent.idempotent_replay);
        expect_eq(settle_ent.actual_cost_micro_usd, 819_000);
        expect_eq(settle_ent.released_excess_micro_usd, 681_000);
        expect_eq(settle_ent.extra_captured_micro_usd, 0);
        expect_eq(settle_ent.cache_savings_micro_usd, 1_215_000);
        expect_eq(settle_ent.held_after_micro_usd, 0);
        expect_eq(settle_ent.balance_after_micro_usd, 10_000_000 - 819_000);
        expect(settle_ent.alert == AlertKind.None);

        // Reconcile RateShieldHub & TenantQuotaHub with exact token & cost telemetry
        const rsh_rec = shield.reconcile(
            grant.lease_id,
            630_000,
            200,
            980,
            RateLimitHeaders {},
            t0_ms + 6_000,
        )?;
        expect_eq(rsh_rec.tokens_refunded, 20_000 as u64);
        * = quota.recordCost(tenant_ent, settle_ent.actual_cost_micro_usd as u64, t0_ms + 6_000)?;
        quota.releaseRunLease(q_lease.lease_id)?;

        // Also record a direct usage charge for tenant_pro (standard list price, no discount)
        const pro_usage = billing.recordUsage(
            tenant_pro,
            "idem-pro-usage-1",
            TokenUsageInput {
                model_id: "gpt-4.1",
                agent_id: "support-agent",
                input_tokens: 200_000,
                cached_input_tokens: 0,
                output_tokens: 50_000,
                reasoning_tokens: 0,
                tool_name: "",
                tool_calls: 0,
                tool_payload_kb: 0,
            },
            t0_ms + 7_000,
            "Pro support turn",
        )?;
        expect(pro_usage.cost.total_cost_micro_usd > 0);
        expect_eq(pro_usage.cost.cache_savings_micro_usd, 0);

        // 5. Generate BillingStatement, render Markdown Invoice & export RFC 8259 JSON Invoice
        let stmt = billing.generateStatement(
            alloc,
            tenant_ent,
            t0_ms,
            t0_ms + 10_000,
            t0_ms + 10_500,
        )?;
        defer stmt.deinit();

        expect_eq(stmt.opening_balance_micro_usd, 0);
        expect_eq(stmt.total_topup_micro_usd, 10 * MICRO_USD_PER_USD);
        expect_eq(stmt.total_charge_micro_usd, 819_000);
        expect_eq(stmt.net_spend_micro_usd, 819_000);
        expect_eq(stmt.total_cache_savings_micro_usd, 1_215_000);
        expect_eq(stmt.total_cached_input_tokens, 500_000 as u64);
        expect_eq(stmt.closing_balance_micro_usd, 10_000_000 - 819_000);
        expect_eq(stmt.modelBreakdownCount(), 1 as usize);
        expect_eq(stmt.agentBreakdownCount(), 1 as usize);

        const m_sum = stmt.findModelSummary("claude-sonnet-4").?;
        expect_eq(m_sum.cost_micro_usd, 819_000);
        expect_eq(m_sum.cache_savings_micro_usd, 1_215_000);
        const a_sum = stmt.findAgentSummary("finops-agent").?;
        expect_eq(a_sum.cost_micro_usd, 819_000);
        expect_eq(a_sum.tool_calls, 2 as u64);

        const md_invoice = renderInvoiceMarkdown(alloc, stmt)?;
        defer alloc.free(md_invoice);
        expect(containsSubstr(md_invoice, "# AI Agent Billing Statement & Invoice"));
        expect(containsSubstr(md_invoice, tenant_ent));
        expect(containsSubstr(md_invoice, "claude-sonnet-4"));
        expect(containsSubstr(md_invoice, "finops-agent"));
        expect(containsSubstr(md_invoice, "$1.215000")); // Prompt Cache savings

        const json_invoice = exportInvoiceJson(alloc, stmt)?;
        defer alloc.free(json_invoice);
        expect(containsSubstr(json_invoice, "\"tenant_id\":\"tenant-saas-ent\""));
        expect(containsSubstr(json_invoice, "\"net_spend_micro_usd\":819000"));
        expect(containsSubstr(json_invoice, "\"total_cache_savings_micro_usd\":1215000"));
        expect(containsSubstr(json_invoice, "\"model_id\":\"claude-sonnet-4\""));

        const chain_ok = billing.verifyTenantLedgerChain(tenant_ent)?;
        expect(chain_ok.valid);
        expect(chain_ok.balance_invariant_ok);
        expect(chain_ok.held_invariant_ok);
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 2:
// LowBalance -> OverdraftActive -> CreditExhausted Alerts
// -> SSRF-Safe HMAC-SHA256 WebhookSinkHub Delivery + AuditTrailHub SHA-256 Chain
// -> Partial Refund (with RefundExceedsOriginal Guard) & verifyTenantLedgerChain
// ============================================================================
test("Scenario 2: Balance Alerts -> SSRF-Safe HMAC Webhook -> SHA-256 Financial Audit -> Partial Refund & Chain", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant = "tenant-fin-alerts";
        const webhook_secret = "whsec_billing_103a_prod_hmac_key";
        const leaked_api_key = "sk-live-billing-9999888877776666";
        const t0_ms: u64 = 1_771_000_000_000;
        const t0_i64: i64 = 1_771_000_000_000;

        let billing = BillingLedgerHub.init(alloc);
        defer billing.deinit();
        billing.registerDefaultPresets()?;

        let whk = WebhookSinkHub.init(alloc);
        defer whk.deinit();

        let aud = AuditTrailHub.init(alloc);
        defer aud.deinit();

        // 1. Register billing tenant with tight thresholds:
        //    initial = $1.00 (1,000,000 u$), credit_limit = $0.50 (500,000 u$),
        //    low_balance_threshold = $0.40 (400,000 u$).
        //    Available spendable headroom = $1.50 (1,500,000 u$).
        billing.createTenant(TenantAccountConfig {
            tenant_id: tenant,
            initial_balance_micro_usd: 1_000_000,
            credit_limit_micro_usd: 500_000,
            rate_bps: BPS_BASE,
            low_balance_threshold_micro_usd: 400_000,
            created_at_ms: t0_ms,
        })?;

        // 2. WebhookSinkHub SSRF defense: reject cloud metadata & IPv6-mapped loopback hooks
        const billing_filters: [1][]const u8 = ["billing.alert.*"];
        let ssrf_blocked = false;
        whk.registerEndpoint(EndpointConfig {
            endpoint_id: "ep-evil-ssrf",
            tenant_id: tenant,
            url: "https://[::ffff:169.254.169.254]/billing-hook",
            secret: "whsec_evil",
            event_filters: &billing_filters,
        }) catch |e| {
            if (e == WebhookError.SsrfBlocked) ssrf_blocked = true;
        };
        expect(ssrf_blocked);

        // Register legitimate HTTPS billing alert webhook endpoint
        whk.registerEndpoint(EndpointConfig {
            endpoint_id: "ep-billing-ops",
            tenant_id: tenant,
            url: "https://billing.acme-saas.example/v1/alerts",
            secret: webhook_secret,
            event_filters: &billing_filters,
        })?;
        expect_eq(whk.endpointCount(), 1 as usize);

        // 3. Usage #1 ($0.75 = 750,000 u$): balance drops from 1,000,000 -> 250,000 u$ (<= 400,000)
        //    => Triggers AlertKind.LowBalance!
        //    claude-sonnet-4: 250k input * $3/1M = 750,000 u$
        const u1 = billing.recordUsage(
            tenant,
            "idem-alert-u1",
            TokenUsageInput {
                model_id: "claude-sonnet-4",
                agent_id: "analyst-agent",
                input_tokens: 250_000,
                cached_input_tokens: 0,
                output_tokens: 0,
                reasoning_tokens: 0,
            },
            t0_ms + 1_000,
            "Batch analysis #1",
        )?;
        expect_eq(u1.cost.total_cost_micro_usd, 750_000);
        expect_eq(u1.balance_after_micro_usd, 250_000);
        expect(u1.alert == AlertKind.LowBalance);

        // 4. Usage #2 ($0.45 = 450,000 u$): balance drops from 250,000 -> -200,000 u$ (overdraft!)
        //    => Triggers AlertKind.OverdraftActive!
        const u2 = billing.recordUsage(
            tenant,
            "idem-alert-u2",
            TokenUsageInput {
                model_id: "claude-sonnet-4",
                agent_id: "analyst-agent",
                input_tokens: 150_000,
                cached_input_tokens: 0,
                output_tokens: 0,
                reasoning_tokens: 0,
            },
            t0_ms + 2_000,
            "Batch analysis #2",
        )?;
        expect_eq(u2.cost.total_cost_micro_usd, 450_000);
        expect_eq(u2.balance_after_micro_usd, -200_000);
        expect(u2.alert == AlertKind.OverdraftActive);

        // 5. Usage #3 ($0.30 = 300,000 u$): balance drops from -200,000 -> -500,000 u$ (available == 0)
        //    => Triggers AlertKind.CreditExhausted!
        const u3 = billing.recordUsage(
            tenant,
            "idem-alert-u3",
            TokenUsageInput {
                model_id: "claude-sonnet-4",
                agent_id: "analyst-agent",
                input_tokens: 100_000,
                cached_input_tokens: 0,
                output_tokens: 0,
                reasoning_tokens: 0,
            },
            t0_ms + 3_000,
            "Batch analysis #3",
        )?;
        expect_eq(u3.cost.total_cost_micro_usd, 300_000);
        expect_eq(u3.balance_after_micro_usd, -500_000);
        expect_eq(u3.available_after_micro_usd, 0);
        expect(u3.alert == AlertKind.CreditExhausted);

        // Subsequent charge must be rejected with InsufficientBalance
        let exhausted_blocked = false;
        * = billing.recordUsage(
            tenant,
            "idem-alert-u4-blocked",
            TokenUsageInput {
                model_id: "claude-sonnet-4",
                agent_id: "analyst-agent",
                input_tokens: 10_000,
            },
            t0_ms + 3_500,
            "Blocked over-limit call",
        ) catch |e| {
            if (e == BillingError.InsufficientBalance) exhausted_blocked = true;
        };
        expect(exhausted_blocked);

        // 6. Enqueue all 3 billing alert webhooks & verify HMAC-SHA256 delivery
        const alerts_arr: [3]AlertKind = [u1.alert, u2.alert, u3.alert];
        let ai: usize = 0;
        while (ai < 3) {
            let pbuf: [256]u8 = undefined;
            const payload = std.fmt.bufPrint(
                &pbuf,
                "{{\"tenant\":\"{s}\",\"alert\":\"{s}\",\"seq\":{d}}}",
                .{ tenant, alerts_arr[ai].label(), ai + 1 },
            ) catch unreachable;

            const fanned = whk.enqueueEvent(
                tenant,
                "billing.alert.threshold",
                payload,
                t0_ms + 4_000 + ((ai as u64) * 100),
            )?;
            expect_eq(fanned, 1 as usize);

            // Seal immutable SHA-256 financial audit record (auto-redacts leaked secret)
            let abuf: [256]u8 = undefined;
            const audit_summary = if (ai == 2)
                (std.fmt.bufPrint(
                    &abuf,
                    "Billing alert {s} dispatched; auth token {s} must be redacted",
                    .{ alerts_arr[ai].label(), leaked_api_key },
                ) catch unreachable)
            else
                (std.fmt.bufPrint(
                    &abuf,
                    "Billing alert {s} dispatched for tenant {s}",
                    .{ alerts_arr[ai].label(), tenant },
                ) catch unreachable);

            * = aud.recordEvent(tenant, AuditEventInput {
                ts_ms: t0_i64 + 4_000 + ((ai as i64) * 100),
                category: AuditCategory.BudgetEvent,
                actor_id: "billing-ledger-hub",
                action: "billing.alert",
                summary: audit_summary,
            })?;
            ai += 1;
        }

        // Claim & verify HMAC-SHA256 signatures for all 3 webhook deliveries
        let batch = whk.claimDueDeliveries(alloc, t0_ms + 5_000, 10)?;
        defer batch.deinit();
        expect_eq(batch.len(), 3 as usize);

        let di: usize = 0;
        while (di < batch.len()) {
            const d = &batch.items.items[di];
            verifyWebhookSignature(
                webhook_secret,
                d.payload,
                d.signature_header,
                ((t0_ms + 5_000) / 1000) + 2,
                300,
            )?;
            whk.recordDeliverySuccess(d.delivery_id, t0_ms + 5_100)?;
            di += 1;
        }
        const whk_stats = whk.getTenantStats(tenant);
        expect_eq(whk_stats.pending_deliveries, 0 as usize);
        expect_eq(whk_stats.in_flight_deliveries, 0 as usize);
        expect_eq(whk_stats.dead_letter_count, 0 as usize);
        const ep_snap = whk.getEndpointSnapshot(tenant, "ep-billing-ops")?;
        expect_eq(ep_snap.total_succeeded, 3 as u64);

        // 7. Partial refund ($0.20 = 200,000 u$) against Usage #3 ($0.30 = 300,000 u$)
        //    + guard against RefundExceedsOriginal
        const ref_rec = billing.refund(
            tenant,
            "idem-refund-partial-1",
            u3.seq,
            200_000,
            t0_ms + 6_000,
            "Partial SLA credit refund for interrupted turn",
        )?;
        expect(!ref_rec.idempotent_replay);
        expect_eq(ref_rec.credit_micro_usd, 200_000);
        expect_eq(ref_rec.balance_after_micro_usd, -300_000);
        expect_eq(ref_rec.available_after_micro_usd, 200_000);
        expect(ref_rec.alert == AlertKind.OverdraftActive);

        // Trying to refund another $0.15 (total $0.35 > original $0.30) must fail
        let over_refund_blocked = false;
        * = billing.refund(
            tenant,
            "idem-refund-over-2",
            u3.seq,
            150_000,
            t0_ms + 6_100,
            "Over-refund attempt",
        ) catch |e| {
            if (e == BillingError.RefundExceedsOriginal) over_refund_blocked = true;
        };
        expect(over_refund_blocked);

        * = aud.recordEvent(tenant, AuditEventInput {
            ts_ms: t0_i64 + 6_200,
            category: AuditCategory.BudgetEvent,
            actor_id: "billing-ledger-hub",
            action: "billing.refund",
            summary: "Partial refund 200000 u$ applied; over-refund guard enforced",
        })?;

        // 8. Verify both BillingLedgerHub FNV-1a64 chain and AuditTrailHub SHA-256 chain + redaction
        const blg_chain = billing.verifyTenantLedgerChain(tenant)?;
        expect(blg_chain.valid);
        expect(blg_chain.balance_invariant_ok);
        expect(blg_chain.held_invariant_ok);
        expect(blg_chain.checked_entries >= 4);

        const aud_chain = aud.verifyTenantChain(tenant)?;
        expect(aud_chain.ok);
        expect_eq(aud_chain.verified_events, 4 as usize);

        const aud_ndjson = aud.exportNdjson(alloc, tenant, AuditQuery {})?;
        defer alloc.free(aud_ndjson);
        expect(!containsSubstr(aud_ndjson, leaked_api_key));
        expect(containsSubstr(aud_ndjson, REDACTED_MARKER));
    }

    expect(gpa.deinit() == .ok);
});

// ============================================================================
// Scenario 3:
// Multi-Tenant "BLG1" + "QTA1" + "RSH1" + "AUD1" Zstd Archives via TieredMemoryPool ("AMS1")
// -> Cross-Tenant Isolation -> Cold Wakeup Restore & Single-Bit Tamper Detection
// ============================================================================
test("Scenario 3: BLG1 + QTA1 + RSH1 + AUD1 via AMS1 Cold Hibernation -> Restore & Single-Bit Tamper Detection", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const tenant_a = "tenant-hib-alpha";
        const tenant_b = "tenant-hib-beta";
        const t0_ms: u64 = 1_772_000_000_000;
        const t0_i64: i64 = 1_772_000_000_000;

        let cold_frames: ColdFrameBatch = undefined;
        let pre_blg_balance_a: i64 = 0;
        let pre_blg_head_a: u64 = 0;
        let pre_blg_entries_a: usize = 0;
        let pre_blg_balance_b: i64 = 0;
        let pre_aud_head_a: [32]u8 = undefined;
        let pre_aud_events_a: usize = 0;
        let blg_raw_bytes: usize = 0;
        let blg_frame_bytes: usize = 0;

        // --------------------------------------------------------------------
        // Phase A: Populate all 4 stateful hubs, export "BLG1"+"QTA1"+"RSH1"+"AUD1"
        //          Zstd archives, drive Hot -> Warm -> Cold ("AMS1") in TieredMemoryPool
        // --------------------------------------------------------------------
        {
            let blg_a = BillingLedgerHub.init(alloc);
            defer blg_a.deinit();
            blg_a.registerDefaultPresets()?;

            let qta_a = TenantQuotaHub.init(alloc);
            defer qta_a.deinit();

            let rsh_a = RateShieldHub.init(alloc);
            defer rsh_a.deinit();

            let aud_a = AuditTrailHub.init(alloc);
            defer aud_a.deinit();

            // Create two tenants in BillingLedgerHub and generate realistic ledger history
            blg_a.createTenant(TenantAccountConfig {
                tenant_id: tenant_a,
                initial_balance_micro_usd: 20 * MICRO_USD_PER_USD,
                credit_limit_micro_usd: 2 * MICRO_USD_PER_USD,
                rate_bps: 9_500,
                low_balance_threshold_micro_usd: 1 * MICRO_USD_PER_USD,
                created_at_ms: t0_ms,
            })?;
            blg_a.createTenant(TenantAccountConfig {
                tenant_id: tenant_b,
                initial_balance_micro_usd: 10 * MICRO_USD_PER_USD,
                credit_limit_micro_usd: 0,
                rate_bps: BPS_BASE,
                low_balance_threshold_micro_usd: 500_000,
                created_at_ms: t0_ms,
            })?;

            let bi: usize = 0;
            while (bi < 12) {
                let kbuf_a: [48]u8 = undefined;
                let kbuf_b: [48]u8 = undefined;
                const key_a = std.fmt.bufPrint(&kbuf_a, "idem-hib-a-{d:0>2}", .{bi}) catch unreachable;
                const key_b = std.fmt.bufPrint(&kbuf_b, "idem-hib-b-{d:0>2}", .{bi}) catch unreachable;

                * = blg_a.recordUsage(
                    tenant_a,
                    key_a,
                    TokenUsageInput {
                        model_id: "claude-sonnet-4",
                        agent_id: "coding-agent",
                        input_tokens: 40_000,
                        cached_input_tokens: 160_000,
                        output_tokens: 8_000,
                        reasoning_tokens: 2_000,
                    },
                    t0_ms + 1_000 + ((bi as u64) * 500),
                    "Hibernation workload alpha",
                )?;
                * = blg_a.recordUsage(
                    tenant_b,
                    key_b,
                    TokenUsageInput {
                        model_id: "gpt-4.1",
                        agent_id: "ops-agent",
                        input_tokens: 80_000,
                        cached_input_tokens: 40_000,
                        output_tokens: 10_000,
                    },
                    t0_ms + 1_100 + ((bi as u64) * 500),
                    "Hibernation workload beta",
                )?;
                bi += 1;
            }

            const snap_a = blg_a.getTenantSnapshot(tenant_a)?;
            const snap_b = blg_a.getTenantSnapshot(tenant_b)?;
            pre_blg_balance_a = snap_a.balance_micro_usd;
            pre_blg_head_a = snap_a.chain_head_hash;
            pre_blg_entries_a = snap_a.entry_count;
            pre_blg_balance_b = snap_b.balance_micro_usd;

            // Populate TenantQuotaHub
            qta_a.registerTenant(tenant_a, TenantTier.Enterprise, QuotaLimits {
                max_concurrent_runs: 16,
                lease_ttl_ms: 30_000,
                max_rpm: 300,
                max_memory_bytes: 512 * 1024 * 1024,
                max_storage_bytes: 1024 * 1024 * 1024,
                max_daily_cost_micros: 50_000_000,
            })?;
            const ql = qta_a.acquireRunLease(tenant_a, t0_ms + 200, LeaseAcquireOptions {})?;
            * = qta_a.recordCost(tenant_a, 123_456, t0_ms + 300)?;
            qta_a.releaseRunLease(ql.lease_id)?;

            // Populate RateShieldHub
            rsh_a.registerKey(KeyPoolConfig {
                key_id: "anth-hib-key-1",
                provider: PROVIDER_ANTHROPIC,
                owner_tenant_id: tenant_a,
                weight: 100,
                rpm_limit: 120,
                tpm_limit: 500_000,
                initial_concurrency: 8,
                min_concurrency: 2,
                max_concurrency: 32,
            }, t0_ms)?;
            rsh_a.registerTenantLimit(TenantLimitConfig {
                tenant_id: tenant_a,
                provider: PROVIDER_ANTHROPIC,
                rpm_limit: 120,
                tpm_limit: 500_000,
                allow_shared_fallback: true,
            }, t0_ms)?;
            const rg = rsh_a.acquire(AcquireRequest {
                tenant_id: tenant_a,
                provider: PROVIDER_ANTHROPIC,
                estimated_tokens: 10_000,
                now_ms: t0_ms + 400,
                prefer_byok: true,
            })?;
            * = rsh_a.reconcile(rg.lease_id, 8_000, 200, 320, RateLimitHeaders {}, t0_ms + 720)?;

            // Populate AuditTrailHub
            let ai: usize = 0;
            while (ai < 6) {
                let sbuf: [160]u8 = undefined;
                const sum = std.fmt.bufPrint(
                    &sbuf,
                    "Commercial billing checkpoint #{d} sealed for {s}",
                    .{ ai, tenant_a },
                ) catch unreachable;
                * = aud_a.recordEvent(tenant_a, AuditEventInput {
                    ts_ms: t0_i64 + ((ai as i64) * 100),
                    category: AuditCategory.BudgetEvent,
                    actor_id: "billing-ledger-hub",
                    action: "billing.checkpoint",
                    summary: sum,
                })?;
                ai += 1;
            }
            const aud_ver_a = aud_a.verifyTenantChain(tenant_a)?;
            expect(aud_ver_a.ok);
            pre_aud_head_a = aud_ver_a.head_hash;
            pre_aud_events_a = aud_ver_a.verified_events;

            // Export all 4 Zstd archives: "BLG1", "QTA1", "RSH1", "AUD1"
            const blg_archive = blg_a.exportArchive(alloc)?;
            defer alloc.free(blg_archive);
            expect(std.mem.eql(u8, blg_archive[0..4], BLG_MAGIC));
            const blg_hdr = inspectBlgArchiveHeader(blg_archive)?;
            blg_raw_bytes = blg_hdr.raw_size as usize;
            blg_frame_bytes = blg_archive.len;
            expect(blg_hdr.compressed_size < blg_hdr.raw_size);
            expect_eq(blg_hdr.tenant_count, 2 as u16);

            const qta_archive = qta_a.exportArchive(alloc)?;
            defer alloc.free(qta_archive);
            expect(std.mem.eql(u8, qta_archive[0..4], QTA_MAGIC));
            * = inspectQtaArchiveHeader(qta_archive)?;

            const rsh_archive = rsh_a.exportArchive(alloc)?;
            defer alloc.free(rsh_archive);
            expect(std.mem.eql(u8, rsh_archive[0..4], RSH_MAGIC));
            * = inspectRshArchiveHeader(rsh_archive)?;

            let aud_arch: AuditArchive = aud_a.exportArchive(alloc, tenant_a)?;
            defer aud_arch.deinit(alloc);
            expect(std.mem.eql(u8, aud_arch.bytes[0..4], AUD_MAGIC));
            * = inspectAudArchiveHeader(aud_arch.bytes)?;

            // Store all 4 archives into TieredMemoryPool -> Hot -> Warm -> Cold ("AMS1")
            let pool_a = TieredMemoryPool.initWithConfig(alloc, PoolConfig {
                hot_budget_bytes: 512 * 1024,
                warm_budget_bytes: 512 * 1024,
                hot_idle_ttl_ms: 1_000,
                warm_idle_ttl_ms: 5_000,
                zstd_level: 3,
                cold_zstd_level: 6,
            })?;
            defer pool_a.deinit();

            const t_put: i64 = 2_000_000;
            * = pool_a.put(tenant_a, "blg_archive", blg_archive, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_a, "qta_archive", qta_archive, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_a, "rsh_archive", rsh_archive, t_put, EntryPriority.Normal)?;
            * = pool_a.put(tenant_a, "aud_archive", aud_arch.bytes, t_put, EntryPriority.Normal)?;

            expect(pool_a.peekTier(tenant_a, "blg_archive").? == MemoryTier.Hot);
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
        // Phase B: Brand-new Instance B enforces cross-tenant isolation, restores
        //          all 4 archives losslessly & catches single-bit BLG1 tampering
        // --------------------------------------------------------------------
        {
            let pool_b = TieredMemoryPool.init(alloc);
            defer pool_b.deinit();

            // Cross-tenant cold hydration must be strictly rejected
            let cross_rejected = false;
            * = pool_b.hydrateColdFrameForTenant(
                alloc,
                tenant_b,
                cold_frames.frames.items[0].frame_bytes,
                2_100_000,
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
                    2_100_000 + ((hi as i64) * 10),
                )?;
                hsum.deinit(alloc);
                hi += 1;
            }

            let blg_get = pool_b.get(alloc, tenant_a, "blg_archive", 2_100_100)?;
            defer blg_get.deinit(alloc);
            let qta_get = pool_b.get(alloc, tenant_a, "qta_archive", 2_100_110)?;
            defer qta_get.deinit(alloc);
            let rsh_get = pool_b.get(alloc, tenant_a, "rsh_archive", 2_100_120)?;
            defer rsh_get.deinit(alloc);
            let aud_get = pool_b.get(alloc, tenant_a, "aud_archive", 2_100_130)?;
            defer aud_get.deinit(alloc);

            // 1. Single-bit tamper detection on hydrated "BLG1" frame -> BillingError.ChecksumMismatch
            let tampered_blg = alloc.dupe(u8, blg_get.payload) catch return error.OutOfMemory;
            defer alloc.free(tampered_blg);
            expect(tampered_blg.len > BLG_HEADER_SIZE);
            tampered_blg[BLG_HEADER_SIZE] ^= 0x01;

            let tamper_caught = false;
            * = inspectBlgArchiveHeader(tampered_blg) catch |e| {
                if (e == BillingError.ChecksumMismatch) tamper_caught = true;
            };
            expect(tamper_caught);

            // 2. Lossless restore of "BLG1" into brand-new BillingLedgerHub
            let blg_b = BillingLedgerHub.init(alloc);
            defer blg_b.deinit();
            const blg_rep = blg_b.importArchive(blg_get.payload)?;
            expect_eq(blg_rep.tenants_restored, 2 as usize);
            expect(blg_rep.entries_restored >= 24);

            const snap_a2 = blg_b.getTenantSnapshot(tenant_a)?;
            const snap_b2 = blg_b.getTenantSnapshot(tenant_b)?;
            expect_eq(snap_a2.balance_micro_usd, pre_blg_balance_a);
            expect_eq(snap_a2.chain_head_hash, pre_blg_head_a);
            expect_eq(snap_a2.entry_count, pre_blg_entries_a);
            expect_eq(snap_b2.balance_micro_usd, pre_blg_balance_b);

            const chain_a2 = blg_b.verifyTenantLedgerChain(tenant_a)?;
            expect(chain_a2.valid);
            expect(chain_a2.balance_invariant_ok);
            expect(chain_a2.held_invariant_ok);
            const chain_b2 = blg_b.verifyTenantLedgerChain(tenant_b)?;
            expect(chain_b2.valid);

            // 3. Restore "QTA1", "RSH1", "AUD1" into fresh hubs and verify exact state parity
            let qta_b = TenantQuotaHub.init(alloc);
            defer qta_b.deinit();
            const qta_rep = qta_b.importArchive(qta_get.payload)?;
            expect_eq(qta_rep.tenants_restored, 1 as usize);
            const q_snap = qta_b.getTenantSnapshot(tenant_a, t0_ms + 1_000)?;
            expect_eq(q_snap.daily_cost_micros, 123_456 as u64);

            let rsh_b = RateShieldHub.init(alloc);
            defer rsh_b.deinit();
            const rsh_rep = rsh_b.importArchive(rsh_get.payload)?;
            expect_eq(rsh_rep.keys_restored, 1 as usize);
            expect_eq(rsh_rep.tenant_limits_restored, 1 as usize);

            let aud_b = AuditTrailHub.init(alloc);
            defer aud_b.deinit();
            const aud_ver_b = aud_b.importArchive(tenant_a, aud_get.payload, true)?;
            expect(aud_ver_b.ok);
            expect_eq(aud_ver_b.verified_events, pre_aud_events_a);
            expect(hashEql(aud_ver_b.head_hash, pre_aud_head_a));

            expect(blg_raw_bytes > blg_frame_bytes);
        }
    }

    expect(gpa.deinit() == .ok);
});
