// Type definitions for CP

import { OwnedBytes, ManagedVec } from "cap:col";
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error BillingError { OutOfMemory, InvalidConfig, EmptyTenantId, EmptyModelId, EmptyAgentId, EmptyToolName, EmptyIdempotencyKey, EmptyHoldId, TenantAlreadyExists, TenantNotFound, TenantSuspended, TenantCapacityExceeded, EntryCapacityExceeded, HoldCapacityExceeded, ModelPriceNotFound, ToolPriceNotFound, InvalidAmount, InvalidRateBps, ArithmeticOverflow, InsufficientBalance, HoldAlreadyExists, HoldNotFound, HoldAlreadyFinalized, HoldExpired, IdempotencyConflict, LedgerEntryNotFound, RefundNotAllowed, RefundExceedsOriginal, InvalidTimeWindow, ChainIntegrityFailed, InvalidZstdLevel, CompressionFailed, DecompressionFailed, InvalidArchive, UnsupportedArchiveVersion, ChecksumMismatch }

export enum LedgerEntryKind {
    TopUp,
    Hold,
    Capture,
    Release,
    UsageCharge,
    Refund,
    Adjustment
}

export enum AccountStatus {
    Active,
    Suspended,
    Closed
}

export enum HoldStatus {
    Active,
    Captured,
    Released,
    Expired
}

export enum AlertKind {
    None,
    LowBalance,
    OverdraftActive,
    CreditExhausted
}

export class BillingLedgerConfig {
    max_tenants: usize,
    max_entries_per_tenant: usize,
    max_holds_per_tenant: usize,
    max_archive_bytes: usize,
    zstd_level: i32,
}

export class ModelPriceInput {
    model_id: &[]u8,
    input_per_1m_micro_usd: i64,
    cached_input_per_1m_micro_usd: i64,
    output_per_1m_micro_usd: i64,
    reasoning_per_1m_micro_usd: i64,
    effective_from_ms: u64,
}

export class ModelPrice {
    model_id: []u8,
    input_per_1m_micro_usd: i64,
    cached_input_per_1m_micro_usd: i64,
    output_per_1m_micro_usd: i64,
    reasoning_per_1m_micro_usd: i64,
    effective_from_ms: u64,
}

export class ToolPriceInput {
    tool_name: &[]u8,
    per_call_micro_usd: i64,
    per_kb_micro_usd: i64,
}

export class ToolPrice {
    tool_name: []u8,
    per_call_micro_usd: i64,
    per_kb_micro_usd: i64,
}

export class TokenUsageInput {
    model_id: &[]u8,
    agent_id: &[]u8,
    input_tokens: u64,
    cached_input_tokens: u64,
    output_tokens: u64,
    reasoning_tokens: u64,
    tool_name: &[]u8,
    tool_calls: u64,
    tool_payload_kb: u64,
}

export class UsageCostBreakdown {
    input_cost_micro_usd: i64,
    cached_input_cost_micro_usd: i64,
    cache_savings_micro_usd: i64,
    output_cost_micro_usd: i64,
    reasoning_cost_micro_usd: i64,
    tool_cost_micro_usd: i64,
    subtotal_micro_usd: i64,
    discount_or_markup_micro_usd: i64,
    total_cost_micro_usd: i64,
    rate_bps: i64,
}

export class TenantAccountConfig {
    tenant_id: &[]u8,
    initial_balance_micro_usd: i64,
    credit_limit_micro_usd: i64,
    rate_bps: i64,
    low_balance_threshold_micro_usd: i64,
    created_at_ms: u64,
}

export class TenantAccountSnapshot {
    status: AccountStatus,
    balance_micro_usd: i64,
    held_micro_usd: i64,
    available_micro_usd: i64,
    credit_limit_micro_usd: i64,
    rate_bps: i64,
    low_balance_threshold_micro_usd: i64,
    alert: AlertKind,
    entry_count: usize,
    active_hold_count: usize,
    total_topup_micro_usd: i64,
    total_spent_micro_usd: i64,
    total_refunded_micro_usd: i64,
    total_cache_savings_micro_usd: i64,
    chain_head_hash: u64,
}

