// @agent/billing — Pure-CP, zero-FFI multi-tenant AI Agent micro-USD
// integer double-entry billing ledger, token & tool metering, Prompt Cache discount
// pricing catalog, pre-authorization Hold/Capture/Release engine, Markdown/JSON
// invoicing, and RFC 8878 Zstd ("BLG1") tamper-evident ledger archive.
//
// Architecture:
//   1. Exact 64-bit Micro-USD Integer Metering (`PricingCatalog` & `calculateUsageCostMicroUsd`):
//      - All monetary values use signed 64-bit micro-USD (`i64`, $1.00 = 1,000,000 u$).
//      - Intermediate multiplications use `i128` with deterministic half-up rounding
//        to guarantee zero floating-point drift and zero 64-bit overflow.
//      - Distinguishes `input_tokens`, `cached_input_tokens` (e.g., 90% Prompt Cache
//        discount), `output_tokens`, `reasoning_tokens`, and per-call / per-KB tool fees.
//      - Applies per-tenant basis-point pricing multipliers (`rate_bps`, 10_000 = 100%).
//   2. Multi-Tenant Double-Entry Prepaid Ledger (`BillingLedgerHub`):
//      - Strict per-tenant isolation with prepaid balance, credit overdraft limit,
//        active pre-authorization holds, and low-balance / overdraft alert thresholds.
//      - Full double-entry lifecycle: `TopUp`, `Hold`, `Capture`, `Release`, `UsageCharge`,
//        `Refund`, and `Adjustment` with idempotency key deduplication (`idempotency_key`).
//      - Anti-overselling pre-authorization (`holdEstimate` -> `settleHold` / `releaseHold` /
//        `reclaimExpiredHolds`) with atomic under-spend refund and over-spend top-up capture.
//      - Tamper-evident FNV-1a64 hash chain across every tenant's ledger entries
//        (`verifyTenantLedgerChain`) verifying both cryptographic linkage and balance invariants.
//   3. Billing Period Statements & Invoice Rendering (`BillingStatement`,
//      `renderInvoiceMarkdown`, `exportInvoiceJson`):
//      - Aggregates any `[period_start_ms, period_end_ms]` window per tenant: opening/closing
//        balances, top-ups, charges, refunds, net spend, Prompt Cache savings, plus
//        per-model and per-agent breakdowns.
//      - Renders human-readable Markdown invoices (with exact `$X.XXXXXX` formatting)
//        and RFC 8259 compliant escaped JSON invoices.
//   4. RFC 8878 Zstd ("BLG1") Tamper-Evident Ledger Archive (`exportArchive`,
//      `exportTenantArchive`, `importArchive`, `inspectArchiveHeader`):
//      - 36-byte dual FNV-1a64 self-verifying `"BLG1"` frame compressed via `cap:pack`.
//      - Supports full-hub or single-tenant export, zero-allocation header inspection,
//        single-bit tamper detection (`ChecksumMismatch`), and lossless cross-instance restore.
//
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";

pub const BLG_MAGIC: []const u8 = "BLG1";
pub const BLG_VERSION: u8 = 1;
pub const BLG_HEADER_SIZE: usize = 36;
pub const BLG_FLAG_ZSTD: u8 = 1;

pub const MICRO_USD_PER_USD: i64 = 1_000_000;
pub const TOKENS_PER_MILLION: u64 = 1_000_000;
pub const BPS_BASE: i64 = 10_000;
pub const MAX_RATE_BPS: i64 = 100_000;

pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 32 * 1024 * 1024;
pub const DEFAULT_MAX_TENANTS: usize = 4_096;
pub const DEFAULT_MAX_ENTRIES_PER_TENANT: usize = 65_536;
pub const DEFAULT_MAX_HOLDS_PER_TENANT: usize = 4_096;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

pub err BillingError {
    OutOfMemory,
    InvalidConfig,
    EmptyTenantId,
    EmptyModelId,
    EmptyAgentId,
    EmptyToolName,
    EmptyIdempotencyKey,
    EmptyHoldId,
    TenantAlreadyExists,
    TenantNotFound,
    TenantSuspended,
    TenantCapacityExceeded,
    EntryCapacityExceeded,
    HoldCapacityExceeded,
    ModelPriceNotFound,
    ToolPriceNotFound,
    InvalidAmount,
    InvalidRateBps,
    ArithmeticOverflow,
    InsufficientBalance,
    HoldAlreadyExists,
    HoldNotFound,
    HoldAlreadyFinalized,
    HoldExpired,
    IdempotencyConflict,
    LedgerEntryNotFound,
    RefundNotAllowed,
    RefundExceedsOriginal,
    InvalidTimeWindow,
    ChainIntegrityFailed,
    InvalidZstdLevel,
    CompressionFailed,
    DecompressionFailed,
    InvalidArchive,
    UnsupportedArchiveVersion,
    ChecksumMismatch,
}

// ============================================================================
// 1. Public Enums, Configurations & Data Contracts
// ============================================================================

pub enum LedgerEntryKind {
    TopUp,
    Hold,
    Capture,
    Release,
    UsageCharge,
    Refund,
    Adjustment,

    pub fn toU8(): u8 {
        return switch (_) {
            .TopUp => 0,
            .Hold => 1,
            .Capture => 2,
            .Release => 3,
            .UsageCharge => 4,
            .Refund => 5,
            .Adjustment => 6,
        };
    }

    pub static fn fromU8(v: u8): LedgerEntryKind! {
        return switch (v) {
            0 => .TopUp,
            1 => .Hold,
            2 => .Capture,
            3 => .Release,
            4 => .UsageCharge,
            5 => .Refund,
            6 => .Adjustment,
            else => BillingError.InvalidArchive,
        };
    }

    pub fn label(): []const u8 {
        return switch (_) {
            .TopUp => "TOP_UP",
            .Hold => "HOLD",
            .Capture => "CAPTURE",
            .Release => "RELEASE",
            .UsageCharge => "USAGE_CHARGE",
            .Refund => "REFUND",
            .Adjustment => "ADJUSTMENT",
        };
    }
}

pub enum AccountStatus {
    Active,
    Suspended,
    Closed,

    pub fn toU8(): u8 {
        return switch (_) {
            .Active => 0,
            .Suspended => 1,
            .Closed => 2,
        };
    }

    pub static fn fromU8(v: u8): AccountStatus! {
        return switch (v) {
            0 => .Active,
            1 => .Suspended,
            2 => .Closed,
            else => BillingError.InvalidArchive,
        };
    }

    pub fn label(): []const u8 {
        return switch (_) {
            .Active => "ACTIVE",
            .Suspended => "SUSPENDED",
            .Closed => "CLOSED",
        };
    }
}

pub enum HoldStatus {
    Active,
    Captured,
    Released,
    Expired,

    pub fn toU8(): u8 {
        return switch (_) {
            .Active => 0,
            .Captured => 1,
            .Released => 2,
            .Expired => 3,
        };
    }

    pub static fn fromU8(v: u8): HoldStatus! {
        return switch (v) {
            0 => .Active,
            1 => .Captured,
            2 => .Released,
            3 => .Expired,
            else => BillingError.InvalidArchive,
        };
    }

    pub fn label(): []const u8 {
        return switch (_) {
            .Active => "ACTIVE",
            .Captured => "CAPTURED",
            .Released => "RELEASED",
            .Expired => "EXPIRED",
        };
    }
}

pub enum AlertKind {
    None,
    LowBalance,
    OverdraftActive,
    CreditExhausted,

    pub fn toU8(): u8 {
        return switch (_) {
            .None => 0,
            .LowBalance => 1,
            .OverdraftActive => 2,
            .CreditExhausted => 3,
        };
    }

    pub fn label(): []const u8 {
        return switch (_) {
            .None => "NONE",
            .LowBalance => "LOW_BALANCE",
            .OverdraftActive => "OVERDRAFT_ACTIVE",
            .CreditExhausted => "CREDIT_EXHAUSTED",
        };
    }
}

pub struct BillingLedgerConfig {
    max_tenants: usize = DEFAULT_MAX_TENANTS,
    max_entries_per_tenant: usize = DEFAULT_MAX_ENTRIES_PER_TENANT,
    max_holds_per_tenant: usize = DEFAULT_MAX_HOLDS_PER_TENANT,
    max_archive_bytes: usize = DEFAULT_MAX_ARCHIVE_BYTES,
    zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
}

pub struct ModelPriceInput {
    model_id: []const u8,
    input_per_1m_micro_usd: i64,
    cached_input_per_1m_micro_usd: i64,
    output_per_1m_micro_usd: i64,
    reasoning_per_1m_micro_usd: i64 = 0,
    effective_from_ms: u64 = 0,
}

pub struct ModelPrice {
    model_id: []u8,
    input_per_1m_micro_usd: i64,
    cached_input_per_1m_micro_usd: i64,
    output_per_1m_micro_usd: i64,
    reasoning_per_1m_micro_usd: i64,
    effective_from_ms: u64,
}

pub struct ToolPriceInput {
    tool_name: []const u8,
    per_call_micro_usd: i64,
    per_kb_micro_usd: i64 = 0,
}

pub struct ToolPrice {
    tool_name: []u8,
    per_call_micro_usd: i64,
    per_kb_micro_usd: i64,
}

pub struct TokenUsageInput {
    model_id: []const u8,
    agent_id: []const u8,
    input_tokens: u64 = 0,
    cached_input_tokens: u64 = 0,
    output_tokens: u64 = 0,
    reasoning_tokens: u64 = 0,
    tool_name: []const u8 = "",
    tool_calls: u64 = 0,
    tool_payload_kb: u64 = 0,
}

pub struct UsageCostBreakdown {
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

pub struct TenantAccountConfig {
    tenant_id: []const u8,
    initial_balance_micro_usd: i64 = 0,
    credit_limit_micro_usd: i64 = 0,
    rate_bps: i64 = BPS_BASE,
    low_balance_threshold_micro_usd: i64 = 0,
    created_at_ms: u64 = 0,
}

pub struct TenantAccountSnapshot {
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

pub struct LedgerEntry {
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

pub struct HoldRecord {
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

pub struct LedgerReceipt {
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

pub struct HoldReceipt {
    seq: u64,
    idempotent_replay: bool,
    estimated_micro_usd: i64,
    balance_after_micro_usd: i64,
    held_after_micro_usd: i64,
    available_after_micro_usd: i64,
    alert: AlertKind,
    entry_hash: u64,
}

pub struct SettlementReceipt {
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

pub struct UsageReceipt {
    seq: u64,
    idempotent_replay: bool,
    cost: UsageCostBreakdown,
    balance_after_micro_usd: i64,
    held_after_micro_usd: i64,
    available_after_micro_usd: i64,
    alert: AlertKind,
    entry_hash: u64,
}

pub struct ChainVerificationResult {
    valid: bool,
    checked_entries: usize,
    broken_seq: u64,
    expected_hash: u64,
    actual_hash: u64,
    balance_invariant_ok: bool,
    held_invariant_ok: bool,
}

pub struct ModelUsageSummary {
    model_id: []u8,
    request_count: u64,
    input_tokens: u64,
    cached_input_tokens: u64,
    output_tokens: u64,
    reasoning_tokens: u64,
    cost_micro_usd: i64,
    cache_savings_micro_usd: i64,
}

pub struct AgentUsageSummary {
    agent_id: []u8,
    request_count: u64,
    total_tokens: u64,
    tool_calls: u64,
    cost_micro_usd: i64,
    cache_savings_micro_usd: i64,
}

pub struct ArchiveHeader {
    version: u8,
    flags: u8,
    raw_size: u32,
    compressed_size: u32,
    tenant_count: u16,
    model_price_count: u16,
    raw_fnv1a64: u64,
    comp_fnv1a64: u64,
}

pub struct RestoreReport {
    tenants_restored: usize,
    entries_restored: usize,
    holds_restored: usize,
    model_prices_restored: usize,
    tool_prices_restored: usize,
    raw_bytes: usize,
    compressed_bytes: usize,
}

// ============================================================================
// 2. Internal Hashing, Math & Serialization Helpers
// ============================================================================

pub fn fnv1a64(data: []const u8): u64 {
    let h: u64 = FNV_OFFSET_BASIS;
    let i: usize = 0;
    while (i < data.len) {
        h ^= data[i] as u64;
        h = h *% FNV_PRIME;
        i += 1;
    }
    return h;
}

fn fnvMixByte(h: u64, b: u8): u64 {
    return (h ^ (b as u64)) *% FNV_PRIME;
}

fn fnvMixU64(h: u64, v: u64): u64 {
    let cur = h;
    let buf: [8]u8 = undefined;
    std.mem.writeInt(u64, &buf, v, .little);
    let i: usize = 0;
    while (i < 8) {
        cur = fnvMixByte(cur, buf[i]);
        i += 1;
    }
    return cur;
}

fn fnvMixI64(h: u64, v: i64): u64 {
    return fnvMixU64(h, @bitCast(v));
}

fn fnvMixSlice(h: u64, data: []const u8): u64 {
    let cur = fnvMixU64(h, data.len as u64);
    let i: usize = 0;
    while (i < data.len) {
        cur = fnvMixByte(cur, data[i]);
        i += 1;
    }
    return cur;
}

fn dupSlice(alloc: std.mem.Allocator, src: []const u8): []u8! {
    const out = alloc.alloc(u8, src.len) catch {
        return BillingError.OutOfMemory;
    };
    if (src.len > 0) {
        @memcpy(out, src);
    }
    return out;
}

fn mulDivRoundHalfUpI128(a: i128, b: i128, denom: i128): i64! {
    if (a < 0 || b < 0 || denom <= 0) return BillingError.InvalidAmount;
    const prod: i128 = a * b;
    if (prod == 0) return 0;
    const half: i128 = @divTrunc(denom, 2);
    const rounded: i128 = @divTrunc(prod + half, denom);
    if (rounded > (std.math.maxInt(i64) as i128)) {
        return BillingError.ArithmeticOverflow;
    }
    return @intCast(rounded);
}

fn checkedAddI64(a: i64, b: i64): i64! {
    const sum: i128 = (a as i128) + (b as i128);
    if (sum > (std.math.maxInt(i64) as i128) || sum < (std.math.minInt(i64) as i128)) {
        return BillingError.ArithmeticOverflow;
    }
    return @intCast(sum);
}

fn checkedSubI64(a: i64, b: i64): i64! {
    const diff: i128 = (a as i128) - (b as i128);
    if (diff > (std.math.maxInt(i64) as i128) || diff < (std.math.minInt(i64) as i128)) {
        return BillingError.ArithmeticOverflow;
    }
    return @intCast(diff);
}

fn evaluateAlert(balance_micro_usd: i64, held_micro_usd: i64, credit_limit_micro_usd: i64, low_threshold: i64): AlertKind {
    const available: i128 = (balance_micro_usd as i128) + (credit_limit_micro_usd as i128) - (held_micro_usd as i128);
    if (available <= 0) return .CreditExhausted;
    if (balance_micro_usd < 0) return .OverdraftActive;
    if (low_threshold > 0 && available <= (low_threshold as i128)) return .LowBalance;
    return .None;
}

fn computeEntryHash(
    tenant_id: []const u8,
    prev_hash: u64,
    seq: u64,
    kind: LedgerEntryKind,
    timestamp_ms: u64,
    idempotency_key: []const u8,
    hold_id: []const u8,
    ref_seq: u64,
    agent_id: []const u8,
    model_id: []const u8,
    tool_name: []const u8,
    memo: []const u8,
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
): u64 {
    let h: u64 = FNV_OFFSET_BASIS;
    h = fnvMixSlice(h, tenant_id);
    h = fnvMixU64(h, prev_hash);
    h = fnvMixU64(h, seq);
    h = fnvMixByte(h, kind.toU8());
    h = fnvMixU64(h, timestamp_ms);
    h = fnvMixSlice(h, idempotency_key);
    h = fnvMixSlice(h, hold_id);
    h = fnvMixU64(h, ref_seq);
    h = fnvMixSlice(h, agent_id);
    h = fnvMixSlice(h, model_id);
    h = fnvMixSlice(h, tool_name);
    h = fnvMixSlice(h, memo);
    h = fnvMixI64(h, debit_micro_usd);
    h = fnvMixI64(h, credit_micro_usd);
    h = fnvMixI64(h, balance_after_micro_usd);
    h = fnvMixI64(h, held_after_micro_usd);
    h = fnvMixU64(h, input_tokens);
    h = fnvMixU64(h, cached_input_tokens);
    h = fnvMixU64(h, output_tokens);
    h = fnvMixU64(h, reasoning_tokens);
    h = fnvMixU64(h, tool_calls);
    h = fnvMixI64(h, cache_savings_micro_usd);
    return h;
}

fn freeEntry(alloc: std.mem.Allocator, e: LedgerEntry) {
    alloc.free(e.idempotency_key);
    alloc.free(e.hold_id);
    alloc.free(e.agent_id);
    alloc.free(e.model_id);
    alloc.free(e.tool_name);
    alloc.free(e.memo);
}

fn freeHold(alloc: std.mem.Allocator, h: HoldRecord) {
    alloc.free(h.hold_id);
    alloc.free(h.agent_id);
    alloc.free(h.model_id);
}

// Binary serialization helpers for BLG1 archive
fn writeU8(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u8): void! {
    out.append(alloc, v) catch {
        return BillingError.OutOfMemory;
    };
}

fn writeU16LE(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u16): void! {
    let buf: [2]u8 = undefined;
    std.mem.writeInt(u16, &buf, v, .little);
    out.appendSlice(alloc, &buf) catch {
        return BillingError.OutOfMemory;
    };
}

fn writeU32LE(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u32): void! {
    let buf: [4]u8 = undefined;
    std.mem.writeInt(u32, &buf, v, .little);
    out.appendSlice(alloc, &buf) catch {
        return BillingError.OutOfMemory;
    };
}

fn writeU64LE(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u64): void! {
    let buf: [8]u8 = undefined;
    std.mem.writeInt(u64, &buf, v, .little);
    out.appendSlice(alloc, &buf) catch {
        return BillingError.OutOfMemory;
    };
}

fn writeI64LE(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: i64): void! {
    writeU64LE(alloc, out, @bitCast(v))?;
}

fn writeBytes(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), data: []const u8): void! {
    if (data.len > std.math.maxInt(u32)) return BillingError.InvalidArchive;
    writeU32LE(alloc, out, @intCast(data.len))?;
    if (data.len > 0) {
        out.appendSlice(alloc, data) catch {
            return BillingError.OutOfMemory;
        };
    }
}

struct BinReader {
    data: []const u8,
    pos: usize,

