# `@agent/billing`

Pure-CP, zero-FFI multi-tenant AI Agent **micro-USD integer double-entry billing ledger**, token/tool metering, Prompt Cache savings & tenant basis-point pricing catalog, pre-authorization Hold/Capture/Release engine, Markdown/JSON invoicing, and RFC 8878 Zstd (`"BLG1"`) tamper-evident archive.

## Key Capabilities

1. **Exact 64-Bit Micro-USD Integer Metering (`PricingCatalog` & `calculateUsageCostMicroUsd`)**
   - Uses signed 64-bit integer micro-USD (`i64`, `$1.00 = 1,000,000 u$`) with `i128` intermediate math and deterministic half-up rounding — zero floating-point drift, zero 64-bit overflow.
   - Separately prices `input_tokens`, `cached_input_tokens` (e.g., 90% Prompt Cache discount), `output_tokens`, `reasoning_tokens`, and per-call / per-KB tool usage.
   - Computes exact Prompt Cache savings (`cache_savings_micro_usd`) and applies per-tenant basis-point multipliers (`rate_bps`, `10_000 = 100%`, e.g., `8_500` for 15% enterprise discount or `11_000` for 10% reseller markup).
   - Ships with built-in model/tool presets (`claude-sonnet-4`, `gemini-2.5-pro`, `gpt-4.1`, `deepseek-r1`, `web_search`, `code_sandbox`, `browser_render`).

2. **Multi-Tenant Double-Entry Prepaid Ledger (`BillingLedgerHub`)**
   - Strict tenant isolation with prepaid balance, credit overdraft limit (`credit_limit_micro_usd`), active hold balance, and low-balance / overdraft / credit-exhausted alerts (`AlertKind`).
   - Full double-entry lifecycle: `TopUp`, `Hold`, `Capture`, `Release`, `UsageCharge`, `Refund`, and `Adjustment`.
   - Built-in idempotency key deduplication (`idempotency_key`) prevents double-crediting or double-charging on retries, and rejects conflicting replays with `BillingError.IdempotencyConflict`.
   - Anti-overselling pre-authorization (`holdEstimate` → `settleHold` / `releaseHold` / `reclaimExpiredHolds`) automatically releases unused hold amounts or atomically captures overages.
   - Tamper-evident FNV-1a64 hash chain across every tenant's ledger entries (`verifyTenantLedgerChain`) verifying both cryptographic linkage and double-entry balance/hold invariants.

3. **Period Statements & Invoice Rendering (`BillingStatement`, `renderInvoiceMarkdown`, `exportInvoiceJson`)**
   - Aggregates any `[period_start_ms, period_end_ms]` window per tenant: opening/closing balances, top-ups, gross charges, refunds, net spend, Prompt Cache savings, and breakdowns by model and by agent.
   - Exports formatted Markdown statements (`$X.XXXXXX`) and RFC 8259 escaped JSON invoices (`cap.billing.invoice.v1`).

4. **RFC 8878 Zstd (`"BLG1"`) Tamper-Evident Ledger Archive**
   - 36-byte dual FNV-1a64 self-verifying `"BLG1"` frame compressed via `cap:pack`.
   - Supports full-hub (`exportArchive`) and single-tenant (`exportTenantArchive`) export, zero-allocation header inspection (`inspectArchiveHeader`), single-bit tamper detection (`ChecksumMismatch`), and atomic cross-instance cold restore (`importArchive`).

5. **Deterministic RAII & Zero Leaks**
   - Explicit `std.mem.Allocator` with idempotent `~init()` / `deinit()` across `PricingCatalog`, `BillingLedgerHub`, and `BillingStatement`, verified at **0 bytes leaked** under `std.heap.DebugAllocator(.{})`.

6. **Zero-Allocation 64-Node Hierarchical Budget Tree & Cost Ledger (`src/budgetTree.cp`)**
   - `AgentBudgetTree` (`BudgetTreeLimits`, `BudgetTreeNode` / `BudgetNode`, `BudgetSpawnResult`, `BudgetSpendResult`, `BudgetTreeStats`, `BudgetAllocationMode`, `BudgetExceededDimension`): 64-node parent/child sub-agent budget tree with cascading stop-loss.
   - `CostLedger` (`ModelRateCard`, `UsageEvent`, `AgentCostSummary`, `TopSpender`, `computeUsageCostMicroUsd`, `computeCacheSavingsMicroUsd`, `topSpenders`): zero-heap micro-USD usage & prompt-cache savings tracker.

## Quick Start

```cp
const std = @import("std");
import {
    BPS_BASE,
    BillingLedgerHub,
    TenantAccountConfig,
    TokenUsageInput,
    renderInvoiceMarkdown,
    exportInvoiceJson,
} from "@agent/billing";

pub fn main(): void! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    defer _ = gpa.deinit();
    const alloc = gpa.allocator();

    let hub = BillingLedgerHub.init(alloc);
    defer hub.deinit();
    hub.registerDefaultPresets()?;

    hub.createTenant(TenantAccountConfig {
        tenant_id: "acme-corp",
        initial_balance_micro_usd: 10_000_000, // $10.00
        credit_limit_micro_usd: 1_000_000,     // $1.00 overdraft
        rate_bps: 8_500,                       // 15% enterprise discount
        low_balance_threshold_micro_usd: 500_000,
        created_at_ms: 1_000,
    })?;

    // 1. Pre-authorize estimated cost before invoking an LLM
    const hold = hub.holdEstimate(
        "acme-corp",
        "hold-001",
        "idem-hold-001",
        "coder-agent",
        "claude-sonnet-4",
        500_000, // $0.50 estimated
        2_000,
        30_000,
    )?;

    // 2. Settle exact token & tool usage (auto-releases unused hold)
    const settlement = hub.settleHold(
        "acme-corp",
        "hold-001",
        "idem-settle-001",
        TokenUsageInput {
            model_id: "claude-sonnet-4",
            agent_id: "coder-agent",
            input_tokens: 40_000,
            cached_input_tokens: 200_000,
            output_tokens: 8_000,
            reasoning_tokens: 2_000,
            tool_name: "code_sandbox",
            tool_calls: 2,
            tool_payload_kb: 10,
        },
        2_500,
        "Turn 1 completion",
    )?;

    // 3. Verify FNV-1a64 ledger chain integrity
    const chain = hub.verifyTenantLedgerChain("acme-corp")?;
    if (!chain.valid) return error.ChainBroken;

    // 4. Generate billing statement & Markdown / JSON invoices
    let stmt = hub.generateStatement(alloc, "acme-corp", 1_000, 3_000, 3_100)?;
    defer stmt.deinit();

    const md = renderInvoiceMarkdown(alloc, stmt)?;
    defer alloc.free(md);

    const json = exportInvoiceJson(alloc, stmt)?;
    defer alloc.free(json);

    // 5. Export tamper-evident RFC 8878 Zstd ("BLG1") cold archive
    const archive = hub.exportArchive(alloc)?;
    defer alloc.free(archive);
}
```

## Testing

```bash
cap test -m cap/test/testCapAgentBillingLedger.cp
```