export class LedgerEntry {
    seq: u64,
    kind: LedgerEntryKind,
    timestamp_ms: u64,
    idempotency_key: []u8,
    hold_id: []u8,
    ref_seq: u64,
    agent_id: []u8,
    model_id: []u8,
    tool_name: []u8,
    memo: []u8,
    debit_micro_usd: i64,
    credit_micro_usd: i64,
    balance_after_micro_usd: i64,
    held_after_micro_usd: i64,
    input_tokens: u64,
    cached_input_tokens: u64,
    output_tokens: u64,
    reasoning_tokens: u64,
    tool_calls: u64,
    cache_savings_micro_usd: i64,
    prev_hash: u64,
    entry_hash: u64,
}

export class HoldRecord {
    hold_id: []u8,
    agent_id: []u8,
    model_id: []u8,
    estimated_micro_usd: i64,
    settled_micro_usd: i64,
    created_at_ms: u64,
    expires_at_ms: u64,
    settled_at_ms: u64,
    status: HoldStatus,
    hold_entry_seq: u64,
    settle_entry_seq: u64,
}

export class LedgerReceipt {
    seq: u64,
    kind: LedgerEntryKind,
    idempotent_replay: bool,
    debit_micro_usd: i64,
    credit_micro_usd: i64,
    balance_after_micro_usd: i64,
    held_after_micro_usd: i64,
    available_after_micro_usd: i64,
    alert: AlertKind,
    entry_hash: u64,
}

export class HoldReceipt {
    seq: u64,
    idempotent_replay: bool,
    estimated_micro_usd: i64,
    balance_after_micro_usd: i64,
    held_after_micro_usd: i64,
    available_after_micro_usd: i64,
    alert: AlertKind,
    entry_hash: u64,
}

export class SettlementReceipt {
    capture_seq: u64,
    release_seq: u64,
    idempotent_replay: bool,
    estimated_micro_usd: i64,
    actual_cost_micro_usd: i64,
    released_excess_micro_usd: i64,
    extra_captured_micro_usd: i64,
    cache_savings_micro_usd: i64,
    balance_after_micro_usd: i64,
    held_after_micro_usd: i64,
    available_after_micro_usd: i64,
    alert: AlertKind,
    entry_hash: u64,
}

export class UsageReceipt {
    seq: u64,
    idempotent_replay: bool,
    cost: UsageCostBreakdown,
    balance_after_micro_usd: i64,
    held_after_micro_usd: i64,
    available_after_micro_usd: i64,
    alert: AlertKind,
    entry_hash: u64,
}

export class ChainVerificationResult {
    valid: bool,
    checked_entries: usize,
    broken_seq: u64,
    expected_hash: u64,
    actual_hash: u64,
    balance_invariant_ok: bool,
    held_invariant_ok: bool,
}

export class ModelUsageSummary {
    model_id: []u8,
    request_count: u64,
    input_tokens: u64,
    cached_input_tokens: u64,
    output_tokens: u64,
    reasoning_tokens: u64,
    cost_micro_usd: i64,
    cache_savings_micro_usd: i64,
}

export class AgentUsageSummary {
    agent_id: []u8,
    request_count: u64,
    total_tokens: u64,
    tool_calls: u64,
    cost_micro_usd: i64,
    cache_savings_micro_usd: i64,
}

export class ArchiveHeader {
    version: u8,
    flags: u8,
    raw_size: u32,
    compressed_size: u32,
    tenant_count: u16,
    model_price_count: u16,
    raw_fnv1a64: u64,
    comp_fnv1a64: u64,
}

export class RestoreReport {
    tenants_restored: usize,
    entries_restored: usize,
    holds_restored: usize,
    model_prices_restored: usize,
    tool_prices_restored: usize,
    raw_bytes: usize,
    compressed_bytes: usize,
}