    fn readU8(*_): u8! {
        if (_.pos + 1 > _.data.len) return BillingError.InvalidArchive;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readU16LE(*_): u16! {
        if (_.pos + 2 > _.data.len) return BillingError.InvalidArchive;
        const v = std.mem.readInt(u16, _.data[_.pos .. _.pos + 2][0..2], .little);
        _.pos += 2;
        return v;
    }

    fn readU32LE(*_): u32! {
        if (_.pos + 4 > _.data.len) return BillingError.InvalidArchive;
        const v = std.mem.readInt(u32, _.data[_.pos .. _.pos + 4][0..4], .little);
        _.pos += 4;
        return v;
    }

    fn readU64LE(*_): u64! {
        if (_.pos + 8 > _.data.len) return BillingError.InvalidArchive;
        const v = std.mem.readInt(u64, _.data[_.pos .. _.pos + 8][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readI64LE(*_): i64! {
        const u = _.readU64LE()?;
        return @bitCast(u);
    }

    fn readSlice(*_): []const u8! {
        const len = (_.readU32LE()?) as usize;
        if (_.pos + len > _.data.len) return BillingError.InvalidArchive;
        const s = _.data[_.pos .. _.pos + len];
        _.pos += len;
        return s;
    }
}

// Text & JSON formatting helpers
fn appendStr(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): void! {
    out.appendSlice(alloc, s) catch {
        return BillingError.OutOfMemory;
    };
}

fn appendU64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u64): void! {
    let buf: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch {
        return BillingError.OutOfMemory;
    };
    appendStr(alloc, out, s)?;
}

fn appendI64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: i64): void! {
    let buf: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch {
        return BillingError.OutOfMemory;
    };
    appendStr(alloc, out, s)?;
}

// Formats signed micro-USD as exact `$12.345678` or `-$0.004250`
pub fn formatMicroUsd(alloc: std.mem.Allocator, micro_usd: i64): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    appendMicroUsdFormatted(alloc, &out, micro_usd)?;
    return out.toOwnedSlice(alloc) catch {
        return BillingError.OutOfMemory;
    };
}

fn appendMicroUsdFormatted(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), micro_usd: i64): void! {
    let abs_val: u64 = 0;
    if (micro_usd < 0) {
        appendStr(alloc, out, "-$")?;
        const neg128: i128 = -(micro_usd as i128);
        abs_val = @intCast(neg128);
    } else {
        appendStr(alloc, out, "$")?;
        abs_val = @intCast(micro_usd);
    }
    const whole: u64 = abs_val / (MICRO_USD_PER_USD as u64);
    const frac: u64 = abs_val % (MICRO_USD_PER_USD as u64);
    let buf: [48]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "{d}.{d:0>6}", .{ whole, frac }) catch {
        return BillingError.OutOfMemory;
    };
    appendStr(alloc, out, s)?;
}

fn appendJsonEscaped(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): void! {
    appendStr(alloc, out, "\"")?;
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        switch (ch) {
            '"' => appendStr(alloc, out, "\\\"")?,
            '\\' => appendStr(alloc, out, "\\\\")?,
            '\n' => appendStr(alloc, out, "\\n")?,
            '\r' => appendStr(alloc, out, "\\r")?,
            '\t' => appendStr(alloc, out, "\\t")?,
            else => {
                if (ch < 0x20) {
                    let buf: [8]u8 = undefined;
                    const esc = std.fmt.bufPrint(&buf, "\\u00{x:0>2}", .{ch}) catch {
                        return BillingError.OutOfMemory;
                    };
                    appendStr(alloc, out, esc)?;
                } else {
                    out.append(alloc, ch) catch {
                        return BillingError.OutOfMemory;
                    };
                }
            },
        }
        i += 1;
    }
    appendStr(alloc, out, "\"")?;
}

// ============================================================================
// 3. Pure Integer Usage Cost Calculator & PricingCatalog
// ============================================================================

pub fn calculateUsageCostMicroUsd(
    price: ModelPriceInput,
    usage: TokenUsageInput,
    tool_price: ToolPriceInput?,
    rate_bps: i64,
): UsageCostBreakdown! {
    if (price.model_id.len == 0) return BillingError.EmptyModelId;
    if (price.input_per_1m_micro_usd < 0 ||
        price.cached_input_per_1m_micro_usd < 0 ||
        price.output_per_1m_micro_usd < 0 ||
        price.reasoning_per_1m_micro_usd < 0)
    {
        return BillingError.InvalidAmount;
    }
    if (rate_bps < 0 || rate_bps > MAX_RATE_BPS) {
        return BillingError.InvalidRateBps;
    }

    const input_cost = mulDivRoundHalfUpI128(
        usage.input_tokens as i128,
        price.input_per_1m_micro_usd as i128,
        TOKENS_PER_MILLION as i128,
    )?;

    const cached_cost = mulDivRoundHalfUpI128(
        usage.cached_input_tokens as i128,
        price.cached_input_per_1m_micro_usd as i128,
        TOKENS_PER_MILLION as i128,
    )?;

    // Prompt Cache savings relative to full input token price
    let raw_cache_savings: i64 = 0;
    if (usage.cached_input_tokens > 0 && price.input_per_1m_micro_usd > price.cached_input_per_1m_micro_usd) {
        const uncached_equiv = mulDivRoundHalfUpI128(
            usage.cached_input_tokens as i128,
            price.input_per_1m_micro_usd as i128,
            TOKENS_PER_MILLION as i128,
        )?;
        if (uncached_equiv > cached_cost) {
            raw_cache_savings = uncached_equiv - cached_cost;
        }
    }

    const output_cost = mulDivRoundHalfUpI128(
        usage.output_tokens as i128,
        price.output_per_1m_micro_usd as i128,
        TOKENS_PER_MILLION as i128,
    )?;

    // If reasoning price is 0, fall back to output token price when reasoning_tokens > 0?
    // No: explicit 0 means reasoning tokens are priced at 0 unless configured; callers set reasoning_per_1m_micro_usd explicitly.
    const reasoning_cost = mulDivRoundHalfUpI128(
        usage.reasoning_tokens as i128,
        price.reasoning_per_1m_micro_usd as i128,
        TOKENS_PER_MILLION as i128,
    )?;

    let tool_cost: i64 = 0;
    if (usage.tool_calls > 0 || usage.tool_payload_kb > 0) {
        if (tp := tool_price) {
            if (tp.per_call_micro_usd < 0 || tp.per_kb_micro_usd < 0) {
                return BillingError.InvalidAmount;
            }
            const call_part: i128 = (usage.tool_calls as i128) * (tp.per_call_micro_usd as i128);
            const kb_part: i128 = (usage.tool_payload_kb as i128) * (tp.per_kb_micro_usd as i128);
            const total_tool: i128 = call_part + kb_part;
            if (total_tool > (std.math.maxInt(i64) as i128)) {
                return BillingError.ArithmeticOverflow;
            }
            tool_cost = @intCast(total_tool);
        } else if (usage.tool_name.len > 0) {
            return BillingError.ToolPriceNotFound;
        }
    }

    let subtotal = checkedAddI64(input_cost, cached_cost)?;
    subtotal = checkedAddI64(subtotal, output_cost)?;
    subtotal = checkedAddI64(subtotal, reasoning_cost)?;
    subtotal = checkedAddI64(subtotal, tool_cost)?;

    const total_cost = mulDivRoundHalfUpI128(
        subtotal as i128,
        rate_bps as i128,
        BPS_BASE as i128,
    )?;

    // Apply tenant bps to cache savings as well so savings match billed currency
    const final_cache_savings = mulDivRoundHalfUpI128(
        raw_cache_savings as i128,
        rate_bps as i128,
        BPS_BASE as i128,
    )?;

    const discount_or_markup = checkedSubI64(total_cost, subtotal)?;

    return UsageCostBreakdown {
        input_cost_micro_usd: input_cost,
        cached_input_cost_micro_usd: cached_cost,
        cache_savings_micro_usd: final_cache_savings,
        output_cost_micro_usd: output_cost,
        reasoning_cost_micro_usd: reasoning_cost,
        tool_cost_micro_usd: tool_cost,
        subtotal_micro_usd: subtotal,
        discount_or_markup_micro_usd: discount_or_markup,
        total_cost_micro_usd: total_cost,
        rate_bps: rate_bps,
    };
}

pub struct PricingCatalog {
    alloc: std.mem.Allocator,
    released: bool,
    models: std.ArrayListUnmanaged(ModelPrice),
    tools: std.ArrayListUnmanaged(ToolPrice),

    pub static fn init(alloc: std.mem.Allocator): PricingCatalog {
        return PricingCatalog {
            alloc: alloc,
            released: false,
            models: .empty,
            tools: .empty,
        };
    }

    pub fn deinit(*_) {
        if (_.released) return;
        _.released = true;
        let i: usize = 0;
        while (i < _.models.items.len) {
            _.alloc.free(_.models.items[i].model_id);
            i += 1;
        }
        _.models.deinit(_.alloc);

        let j: usize = 0;
        while (j < _.tools.items.len) {
            _.alloc.free(_.tools.items[j].tool_name);
            j += 1;
        }
        _.tools.deinit(_.alloc);
    }

    ~init() {
        _.deinit();
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.models.items.len) {
            _.alloc.free(_.models.items[i].model_id);
            i += 1;
        }
        _.models.clearRetainingCapacity();

        let j: usize = 0;
        while (j < _.tools.items.len) {
            _.alloc.free(_.tools.items[j].tool_name);
            j += 1;
        }
        _.tools.clearRetainingCapacity();
    }

    pub fn modelCount(): usize {
        return _.models.items.len;
    }

    pub fn toolCount(): usize {
        return _.tools.items.len;
    }

    pub fn upsertModelPrice(*_, input: ModelPriceInput): void! {
        if (input.model_id.len == 0) return BillingError.EmptyModelId;
        if (input.input_per_1m_micro_usd < 0 ||
            input.cached_input_per_1m_micro_usd < 0 ||
            input.output_per_1m_micro_usd < 0 ||
            input.reasoning_per_1m_micro_usd < 0)
        {
            return BillingError.InvalidAmount;
        }

        let i: usize = 0;
        while (i < _.models.items.len) {
            if (std.mem.eql(u8, _.models.items[i].model_id, input.model_id)) {
                _.models.items[i].input_per_1m_micro_usd = input.input_per_1m_micro_usd;
                _.models.items[i].cached_input_per_1m_micro_usd = input.cached_input_per_1m_micro_usd;
                _.models.items[i].output_per_1m_micro_usd = input.output_per_1m_micro_usd;
                _.models.items[i].reasoning_per_1m_micro_usd = input.reasoning_per_1m_micro_usd;
                _.models.items[i].effective_from_ms = input.effective_from_ms;
                return;
            }
            i += 1;
        }

        const id_copy = dupSlice(_.alloc, input.model_id)?;
        errdefer _.alloc.free(id_copy);
        _.models.append(_.alloc, ModelPrice {
            model_id: id_copy,
            input_per_1m_micro_usd: input.input_per_1m_micro_usd,
            cached_input_per_1m_micro_usd: input.cached_input_per_1m_micro_usd,
            output_per_1m_micro_usd: input.output_per_1m_micro_usd,
            reasoning_per_1m_micro_usd: input.reasoning_per_1m_micro_usd,
            effective_from_ms: input.effective_from_ms,
        }) catch {
            return BillingError.OutOfMemory;
        };
    }

    pub fn upsertToolPrice(*_, input: ToolPriceInput): void! {
        if (input.tool_name.len == 0) return BillingError.EmptyToolName;
        if (input.per_call_micro_usd < 0 || input.per_kb_micro_usd < 0) {
            return BillingError.InvalidAmount;
        }

        let i: usize = 0;
        while (i < _.tools.items.len) {
            if (std.mem.eql(u8, _.tools.items[i].tool_name, input.tool_name)) {
                _.tools.items[i].per_call_micro_usd = input.per_call_micro_usd;
                _.tools.items[i].per_kb_micro_usd = input.per_kb_micro_usd;
                return;
            }
            i += 1;
        }

        const name_copy = dupSlice(_.alloc, input.tool_name)?;
        errdefer _.alloc.free(name_copy);
        _.tools.append(_.alloc, ToolPrice {
            tool_name: name_copy,
            per_call_micro_usd: input.per_call_micro_usd,
            per_kb_micro_usd: input.per_kb_micro_usd,
        }) catch {
            return BillingError.OutOfMemory;
        };
    }

    pub fn getModelPrice(model_id: []const u8): ModelPriceInput? {
        let i: usize = 0;
        while (i < _.models.items.len) {
            const m = _.models.items[i];
            if (std.mem.eql(u8, m.model_id, model_id)) {
                return ModelPriceInput {
                    model_id: m.model_id,
                    input_per_1m_micro_usd: m.input_per_1m_micro_usd,
                    cached_input_per_1m_micro_usd: m.cached_input_per_1m_micro_usd,
                    output_per_1m_micro_usd: m.output_per_1m_micro_usd,
                    reasoning_per_1m_micro_usd: m.reasoning_per_1m_micro_usd,
                    effective_from_ms: m.effective_from_ms,
                };
            }
            i += 1;
        }
        return null;
    }

    pub fn getToolPrice(tool_name: []const u8): ToolPriceInput? {
        let i: usize = 0;
        while (i < _.tools.items.len) {
            const t = _.tools.items[i];
            if (std.mem.eql(u8, t.tool_name, tool_name)) {
                return ToolPriceInput {
                    tool_name: t.tool_name,
                    per_call_micro_usd: t.per_call_micro_usd,
                    per_kb_micro_usd: t.per_kb_micro_usd,
                };
            }
            i += 1;
        }
        return null;
    }

    pub fn removeModelPrice(*_, model_id: []const u8): bool {
        let i: usize = 0;
        while (i < _.models.items.len) {
            if (std.mem.eql(u8, _.models.items[i].model_id, model_id)) {
                _.alloc.free(_.models.items[i].model_id);
                * = _.models.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn calculateCost(usage: TokenUsageInput, rate_bps: i64): UsageCostBreakdown! {
        const model_price = _.getModelPrice(usage.model_id) orelse return BillingError.ModelPriceNotFound;
        let tool_price: ToolPriceInput? = null;
        if (usage.tool_name.len > 0 && (usage.tool_calls > 0 || usage.tool_payload_kb > 0)) {
            tool_price = _.getToolPrice(usage.tool_name) orelse return BillingError.ToolPriceNotFound;
        }
        return calculateUsageCostMicroUsd(model_price, usage, tool_price, rate_bps);
    }

    pub fn registerDefaultPresets(*_): void! {
        // Claude Sonnet 4: $3/1M input, $0.30/1M cached (90% off), $15/1M output, $15/1M reasoning
        _.upsertModelPrice(ModelPriceInput {
            model_id: "claude-sonnet-4",
            input_per_1m_micro_usd: 3_000_000,
            cached_input_per_1m_micro_usd: 300_000,
            output_per_1m_micro_usd: 15_000_000,
            reasoning_per_1m_micro_usd: 15_000_000,
            effective_from_ms: 0,
        })?;
        // Gemini 2.5 Pro: $1.25/1M input, $0.125/1M cached (90% off), $10/1M output, $10/1M reasoning
        _.upsertModelPrice(ModelPriceInput {
            model_id: "gemini-2.5-pro",
            input_per_1m_micro_usd: 1_250_000,
            cached_input_per_1m_micro_usd: 125_000,
            output_per_1m_micro_usd: 10_000_000,
            reasoning_per_1m_micro_usd: 10_000_000,
            effective_from_ms: 0,
        })?;
        // GPT-4.1: $2/1M input, $0.50/1M cached (75% off), $8/1M output, $8/1M reasoning
        _.upsertModelPrice(ModelPriceInput {
            model_id: "gpt-4.1",
            input_per_1m_micro_usd: 2_000_000,
            cached_input_per_1m_micro_usd: 500_000,
            output_per_1m_micro_usd: 8_000_000,
            reasoning_per_1m_micro_usd: 8_000_000,
            effective_from_ms: 0,
        })?;
        // DeepSeek-R1: $0.55/1M input, $0.14/1M cached, $2.19/1M output, $2.19/1M reasoning
        _.upsertModelPrice(ModelPriceInput {
            model_id: "deepseek-r1",
            input_per_1m_micro_usd: 550_000,
            cached_input_per_1m_micro_usd: 140_000,
            output_per_1m_micro_usd: 2_190_000,
            reasoning_per_1m_micro_usd: 2_190_000,
            effective_from_ms: 0,
        })?;
        // Default tool pricing presets
        _.upsertToolPrice(ToolPriceInput {
            tool_name: "web_search",
            per_call_micro_usd: 5_000, // $0.005 / call
            per_kb_micro_usd: 0,
        })?;
        _.upsertToolPrice(ToolPriceInput {
            tool_name: "code_sandbox",
            per_call_micro_usd: 2_000, // $0.002 / call
            per_kb_micro_usd: 50,      // $0.00005 / KB
        })?;
        _.upsertToolPrice(ToolPriceInput {
            tool_name: "browser_render",
            per_call_micro_usd: 10_000, // $0.01 / call
            per_kb_micro_usd: 100,
        })?;
    }
}

// ============================================================================
// 4. Tenant Ledger Account (Internal State Container)
// ============================================================================

struct TenantAccount {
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
    entries: std.ArrayListUnmanaged(LedgerEntry),
    holds: std.ArrayListUnmanaged(HoldRecord),

    fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.tenant_id);
        let i: usize = 0;
        while (i < _.entries.items.len) {
            freeEntry(alloc, _.entries.items[i]);
            i += 1;
        }
        _.entries.deinit(alloc);

        let j: usize = 0;
        while (j < _.holds.items.len) {
            freeHold(alloc, _.holds.items[j]);
            j += 1;
        }
        _.holds.deinit(alloc);
    }

    fn availableMicroUsd(): i64! {
        const with_credit = checkedAddI64(_.balance_micro_usd, _.credit_limit_micro_usd)?;
        return checkedSubI64(with_credit, _.held_micro_usd);
    }

    fn activeHoldCount(): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.holds.items.len) {
            if (_.holds.items[i].status == .Active) {
                count += 1;
            }
            i += 1;
        }
        return count;
    }

    fn findEntryByIdempotency(key: []const u8): usize? {
        if (key.len == 0) return null;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].idempotency_key, key)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn findEntryBySeq(seq: u64): usize? {
        if (seq == 0 || seq > (_.entries.items.len as u64)) return null;
        const idx = (seq - 1) as usize;
        if (_.entries.items[idx].seq == seq) return idx;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].seq == seq) return i;
            i += 1;
        }
        return null;
    }

    fn findHoldIndex(hold_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.holds.items.len) {
            if (std.mem.eql(u8, _.holds.items[i].hold_id, hold_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn refundedSoFarForSeq(ref_seq: u64): i64 {
        let sum: i64 = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            const e = _.entries.items[i];
            if (e.kind == .Refund && e.ref_seq == ref_seq) {
                sum += e.credit_micro_usd;
            }
            i += 1;
        }
        return sum;
    }

    fn appendEntry(
        *_,
        alloc: std.mem.Allocator,
        max_entries: usize,
        kind: LedgerEntryKind,
        timestamp_ms: u64,
        idempotency_key: []const u8,
        hold_id: []const u8,
        ref_seq: u64,
        agent_id: []const u8,
        model_id: []const u8,
        tool_name: []const u8,
        memo: []const u8,
        debit_micro_usd: i64,
        credit_micro_usd: i64,
        input_tokens: u64,
        cached_input_tokens: u64,
        output_tokens: u64,
        reasoning_tokens: u64,
        tool_calls: u64,
        cache_savings_micro_usd: i64,
    ): LedgerEntry! {
        if (_.entries.items.len >= max_entries) {
            return BillingError.EntryCapacityExceeded;
        }

        const seq: u64 = (_.entries.items.len as u64) + 1;
        const prev_hash = _.chain_head_hash;
        const entry_hash = computeEntryHash(
            _.tenant_id,
            prev_hash,
            seq,
            kind,
            timestamp_ms,
            idempotency_key,
            hold_id,
            ref_seq,
            agent_id,
            model_id,
            tool_name,
            memo,
            debit_micro_usd,
            credit_micro_usd,
            _.balance_micro_usd,
            _.held_micro_usd,
            input_tokens,
            cached_input_tokens,
            output_tokens,
            reasoning_tokens,
            tool_calls,
            cache_savings_micro_usd,
        );

        const idem_copy = dupSlice(alloc, idempotency_key)?;
        errdefer alloc.free(idem_copy);
        const hold_copy = dupSlice(alloc, hold_id)?;
        errdefer alloc.free(hold_copy);
        const agent_copy = dupSlice(alloc, agent_id)?;
        errdefer alloc.free(agent_copy);
        const model_copy = dupSlice(alloc, model_id)?;
        errdefer alloc.free(model_copy);
        const tool_copy = dupSlice(alloc, tool_name)?;
        errdefer alloc.free(tool_copy);
        const memo_copy = dupSlice(alloc, memo)?;
        errdefer alloc.free(memo_copy);

        const entry = LedgerEntry {
            seq: seq,
            kind: kind,
            timestamp_ms: timestamp_ms,
            idempotency_key: idem_copy,
            hold_id: hold_copy,
            ref_seq: ref_seq,
            agent_id: agent_copy,
            model_id: model_copy,
            tool_name: tool_copy,
            memo: memo_copy,
            debit_micro_usd: debit_micro_usd,
            credit_micro_usd: credit_micro_usd,
            balance_after_micro_usd: _.balance_micro_usd,
            held_after_micro_usd: _.held_micro_usd,
            input_tokens: input_tokens,
            cached_input_tokens: cached_input_tokens,
            output_tokens: output_tokens,
            reasoning_tokens: reasoning_tokens,
            tool_calls: tool_calls,
            cache_savings_micro_usd: cache_savings_micro_usd,
            prev_hash: prev_hash,
            entry_hash: entry_hash,
        };

        _.entries.append(alloc, entry) catch {
            return BillingError.OutOfMemory;
        };
        _.chain_head_hash = entry_hash;
        return entry;
    }

    fn verifyChain(): ChainVerificationResult {
        let prev_hash: u64 = 0;
        let running_balance: i64 = 0;
        let running_held: i64 = 0;
        let balance_ok = true;
        let held_ok = true;

        let i: usize = 0;
        while (i < _.entries.items.len) {
            const e = _.entries.items[i];
            const expected_seq: u64 = (i as u64) + 1;

            // Update double-entry running balances
            switch (e.kind) {
                .TopUp, .Refund => {
                    running_balance += e.credit_micro_usd;
                },
                .UsageCharge => {
                    running_balance -= e.debit_micro_usd;
                },
                .Hold => {
                    running_held += e.debit_micro_usd;
                },
                .Release => {
                    running_held -= e.credit_micro_usd;
                },
                .Capture => {
                    // Capture deducts actual cost from balance AND clears the held amount:
                    // debit_micro_usd = actual cost captured from balance;
                    // credit_micro_usd = held amount cleared by this capture.
                    running_balance -= e.debit_micro_usd;
                    running_held -= e.credit_micro_usd;
                },
                .Adjustment => {
                    running_balance += e.credit_micro_usd;
                    running_balance -= e.debit_micro_usd;
                },
            }

            if (running_balance != e.balance_after_micro_usd) {
                balance_ok = false;
            }
            if (running_held != e.held_after_micro_usd || running_held < 0) {
                held_ok = false;
            }

            const expected_hash = computeEntryHash(
                _.tenant_id,
                prev_hash,
                e.seq,
                e.kind,
                e.timestamp_ms,
                e.idempotency_key,
                e.hold_id,
                e.ref_seq,
                e.agent_id,
                e.model_id,
                e.tool_name,
                e.memo,
                e.debit_micro_usd,
                e.credit_micro_usd,
                e.balance_after_micro_usd,
                e.held_after_micro_usd,
                e.input_tokens,
                e.cached_input_tokens,
                e.output_tokens,
                e.reasoning_tokens,
                e.tool_calls,
                e.cache_savings_micro_usd,
            );

            if (e.seq != expected_seq || e.prev_hash != prev_hash || e.entry_hash != expected_hash || !balance_ok || !held_ok) {
                return ChainVerificationResult {
                    valid: false,
                    checked_entries: i + 1,
                    broken_seq: e.seq,
                    expected_hash: expected_hash,
                    actual_hash: e.entry_hash,
                    balance_invariant_ok: balance_ok,
                    held_invariant_ok: held_ok,
                };
            }

            prev_hash = e.entry_hash;
            i += 1;
        }

        if (running_balance != _.balance_micro_usd) balance_ok = false;
        if (running_held != _.held_micro_usd) held_ok = false;

        const head_ok = prev_hash == _.chain_head_hash;
        return ChainVerificationResult {
            valid: head_ok && balance_ok && held_ok,
            checked_entries: _.entries.items.len,
            broken_seq: if (head_ok && balance_ok && held_ok) 0 else (_.entries.items.len as u64),
            expected_hash: prev_hash,
            actual_hash: _.chain_head_hash,
            balance_invariant_ok: balance_ok,
            held_invariant_ok: held_ok,
        };
    }
}

// ============================================================================
// 5. Billing Statement (RAII) & Invoice Rendering (Markdown + JSON)
// ============================================================================

pub struct BillingStatement {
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
    by_model: std.ArrayListUnmanaged(ModelUsageSummary),
    by_agent: std.ArrayListUnmanaged(AgentUsageSummary),

    pub fn deinit(*_) {
        if (_.released) return;
        _.released = true;
        _.alloc.free(_.tenant_id);

        let i: usize = 0;
        while (i < _.by_model.items.len) {
            _.alloc.free(_.by_model.items[i].model_id);
            i += 1;
        }
        _.by_model.deinit(_.alloc);

        let j: usize = 0;
        while (j < _.by_agent.items.len) {
            _.alloc.free(_.by_agent.items[j].agent_id);
            j += 1;
        }
        _.by_agent.deinit(_.alloc);
    }

    ~init() {
        _.deinit();
    }

    pub fn modelBreakdownCount(): usize {
        return _.by_model.items.len;
    }

    pub fn agentBreakdownCount(): usize {
        return _.by_agent.items.len;
    }

    pub fn findModelSummary(model_id: []const u8): ModelUsageSummary? {
        let i: usize = 0;
        while (i < _.by_model.items.len) {
            if (std.mem.eql(u8, _.by_model.items[i].model_id, model_id)) {
                return _.by_model.items[i];
            }
            i += 1;
        }
        return null;
    }

    pub fn findAgentSummary(agent_id: []const u8): AgentUsageSummary? {
        let i: usize = 0;
        while (i < _.by_agent.items.len) {
            if (std.mem.eql(u8, _.by_agent.items[i].agent_id, agent_id)) {
                return _.by_agent.items[i];
            }
            i += 1;
        }
        return null;
    }
}

pub fn renderInvoiceMarkdown(out_alloc: std.mem.Allocator, stmt: BillingStatement): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(out_alloc);

    appendStr(out_alloc, &out, "# AI Agent Billing Statement & Invoice\n\n")?;
    appendStr(out_alloc, &out, "- **Tenant**: `")?;
    appendStr(out_alloc, &out, stmt.tenant_id)?;
    appendStr(out_alloc, &out, "`\n- **Billing Period (ms)**: `")?;
    appendU64(out_alloc, &out, stmt.period_start_ms)?;
    appendStr(out_alloc, &out, "` .. `")?;
    appendU64(out_alloc, &out, stmt.period_end_ms)?;
    appendStr(out_alloc, &out, "`\n- **Generated At (ms)**: `")?;
    appendU64(out_alloc, &out, stmt.generated_at_ms)?;
    appendStr(out_alloc, &out, "`\n- **Pricing Rate**: `")?;
    appendI64(out_alloc, &out, stmt.rate_bps)?;
    appendStr(out_alloc, &out, " bps`\n- **Account Alert**: `")?;
    appendStr(out_alloc, &out, stmt.alert.label())?;
    appendStr(out_alloc, &out, "`\n- **Ledger Entries In Period**: `")?;
    appendU64(out_alloc, &out, stmt.entry_count as u64)?;
    appendStr(out_alloc, &out, "`\n\n")?;

    appendStr(out_alloc, &out, "## Financial Summary\n\n")?;
    appendStr(out_alloc, &out, "| Line Item | Amount (USD) | Micro-USD |\n")?;
    appendStr(out_alloc, &out, "| :--- | ---: | ---: |\n")?;

    appendStr(out_alloc, &out, "| Opening Balance | ")?;
    appendMicroUsdFormatted(out_alloc, &out, stmt.opening_balance_micro_usd)?;
    appendStr(out_alloc, &out, " | ")?;
    appendI64(out_alloc, &out, stmt.opening_balance_micro_usd)?;
    appendStr(out_alloc, &out, " |\n")?;

    appendStr(out_alloc, &out, "| Total Top-Ups | ")?;
    appendMicroUsdFormatted(out_alloc, &out, stmt.total_topup_micro_usd)?;
    appendStr(out_alloc, &out, " | ")?;
    appendI64(out_alloc, &out, stmt.total_topup_micro_usd)?;
    appendStr(out_alloc, &out, " |\n")?;

    appendStr(out_alloc, &out, "| Gross Usage Charges | ")?;
    appendMicroUsdFormatted(out_alloc, &out, stmt.total_charge_micro_usd)?;
    appendStr(out_alloc, &out, " | ")?;
    appendI64(out_alloc, &out, stmt.total_charge_micro_usd)?;
    appendStr(out_alloc, &out, " |\n")?;

    appendStr(out_alloc, &out, "| Refunds Credited | ")?;
    appendMicroUsdFormatted(out_alloc, &out, stmt.total_refund_micro_usd)?;
    appendStr(out_alloc, &out, " | ")?;
    appendI64(out_alloc, &out, stmt.total_refund_micro_usd)?;
    appendStr(out_alloc, &out, " |\n")?;

    appendStr(out_alloc, &out, "| Adjustments (Net) | ")?;
    appendMicroUsdFormatted(out_alloc, &out, stmt.total_adjustment_micro_usd)?;
    appendStr(out_alloc, &out, " | ")?;
    appendI64(out_alloc, &out, stmt.total_adjustment_micro_usd)?;
    appendStr(out_alloc, &out, " |\n")?;

    appendStr(out_alloc, &out, "| **Net Spend** | **")?;
    appendMicroUsdFormatted(out_alloc, &out, stmt.net_spend_micro_usd)?;
    appendStr(out_alloc, &out, "** | **")?;
    appendI64(out_alloc, &out, stmt.net_spend_micro_usd)?;
    appendStr(out_alloc, &out, "** |\n")?;

    appendStr(out_alloc, &out, "| Prompt Cache Savings | ")?;
    appendMicroUsdFormatted(out_alloc, &out, stmt.total_cache_savings_micro_usd)?;
    appendStr(out_alloc, &out, " | ")?;
    appendI64(out_alloc, &out, stmt.total_cache_savings_micro_usd)?;
    appendStr(out_alloc, &out, " |\n")?;

    appendStr(out_alloc, &out, "| Closing Balance | ")?;
    appendMicroUsdFormatted(out_alloc, &out, stmt.closing_balance_micro_usd)?;
    appendStr(out_alloc, &out, " | ")?;
    appendI64(out_alloc, &out, stmt.closing_balance_micro_usd)?;
    appendStr(out_alloc, &out, " |\n")?;

    appendStr(out_alloc, &out, "| Active Holds | ")?;
    appendMicroUsdFormatted(out_alloc, &out, stmt.closing_held_micro_usd)?;
    appendStr(out_alloc, &out, " | ")?;
    appendI64(out_alloc, &out, stmt.closing_held_micro_usd)?;
    appendStr(out_alloc, &out, " |\n\n")?;

    appendStr(out_alloc, &out, "## Token & Tool Metering\n\n")?;
    appendStr(out_alloc, &out, "- Input Tokens: `")?;
    appendU64(out_alloc, &out, stmt.total_input_tokens)?;
    appendStr(out_alloc, &out, "`\n- Cached Input Tokens: `")?;
    appendU64(out_alloc, &out, stmt.total_cached_input_tokens)?;
    appendStr(out_alloc, &out, "`\n- Output Tokens: `")?;
    appendU64(out_alloc, &out, stmt.total_output_tokens)?;
    appendStr(out_alloc, &out, "`\n- Reasoning Tokens: `")?;
    appendU64(out_alloc, &out, stmt.total_reasoning_tokens)?;
    appendStr(out_alloc, &out, "`\n- Tool Calls: `")?;
    appendU64(out_alloc, &out, stmt.total_tool_calls)?;
    appendStr(out_alloc, &out, "`\n\n")?;

    appendStr(out_alloc, &out, "## Breakdown by Model\n\n")?;
    if (stmt.by_model.items.len == 0) {
        appendStr(out_alloc, &out, "_No model usage recorded in this period._\n\n")?;
    } else {
        appendStr(out_alloc, &out, "| Model | Requests | Input | Cached | Output | Reasoning | Cost (USD) | Cache Savings |\n")?;
        appendStr(out_alloc, &out, "| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |\n")?;
        let i: usize = 0;
        while (i < stmt.by_model.items.len) {
            const m = stmt.by_model.items[i];
            appendStr(out_alloc, &out, "| `")?;
            appendStr(out_alloc, &out, m.model_id)?;
            appendStr(out_alloc, &out, "` | ")?;
            appendU64(out_alloc, &out, m.request_count)?;
            appendStr(out_alloc, &out, " | ")?;
            appendU64(out_alloc, &out, m.input_tokens)?;
            appendStr(out_alloc, &out, " | ")?;
            appendU64(out_alloc, &out, m.cached_input_tokens)?;
            appendStr(out_alloc, &out, " | ")?;
            appendU64(out_alloc, &out, m.output_tokens)?;
            appendStr(out_alloc, &out, " | ")?;
            appendU64(out_alloc, &out, m.reasoning_tokens)?;
            appendStr(out_alloc, &out, " | ")?;
            appendMicroUsdFormatted(out_alloc, &out, m.cost_micro_usd)?;
            appendStr(out_alloc, &out, " | ")?;
            appendMicroUsdFormatted(out_alloc, &out, m.cache_savings_micro_usd)?;
            appendStr(out_alloc, &out, " |\n")?;
            i += 1;
        }
        appendStr(out_alloc, &out, "\n")?;
    }

    appendStr(out_alloc, &out, "## Breakdown by Agent\n\n")?;
    if (stmt.by_agent.items.len == 0) {
        appendStr(out_alloc, &out, "_No agent usage recorded in this period._\n")?;
    } else {
        appendStr(out_alloc, &out, "| Agent | Requests | Total Tokens | Tool Calls | Cost (USD) | Cache Savings |\n")?;
        appendStr(out_alloc, &out, "| :--- | ---: | ---: | ---: | ---: | ---: |\n")?;
        let j: usize = 0;
        while (j < stmt.by_agent.items.len) {
            const a = stmt.by_agent.items[j];
            appendStr(out_alloc, &out, "| `")?;
            appendStr(out_alloc, &out, a.agent_id)?;
            appendStr(out_alloc, &out, "` | ")?;
            appendU64(out_alloc, &out, a.request_count)?;
            appendStr(out_alloc, &out, " | ")?;
            appendU64(out_alloc, &out, a.total_tokens)?;
            appendStr(out_alloc, &out, " | ")?;
            appendU64(out_alloc, &out, a.tool_calls)?;
            appendStr(out_alloc, &out, " | ")?;
            appendMicroUsdFormatted(out_alloc, &out, a.cost_micro_usd)?;
            appendStr(out_alloc, &out, " | ")?;
            appendMicroUsdFormatted(out_alloc, &out, a.cache_savings_micro_usd)?;
            appendStr(out_alloc, &out, " |\n")?;
            j += 1;
        }
    }

    return out.toOwnedSlice(out_alloc) catch {
        return BillingError.OutOfMemory;
    };
}