export fn fnv1a64(data: &[]u8): u64;
export fn fnvMixByte(h: u64, b: u8): u64;
export fn fnvMixU64(h: u64, v: u64): u64;
export fn fnvMixI64(h: u64, v: i64): u64;
export fn fnvMixSlice(h: u64, data: &[]u8): u64;
export fn dupSlice(alloc: std.mem.Allocator, src: &[]u8): ![]u8;
export fn freeSlice(alloc: std.mem.Allocator, s: []u8);
export fn mulDivRoundHalfUpI128(a: i128, b: i128, denom: i128): !i64;
export fn checkedAddI64(a: i64, b: i64): !i64;
export fn checkedSubI64(a: i64, b: i64): !i64;
export fn evaluateAlert(balance_micro_usd: i64, held_micro_usd: i64, credit_limit_micro_usd: i64, low_threshold: i64): AlertKind;
export fn computeEntryHash(tenant_id: &[]u8, prev_hash: u64, seq: u64, kind: LedgerEntryKind, timestamp_ms: u64, idempotency_key: &[]u8, hold_id: &[]u8, ref_seq: u64, agent_id: &[]u8, model_id: &[]u8, tool_name: &[]u8, memo: &[]u8, debit_micro_usd: i64, credit_micro_usd: i64, balance_after_micro_usd: i64, held_after_micro_usd: i64, input_tokens: u64, cached_input_tokens: u64, output_tokens: u64, reasoning_tokens: u64, tool_calls: u64, cache_savings_micro_usd: i64): u64;
export fn freeEntry(alloc: std.mem.Allocator, e: LedgerEntry);
export fn freeHold(alloc: std.mem.Allocator, h: HoldRecord);
export fn writeU8(out: &mut OwnedBytes, v: u8): !void;
export fn writeU16LE(out: &mut OwnedBytes, v: u16): !void;
export fn writeU32LE(out: &mut OwnedBytes, v: u32): !void;
export fn writeU64LE(out: &mut OwnedBytes, v: u64): !void;
export fn writeI64LE(out: &mut OwnedBytes, v: i64): !void;
export fn writeBytes(out: &mut OwnedBytes, data: &[]u8): !void;
export class BinReader {
    data: &[]u8,
    pos: usize,
    fn readU8(_: auto): !u8;
    fn readU16LE(_: auto): !u16;
    fn readU32LE(_: auto): !u32;
    fn readU64LE(_: auto): !u64;
    fn readI64LE(_: auto): !i64;
    fn readSlice(_: auto): !&[]u8;
}

export fn appendStr(out: &mut OwnedBytes, s: &[]u8): !void;
export fn appendU64(out: &mut OwnedBytes, v: u64): !void;
export fn appendI64(out: &mut OwnedBytes, v: i64): !void;
export fn formatMicroUsd(alloc: std.mem.Allocator, micro_usd: i64): ![]u8;
export fn appendMicroUsdFormatted(out: &mut OwnedBytes, micro_usd: i64): !void;
export fn appendJsonEscaped(out: &mut OwnedBytes, s: &[]u8): !void;
export fn calculateUsageCostMicroUsd(price: ModelPriceInput, usage: TokenUsageInput, tool_price: ToolPriceInput?, rate_bps: i64): !UsageCostBreakdown;
export class PricingCatalog {
    alloc: std.mem.Allocator,
    released: bool,
    models: ManagedVec<ModelPrice>,
    tools: ManagedVec<ToolPrice>,
    fn init(alloc: std.mem.Allocator): PricingCatalog;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut PricingCatalog);
    fn clear(_: auto);
    fn modelCount(): usize;
    fn toolCount(): usize;
    fn upsertModelPrice(_: auto, input: ModelPriceInput): !void;
    fn upsertToolPrice(_: auto, input: ToolPriceInput): !void;
    fn getModelPrice(model_id: &[]u8): ModelPriceInput?;
    fn getToolPrice(tool_name: &[]u8): ToolPriceInput?;
    fn removeModelPrice(_: auto, model_id: &[]u8): bool;
    fn calculateCost(usage: TokenUsageInput, rate_bps: i64): !UsageCostBreakdown;
    fn registerDefaultPresets(_: auto): !void;
}