pub fn exportInvoiceJson(out_alloc: std.mem.Allocator, stmt: BillingStatement): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(out_alloc);

    appendStr(out_alloc, &out, "{\"schema\":\"cap.billing.invoice.v1\",\"currency\":\"USD\",\"unit\":\"micro_usd\",\"tenant_id\":")?;
    appendJsonEscaped(out_alloc, &out, stmt.tenant_id)?;
    appendStr(out_alloc, &out, ",\"period_start_ms\":")?;
    appendU64(out_alloc, &out, stmt.period_start_ms)?;
    appendStr(out_alloc, &out, ",\"period_end_ms\":")?;
    appendU64(out_alloc, &out, stmt.period_end_ms)?;
    appendStr(out_alloc, &out, ",\"generated_at_ms\":")?;
    appendU64(out_alloc, &out, stmt.generated_at_ms)?;
    appendStr(out_alloc, &out, ",\"rate_bps\":")?;
    appendI64(out_alloc, &out, stmt.rate_bps)?;
    appendStr(out_alloc, &out, ",\"alert\":")?;
    appendJsonEscaped(out_alloc, &out, stmt.alert.label())?;
    appendStr(out_alloc, &out, ",\"entry_count\":")?;
    appendU64(out_alloc, &out, stmt.entry_count as u64)?;

    appendStr(out_alloc, &out, ",\"summary\":{\"opening_balance_micro_usd\":")?;
    appendI64(out_alloc, &out, stmt.opening_balance_micro_usd)?;
    appendStr(out_alloc, &out, ",\"closing_balance_micro_usd\":")?;
    appendI64(out_alloc, &out, stmt.closing_balance_micro_usd)?;
    appendStr(out_alloc, &out, ",\"closing_held_micro_usd\":")?;
    appendI64(out_alloc, &out, stmt.closing_held_micro_usd)?;
    appendStr(out_alloc, &out, ",\"total_topup_micro_usd\":")?;
    appendI64(out_alloc, &out, stmt.total_topup_micro_usd)?;
    appendStr(out_alloc, &out, ",\"total_charge_micro_usd\":")?;
    appendI64(out_alloc, &out, stmt.total_charge_micro_usd)?;
    appendStr(out_alloc, &out, ",\"total_refund_micro_usd\":")?;
    appendI64(out_alloc, &out, stmt.total_refund_micro_usd)?;
    appendStr(out_alloc, &out, ",\"total_adjustment_micro_usd\":")?;
    appendI64(out_alloc, &out, stmt.total_adjustment_micro_usd)?;
    appendStr(out_alloc, &out, ",\"net_spend_micro_usd\":")?;
    appendI64(out_alloc, &out, stmt.net_spend_micro_usd)?;
    appendStr(out_alloc, &out, ",\"total_cache_savings_micro_usd\":")?;
    appendI64(out_alloc, &out, stmt.total_cache_savings_micro_usd)?;
    appendStr(out_alloc, &out, "}")?;

    appendStr(out_alloc, &out, ",\"tokens\":{\"input\":")?;
    appendU64(out_alloc, &out, stmt.total_input_tokens)?;
    appendStr(out_alloc, &out, ",\"cached_input\":")?;
    appendU64(out_alloc, &out, stmt.total_cached_input_tokens)?;
    appendStr(out_alloc, &out, ",\"output\":")?;
    appendU64(out_alloc, &out, stmt.total_output_tokens)?;
    appendStr(out_alloc, &out, ",\"reasoning\":")?;
    appendU64(out_alloc, &out, stmt.total_reasoning_tokens)?;
    appendStr(out_alloc, &out, ",\"tool_calls\":")?;
    appendU64(out_alloc, &out, stmt.total_tool_calls)?;
    appendStr(out_alloc, &out, "}")?;

    appendStr(out_alloc, &out, ",\"by_model\":[")?;
    let i: usize = 0;
    while (i < stmt.by_model.items.len) {
        if (i > 0) appendStr(out_alloc, &out, ",")?;
        const m = stmt.by_model.items[i];
        appendStr(out_alloc, &out, "{\"model_id\":")?;
        appendJsonEscaped(out_alloc, &out, m.model_id)?;
        appendStr(out_alloc, &out, ",\"request_count\":")?;
        appendU64(out_alloc, &out, m.request_count)?;
        appendStr(out_alloc, &out, ",\"input_tokens\":")?;
        appendU64(out_alloc, &out, m.input_tokens)?;
        appendStr(out_alloc, &out, ",\"cached_input_tokens\":")?;
        appendU64(out_alloc, &out, m.cached_input_tokens)?;
        appendStr(out_alloc, &out, ",\"output_tokens\":")?;
        appendU64(out_alloc, &out, m.output_tokens)?;
        appendStr(out_alloc, &out, ",\"reasoning_tokens\":")?;
        appendU64(out_alloc, &out, m.reasoning_tokens)?;
        appendStr(out_alloc, &out, ",\"cost_micro_usd\":")?;
        appendI64(out_alloc, &out, m.cost_micro_usd)?;
        appendStr(out_alloc, &out, ",\"cache_savings_micro_usd\":")?;
        appendI64(out_alloc, &out, m.cache_savings_micro_usd)?;
        appendStr(out_alloc, &out, "}")?;
        i += 1;
    }
    appendStr(out_alloc, &out, "]")?;

    appendStr(out_alloc, &out, ",\"by_agent\":[")?;
    let j: usize = 0;
    while (j < stmt.by_agent.items.len) {
        if (j > 0) appendStr(out_alloc, &out, ",")?;
        const a = stmt.by_agent.items[j];
        appendStr(out_alloc, &out, "{\"agent_id\":")?;
        appendJsonEscaped(out_alloc, &out, a.agent_id)?;
        appendStr(out_alloc, &out, ",\"request_count\":")?;
        appendU64(out_alloc, &out, a.request_count)?;
        appendStr(out_alloc, &out, ",\"total_tokens\":")?;
        appendU64(out_alloc, &out, a.total_tokens)?;
        appendStr(out_alloc, &out, ",\"tool_calls\":")?;
        appendU64(out_alloc, &out, a.tool_calls)?;
        appendStr(out_alloc, &out, ",\"cost_micro_usd\":")?;
        appendI64(out_alloc, &out, a.cost_micro_usd)?;
        appendStr(out_alloc, &out, ",\"cache_savings_micro_usd\":")?;
        appendI64(out_alloc, &out, a.cache_savings_micro_usd)?;
        appendStr(out_alloc, &out, "}")?;
        j += 1;
    }
    appendStr(out_alloc, &out, "]}")?;

    return out.toOwnedSlice(out_alloc) catch {
        return BillingError.OutOfMemory;
    };
}

// ============================================================================
// 6. Zero-Allocation BLG1 Archive Header Inspection
// ============================================================================

pub fn inspectArchiveHeader(archive: []const u8): ArchiveHeader! {
    if (archive.len < BLG_HEADER_SIZE) return BillingError.InvalidArchive;
    if (!std.mem.eql(u8, archive[0..4], BLG_MAGIC)) return BillingError.InvalidArchive;

    const version = archive[4];
    if (version != BLG_VERSION) return BillingError.UnsupportedArchiveVersion;

    const flags = archive[5];
    if ((flags & BLG_FLAG_ZSTD) == 0) return BillingError.InvalidArchive;

    const raw_size = std.mem.readInt(u32, archive[8..12], .little);
    const comp_size = std.mem.readInt(u32, archive[12..16], .little);
    const tenant_count = std.mem.readInt(u16, archive[16..18], .little);
    const model_price_count = std.mem.readInt(u16, archive[18..20], .little);
    const raw_hash = std.mem.readInt(u64, archive[20..28], .little);
    const comp_hash = std.mem.readInt(u64, archive[28..36], .little);

    if (archive.len != BLG_HEADER_SIZE + (comp_size as usize)) {
        return BillingError.InvalidArchive;
    }

    const payload = archive[BLG_HEADER_SIZE..];
    if (fnv1a64(payload) != comp_hash) {
        return BillingError.ChecksumMismatch;
    }

    return ArchiveHeader {
        version: version,
        flags: flags,
        raw_size: raw_size,
        compressed_size: comp_size,
        tenant_count: tenant_count,
        model_price_count: model_price_count,
        raw_fnv1a64: raw_hash,
        comp_fnv1a64: comp_hash,
    };
}

// ============================================================================
// 7. Multi-Tenant Double-Entry Prepaid Ledger (`BillingLedgerHub`)
// ============================================================================

pub struct BillingLedgerHub {
    alloc: std.mem.Allocator,
    released: bool,
    config: BillingLedgerConfig,
    catalog: PricingCatalog,
    tenants: std.ArrayListUnmanaged(TenantAccount),

    pub static fn init(alloc: std.mem.Allocator): BillingLedgerHub {
        return BillingLedgerHub {
            alloc: alloc,
            released: false,
            config: BillingLedgerConfig {},
            catalog: PricingCatalog.init(alloc),
            tenants: .empty,
        };
    }