export class TenantAccount {
    tenant_id: []u8,
    status: AccountStatus,
    created_at_ms: u64,
    balance_micro_usd: i64,
    held_micro_usd: i64,
    credit_limit_micro_usd: i64,
    rate_bps: i64,
    low_balance_threshold_micro_usd: i64,
    total_topup_micro_usd: i64,
    total_spent_micro_usd: i64,
    total_refunded_micro_usd: i64,
    total_cache_savings_micro_usd: i64,
    chain_head_hash: u64,
    entries: ManagedVec<LedgerEntry>,
    holds: ManagedVec<HoldRecord>,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn availableMicroUsd(): !i64;
    fn activeHoldCount(): usize;
    fn findEntryByIdempotency(key: &[]u8): usize?;
    fn findEntryBySeq(seq: u64): usize?;
    fn findHoldIndex(hold_id: &[]u8): usize?;
    fn refundedSoFarForSeq(ref_seq: u64): i64;
    fn appendEntry(_: auto, alloc: std.mem.Allocator, max_entries: usize, kind: LedgerEntryKind, timestamp_ms: u64, idempotency_key: &[]u8, hold_id: &[]u8, ref_seq: u64, agent_id: &[]u8, model_id: &[]u8, tool_name: &[]u8, memo: &[]u8, debit_micro_usd: i64, credit_micro_usd: i64, input_tokens: u64, cached_input_tokens: u64, output_tokens: u64, reasoning_tokens: u64, tool_calls: u64, cache_savings_micro_usd: i64): !LedgerEntry;
    fn verifyChain(): ChainVerificationResult;
}

export class BillingStatement {
    alloc: std.mem.Allocator,
    released: bool,
    tenant_id: []u8,
    period_start_ms: u64,
    period_end_ms: u64,
    generated_at_ms: u64,
    opening_balance_micro_usd: i64,
    closing_balance_micro_usd: i64,
    closing_held_micro_usd: i64,
    total_topup_micro_usd: i64,
    total_charge_micro_usd: i64,
    total_refund_micro_usd: i64,
    total_adjustment_micro_usd: i64,
    net_spend_micro_usd: i64,
    total_input_tokens: u64,
    total_cached_input_tokens: u64,
    total_output_tokens: u64,
    total_reasoning_tokens: u64,
    total_tool_calls: u64,
    total_cache_savings_micro_usd: i64,
    entry_count: usize,
    rate_bps: i64,
    alert: AlertKind,
    by_model: ManagedVec<ModelUsageSummary>,
    by_agent: ManagedVec<AgentUsageSummary>,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut BillingStatement);
    fn modelBreakdownCount(): usize;
    fn agentBreakdownCount(): usize;
    fn findModelSummary(model_id: &[]u8): ModelUsageSummary?;
    fn findAgentSummary(agent_id: &[]u8): AgentUsageSummary?;
}