    pub static fn initWithConfig(alloc: std.mem.Allocator, cfg: BillingLedgerConfig): BillingLedgerHub! {
        if (cfg.max_tenants == 0 ||
            cfg.max_entries_per_tenant == 0 ||
            cfg.max_holds_per_tenant == 0 ||
            cfg.max_archive_bytes < BLG_HEADER_SIZE)
        {
            return BillingError.InvalidConfig;
        }
        if (cfg.zstd_level < 1 || cfg.zstd_level > 22) {
            return BillingError.InvalidZstdLevel;
        }
        return BillingLedgerHub {
            alloc: alloc,
            released: false,
            config: cfg,
            catalog: PricingCatalog.init(alloc),
            tenants: .empty,
        };
    }

    pub fn deinit(*_) {
        if (_.released) return;
        _.released = true;
        _.catalog.deinit();
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            _.tenants.items[i].deinit(_.alloc);
            i += 1;
        }
        _.tenants.deinit(_.alloc);
    }

    ~init() {
        _.deinit();
    }

    pub fn tenantCount(): usize {
        return _.tenants.items.len;
    }

    pub fn modelPriceCount(): usize {
        return _.catalog.modelCount();
    }

    pub fn toolPriceCount(): usize {
        return _.catalog.toolCount();
    }

    pub fn registerDefaultPresets(*_): void! {
        return _.catalog.registerDefaultPresets();
    }

    pub fn upsertModelPrice(*_, input: ModelPriceInput): void! {
        return _.catalog.upsertModelPrice(input);
    }

    pub fn upsertToolPrice(*_, input: ToolPriceInput): void! {
        return _.catalog.upsertToolPrice(input);
    }

    pub fn getModelPrice(model_id: []const u8): ModelPriceInput? {
        return _.catalog.getModelPrice(model_id);
    }

    pub fn getToolPrice(tool_name: []const u8): ToolPriceInput? {
        return _.catalog.getToolPrice(tool_name);
    }

    fn findTenantIndex(tenant_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            if (std.mem.eql(u8, _.tenants.items[i].tenant_id, tenant_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    // ------------------------------------------------------------------------
    // Tenant Lifecycle & Policy Management
    // ------------------------------------------------------------------------

    pub fn createTenant(*_, cfg: TenantAccountConfig): void! {
        if (cfg.tenant_id.len == 0) return BillingError.EmptyTenantId;
        if (cfg.initial_balance_micro_usd < 0 ||
            cfg.credit_limit_micro_usd < 0 ||
            cfg.low_balance_threshold_micro_usd < 0)
        {
            return BillingError.InvalidAmount;
        }
        if (cfg.rate_bps < 0 || cfg.rate_bps > MAX_RATE_BPS) {
            return BillingError.InvalidRateBps;
        }
        if (_.findTenantIndex(cfg.tenant_id) != null) {
            return BillingError.TenantAlreadyExists;
        }
        if (_.tenants.items.len >= _.config.max_tenants) {
            return BillingError.TenantCapacityExceeded;
        }

        const id_copy = dupSlice(_.alloc, cfg.tenant_id)?;
        errdefer _.alloc.free(id_copy);

        let acct = TenantAccount {
            tenant_id: id_copy,
            status: .Active,
            created_at_ms: cfg.created_at_ms,
            balance_micro_usd: 0,
            held_micro_usd: 0,
            credit_limit_micro_usd: cfg.credit_limit_micro_usd,
            rate_bps: cfg.rate_bps,
            low_balance_threshold_micro_usd: cfg.low_balance_threshold_micro_usd,
            total_topup_micro_usd: 0,
            total_spent_micro_usd: 0,
            total_refunded_micro_usd: 0,
            total_cache_savings_micro_usd: 0,
            chain_head_hash: 0,
            entries: .empty,
            holds: .empty,
        };
        errdefer acct.deinit(_.alloc);

        // If initial balance > 0, record an opening TopUp ledger entry so double-entry invariants hold from seq 1.
        if (cfg.initial_balance_micro_usd > 0) {
            acct.balance_micro_usd = cfg.initial_balance_micro_usd;
            acct.total_topup_micro_usd = cfg.initial_balance_micro_usd;
            * = acct.appendEntry(
                _.alloc,
                _.config.max_entries_per_tenant,
                .TopUp,
                cfg.created_at_ms,
                "__opening_balance__",
                "",
                0,
                "system",
                "",
                "",
                "Opening prepaid balance",
                0,
                cfg.initial_balance_micro_usd,
                0,
                0,
                0,
                0,
                0,
                0,
            )?;
        }

        _.tenants.append(_.alloc, acct) catch {
            return BillingError.OutOfMemory;
        };
    }

    pub fn updateTenantPolicy(
        *_,
        tenant_id: []const u8,
        credit_limit_micro_usd: i64,
        rate_bps: i64,
        low_balance_threshold_micro_usd: i64,
        status: AccountStatus,
    ): void! {
        if (tenant_id.len == 0) return BillingError.EmptyTenantId;
        if (credit_limit_micro_usd < 0 || low_balance_threshold_micro_usd < 0) {
            return BillingError.InvalidAmount;
        }
        if (rate_bps < 0 || rate_bps > MAX_RATE_BPS) {
            return BillingError.InvalidRateBps;
        }
        const idx = _.findTenantIndex(tenant_id) orelse return BillingError.TenantNotFound;
        _.tenants.items[idx].credit_limit_micro_usd = credit_limit_micro_usd;
        _.tenants.items[idx].rate_bps = rate_bps;
        _.tenants.items[idx].low_balance_threshold_micro_usd = low_balance_threshold_micro_usd;
        _.tenants.items[idx].status = status;
    }

    pub fn getTenantSnapshot(tenant_id: []const u8): TenantAccountSnapshot! {
        if (tenant_id.len == 0) return BillingError.EmptyTenantId;
        const idx = _.findTenantIndex(tenant_id) orelse return BillingError.TenantNotFound;
        const t = _.tenants.items[idx];
        const avail = t.availableMicroUsd()?;
        const alert = evaluateAlert(
            t.balance_micro_usd,
            t.held_micro_usd,
            t.credit_limit_micro_usd,
            t.low_balance_threshold_micro_usd,
        );
        return TenantAccountSnapshot {
            status: t.status,
            balance_micro_usd: t.balance_micro_usd,
            held_micro_usd: t.held_micro_usd,
            available_micro_usd: avail,
            credit_limit_micro_usd: t.credit_limit_micro_usd,
            rate_bps: t.rate_bps,
            low_balance_threshold_micro_usd: t.low_balance_threshold_micro_usd,
            alert: alert,
            entry_count: t.entries.items.len,
            active_hold_count: t.activeHoldCount(),
            total_topup_micro_usd: t.total_topup_micro_usd,
            total_spent_micro_usd: t.total_spent_micro_usd,
            total_refunded_micro_usd: t.total_refunded_micro_usd,
            total_cache_savings_micro_usd: t.total_cache_savings_micro_usd,
            chain_head_hash: t.chain_head_hash,
        };
    }

    // ------------------------------------------------------------------------
    // Top-Up & Manual Adjustment
    // ------------------------------------------------------------------------

    pub fn topUp(
        *_,
        tenant_id: []const u8,
        idempotency_key: []const u8,
        amount_micro_usd: i64,
        timestamp_ms: u64,
        memo: []const u8,
    ): LedgerReceipt! {
        if (tenant_id.len == 0) return BillingError.EmptyTenantId;
        if (idempotency_key.len == 0) return BillingError.EmptyIdempotencyKey;
        if (amount_micro_usd <= 0) return BillingError.InvalidAmount;

        const idx = _.findTenantIndex(tenant_id) orelse return BillingError.TenantNotFound;
        let t = &_.tenants.items[idx];
        if (t.status == .Closed) return BillingError.TenantSuspended;

        // Idempotency deduplication
        if (existing_idx := t.findEntryByIdempotency(idempotency_key)) {
            const e = t.entries.items[existing_idx];
            if (e.kind != .TopUp || e.credit_micro_usd != amount_micro_usd) {
                return BillingError.IdempotencyConflict;
            }
            const avail = t.availableMicroUsd()?;
            return LedgerReceipt {
                seq: e.seq,
                kind: e.kind,
                idempotent_replay: true,
                debit_micro_usd: e.debit_micro_usd,
                credit_micro_usd: e.credit_micro_usd,
                balance_after_micro_usd: e.balance_after_micro_usd,
                held_after_micro_usd: e.held_after_micro_usd,
                available_after_micro_usd: avail,
                alert: evaluateAlert(t.balance_micro_usd, t.held_micro_usd, t.credit_limit_micro_usd, t.low_balance_threshold_micro_usd),
                entry_hash: e.entry_hash,
            };
        }

        const new_balance = checkedAddI64(t.balance_micro_usd, amount_micro_usd)?;
        const new_total_topup = checkedAddI64(t.total_topup_micro_usd, amount_micro_usd)?;
        t.balance_micro_usd = new_balance;
        t.total_topup_micro_usd = new_total_topup;

        const entry = t.appendEntry(
            _.alloc,
            _.config.max_entries_per_tenant,
            .TopUp,
            timestamp_ms,
            idempotency_key,
            "",
            0,
            "system",
            "",
            "",
            memo,
            0,
            amount_micro_usd,
            0,
            0,
            0,
            0,
            0,
            0,
        )?;

        const avail = t.availableMicroUsd()?;
        return LedgerReceipt {
            seq: entry.seq,
            kind: entry.kind,
            idempotent_replay: false,
            debit_micro_usd: entry.debit_micro_usd,
            credit_micro_usd: entry.credit_micro_usd,
            balance_after_micro_usd: entry.balance_after_micro_usd,
            held_after_micro_usd: entry.held_after_micro_usd,
            available_after_micro_usd: avail,
            alert: evaluateAlert(t.balance_micro_usd, t.held_micro_usd, t.credit_limit_micro_usd, t.low_balance_threshold_micro_usd),
            entry_hash: entry.entry_hash,
        };
    }

    pub fn adjustBalance(
        *_,
        tenant_id: []const u8,
        idempotency_key: []const u8,
        delta_micro_usd: i64,
        timestamp_ms: u64,
        memo: []const u8,
    ): LedgerReceipt! {
        if (tenant_id.len == 0) return BillingError.EmptyTenantId;
        if (idempotency_key.len == 0) return BillingError.EmptyIdempotencyKey;
        if (delta_micro_usd == 0) return BillingError.InvalidAmount;

        const idx = _.findTenantIndex(tenant_id) orelse return BillingError.TenantNotFound;
        let t = &_.tenants.items[idx];
        if (t.status == .Closed) return BillingError.TenantSuspended;

        const debit: i64 = if (delta_micro_usd < 0) -delta_micro_usd else 0;
        const credit: i64 = if (delta_micro_usd > 0) delta_micro_usd else 0;

        if (existing_idx := t.findEntryByIdempotency(idempotency_key)) {
            const e = t.entries.items[existing_idx];
            if (e.kind != .Adjustment || e.debit_micro_usd != debit || e.credit_micro_usd != credit) {
                return BillingError.IdempotencyConflict;
            }
            const avail = t.availableMicroUsd()?;
            return LedgerReceipt {
                seq: e.seq,
                kind: e.kind,
                idempotent_replay: true,
                debit_micro_usd: e.debit_micro_usd,
                credit_micro_usd: e.credit_micro_usd,
                balance_after_micro_usd: e.balance_after_micro_usd,
                held_after_micro_usd: e.held_after_micro_usd,
                available_after_micro_usd: avail,
                alert: evaluateAlert(t.balance_micro_usd, t.held_micro_usd, t.credit_limit_micro_usd, t.low_balance_threshold_micro_usd),
                entry_hash: e.entry_hash,
            };
        }

        const new_balance = checkedAddI64(t.balance_micro_usd, delta_micro_usd)?;
        t.balance_micro_usd = new_balance;

        const entry = t.appendEntry(
            _.alloc,
            _.config.max_entries_per_tenant,
            .Adjustment,
            timestamp_ms,
            idempotency_key,
            "",
            0,
            "admin",
            "",
            "",
            memo,
            debit,
            credit,
            0,
            0,
            0,
            0,
            0,
            0,
        )?;

        const avail = t.availableMicroUsd()?;
        return LedgerReceipt {
            seq: entry.seq,
            kind: entry.kind,
            idempotent_replay: false,
            debit_micro_usd: entry.debit_micro_usd,
            credit_micro_usd: entry.credit_micro_usd,
            balance_after_micro_usd: entry.balance_after_micro_usd,
            held_after_micro_usd: entry.held_after_micro_usd,
            available_after_micro_usd: avail,
            alert: evaluateAlert(t.balance_micro_usd, t.held_micro_usd, t.credit_limit_micro_usd, t.low_balance_threshold_micro_usd),
            entry_hash: entry.entry_hash,
        };
    }

    // ------------------------------------------------------------------------
    // Pre-Authorization Hold / Settle / Release / Reclaim
    // ------------------------------------------------------------------------

    pub fn holdEstimate(
        *_,
        tenant_id: []const u8,
        hold_id: []const u8,
        idempotency_key: []const u8,
        agent_id: []const u8,
        model_id: []const u8,
        estimated_micro_usd: i64,
        timestamp_ms: u64,
        ttl_ms: u64,
    ): HoldReceipt! {
        if (tenant_id.len == 0) return BillingError.EmptyTenantId;
        if (hold_id.len == 0) return BillingError.EmptyHoldId;
        if (idempotency_key.len == 0) return BillingError.EmptyIdempotencyKey;
        if (agent_id.len == 0) return BillingError.EmptyAgentId;
        if (estimated_micro_usd <= 0) return BillingError.InvalidAmount;

        const idx = _.findTenantIndex(tenant_id) orelse return BillingError.TenantNotFound;
        let t = &_.tenants.items[idx];
        if (t.status != .Active) return BillingError.TenantSuspended;

        // Idempotency replay check
        if (existing_idx := t.findEntryByIdempotency(idempotency_key)) {
            const e = t.entries.items[existing_idx];
            if (e.kind != .Hold || !std.mem.eql(u8, e.hold_id, hold_id) || e.debit_micro_usd != estimated_micro_usd) {
                return BillingError.IdempotencyConflict;
            }
            const avail = t.availableMicroUsd()?;
            return HoldReceipt {
                seq: e.seq,
                idempotent_replay: true,
                estimated_micro_usd: e.debit_micro_usd,
                balance_after_micro_usd: e.balance_after_micro_usd,
                held_after_micro_usd: e.held_after_micro_usd,
                available_after_micro_usd: avail,
                alert: evaluateAlert(t.balance_micro_usd, t.held_micro_usd, t.credit_limit_micro_usd, t.low_balance_threshold_micro_usd),
                entry_hash: e.entry_hash,
            };
        }

        if (t.findHoldIndex(hold_id) != null) {
            return BillingError.HoldAlreadyExists;
        }
        if (t.holds.items.len >= _.config.max_holds_per_tenant) {
            return BillingError.HoldCapacityExceeded;
        }

        const avail = t.availableMicroUsd()?;
        if (avail < estimated_micro_usd) {
            return BillingError.InsufficientBalance;
        }

        const hold_copy = dupSlice(_.alloc, hold_id)?;
        errdefer _.alloc.free(hold_copy);
        const agent_copy = dupSlice(_.alloc, agent_id)?;
        errdefer _.alloc.free(agent_copy);
        const model_copy = dupSlice(_.alloc, model_id)?;
        errdefer _.alloc.free(model_copy);

        const new_held = checkedAddI64(t.held_micro_usd, estimated_micro_usd)?;
        t.held_micro_usd = new_held;

        const entry = t.appendEntry(
            _.alloc,
            _.config.max_entries_per_tenant,
            .Hold,
            timestamp_ms,
            idempotency_key,
            hold_id,
            0,
            agent_id,
            model_id,
            "",
            "Pre-authorization hold",
            estimated_micro_usd,
            0,
            0,
            0,
            0,
            0,
            0,
            0,
        ) catch |e| {
            t.held_micro_usd -= estimated_micro_usd;
            return e;
        };

        const expires_at = if (ttl_ms == 0) 0 else timestamp_ms + ttl_ms;
        t.holds.append(_.alloc, HoldRecord {
            hold_id: hold_copy,
            agent_id: agent_copy,
            model_id: model_copy,
            estimated_micro_usd: estimated_micro_usd,
            settled_micro_usd: 0,
            created_at_ms: timestamp_ms,
            expires_at_ms: expires_at,
            settled_at_ms: 0,
            status: .Active,
            hold_entry_seq: entry.seq,
            settle_entry_seq: 0,
        }) catch {
            return BillingError.OutOfMemory;
        };

        const avail_after = t.availableMicroUsd()?;
        return HoldReceipt {
            seq: entry.seq,
            idempotent_replay: false,
            estimated_micro_usd: estimated_micro_usd,
            balance_after_micro_usd: entry.balance_after_micro_usd,
            held_after_micro_usd: entry.held_after_micro_usd,
            available_after_micro_usd: avail_after,
            alert: evaluateAlert(t.balance_micro_usd, t.held_micro_usd, t.credit_limit_micro_usd, t.low_balance_threshold_micro_usd),
            entry_hash: entry.entry_hash,
        };
    }

    pub fn settleHold(
        *_,
        tenant_id: []const u8,
        hold_id: []const u8,
        idempotency_key: []const u8,
        usage: TokenUsageInput,
        timestamp_ms: u64,
        memo: []const u8,
    ): SettlementReceipt! {
        if (tenant_id.len == 0) return BillingError.EmptyTenantId;
        if (hold_id.len == 0) return BillingError.EmptyHoldId;
        if (idempotency_key.len == 0) return BillingError.EmptyIdempotencyKey;
        if (usage.agent_id.len == 0) return BillingError.EmptyAgentId;

        const idx = _.findTenantIndex(tenant_id) orelse return BillingError.TenantNotFound;
        let t = &_.tenants.items[idx];
        if (t.status == .Closed) return BillingError.TenantSuspended;

        // Idempotency replay check
        if (existing_idx := t.findEntryByIdempotency(idempotency_key)) {
            const e = t.entries.items[existing_idx];
            if (e.kind != .Capture || !std.mem.eql(u8, e.hold_id, hold_id)) {
                return BillingError.IdempotencyConflict;
            }
            const h_idx = t.findHoldIndex(hold_id) orelse return BillingError.HoldNotFound;
            const h = t.holds.items[h_idx];
            const released_excess: i64 = if (h.estimated_micro_usd > e.debit_micro_usd) h.estimated_micro_usd - e.debit_micro_usd else 0;
            const extra_captured: i64 = if (e.debit_micro_usd > h.estimated_micro_usd) e.debit_micro_usd - h.estimated_micro_usd else 0;
            const avail = t.availableMicroUsd()?;
            return SettlementReceipt {
                capture_seq: e.seq,
                release_seq: if (released_excess > 0) e.seq + 1 else 0,
                idempotent_replay: true,
                estimated_micro_usd: h.estimated_micro_usd,
                actual_cost_micro_usd: e.debit_micro_usd,
                released_excess_micro_usd: released_excess,
                extra_captured_micro_usd: extra_captured,
                cache_savings_micro_usd: e.cache_savings_micro_usd,
                balance_after_micro_usd: e.balance_after_micro_usd,
                held_after_micro_usd: e.held_after_micro_usd,
                available_after_micro_usd: avail,
                alert: evaluateAlert(t.balance_micro_usd, t.held_micro_usd, t.credit_limit_micro_usd, t.low_balance_threshold_micro_usd),
                entry_hash: e.entry_hash,
            };
        }

        const h_idx = t.findHoldIndex(hold_id) orelse return BillingError.HoldNotFound;
        let h = &t.holds.items[h_idx];
        if (h.status != .Active) return BillingError.HoldAlreadyFinalized;
        if (h.expires_at_ms > 0 && timestamp_ms > h.expires_at_ms) {
            return BillingError.HoldExpired;
        }

        const breakdown = _.catalog.calculateCost(usage, t.rate_bps)?;
        const actual = breakdown.total_cost_micro_usd;
        const estimated = h.estimated_micro_usd;

        let released_excess: i64 = 0;
        let extra_captured: i64 = 0;
        if (actual < estimated) {
            released_excess = estimated - actual;
        } else if (actual > estimated) {
            extra_captured = actual - estimated;
            // Ensure tenant has enough remaining available balance (+ credit limit) to cover the overage
            const avail = t.availableMicroUsd()?;
            if (avail < extra_captured) {
                return BillingError.InsufficientBalance;
            }
        }

        // Check entry capacity upfront (may need 2 entries if releasing excess)
        const needed_entries: usize = if (released_excess > 0) 2 else 1;
        if (t.entries.items.len + needed_entries > _.config.max_entries_per_tenant) {
            return BillingError.EntryCapacityExceeded;
        }

        // Double-entry settlement:
        //   - Capture entry: debit_micro_usd = actual cost from balance,
        //                    credit_micro_usd = min(actual, estimated) cleared from held_micro_usd
        //                    (or full `estimated` if actual >= estimated).
        //   - If actual < estimated: Release entry clears the remaining `released_excess` from held_micro_usd.
        const held_cleared_on_capture: i64 = if (actual < estimated) actual else estimated;

        const new_balance = checkedSubI64(t.balance_micro_usd, actual)?;
        const new_held_after_capture = checkedSubI64(t.held_micro_usd, held_cleared_on_capture)?;
        t.balance_micro_usd = new_balance;
        t.held_micro_usd = new_held_after_capture;
        t.total_spent_micro_usd = checkedAddI64(t.total_spent_micro_usd, actual)?;
        t.total_cache_savings_micro_usd = checkedAddI64(t.total_cache_savings_micro_usd, breakdown.cache_savings_micro_usd)?;

        const cap_entry = t.appendEntry(
            _.alloc,
            _.config.max_entries_per_tenant,
            .Capture,
            timestamp_ms,
            idempotency_key,
            hold_id,
            h.hold_entry_seq,
            usage.agent_id,
            usage.model_id,
            usage.tool_name,
            memo,
            actual,
            held_cleared_on_capture,
            usage.input_tokens,
            usage.cached_input_tokens,
            usage.output_tokens,
            usage.reasoning_tokens,
            usage.tool_calls,
            breakdown.cache_savings_micro_usd,
        )?;

        let release_seq: u64 = 0;
        let final_hash = cap_entry.entry_hash;
        if (released_excess > 0) {
            t.held_micro_usd = checkedSubI64(t.held_micro_usd, released_excess)?;
            const rel_entry = t.appendEntry(
                _.alloc,
                _.config.max_entries_per_tenant,
                .Release,
                timestamp_ms,
                "",
                hold_id,
                cap_entry.seq,
                usage.agent_id,
                usage.model_id,
                "",
                "Release excess pre-authorization hold",
                0,
                released_excess,
                0,
                0,
                0,
                0,
                0,
                0,
            )?;
            release_seq = rel_entry.seq;
            final_hash = rel_entry.entry_hash;
        }

        h.status = .Captured;
        h.settled_micro_usd = actual;
        h.settled_at_ms = timestamp_ms;
        h.settle_entry_seq = cap_entry.seq;

        const avail_after = t.availableMicroUsd()?;
        return SettlementReceipt {
            capture_seq: cap_entry.seq,
            release_seq: release_seq,
            idempotent_replay: false,
            estimated_micro_usd: estimated,
            actual_cost_micro_usd: actual,
            released_excess_micro_usd: released_excess,
            extra_captured_micro_usd: extra_captured,
            cache_savings_micro_usd: breakdown.cache_savings_micro_usd,
            balance_after_micro_usd: t.balance_micro_usd,
            held_after_micro_usd: t.held_micro_usd,
            available_after_micro_usd: avail_after,
            alert: evaluateAlert(t.balance_micro_usd, t.held_micro_usd, t.credit_limit_micro_usd, t.low_balance_threshold_micro_usd),
            entry_hash: final_hash,
        };
    }

    pub fn releaseHold(
        *_,
        tenant_id: []const u8,
        hold_id: []const u8,
        idempotency_key: []const u8,
        timestamp_ms: u64,
        memo: []const u8,
    ): LedgerReceipt! {
        if (tenant_id.len == 0) return BillingError.EmptyTenantId;
        if (hold_id.len == 0) return BillingError.EmptyHoldId;
        if (idempotency_key.len == 0) return BillingError.EmptyIdempotencyKey;

        const idx = _.findTenantIndex(tenant_id) orelse return BillingError.TenantNotFound;
        let t = &_.tenants.items[idx];

        if (existing_idx := t.findEntryByIdempotency(idempotency_key)) {
            const e = t.entries.items[existing_idx];
            if (e.kind != .Release || !std.mem.eql(u8, e.hold_id, hold_id)) {
                return BillingError.IdempotencyConflict;
            }
            const avail = t.availableMicroUsd()?;
            return LedgerReceipt {
                seq: e.seq,
                kind: e.kind,
                idempotent_replay: true,
                debit_micro_usd: e.debit_micro_usd,
                credit_micro_usd: e.credit_micro_usd,
                balance_after_micro_usd: e.balance_after_micro_usd,
                held_after_micro_usd: e.held_after_micro_usd,
                available_after_micro_usd: avail,
                alert: evaluateAlert(t.balance_micro_usd, t.held_micro_usd, t.credit_limit_micro_usd, t.low_balance_threshold_micro_usd),
                entry_hash: e.entry_hash,
            };
        }

        const h_idx = t.findHoldIndex(hold_id) orelse return BillingError.HoldNotFound;
        let h = &t.holds.items[h_idx];
        if (h.status != .Active) return BillingError.HoldAlreadyFinalized;

        const released_amt = h.estimated_micro_usd;
        t.held_micro_usd = checkedSubI64(t.held_micro_usd, released_amt)?;

        const entry = t.appendEntry(
            _.alloc,
            _.config.max_entries_per_tenant,
            .Release,
            timestamp_ms,
            idempotency_key,
            hold_id,
            h.hold_entry_seq,
            h.agent_id,
            h.model_id,
            "",
            memo,
            0,
            released_amt,
            0,
            0,
            0,
            0,
            0,
            0,
        )?;

        h.status = .Released;
        h.settled_at_ms = timestamp_ms;
        h.settle_entry_seq = entry.seq;

        const avail = t.availableMicroUsd()?;
        return LedgerReceipt {
            seq: entry.seq,
            kind: entry.kind,
            idempotent_replay: false,
            debit_micro_usd: entry.debit_micro_usd,
            credit_micro_usd: entry.credit_micro_usd,
            balance_after_micro_usd: entry.balance_after_micro_usd,
            held_after_micro_usd: entry.held_after_micro_usd,
            available_after_micro_usd: avail,
            alert: evaluateAlert(t.balance_micro_usd, t.held_micro_usd, t.credit_limit_micro_usd, t.low_balance_threshold_micro_usd),
            entry_hash: entry.entry_hash,
        };
    }

    pub fn reclaimExpiredHolds(*_, tenant_id: []const u8, now_ms: u64): usize! {
        if (tenant_id.len == 0) return BillingError.EmptyTenantId;
        const idx = _.findTenantIndex(tenant_id) orelse return BillingError.TenantNotFound;
        let t = &_.tenants.items[idx];

        let reclaimed: usize = 0;
        let i: usize = 0;
        while (i < t.holds.items.len) {
            let h = &t.holds.items[i];
            if (h.status == .Active && h.expires_at_ms > 0 && now_ms > h.expires_at_ms) {
                t.held_micro_usd = checkedSubI64(t.held_micro_usd, h.estimated_micro_usd)?;
                const entry = t.appendEntry(
                    _.alloc,
                    _.config.max_entries_per_tenant,
                    .Release,
                    now_ms,
                    "",
                    h.hold_id,
                    h.hold_entry_seq,
                    h.agent_id,
                    h.model_id,
                    "",
                    "Expired hold auto-reclaimed",
                    0,
                    h.estimated_micro_usd,
                    0,
                    0,
                    0,
                    0,
                    0,
                    0,
                )?;
                h.status = .Expired;
                h.settled_at_ms = now_ms;
                h.settle_entry_seq = entry.seq;
                reclaimed += 1;
            }
            i += 1;
        }
        return reclaimed;
    }

    // ------------------------------------------------------------------------
    // Direct Usage Metering Charge & Refund
    // ------------------------------------------------------------------------

    pub fn recordUsage(
        *_,
        tenant_id: []const u8,
        idempotency_key: []const u8,
        usage: TokenUsageInput,
        timestamp_ms: u64,
        memo: []const u8,
    ): UsageReceipt! {
        if (tenant_id.len == 0) return BillingError.EmptyTenantId;
        if (idempotency_key.len == 0) return BillingError.EmptyIdempotencyKey;
        if (usage.agent_id.len == 0) return BillingError.EmptyAgentId;

        const idx = _.findTenantIndex(tenant_id) orelse return BillingError.TenantNotFound;
        let t = &_.tenants.items[idx];
        if (t.status != .Active) return BillingError.TenantSuspended;

        const breakdown = _.catalog.calculateCost(usage, t.rate_bps)?;

        if (existing_idx := t.findEntryByIdempotency(idempotency_key)) {
            const e = t.entries.items[existing_idx];
            if (e.kind != .UsageCharge || e.debit_micro_usd != breakdown.total_cost_micro_usd) {
                return BillingError.IdempotencyConflict;
            }
            const avail = t.availableMicroUsd()?;
            return UsageReceipt {
                seq: e.seq,
                idempotent_replay: true,
                cost: breakdown,
                balance_after_micro_usd: e.balance_after_micro_usd,
                held_after_micro_usd: e.held_after_micro_usd,
                available_after_micro_usd: avail,
                alert: evaluateAlert(t.balance_micro_usd, t.held_micro_usd, t.credit_limit_micro_usd, t.low_balance_threshold_micro_usd),
                entry_hash: e.entry_hash,
            };
        }

        const avail = t.availableMicroUsd()?;
        if (avail < breakdown.total_cost_micro_usd) {
            return BillingError.InsufficientBalance;
        }

        t.balance_micro_usd = checkedSubI64(t.balance_micro_usd, breakdown.total_cost_micro_usd)?;
        t.total_spent_micro_usd = checkedAddI64(t.total_spent_micro_usd, breakdown.total_cost_micro_usd)?;
        t.total_cache_savings_micro_usd = checkedAddI64(t.total_cache_savings_micro_usd, breakdown.cache_savings_micro_usd)?;

        const entry = t.appendEntry(
            _.alloc,
            _.config.max_entries_per_tenant,
            .UsageCharge,
            timestamp_ms,
            idempotency_key,
            "",
            0,
            usage.agent_id,
            usage.model_id,
            usage.tool_name,
            memo,
            breakdown.total_cost_micro_usd,
            0,
            usage.input_tokens,
            usage.cached_input_tokens,
            usage.output_tokens,
            usage.reasoning_tokens,
            usage.tool_calls,
            breakdown.cache_savings_micro_usd,
        )?;

        const avail_after = t.availableMicroUsd()?;
        return UsageReceipt {
            seq: entry.seq,
            idempotent_replay: false,
            cost: breakdown,
            balance_after_micro_usd: entry.balance_after_micro_usd,
            held_after_micro_usd: entry.held_after_micro_usd,
            available_after_micro_usd: avail_after,
            alert: evaluateAlert(t.balance_micro_usd, t.held_micro_usd, t.credit_limit_micro_usd, t.low_balance_threshold_micro_usd),
            entry_hash: entry.entry_hash,
        };
    }

    pub fn refund(
        *_,
        tenant_id: []const u8,
        idempotency_key: []const u8,
        ref_seq: u64,
        amount_micro_usd: i64,
        timestamp_ms: u64,
        memo: []const u8,
    ): LedgerReceipt! {
        if (tenant_id.len == 0) return BillingError.EmptyTenantId;
        if (idempotency_key.len == 0) return BillingError.EmptyIdempotencyKey;
        if (amount_micro_usd <= 0) return BillingError.InvalidAmount;

        const idx = _.findTenantIndex(tenant_id) orelse return BillingError.TenantNotFound;
        let t = &_.tenants.items[idx];
        if (t.status == .Closed) return BillingError.TenantSuspended;

        if (existing_idx := t.findEntryByIdempotency(idempotency_key)) {
            const e = t.entries.items[existing_idx];
            if (e.kind != .Refund || e.ref_seq != ref_seq || e.credit_micro_usd != amount_micro_usd) {
                return BillingError.IdempotencyConflict;
            }
            const avail = t.availableMicroUsd()?;
            return LedgerReceipt {
                seq: e.seq,
                kind: e.kind,
                idempotent_replay: true,
                debit_micro_usd: e.debit_micro_usd,
                credit_micro_usd: e.credit_micro_usd,
                balance_after_micro_usd: e.balance_after_micro_usd,
                held_after_micro_usd: e.held_after_micro_usd,
                available_after_micro_usd: avail,
                alert: evaluateAlert(t.balance_micro_usd, t.held_micro_usd, t.credit_limit_micro_usd, t.low_balance_threshold_micro_usd),
                entry_hash: e.entry_hash,
            };
        }

        const orig_idx = t.findEntryBySeq(ref_seq) orelse return BillingError.LedgerEntryNotFound;
        const orig = t.entries.items[orig_idx];
        if (orig.kind != .UsageCharge && orig.kind != .Capture) {
            return BillingError.RefundNotAllowed;
        }

        const already_refunded = t.refundedSoFarForSeq(ref_seq);
        const total_after = checkedAddI64(already_refunded, amount_micro_usd)?;
        if (total_after > orig.debit_micro_usd) {
            return BillingError.RefundExceedsOriginal;
        }

        t.balance_micro_usd = checkedAddI64(t.balance_micro_usd, amount_micro_usd)?;
        t.total_refunded_micro_usd = checkedAddI64(t.total_refunded_micro_usd, amount_micro_usd)?;

        const entry = t.appendEntry(
            _.alloc,
            _.config.max_entries_per_tenant,
            .Refund,
            timestamp_ms,
            idempotency_key,
            orig.hold_id,
            ref_seq,
            orig.agent_id,
            orig.model_id,
            orig.tool_name,
            memo,
            0,
            amount_micro_usd,
            0,
            0,
            0,
            0,
            0,
            0,
        )?;

        const avail = t.availableMicroUsd()?;
        return LedgerReceipt {
            seq: entry.seq,
            kind: entry.kind,
            idempotent_replay: false,
            debit_micro_usd: entry.debit_micro_usd,
            credit_micro_usd: entry.credit_micro_usd,
            balance_after_micro_usd: entry.balance_after_micro_usd,
            held_after_micro_usd: entry.held_after_micro_usd,
            available_after_micro_usd: avail,
            alert: evaluateAlert(t.balance_micro_usd, t.held_micro_usd, t.credit_limit_micro_usd, t.low_balance_threshold_micro_usd),
            entry_hash: entry.entry_hash,
        };
    }

    // ------------------------------------------------------------------------
    // Chain Integrity Verification
    // ------------------------------------------------------------------------

    pub fn verifyTenantLedgerChain(tenant_id: []const u8): ChainVerificationResult! {
        if (tenant_id.len == 0) return BillingError.EmptyTenantId;
        const idx = _.findTenantIndex(tenant_id) orelse return BillingError.TenantNotFound;
        return _.tenants.items[idx].verifyChain();
    }

    // ------------------------------------------------------------------------
    // Billing Statement Generation (Period Window Aggregation)
    // ------------------------------------------------------------------------

    pub fn generateStatement(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        period_start_ms: u64,
        period_end_ms: u64,
        generated_at_ms: u64,
    ): BillingStatement! {
        if (tenant_id.len == 0) return BillingError.EmptyTenantId;
        if (period_end_ms < period_start_ms) return BillingError.InvalidTimeWindow;
        const idx = _.findTenantIndex(tenant_id) orelse return BillingError.TenantNotFound;
        const t = _.tenants.items[idx];

        const id_copy = dupSlice(out_alloc, t.tenant_id)?;
        errdefer out_alloc.free(id_copy);

        let by_model: std.ArrayListUnmanaged(ModelUsageSummary) = .empty;
        errdefer {
            let mi: usize = 0;
            while (mi < by_model.items.len) {
                out_alloc.free(by_model.items[mi].model_id);
                mi += 1;
            }
            by_model.deinit(out_alloc);
        }

        let by_agent: std.ArrayListUnmanaged(AgentUsageSummary) = .empty;
        errdefer {
            let ai: usize = 0;
            while (ai < by_agent.items.len) {
                out_alloc.free(by_agent.items[ai].agent_id);
                ai += 1;
            }
            by_agent.deinit(out_alloc);
        }

        let opening_balance: i64 = 0;
        let closing_balance: i64 = 0;
        let closing_held: i64 = 0;
        let total_topup: i64 = 0;
        let total_charge: i64 = 0;
        let total_refund: i64 = 0;
        let total_adjustment: i64 = 0;
        let total_input_tokens: u64 = 0;
        let total_cached_tokens: u64 = 0;
        let total_output_tokens: u64 = 0;
        let total_reasoning_tokens: u64 = 0;
        let total_tool_calls: u64 = 0;
        let total_cache_savings: i64 = 0;
        let entry_count: usize = 0;

        let i: usize = 0;
        while (i < t.entries.items.len) {
            const e = t.entries.items[i];
            if (e.timestamp_ms < period_start_ms) {
                opening_balance = e.balance_after_micro_usd;
                closing_balance = e.balance_after_micro_usd;
                closing_held = e.held_after_micro_usd;
                i += 1;
                continue;
            }
            if (e.timestamp_ms > period_end_ms) {
                i += 1;
                continue;
            }

            entry_count += 1;
            closing_balance = e.balance_after_micro_usd;
            closing_held = e.held_after_micro_usd;

            switch (e.kind) {
                .TopUp => {
                    total_topup += e.credit_micro_usd;
                },
                .Refund => {
                    total_refund += e.credit_micro_usd;
                },
                .Adjustment => {
                    total_adjustment += e.credit_micro_usd;
                    total_adjustment -= e.debit_micro_usd;
                },
                .UsageCharge, .Capture => {
                    total_charge += e.debit_micro_usd;
                    total_input_tokens += e.input_tokens;
                    total_cached_tokens += e.cached_input_tokens;
                    total_output_tokens += e.output_tokens;
                    total_reasoning_tokens += e.reasoning_tokens;
                    total_tool_calls += e.tool_calls;
                    total_cache_savings += e.cache_savings_micro_usd;

                    // Aggregate by model
                    if (e.model_id.len > 0) {
                        let found_m = false;
                        let mi: usize = 0;
                        while (mi < by_model.items.len) {
                            if (std.mem.eql(u8, by_model.items[mi].model_id, e.model_id)) {
                                by_model.items[mi].request_count += 1;
                                by_model.items[mi].input_tokens += e.input_tokens;
                                by_model.items[mi].cached_input_tokens += e.cached_input_tokens;
                                by_model.items[mi].output_tokens += e.output_tokens;
                                by_model.items[mi].reasoning_tokens += e.reasoning_tokens;
                                by_model.items[mi].cost_micro_usd += e.debit_micro_usd;
                                by_model.items[mi].cache_savings_micro_usd += e.cache_savings_micro_usd;
                                found_m = true;
                                break;
                            }
                            mi += 1;
                        }
                        if (!found_m) {
                            const m_copy = dupSlice(out_alloc, e.model_id)?;
                            errdefer out_alloc.free(m_copy);
                            by_model.append(out_alloc, ModelUsageSummary {
                                model_id: m_copy,
                                request_count: 1,
                                input_tokens: e.input_tokens,
                                cached_input_tokens: e.cached_input_tokens,
                                output_tokens: e.output_tokens,
                                reasoning_tokens: e.reasoning_tokens,
                                cost_micro_usd: e.debit_micro_usd,
                                cache_savings_micro_usd: e.cache_savings_micro_usd,
                            }) catch {
                                return BillingError.OutOfMemory;
                            };
                        }
                    }

                    // Aggregate by agent
                    if (e.agent_id.len > 0) {
                        const req_tokens = e.input_tokens + e.cached_input_tokens + e.output_tokens + e.reasoning_tokens;
                        let found_a = false;
                        let ai: usize = 0;
                        while (ai < by_agent.items.len) {
                            if (std.mem.eql(u8, by_agent.items[ai].agent_id, e.agent_id)) {
                                by_agent.items[ai].request_count += 1;
                                by_agent.items[ai].total_tokens += req_tokens;
                                by_agent.items[ai].tool_calls += e.tool_calls;
                                by_agent.items[ai].cost_micro_usd += e.debit_micro_usd;
                                by_agent.items[ai].cache_savings_micro_usd += e.cache_savings_micro_usd;
                                found_a = true;
                                break;
                            }
                            ai += 1;
                        }
                        if (!found_a) {
                            const a_copy = dupSlice(out_alloc, e.agent_id)?;
                            errdefer out_alloc.free(a_copy);
                            by_agent.append(out_alloc, AgentUsageSummary {
                                agent_id: a_copy,
                                request_count: 1,
                                total_tokens: req_tokens,
                                tool_calls: e.tool_calls,
                                cost_micro_usd: e.debit_micro_usd,
                                cache_savings_micro_usd: e.cache_savings_micro_usd,
                            }) catch {
                                return BillingError.OutOfMemory;
                            };
                        }
                    }
                },
                .Hold, .Release => {},
            }

            i += 1;
        }

        const net_spend = total_charge - total_refund;
        const alert = evaluateAlert(
            t.balance_micro_usd,
            t.held_micro_usd,
            t.credit_limit_micro_usd,
            t.low_balance_threshold_micro_usd,
        );

        return BillingStatement {
            alloc: out_alloc,
            released: false,
            tenant_id: id_copy,
            period_start_ms: period_start_ms,
            period_end_ms: period_end_ms,
            generated_at_ms: generated_at_ms,
            opening_balance_micro_usd: opening_balance,
            closing_balance_micro_usd: closing_balance,
            closing_held_micro_usd: closing_held,
            total_topup_micro_usd: total_topup,
            total_charge_micro_usd: total_charge,
            total_refund_micro_usd: total_refund,
            total_adjustment_micro_usd: total_adjustment,
            net_spend_micro_usd: net_spend,
            total_input_tokens: total_input_tokens,
            total_cached_input_tokens: total_cached_tokens,
            total_output_tokens: total_output_tokens,
            total_reasoning_tokens: total_reasoning_tokens,
            total_tool_calls: total_tool_calls,
            total_cache_savings_micro_usd: total_cache_savings,
            entry_count: entry_count,
            rate_bps: t.rate_bps,
            alert: alert,
            by_model: by_model,
            by_agent: by_agent,
        };
    }

    // ------------------------------------------------------------------------
    // RFC 8878 Zstd ("BLG1") Tamper-Evident Archive Export & Atomic Restore
    // ------------------------------------------------------------------------

    fn encodeRawPayload(out_alloc: std.mem.Allocator, filter_tenant: ([]const u8)?): []u8! {
        let raw: std.ArrayListUnmanaged(u8) = .empty;
        errdefer raw.deinit(out_alloc);

        // 1. Model prices
        writeU16LE(out_alloc, &raw, @intCast(_.catalog.models.items.len))?;
        let mi: usize = 0;
        while (mi < _.catalog.models.items.len) {
            const m = _.catalog.models.items[mi];
            writeBytes(out_alloc, &raw, m.model_id)?;
            writeI64LE(out_alloc, &raw, m.input_per_1m_micro_usd)?;
            writeI64LE(out_alloc, &raw, m.cached_input_per_1m_micro_usd)?;
            writeI64LE(out_alloc, &raw, m.output_per_1m_micro_usd)?;
            writeI64LE(out_alloc, &raw, m.reasoning_per_1m_micro_usd)?;
            writeU64LE(out_alloc, &raw, m.effective_from_ms)?;
            mi += 1;
        }

        // 2. Tool prices
        writeU16LE(out_alloc, &raw, @intCast(_.catalog.tools.items.len))?;
        let ti: usize = 0;
        while (ti < _.catalog.tools.items.len) {
            const tp = _.catalog.tools.items[ti];
            writeBytes(out_alloc, &raw, tp.tool_name)?;
            writeI64LE(out_alloc, &raw, tp.per_call_micro_usd)?;
            writeI64LE(out_alloc, &raw, tp.per_kb_micro_usd)?;
            ti += 1;
        }

        // 3. Count matching tenants
        let t_count: usize = 0;
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            if (ft := filter_tenant) {
                if (std.mem.eql(u8, _.tenants.items[i].tenant_id, ft)) t_count += 1;
            } else {
                t_count += 1;
            }
            i += 1;
        }
        writeU16LE(out_alloc, &raw, @intCast(t_count))?;

        // 4. Serialize tenants, entries & holds
        let k: usize = 0;
        while (k < _.tenants.items.len) {
            const t = _.tenants.items[k];
            if (ft := filter_tenant) {
                if (!std.mem.eql(u8, t.tenant_id, ft)) {
                    k += 1;
                    continue;
                }
            }

            writeBytes(out_alloc, &raw, t.tenant_id)?;
            writeU8(out_alloc, &raw, t.status.toU8())?;
            writeU64LE(out_alloc, &raw, t.created_at_ms)?;
            writeI64LE(out_alloc, &raw, t.balance_micro_usd)?;
            writeI64LE(out_alloc, &raw, t.held_micro_usd)?;
            writeI64LE(out_alloc, &raw, t.credit_limit_micro_usd)?;
            writeI64LE(out_alloc, &raw, t.rate_bps)?;
            writeI64LE(out_alloc, &raw, t.low_balance_threshold_micro_usd)?;
            writeI64LE(out_alloc, &raw, t.total_topup_micro_usd)?;
            writeI64LE(out_alloc, &raw, t.total_spent_micro_usd)?;
            writeI64LE(out_alloc, &raw, t.total_refunded_micro_usd)?;
            writeI64LE(out_alloc, &raw, t.total_cache_savings_micro_usd)?;
            writeU64LE(out_alloc, &raw, t.chain_head_hash)?;

            writeU32LE(out_alloc, &raw, @intCast(t.entries.items.len))?;
            let ei: usize = 0;
            while (ei < t.entries.items.len) {
                const e = t.entries.items[ei];
                writeU64LE(out_alloc, &raw, e.seq)?;
                writeU8(out_alloc, &raw, e.kind.toU8())?;
                writeU64LE(out_alloc, &raw, e.timestamp_ms)?;
                writeBytes(out_alloc, &raw, e.idempotency_key)?;
                writeBytes(out_alloc, &raw, e.hold_id)?;
                writeU64LE(out_alloc, &raw, e.ref_seq)?;
                writeBytes(out_alloc, &raw, e.agent_id)?;
                writeBytes(out_alloc, &raw, e.model_id)?;
                writeBytes(out_alloc, &raw, e.tool_name)?;
                writeBytes(out_alloc, &raw, e.memo)?;
                writeI64LE(out_alloc, &raw, e.debit_micro_usd)?;
                writeI64LE(out_alloc, &raw, e.credit_micro_usd)?;
                writeI64LE(out_alloc, &raw, e.balance_after_micro_usd)?;
                writeI64LE(out_alloc, &raw, e.held_after_micro_usd)?;
                writeU64LE(out_alloc, &raw, e.input_tokens)?;
                writeU64LE(out_alloc, &raw, e.cached_input_tokens)?;
                writeU64LE(out_alloc, &raw, e.output_tokens)?;
                writeU64LE(out_alloc, &raw, e.reasoning_tokens)?;
                writeU64LE(out_alloc, &raw, e.tool_calls)?;
                writeI64LE(out_alloc, &raw, e.cache_savings_micro_usd)?;
                writeU64LE(out_alloc, &raw, e.prev_hash)?;
                writeU64LE(out_alloc, &raw, e.entry_hash)?;
                ei += 1;
            }

            writeU32LE(out_alloc, &raw, @intCast(t.holds.items.len))?;
            let hi: usize = 0;
            while (hi < t.holds.items.len) {
                const h = t.holds.items[hi];
                writeBytes(out_alloc, &raw, h.hold_id)?;
                writeBytes(out_alloc, &raw, h.agent_id)?;
                writeBytes(out_alloc, &raw, h.model_id)?;
                writeI64LE(out_alloc, &raw, h.estimated_micro_usd)?;
                writeI64LE(out_alloc, &raw, h.settled_micro_usd)?;
                writeU64LE(out_alloc, &raw, h.created_at_ms)?;
                writeU64LE(out_alloc, &raw, h.expires_at_ms)?;
                writeU64LE(out_alloc, &raw, h.settled_at_ms)?;
                writeU8(out_alloc, &raw, h.status.toU8())?;
                writeU64LE(out_alloc, &raw, h.hold_entry_seq)?;
                writeU64LE(out_alloc, &raw, h.settle_entry_seq)?;
                hi += 1;
            }

            k += 1;
        }

        return raw.toOwnedSlice(out_alloc) catch {
            return BillingError.OutOfMemory;
        };
    }

    fn buildArchiveFrame(out_alloc: std.mem.Allocator, raw: []const u8, tenant_count: u16, zstd_level: i32): []u8! {
        if (zstd_level < 1 || zstd_level > 22) return BillingError.InvalidZstdLevel;
        if (raw.len > _.config.max_archive_bytes || raw.len > std.math.maxInt(u32)) {
            return BillingError.InvalidArchive;
        }

        const compressed = zstdCompressWithLevel(out_alloc, raw, zstd_level, true) catch {
            return BillingError.CompressionFailed;
        };
        defer out_alloc.free(compressed);

        if (compressed.len > std.math.maxInt(u32)) return BillingError.CompressionFailed;

        const raw_hash = fnv1a64(raw);
        const comp_hash = fnv1a64(compressed);

        let frame = out_alloc.alloc(u8, BLG_HEADER_SIZE + compressed.len) catch {
            return BillingError.OutOfMemory;
        };
        @memcpy(frame[0..4], BLG_MAGIC);
        frame[4] = BLG_VERSION;
        frame[5] = BLG_FLAG_ZSTD;
        frame[6] = 0;
        frame[7] = 0;
        std.mem.writeInt(u32, frame[8..12], @intCast(raw.len), .little);
        std.mem.writeInt(u32, frame[12..16], @intCast(compressed.len), .little);
        std.mem.writeInt(u16, frame[16..18], tenant_count, .little);
        std.mem.writeInt(u16, frame[18..20], @intCast(_.catalog.models.items.len), .little);
        std.mem.writeInt(u64, frame[20..28], raw_hash, .little);
        std.mem.writeInt(u64, frame[28..36], comp_hash, .little);
        if (compressed.len > 0) {
            @memcpy(frame[BLG_HEADER_SIZE..], compressed);
        }
        return frame;
    }

    pub fn exportArchive(out_alloc: std.mem.Allocator): []u8! {
        return _.exportArchiveWithLevel(out_alloc, _.config.zstd_level);
    }

    pub fn exportArchiveWithLevel(out_alloc: std.mem.Allocator, zstd_level: i32): []u8! {
        const raw = _.encodeRawPayload(out_alloc, null)?;
        defer out_alloc.free(raw);
        return _.buildArchiveFrame(out_alloc, raw, @intCast(_.tenants.items.len), zstd_level);
    }

    pub fn exportTenantArchive(out_alloc: std.mem.Allocator, tenant_id: []const u8): []u8! {
        return _.exportTenantArchiveWithLevel(out_alloc, tenant_id, _.config.zstd_level);
    }

    pub fn exportTenantArchiveWithLevel(out_alloc: std.mem.Allocator, tenant_id: []const u8, zstd_level: i32): []u8! {
        if (tenant_id.len == 0) return BillingError.EmptyTenantId;
        if (_.findTenantIndex(tenant_id) == null) return BillingError.TenantNotFound;
        const raw = _.encodeRawPayload(out_alloc, tenant_id)?;
        defer out_alloc.free(raw);
        return _.buildArchiveFrame(out_alloc, raw, 1, zstd_level);
    }

    pub fn importArchive(*_, archive: []const u8): RestoreReport! {
        const hdr = inspectArchiveHeader(archive)?;
        if ((hdr.raw_size as usize) > _.config.max_archive_bytes) {
            return BillingError.InvalidArchive;
        }

        const comp_payload = archive[BLG_HEADER_SIZE..];
        const raw = zstdDecompress(_.alloc, comp_payload, _.config.max_archive_bytes) catch {
            return BillingError.DecompressionFailed;
        };
        defer _.alloc.free(raw);

        if (raw.len != (hdr.raw_size as usize)) {
            return BillingError.InvalidArchive;
        }
        if (fnv1a64(raw) != hdr.raw_fnv1a64) {
            return BillingError.ChecksumMismatch;
        }

        // Stage into temporary structures so failed imports leave hub untouched (atomic restore)
        let staged_catalog = PricingCatalog.init(_.alloc);
        errdefer staged_catalog.deinit();

        let staged_tenants: std.ArrayListUnmanaged(TenantAccount) = .empty;
        errdefer {
            let si: usize = 0;
            while (si < staged_tenants.items.len) {
                staged_tenants.items[si].deinit(_.alloc);
                si += 1;
            }
            staged_tenants.deinit(_.alloc);
        }

        let r = BinReader { data: raw, pos: 0 };

        // 1. Model prices
        const m_count = (r.readU16LE()?) as usize;
        let mi: usize = 0;
        while (mi < m_count) {
            const m_id = r.readSlice()?;
            const in_p = r.readI64LE()?;
            const cached_p = r.readI64LE()?;
            const out_p = r.readI64LE()?;
            const reason_p = r.readI64LE()?;
            const eff = r.readU64LE()?;
            staged_catalog.upsertModelPrice(ModelPriceInput {
                model_id: m_id,
                input_per_1m_micro_usd: in_p,
                cached_input_per_1m_micro_usd: cached_p,
                output_per_1m_micro_usd: out_p,
                reasoning_per_1m_micro_usd: reason_p,
                effective_from_ms: eff,
            })?;
            mi += 1;
        }

        // 2. Tool prices
        const tp_count = (r.readU16LE()?) as usize;
        let ti: usize = 0;
        while (ti < tp_count) {
            const t_name = r.readSlice()?;
            const per_call = r.readI64LE()?;
            const per_kb = r.readI64LE()?;
            staged_catalog.upsertToolPrice(ToolPriceInput {
                tool_name: t_name,
                per_call_micro_usd: per_call,
                per_kb_micro_usd: per_kb,
            })?;
            ti += 1;
        }

        // 3. Tenants
        const t_count = (r.readU16LE()?) as usize;
        if (t_count > _.config.max_tenants) return BillingError.TenantCapacityExceeded;

        let total_entries: usize = 0;
        let total_holds: usize = 0;

        let k: usize = 0;
        while (k < t_count) {
            const t_id_slice = r.readSlice()?;
            if (t_id_slice.len == 0) return BillingError.InvalidArchive;
            const status = AccountStatus.fromU8(r.readU8()?)?;
            const created_at = r.readU64LE()?;
            const balance = r.readI64LE()?;
            const held = r.readI64LE()?;
            const credit_limit = r.readI64LE()?;
            const rate_bps = r.readI64LE()?;
            const low_thresh = r.readI64LE()?;
            const tot_topup = r.readI64LE()?;
            const tot_spent = r.readI64LE()?;
            const tot_refund = r.readI64LE()?;
            const tot_cache_sav = r.readI64LE()?;
            const chain_head = r.readU64LE()?;

            const t_id_copy = dupSlice(_.alloc, t_id_slice)?;
            errdefer _.alloc.free(t_id_copy);

            let acct = TenantAccount {
                tenant_id: t_id_copy,
                status: status,
                created_at_ms: created_at,
                balance_micro_usd: balance,
                held_micro_usd: held,
                credit_limit_micro_usd: credit_limit,
                rate_bps: rate_bps,
                low_balance_threshold_micro_usd: low_thresh,
                total_topup_micro_usd: tot_topup,
                total_spent_micro_usd: tot_spent,
                total_refunded_micro_usd: tot_refund,
                total_cache_savings_micro_usd: tot_cache_sav,
                chain_head_hash: chain_head,
                entries: .empty,
                holds: .empty,
            };
            errdefer acct.deinit(_.alloc);

            const e_count = (r.readU32LE()?) as usize;
            if (e_count > _.config.max_entries_per_tenant) return BillingError.EntryCapacityExceeded;
            let ei: usize = 0;
            while (ei < e_count) {
                const seq = r.readU64LE()?;
                const kind = LedgerEntryKind.fromU8(r.readU8()?)?;
                const ts = r.readU64LE()?;
                const idem = dupSlice(_.alloc, r.readSlice()?)?;
                errdefer _.alloc.free(idem);
                const hid = dupSlice(_.alloc, r.readSlice()?)?;
                errdefer _.alloc.free(hid);
                const ref_seq = r.readU64LE()?;
                const ag = dupSlice(_.alloc, r.readSlice()?)?;
                errdefer _.alloc.free(ag);
                const mod = dupSlice(_.alloc, r.readSlice()?)?;
                errdefer _.alloc.free(mod);
                const tn = dupSlice(_.alloc, r.readSlice()?)?;
                errdefer _.alloc.free(tn);
                const mem = dupSlice(_.alloc, r.readSlice()?)?;
                errdefer _.alloc.free(mem);
                const deb = r.readI64LE()?;
                const cred = r.readI64LE()?;
                const bal_after = r.readI64LE()?;
                const held_after = r.readI64LE()?;
                const in_tok = r.readU64LE()?;
                const c_tok = r.readU64LE()?;
                const out_tok = r.readU64LE()?;
                const reas_tok = r.readU64LE()?;
                const t_calls = r.readU64LE()?;
                const c_sav = r.readI64LE()?;
                const p_hash = r.readU64LE()?;
                const e_hash = r.readU64LE()?;

                acct.entries.append(_.alloc, LedgerEntry {
                    seq: seq,
                    kind: kind,
                    timestamp_ms: ts,
                    idempotency_key: idem,
                    hold_id: hid,
                    ref_seq: ref_seq,
                    agent_id: ag,
                    model_id: mod,
                    tool_name: tn,
                    memo: mem,
                    debit_micro_usd: deb,
                    credit_micro_usd: cred,
                    balance_after_micro_usd: bal_after,
                    held_after_micro_usd: held_after,
                    input_tokens: in_tok,
                    cached_input_tokens: c_tok,
                    output_tokens: out_tok,
                    reasoning_tokens: reas_tok,
                    tool_calls: t_calls,
                    cache_savings_micro_usd: c_sav,
                    prev_hash: p_hash,
                    entry_hash: e_hash,
                }) catch {
                    return BillingError.OutOfMemory;
                };
                total_entries += 1;
                ei += 1;
            }

            const h_count = (r.readU32LE()?) as usize;
            if (h_count > _.config.max_holds_per_tenant) return BillingError.HoldCapacityExceeded;
            let hi: usize = 0;
            while (hi < h_count) {
                const hid = dupSlice(_.alloc, r.readSlice()?)?;
                errdefer _.alloc.free(hid);
                const ag = dupSlice(_.alloc, r.readSlice()?)?;
                errdefer _.alloc.free(ag);
                const mod = dupSlice(_.alloc, r.readSlice()?)?;
                errdefer _.alloc.free(mod);
                const est = r.readI64LE()?;
                const set_amt = r.readI64LE()?;
                const c_at = r.readU64LE()?;
                const exp_at = r.readU64LE()?;
                const set_at = r.readU64LE()?;
                const h_status = HoldStatus.fromU8(r.readU8()?)?;
                const h_seq = r.readU64LE()?;
                const s_seq = r.readU64LE()?;

                acct.holds.append(_.alloc, HoldRecord {
                    hold_id: hid,
                    agent_id: ag,
                    model_id: mod,
                    estimated_micro_usd: est,
                    settled_micro_usd: set_amt,
                    created_at_ms: c_at,
                    expires_at_ms: exp_at,
                    settled_at_ms: set_at,
                    status: h_status,
                    hold_entry_seq: h_seq,
                    settle_entry_seq: s_seq,
                }) catch {
                    return BillingError.OutOfMemory;
                };
                total_holds += 1;
                hi += 1;
            }

            // Verify restored tenant hash chain before committing
            const check = acct.verifyChain();
            if (!check.valid) {
                return BillingError.ChainIntegrityFailed;
            }

            staged_tenants.append(_.alloc, acct) catch {
                return BillingError.OutOfMemory;
            };
            k += 1;
        }

        if (r.pos != raw.len) return BillingError.InvalidArchive;

        // Commit staged catalog & tenants atomically
        let m_i: usize = 0;
        while (m_i < staged_catalog.models.items.len) {
            const m = staged_catalog.models.items[m_i];
            _.catalog.upsertModelPrice(ModelPriceInput {
                model_id: m.model_id,
                input_per_1m_micro_usd: m.input_per_1m_micro_usd,
                cached_input_per_1m_micro_usd: m.cached_input_per_1m_micro_usd,
                output_per_1m_micro_usd: m.output_per_1m_micro_usd,
                reasoning_per_1m_micro_usd: m.reasoning_per_1m_micro_usd,
                effective_from_ms: m.effective_from_ms,
            })?;
            m_i += 1;
        }
        let t_i: usize = 0;
        while (t_i < staged_catalog.tools.items.len) {
            const tp = staged_catalog.tools.items[t_i];
            _.catalog.upsertToolPrice(ToolPriceInput {
                tool_name: tp.tool_name,
                per_call_micro_usd: tp.per_call_micro_usd,
                per_kb_micro_usd: tp.per_kb_micro_usd,
            })?;
            t_i += 1;
        }
        staged_catalog.deinit();

        // Replace existing tenants with same tenant_id or append new ones
        let st_i: usize = 0;
        while (st_i < staged_tenants.items.len) {
            const new_acct = staged_tenants.items[st_i];
            if (existing_idx := _.findTenantIndex(new_acct.tenant_id)) {
                _.tenants.items[existing_idx].deinit(_.alloc);
                _.tenants.items[existing_idx] = new_acct;
            } else {
                _.tenants.append(_.alloc, new_acct) catch {
                    return BillingError.OutOfMemory;
                };
            }
            st_i += 1;
        }
        // Ownership of each TenantAccount transferred to _.tenants; free outer slice only.
        staged_tenants.deinit(_.alloc);

        return RestoreReport {
            tenants_restored: t_count,
            entries_restored: total_entries,
            holds_restored: total_holds,
            model_prices_restored: m_count,
            tool_prices_restored: tp_count,
            raw_bytes: raw.len,
            compressed_bytes: comp_payload.len,
        };
    }
}

export {
    BUDGET_TREE_MAX_NODES,
    BUDGET_TREE_NO_PARENT,
    BudgetNodeState,
    BudgetAllocationMode,
    BudgetExceededDimension,
    BudgetTreeStatus,
    BudgetTreeLimits,
    BudgetTreeNode,
    BudgetNode,
    BudgetSpawnResult,
    BudgetSpendResult,
    BudgetTreeStats,
    AgentBudgetTree,
    ModelRateCard,
    UsageEvent,
    AgentCostSummary,
    TopSpender,
    computeUsageCostMicroUsd,
    computeCacheSavingsMicroUsd,
    topSpenders,
    CostLedger,
} from "./budgetTree.cp";