export fn renderInvoiceMarkdown(out_alloc: std.mem.Allocator, stmt: BillingStatement): ![]u8;
export fn exportInvoiceJson(out_alloc: std.mem.Allocator, stmt: BillingStatement): ![]u8;
export fn inspectArchiveHeader(archive: &[]u8): !ArchiveHeader;
export class BillingLedgerHub {
    alloc: std.mem.Allocator,
    released: bool,
    config: BillingLedgerConfig,
    catalog: PricingCatalog,
    tenants: ManagedVec<TenantAccount>,
    fn init(alloc: std.mem.Allocator): BillingLedgerHub;
    fn initWithConfig(alloc: std.mem.Allocator, cfg: BillingLedgerConfig): !BillingLedgerHub;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut BillingLedgerHub);
    fn tenantCount(): usize;
    fn modelPriceCount(): usize;
    fn toolPriceCount(): usize;
    fn registerDefaultPresets(_: auto): !void;
    fn upsertModelPrice(_: auto, input: ModelPriceInput): !void;
    fn upsertToolPrice(_: auto, input: ToolPriceInput): !void;
    fn getModelPrice(model_id: &[]u8): ModelPriceInput?;
    fn getToolPrice(tool_name: &[]u8): ToolPriceInput?;
    fn findTenantIndex(tenant_id: &[]u8): usize?;
    fn createTenant(_: auto, cfg: TenantAccountConfig): !void;
    fn updateTenantPolicy(_: auto, tenant_id: &[]u8, credit_limit_micro_usd: i64, rate_bps: i64, low_balance_threshold_micro_usd: i64, status: AccountStatus): !void;
    fn getTenantSnapshot(tenant_id: &[]u8): !TenantAccountSnapshot;
    fn topUp(_: auto, tenant_id: &[]u8, idempotency_key: &[]u8, amount_micro_usd: i64, timestamp_ms: u64, memo: &[]u8): !LedgerReceipt;
    fn adjustBalance(_: auto, tenant_id: &[]u8, idempotency_key: &[]u8, delta_micro_usd: i64, timestamp_ms: u64, memo: &[]u8): !LedgerReceipt;
    fn holdEstimate(_: auto, tenant_id: &[]u8, hold_id: &[]u8, idempotency_key: &[]u8, agent_id: &[]u8, model_id: &[]u8, estimated_micro_usd: i64, timestamp_ms: u64, ttl_ms: u64): !HoldReceipt;
    fn settleHold(_: auto, tenant_id: &[]u8, hold_id: &[]u8, idempotency_key: &[]u8, usage: TokenUsageInput, timestamp_ms: u64, memo: &[]u8): !SettlementReceipt;
    fn releaseHold(_: auto, tenant_id: &[]u8, hold_id: &[]u8, idempotency_key: &[]u8, timestamp_ms: u64, memo: &[]u8): !LedgerReceipt;
    fn reclaimExpiredHolds(_: auto, tenant_id: &[]u8, now_ms: u64): !usize;
    fn recordUsage(_: auto, tenant_id: &[]u8, idempotency_key: &[]u8, usage: TokenUsageInput, timestamp_ms: u64, memo: &[]u8): !UsageReceipt;
    fn refund(_: auto, tenant_id: &[]u8, idempotency_key: &[]u8, ref_seq: u64, amount_micro_usd: i64, timestamp_ms: u64, memo: &[]u8): !LedgerReceipt;
    fn verifyTenantLedgerChain(tenant_id: &[]u8): !ChainVerificationResult;
    fn generateStatement(out_alloc: std.mem.Allocator, tenant_id: &[]u8, period_start_ms: u64, period_end_ms: u64, generated_at_ms: u64): !BillingStatement;
    fn encodeRawPayload(out_alloc: std.mem.Allocator, filter_tenant: (&[]u8)?): !OwnedBytes;
    fn buildArchiveFrame(out_alloc: std.mem.Allocator, raw: &[]u8, tenant_count: u16, zstd_level: i32): ![]u8;
    fn exportArchive(out_alloc: std.mem.Allocator): ![]u8;
    fn exportArchiveWithLevel(out_alloc: std.mem.Allocator, zstd_level: i32): ![]u8;
    fn exportTenantArchive(out_alloc: std.mem.Allocator, tenant_id: &[]u8): ![]u8;
    fn exportTenantArchiveWithLevel(out_alloc: std.mem.Allocator, tenant_id: &[]u8, zstd_level: i32): ![]u8;
    fn importArchive(_: auto, archive: &[]u8): !RestoreReport;
}

export { BUDGET_TREE_MAX_NODES, BUDGET_TREE_NO_PARENT, BudgetNodeState, BudgetAllocationMode, BudgetExceededDimension, BudgetTreeStatus, BudgetTreeLimits, BudgetTreeNode, BudgetNode, BudgetSpawnResult, BudgetSpendResult, BudgetTreeStats, AgentBudgetTree, ModelRateCard, UsageEvent, AgentCostSummary, TopSpender, computeUsageCostMicroUsd, computeCacheSavingsMicroUsd, topSpenders, CostLedger } from "./budgetTree.cp";
