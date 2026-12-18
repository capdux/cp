// @cap/agent-model-router — Pure-CP, zero-FFI multi-tenant AI Agent LLM model router,
// cost/latency/quality Pareto optimizer, strict data-residency compliance engine,
// dynamic EMA latency & circuit-breaker fallback planner, and RFC 8878 Zstd ("MRT1")
// cold archive & lossless recovery engine for Capdux / CapClaw / CapCode.
//
// Architecture:
//   1. Multi-Dimensional Model Catalog (`ModelProfile`):
//      - Capability bitmask (`CAP_TOOL_CALL`, `CAP_VISION`, `CAP_REASONING`, `CAP_JSON_SCHEMA`,
//        `CAP_PROMPT_CACHE`, `CAP_STREAMING`, `CAP_CODE_EXEC`, `CAP_LONG_CONTEXT`).
//      - Context & output token window caps, per-million-token micro-USD pricing (input, output,
//        cached input), quality score (`0..10000`), data residency region (`US` / `EU` / `CN` /
//        `APAC` / `Local`), EMA latency tracking, and live health (`Healthy` / `Degraded` / `CircuitOpen`).
//   2. Four Routing Strategies & Hard Compliance Boundaries (`RoutingStrategy`):
//      - `CheapestQualified`: lowest estimated micro-USD cost among compliant qualified models.
//      - `LowestLatency`: lowest real-time EMA latency among compliant qualified models.
//      - `QualityFirst`: highest quality score within `max_cost_micro_usd` budget.
//      - `BalancedPareto`: pure-integer normalized weighted Pareto scoring across cost, latency,
//        and quality (configurable basis-point weights summing to 10,000).
//      - Strict Data Residency Compliance: tenants pinned to `EU` (GDPR) or `Local` (air-gapped
//        on-prem) NEVER cross regional boundaries even during cascading failover; returns
//        `NoQualifiedModel` if no compliant candidate survives filtering.
//      - Tenant allowlists, blocklists, provider blocklists, and per-request / default cost budgets.
//   3. Dynamic Health Feedback & Ordered Cascading Fallback Chains (`recordOutcome`, `routeAndPlanFallback`):
//      - Updates integer EMA latency on successful calls and resets consecutive failure streaks.
//      - Consecutive failures degrade models (`Degraded`) and trip the circuit breaker (`CircuitOpen`)
//        with configurable cooldown probing and manual `resetModelHealth` / `tripModelCircuit`.
//      - Every route call produces an ordered cascading fallback plan (`primary -> secondary -> fallback`)
//        plus detailed `ExcludedCandidate` diagnostics with exact `ExclusionReason` codes.
//   4. RFC 8878 Zstd ("MRT1") State Archive & Lossless Cold Recovery:
//      - 36-byte dual FNV-1a64 self-verifying `"MRT1"` binary frame compressed via `cap:pack`
//        `zstdCompressWithLevel` / `zstdDecompress`.
//      - Supports full-router and single-tenant privacy-isolated export (exporting only models
//        compliant with that tenant's residency policy), single-bit tamper detection
//        (`ChecksumMismatch`), and atomic staged cross-instance restore with 0-leak `errdefer`.
//
// Zero external C/FFI deps, explicit `std.mem.Allocator`, deterministic `~init()`/`deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";

pub const MRT_MAGIC: []const u8 = "MRT1";
pub const MRT_VERSION: u8 = 1;
pub const MRT_HEADER_SIZE: usize = 36;
pub const MRT_FLAG_ZSTD: u8 = 1;

// Capability bitmasks
pub const CAP_NONE: u32 = 0;
pub const CAP_TOOL_CALL: u32 = 1 << 0;
pub const CAP_VISION: u32 = 1 << 1;
pub const CAP_REASONING: u32 = 1 << 2;
pub const CAP_JSON_SCHEMA: u32 = 1 << 3;
pub const CAP_PROMPT_CACHE: u32 = 1 << 4;
pub const CAP_STREAMING: u32 = 1 << 5;
pub const CAP_CODE_EXEC: u32 = 1 << 6;
pub const CAP_LONG_CONTEXT: u32 = 1 << 7;

// Data residency region bitmasks
pub const REGION_MASK_US: u32 = 1 << 0;
pub const REGION_MASK_EU: u32 = 1 << 1;
pub const REGION_MASK_CN: u32 = 1 << 2;
pub const REGION_MASK_APAC: u32 = 1 << 3;
pub const REGION_MASK_LOCAL: u32 = 1 << 4;
pub const REGION_MASK_ALL: u32 = REGION_MASK_US | REGION_MASK_EU | REGION_MASK_CN | REGION_MASK_APAC | REGION_MASK_LOCAL;

// Default engine limits & scoring parameters
pub const DEFAULT_MAX_MODELS: usize = 512;
pub const DEFAULT_MAX_TENANTS: usize = 2_048;
pub const DEFAULT_MAX_FALLBACK_CHAIN: usize = 8;
pub const DEFAULT_DEGRADED_FAILURE_THRESHOLD: u32 = 1;
pub const DEFAULT_CIRCUIT_FAILURE_THRESHOLD: u32 = 3;
pub const DEFAULT_CIRCUIT_COOLDOWN_MS: i64 = 60_000;
pub const DEFAULT_EMA_ALPHA_BPS: u32 = 2_500;
pub const DEFAULT_DEGRADED_LATENCY_PENALTY_BPS: u32 = 5_000;
pub const DEFAULT_PREFERRED_PROVIDER_BONUS_BPS: u32 = 250;
pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 64 * 1024 * 1024;

pub const MAX_QUALITY_SCORE: u32 = 10_000;
pub const BPS_SCALE: u32 = 10_000;
pub const TOKENS_PER_MILLION: u64 = 1_000_000;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

// ============================================================================
// 1. Errors, Enums & Configuration
// ============================================================================

pub err ModelRouterError {
    OutOfMemory,
    InvalidConfig,
    EmptyModelId,
    EmptyProvider,
    EmptyTenantId,
    InvalidQualityScore,
    InvalidContextWindow,
    InvalidParetoWeights,
    InvalidResidencyMask,
    InvalidFallbackLimit,
    ModelAlreadyExists,
    ModelNotFound,
    ModelCapacityExceeded,
    TenantNotFound,
    TenantCapacityExceeded,
    NoQualifiedModel,
    ArchiveTooSmall,
    ArchiveTooLarge,
    InvalidArchiveMagic,
    UnsupportedArchiveVersion,
    UnsupportedArchiveFlags,
    ChecksumMismatch,
    CorruptArchive,
    ZstdError,
}

pub enum DataResidency: u8 {
    US = 0,
    EU = 1,
    CN = 2,
    APAC = 3,
    Local = 4,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .US => "US",
            .EU => "EU",
            .CN => "CN",
            .APAC => "APAC",
            .Local => "Local",
        };
    }

    pub fn bitMask(): u32 {
        return switch (_) {
            .US => REGION_MASK_US,
            .EU => REGION_MASK_EU,
            .CN => REGION_MASK_CN,
            .APAC => REGION_MASK_APAC,
            .Local => REGION_MASK_LOCAL,
        };
    }

    pub static fn fromU8(v: u8): DataResidency! {
        return switch (v) {
            0 => .US,
            1 => .EU,
            2 => .CN,
            3 => .APAC,
            4 => .Local,
            else => error.CorruptArchive,
        };
    }
}

pub enum ModelHealth: u8 {
    Healthy = 0,
    Degraded = 1,
    CircuitOpen = 2,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Healthy => "Healthy",
            .Degraded => "Degraded",
            .CircuitOpen => "CircuitOpen",
        };
    }

    pub static fn fromU8(v: u8): ModelHealth! {
        return switch (v) {
            0 => .Healthy,
            1 => .Degraded,
            2 => .CircuitOpen,
            else => error.CorruptArchive,
        };
    }
}

pub enum RoutingStrategy: u8 {
    CheapestQualified = 0,
    LowestLatency = 1,
    QualityFirst = 2,
    BalancedPareto = 3,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .CheapestQualified => "CheapestQualified",
            .LowestLatency => "LowestLatency",
            .QualityFirst => "QualityFirst",
            .BalancedPareto => "BalancedPareto",
        };
    }

    pub static fn fromU8(v: u8): RoutingStrategy! {
        return switch (v) {
            0 => .CheapestQualified,
            1 => .LowestLatency,
            2 => .QualityFirst,
            3 => .BalancedPareto,
            else => error.CorruptArchive,
        };
    }
}

pub enum ExclusionReason: u8 {
    ModelDisabled = 0,
    CircuitOpen = 1,
    ResidencyViolation = 2,
    MissingCapability = 3,
    ContextWindowExceeded = 4,
    TenantBlocked = 5,
    NotInTenantAllowlist = 6,
    BudgetExceeded = 7,
    ProviderBlocked = 8,
    DegradedDisallowed = 9,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .ModelDisabled => "ModelDisabled",
            .CircuitOpen => "CircuitOpen",
            .ResidencyViolation => "ResidencyViolation",
            .MissingCapability => "MissingCapability",
            .ContextWindowExceeded => "ContextWindowExceeded",
            .TenantBlocked => "TenantBlocked",
            .NotInTenantAllowlist => "NotInTenantAllowlist",
            .BudgetExceeded => "BudgetExceeded",
            .ProviderBlocked => "ProviderBlocked",
            .DegradedDisallowed => "DegradedDisallowed",
        };
    }

    pub static fn fromU8(v: u8): ExclusionReason! {
        return switch (v) {
            0 => .ModelDisabled,
            1 => .CircuitOpen,
            2 => .ResidencyViolation,
            3 => .MissingCapability,
            4 => .ContextWindowExceeded,
            5 => .TenantBlocked,
            6 => .NotInTenantAllowlist,
            7 => .BudgetExceeded,
            8 => .ProviderBlocked,
            9 => .DegradedDisallowed,
            else => error.CorruptArchive,
        };
    }
}

pub struct ParetoWeights {
    cost_weight_bps: u32 = 3_500,
    latency_weight_bps: u32 = 3_000,
    quality_weight_bps: u32 = 3_500,

    pub fn validate(): void! {
        const sum: u64 = @as(u64, _.cost_weight_bps) + @as(u64, _.latency_weight_bps) + @as(u64, _.quality_weight_bps);
        if (sum != @as(u64, BPS_SCALE)) {
            return error.InvalidParetoWeights;
        }
    }
}

pub struct ModelRouterConfig {
    max_models: usize = DEFAULT_MAX_MODELS,
    max_tenants: usize = DEFAULT_MAX_TENANTS,
    max_fallback_chain: usize = DEFAULT_MAX_FALLBACK_CHAIN,
    degraded_failure_threshold: u32 = DEFAULT_DEGRADED_FAILURE_THRESHOLD,
    circuit_failure_threshold: u32 = DEFAULT_CIRCUIT_FAILURE_THRESHOLD,
    circuit_cooldown_ms: i64 = DEFAULT_CIRCUIT_COOLDOWN_MS,
    ema_alpha_bps: u32 = DEFAULT_EMA_ALPHA_BPS,
    degraded_latency_penalty_bps: u32 = DEFAULT_DEGRADED_LATENCY_PENALTY_BPS,
    preferred_provider_bonus_bps: u32 = DEFAULT_PREFERRED_PROVIDER_BONUS_BPS,
    default_pareto_weights: ParetoWeights = ParetoWeights {},
    default_zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
    max_archive_bytes: usize = DEFAULT_MAX_ARCHIVE_BYTES,

    pub fn validate(): void! {
        if (_.max_models == 0 or _.max_tenants == 0 or _.max_fallback_chain == 0) {
            return error.InvalidConfig;
        }
        if (_.degraded_failure_threshold == 0 or _.circuit_failure_threshold == 0) {
            return error.InvalidConfig;
        }
        if (_.degraded_failure_threshold > _.circuit_failure_threshold) {
            return error.InvalidConfig;
        }
        if (_.circuit_cooldown_ms < 0) {
            return error.InvalidConfig;
        }
        if (_.ema_alpha_bps == 0 or _.ema_alpha_bps > BPS_SCALE) {
            return error.InvalidConfig;
        }
        if (_.default_zstd_level < 1 or _.default_zstd_level > 19) {
            return error.InvalidConfig;
        }
        if (_.max_archive_bytes < MRT_HEADER_SIZE) {
            return error.InvalidConfig;
        }
        _.default_pareto_weights.validate()?;
    }
}

// ============================================================================
// 2. Pure Mathematical & Utility Functions
// ============================================================================

pub fn computeFnv1a64(data: []const u8): u64 {
    let h: u64 = FNV_OFFSET_BASIS;
    let i: usize = 0;
    while (i < data.len) {
        h ^= @as(u64, data[i]);
        h *%= FNV_PRIME;
        i += 1;
    }
    return h;
}

pub fn residencyMaskContains(mask: u32, region: DataResidency): bool {
    return (mask & region.bitMask()) != 0;
}

pub fn estimateRequestCostMicroUsd(
    input_tokens: u64,
    output_tokens: u64,
    cached_input_tokens: u64,
    input_price_per_m: u64,
    output_price_per_m: u64,
    cached_price_per_m: u64,
): u64 {
    const billable_cached: u64 = if (cached_input_tokens > input_tokens) input_tokens else cached_input_tokens;
    const uncached_input: u64 = input_tokens - billable_cached;

    const in_num: u128 = @as(u128, uncached_input) * @as(u128, input_price_per_m);
    const out_num: u128 = @as(u128, output_tokens) * @as(u128, output_price_per_m);
    const cache_num: u128 = @as(u128, billable_cached) * @as(u128, cached_price_per_m);
    const total_num: u128 = in_num + out_num + cache_num;

    if (total_num == 0) return 0;

    // Rounded up to nearest micro-USD when non-zero so tiny requests never round to free erroneously
    const denom: u128 = @as(u128, TOKENS_PER_MILLION);
    const rounded: u128 = (total_num + denom - 1) / denom;
    if (rounded > @as(u128, std.math.maxInt(u64))) {
        return std.math.maxInt(u64);
    }
    return @as(u64, @intCast(rounded));
}

pub fn computeEmaLatencyMs(prev_ema_ms: u32, sample_ms: u32, alpha_bps: u32): u32 {
    if (prev_ema_ms == 0) return sample_ms;
    const a: u64 = if (alpha_bps > BPS_SCALE) @as(u64, BPS_SCALE) else @as(u64, alpha_bps);
    const inv: u64 = @as(u64, BPS_SCALE) - a;
    const blended: u64 = (@as(u64, sample_ms) * a + @as(u64, prev_ema_ms) * inv + @as(u64, BPS_SCALE / 2)) / @as(u64, BPS_SCALE);
    if (blended > @as(u64, std.math.maxInt(u32))) {
        return std.math.maxInt(u32);
    }
    return @as(u32, @intCast(blended));
}

fn appendDelimited(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), first: *bool, label: []const u8): void! {
    if (!first.*) {
        out.appendSlice(alloc, "|") catch return error.OutOfMemory;
    }
    out.appendSlice(alloc, label) catch return error.OutOfMemory;
    first.* = false;
}

pub fn formatCapabilityMask(alloc: std.mem.Allocator, mask: u32): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    if (mask == CAP_NONE) {
        out.appendSlice(alloc, "none") catch return error.OutOfMemory;
        return out.toOwnedSlice(alloc) catch return error.OutOfMemory;
    }

    let first = true;
    if ((mask & CAP_TOOL_CALL) != 0) appendDelimited(alloc, &out, &first, "tool_call")?;
    if ((mask & CAP_VISION) != 0) appendDelimited(alloc, &out, &first, "vision")?;
    if ((mask & CAP_REASONING) != 0) appendDelimited(alloc, &out, &first, "reasoning")?;
    if ((mask & CAP_JSON_SCHEMA) != 0) appendDelimited(alloc, &out, &first, "json_schema")?;
    if ((mask & CAP_PROMPT_CACHE) != 0) appendDelimited(alloc, &out, &first, "prompt_cache")?;
    if ((mask & CAP_STREAMING) != 0) appendDelimited(alloc, &out, &first, "streaming")?;
    if ((mask & CAP_CODE_EXEC) != 0) appendDelimited(alloc, &out, &first, "code_exec")?;
    if ((mask & CAP_LONG_CONTEXT) != 0) appendDelimited(alloc, &out, &first, "long_context")?;

    return out.toOwnedSlice(alloc) catch return error.OutOfMemory;
}

pub fn formatResidencyMask(alloc: std.mem.Allocator, mask: u32): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    if (mask == 0) {
        out.appendSlice(alloc, "none") catch return error.OutOfMemory;
        return out.toOwnedSlice(alloc) catch return error.OutOfMemory;
    }

    let first = true;
    if (residencyMaskContains(mask, .US)) appendDelimited(alloc, &out, &first, "US")?;
    if (residencyMaskContains(mask, .EU)) appendDelimited(alloc, &out, &first, "EU")?;
    if (residencyMaskContains(mask, .CN)) appendDelimited(alloc, &out, &first, "CN")?;
    if (residencyMaskContains(mask, .APAC)) appendDelimited(alloc, &out, &first, "APAC")?;
    if (residencyMaskContains(mask, .Local)) appendDelimited(alloc, &out, &first, "Local")?;

    return out.toOwnedSlice(alloc) catch return error.OutOfMemory;
}

// ============================================================================
// 3. Public Input, View & Archive Structs
// ============================================================================

pub struct ModelProfileInput {
    model_id: []const u8,
    provider: []const u8,
    display_name: []const u8 = "",
    capabilities: u32 = CAP_TOOL_CALL,
    max_context_tokens: u32 = 128_000,
    max_output_tokens: u32 = 8_192,
    input_price_micro_usd_per_m: u64 = 0,
    output_price_micro_usd_per_m: u64 = 0,
    cached_input_price_micro_usd_per_m: u64 = 0,
    quality_score: u32 = 7_500,
    residency: DataResidency = .US,
    initial_latency_ms: u32 = 500,
    enabled: bool = true,
    now_ms: i64 = 0,
}

pub struct ModelProfileView {
    alloc: std.mem.Allocator,
    model_id: []u8,
    provider: []u8,
    display_name: []u8,
    capabilities: u32,
    max_context_tokens: u32,
    max_output_tokens: u32,
    input_price_micro_usd_per_m: u64,
    output_price_micro_usd_per_m: u64,
    cached_input_price_micro_usd_per_m: u64,
    quality_score: u32,
    residency: DataResidency,
    ema_latency_ms: u32,
    health: ModelHealth,
    enabled: bool,
    consecutive_failures: u32,
    total_requests: u64,
    total_successes: u64,
    total_failures: u64,
    total_actual_cost_micro_usd: u64,
    circuit_opened_at_ms: i64,
    last_outcome_at_ms: i64,
    deinitialized: bool = false,

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        _.alloc.free(_.model_id);
        _.alloc.free(_.provider);
        _.alloc.free(_.display_name);
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct ModelProfileList {
    alloc: std.mem.Allocator,
    items: []ModelProfileView,
    deinitialized: bool = false,

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        let i: usize = 0;
        while (i < _.items.len) {
            _.items[i].deinit();
            i += 1;
        }
        _.alloc.free(_.items);
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct TenantPolicyInput {
    tenant_id: []const u8,
    allowed_residency_mask: u32 = REGION_MASK_ALL,
    default_strategy: RoutingStrategy = .BalancedPareto,
    default_max_cost_micro_usd: u64 = 0,
    allow_degraded_fallback: bool = true,
    allowed_models: []const []const u8 = &.{},
    blocked_models: []const []const u8 = &.{},
    blocked_providers: []const []const u8 = &.{},
    pareto_weights: ParetoWeights? = null,
    now_ms: i64 = 0,
}

pub struct TenantPolicyView {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    allowed_residency_mask: u32,
    default_strategy: RoutingStrategy,
    default_max_cost_micro_usd: u64,
    allow_degraded_fallback: bool,
    allowed_models: [][]u8,
    blocked_models: [][]u8,
    blocked_providers: [][]u8,
    has_custom_pareto: bool,
    pareto_weights: ParetoWeights,
    deinitialized: bool = false,

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        _.alloc.free(_.tenant_id);
        freeStringSlice(_.alloc, _.allowed_models);
        freeStringSlice(_.alloc, _.blocked_models);
        freeStringSlice(_.alloc, _.blocked_providers);
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct RouteRequest {
    tenant_id: []const u8,
    strategy: RoutingStrategy? = null,
    required_capabilities: u32 = CAP_NONE,
    estimated_input_tokens: u32 = 1_000,
    estimated_output_tokens: u32 = 500,
    estimated_cached_tokens: u32 = 0,
    max_cost_micro_usd: u64 = 0,
    max_fallback_count: usize = 3,
    preferred_provider: ([]const u8)? = null,
    pareto_weights: ParetoWeights? = null,
    now_ms: i64 = 0,
}

pub struct RankedCandidate {
    alloc: std.mem.Allocator,
    rank: u32,
    model_id: []u8,
    provider: []u8,
    residency: DataResidency,
    health: ModelHealth,
    estimated_cost_micro_usd: u64,
    ema_latency_ms: u32,
    quality_score: u32,
    pareto_score: u32,
    deinitialized: bool = false,

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        _.alloc.free(_.model_id);
        _.alloc.free(_.provider);
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct ExcludedCandidate {
    alloc: std.mem.Allocator,
    model_id: []u8,
    provider: []u8,
    residency: DataResidency,
    reason: ExclusionReason,
    detail_value: u64,
    deinitialized: bool = false,

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        _.alloc.free(_.model_id);
        _.alloc.free(_.provider);
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct RoutePlan {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    strategy_used: RoutingStrategy,
    candidates: []RankedCandidate,
    excluded: []ExcludedCandidate,
    deinitialized: bool = false,

    pub fn primary(*_): *const RankedCandidate {
        return &_.candidates[0];
    }

    pub fn fallbackCount(): usize {
        if (_.candidates.len <= 1) return 0;
        return _.candidates.len - 1;
    }

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        _.alloc.free(_.tenant_id);
        let i: usize = 0;
        while (i < _.candidates.len) {
            _.candidates[i].deinit();
            i += 1;
        }
        _.alloc.free(_.candidates);
        let j: usize = 0;
        while (j < _.excluded.len) {
            _.excluded[j].deinit();
            j += 1;
        }
        _.alloc.free(_.excluded);
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct OutcomeInput {
    tenant_id: ([]const u8)? = null,
    model_id: []const u8,
    success: bool,
    latency_ms: u32 = 0,
    actual_cost_micro_usd: u64 = 0,
    now_ms: i64 = 0,
}

pub struct OutcomeReport {
    previous_health: ModelHealth,
    current_health: ModelHealth,
    ema_latency_ms: u32,
    consecutive_failures: u32,
    tripped_circuit: bool,
}

pub struct RouterMetrics {
    model_count: usize,
    healthy_models: usize,
    degraded_models: usize,
    circuit_open_models: usize,
    disabled_models: usize,
    tenant_count: usize,
    total_route_requests: u64,
    total_route_failures: u64,
    total_residency_blocks: u64,
    total_budget_blocks: u64,
    total_outcomes_recorded: u64,
    total_circuit_trips: u64,
    total_actual_cost_micro_usd: u64,
}

pub struct TenantRoutingStatsView {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    allowed_residency_mask: u32,
    default_strategy: RoutingStrategy,
    route_requests: u64,
    route_failures: u64,
    residency_blocks: u64,
    budget_blocks: u64,
    outcomes_recorded: u64,
    total_actual_cost_micro_usd: u64,
    deinitialized: bool = false,

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        _.alloc.free(_.tenant_id);
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }
}

pub struct ArchiveHeader {
    version: u8,
    flags: u8,
    model_count: u16,
    raw_len: u32,
    compressed_len: u32,
    tenant_count: u32,
    raw_fnv64: u64,
    compressed_fnv64: u64,

    pub fn compressionRatioBps(): u32 {
        if (_.raw_len == 0) return BPS_SCALE;
        const scaled: u64 = (@as(u64, _.compressed_len) * @as(u64, BPS_SCALE)) / @as(u64, _.raw_len);
        if (scaled > @as(u64, std.math.maxInt(u32))) return std.math.maxInt(u32);
        return @as(u32, @intCast(scaled));
    }
}

pub struct ArchiveImportReport {
    models_imported: usize,
    tenants_imported: usize,
    raw_bytes: usize,
    compressed_bytes: usize,
}

// ============================================================================
// 4. Internal Owned Records & Helpers
// ============================================================================

fn dupStr(alloc: std.mem.Allocator, s: []const u8): []u8! {
    return alloc.dupe(u8, s) catch return error.OutOfMemory;
}

fn freeStringSlice(alloc: std.mem.Allocator, list: [][]u8) {
    let i: usize = 0;
    while (i < list.len) {
        alloc.free(list[i]);
        i += 1;
    }
    alloc.free(list);
}

fn cloneStringArrayList(alloc: std.mem.Allocator, src: []const []const u8): std.ArrayListUnmanaged([]u8)! {
    let list: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        let k: usize = 0;
        while (k < list.items.len) {
            alloc.free(list.items[k]);
            k += 1;
        }
        list.deinit(alloc);
    }

    let i: usize = 0;
    while (i < src.len) {
        if (src[i].len > 0) {
            const copy = dupStr(alloc, src[i])?;
            errdefer alloc.free(copy);
            list.append(alloc, copy) catch return error.OutOfMemory;
        }
        i += 1;
    }
    return list;
}

fn cloneOwnedStringSlice(alloc: std.mem.Allocator, src: []const []u8): [][]u8! {
    let out = alloc.alloc([]u8, src.len) catch return error.OutOfMemory;
    let built: usize = 0;
    errdefer {
        let k: usize = 0;
        while (k < built) {
            alloc.free(out[k]);
            k += 1;
        }
        alloc.free(out);
    }

    while (built < src.len) {
        out[built] = dupStr(alloc, src[built])?;
        built += 1;
    }
    return out;
}

fn containsStr(list: []const []u8, needle: []const u8): bool {
    let i: usize = 0;
    while (i < list.len) {
        if (std.mem.eql(u8, list[i], needle)) return true;
        i += 1;
    }
    return false;
}

fn freeOwnedArrayList(alloc: std.mem.Allocator, list: *std.ArrayListUnmanaged([]u8)) {
    let i: usize = 0;
    while (i < list.items.len) {
        alloc.free(list.items[i]);
        i += 1;
    }
    list.deinit(alloc);
}

struct ModelEntry {
    model_id: []u8,
    provider: []u8,
    display_name: []u8,
    capabilities: u32,
    max_context_tokens: u32,
    max_output_tokens: u32,
    input_price_micro_usd_per_m: u64,
    output_price_micro_usd_per_m: u64,
    cached_input_price_micro_usd_per_m: u64,
    quality_score: u32,
    residency: DataResidency,
    ema_latency_ms: u32,
    health: ModelHealth,
    enabled: bool,
    consecutive_failures: u32,
    total_requests: u64,
    total_successes: u64,
    total_failures: u64,
    total_actual_cost_micro_usd: u64,
    circuit_opened_at_ms: i64,
    last_outcome_at_ms: i64,
    created_at_ms: i64,
    updated_at_ms: i64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.model_id);
        alloc.free(_.provider);
        alloc.free(_.display_name);
    }

    fn toView(alloc: std.mem.Allocator): ModelProfileView! {
        const mid = dupStr(alloc, _.model_id)?;
        errdefer alloc.free(mid);
        const prov = dupStr(alloc, _.provider)?;
        errdefer alloc.free(prov);
        const disp = dupStr(alloc, _.display_name)?;
        errdefer alloc.free(disp);

        return ModelProfileView {
            alloc: alloc,
            model_id: mid,
            provider: prov,
            display_name: disp,
            capabilities: _.capabilities,
            max_context_tokens: _.max_context_tokens,
            max_output_tokens: _.max_output_tokens,
            input_price_micro_usd_per_m: _.input_price_micro_usd_per_m,
            output_price_micro_usd_per_m: _.output_price_micro_usd_per_m,
            cached_input_price_micro_usd_per_m: _.cached_input_price_micro_usd_per_m,
            quality_score: _.quality_score,
            residency: _.residency,
            ema_latency_ms: _.ema_latency_ms,
            health: _.health,
            enabled: _.enabled,
            consecutive_failures: _.consecutive_failures,
            total_requests: _.total_requests,
            total_successes: _.total_successes,
            total_failures: _.total_failures,
            total_actual_cost_micro_usd: _.total_actual_cost_micro_usd,
            circuit_opened_at_ms: _.circuit_opened_at_ms,
            last_outcome_at_ms: _.last_outcome_at_ms,
            deinitialized: false,
        };
    }
}

struct TenantPolicyEntry {
    tenant_id: []u8,
    allowed_residency_mask: u32,
    default_strategy: RoutingStrategy,
    default_max_cost_micro_usd: u64,
    allow_degraded_fallback: bool,
    allowed_models: std.ArrayListUnmanaged([]u8),
    blocked_models: std.ArrayListUnmanaged([]u8),
    blocked_providers: std.ArrayListUnmanaged([]u8),
    has_custom_pareto: bool,
    pareto_weights: ParetoWeights,
    route_requests: u64,
    route_failures: u64,
    residency_blocks: u64,
    budget_blocks: u64,
    outcomes_recorded: u64,
    total_actual_cost_micro_usd: u64,
    created_at_ms: i64,
    updated_at_ms: i64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.tenant_id);
        freeOwnedArrayList(alloc, &_.allowed_models);
        freeOwnedArrayList(alloc, &_.blocked_models);
        freeOwnedArrayList(alloc, &_.blocked_providers);
    }

    fn toView(alloc: std.mem.Allocator): TenantPolicyView! {
        const tid = dupStr(alloc, _.tenant_id)?;
        errdefer alloc.free(tid);
        const allow = cloneOwnedStringSlice(alloc, _.allowed_models.items)?;
        errdefer freeStringSlice(alloc, allow);
        const block = cloneOwnedStringSlice(alloc, _.blocked_models.items)?;
        errdefer freeStringSlice(alloc, block);
        const block_prov = cloneOwnedStringSlice(alloc, _.blocked_providers.items)?;
        errdefer freeStringSlice(alloc, block_prov);

        return TenantPolicyView {
            alloc: alloc,
            tenant_id: tid,
            allowed_residency_mask: _.allowed_residency_mask,
            default_strategy: _.default_strategy,
            default_max_cost_micro_usd: _.default_max_cost_micro_usd,
            allow_degraded_fallback: _.allow_degraded_fallback,
            allowed_models: allow,
            blocked_models: block,
            blocked_providers: block_prov,
            has_custom_pareto: _.has_custom_pareto,
            pareto_weights: _.pareto_weights,
            deinitialized: false,
        };
    }

    fn toStatsView(alloc: std.mem.Allocator): TenantRoutingStatsView! {
        const tid = dupStr(alloc, _.tenant_id)?;
        return TenantRoutingStatsView {
            alloc: alloc,
            tenant_id: tid,
            allowed_residency_mask: _.allowed_residency_mask,
            default_strategy: _.default_strategy,
            route_requests: _.route_requests,
            route_failures: _.route_failures,
            residency_blocks: _.residency_blocks,
            budget_blocks: _.budget_blocks,
            outcomes_recorded: _.outcomes_recorded,
            total_actual_cost_micro_usd: _.total_actual_cost_micro_usd,
            deinitialized: false,
        };
    }
}

struct CandidateScratch {
    model_idx: usize,
    effective_health: ModelHealth,
    estimated_cost: u64,
    effective_latency: u32,
    raw_latency: u32,
    quality_score: u32,
    pareto_score: u32,
    preferred_match: bool,
}

// ============================================================================
// 5. Binary Serialization Helpers ("MRT1" Frame Format)
// ============================================================================

struct BinWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),

    static fn init(alloc: std.mem.Allocator): BinWriter {
        return BinWriter { alloc: alloc, buf: .empty };
    }

    fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }

    fn writeU8(*_, v: u8): void! {
        _.buf.append(_.alloc, v) catch return error.OutOfMemory;
    }

    fn writeBool(*_, v: bool): void! {
        _.writeU8(if (v) 1 else 0)?;
    }

    fn writeU32Le(*_, v: u32): void! {
        let tmp: [4]u8 = undefined;
        std.mem.writeInt(u32, &tmp, v, .little);
        _.buf.appendSlice(_.alloc, &tmp) catch return error.OutOfMemory;
    }

    fn writeU64Le(*_, v: u64): void! {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(u64, &tmp, v, .little);
        _.buf.appendSlice(_.alloc, &tmp) catch return error.OutOfMemory;
    }

    fn writeI64Le(*_, v: i64): void! {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(i64, &tmp, v, .little);
        _.buf.appendSlice(_.alloc, &tmp) catch return error.OutOfMemory;
    }

    fn writeBytes(*_, s: []const u8): void! {
        if (s.len > std.math.maxInt(u32)) return error.ArchiveTooLarge;
        _.writeU32Le(@as(u32, @intCast(s.len)))?;
        _.buf.appendSlice(_.alloc, s) catch return error.OutOfMemory;
    }

    fn writeStringList(*_, list: []const []u8): void! {
        if (list.len > std.math.maxInt(u32)) return error.ArchiveTooLarge;
        _.writeU32Le(@as(u32, @intCast(list.len)))?;
        let i: usize = 0;
        while (i < list.len) {
            _.writeBytes(list[i])?;
            i += 1;
        }
    }
}

struct BinReader {
    data: []const u8,
    pos: usize,

    static fn init(data: []const u8): BinReader {
        return BinReader { data: data, pos: 0 };
    }

    fn remaining(): usize {
        return _.data.len - _.pos;
    }

    fn readU8(*_): u8! {
        if (_.remaining() < 1) return error.CorruptArchive;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readBool(*_): bool! {
        const v = _.readU8()?;
        if (v == 0) return false;
        if (v == 1) return true;
        return error.CorruptArchive;
    }

    fn readU32Le(*_): u32! {
        if (_.remaining() < 4) return error.CorruptArchive;
        const v = std.mem.readInt(u32, _.data[_.pos .. _.pos + 4][0..4], .little);
        _.pos += 4;
        return v;
    }

    fn readU64Le(*_): u64! {
        if (_.remaining() < 8) return error.CorruptArchive;
        const v = std.mem.readInt(u64, _.data[_.pos .. _.pos + 8][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readI64Le(*_): i64! {
        if (_.remaining() < 8) return error.CorruptArchive;
        const v = std.mem.readInt(i64, _.data[_.pos .. _.pos + 8][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readSlice(*_): []const u8! {
        const n = @as(usize, _.readU32Le()?);
        if (_.remaining() < n) return error.CorruptArchive;
        const s = _.data[_.pos .. _.pos + n];
        _.pos += n;
        return s;
    }

    fn readDupStr(*_, alloc: std.mem.Allocator): []u8! {
        const s = _.readSlice()?;
        return dupStr(alloc, s);
    }

    fn readStringList(*_, alloc: std.mem.Allocator): std.ArrayListUnmanaged([]u8)! {
        const cnt = @as(usize, _.readU32Le()?);
        if (cnt > 4_096) return error.CorruptArchive;

        let list: std.ArrayListUnmanaged([]u8) = .empty;
        errdefer freeOwnedArrayList(alloc, &list);

        let i: usize = 0;
        while (i < cnt) {
            const s = _.readDupStr(alloc)?;
            errdefer alloc.free(s);
            list.append(alloc, s) catch return error.OutOfMemory;
            i += 1;
        }
        return list;
    }
}

pub fn inspectArchiveHeader(archive: []const u8): ArchiveHeader! {
    if (archive.len < MRT_HEADER_SIZE) {
        return error.ArchiveTooSmall;
    }
    if (!std.mem.eql(u8, archive[0..4], MRT_MAGIC)) {
        return error.InvalidArchiveMagic;
    }
    const version = archive[4];
    if (version != MRT_VERSION) {
        return error.UnsupportedArchiveVersion;
    }
    const flags = archive[5];
    if ((flags & ~MRT_FLAG_ZSTD) != 0) {
        return error.UnsupportedArchiveFlags;
    }

    const model_count = std.mem.readInt(u16, archive[6..8][0..2], .little);
    const raw_len = std.mem.readInt(u32, archive[8..12][0..4], .little);
    const comp_len = std.mem.readInt(u32, archive[12..16][0..4], .little);
    const tenant_count = std.mem.readInt(u32, archive[16..20][0..4], .little);
    const raw_fnv64 = std.mem.readInt(u64, archive[20..28][0..8], .little);
    const comp_fnv64 = std.mem.readInt(u64, archive[28..36][0..8], .little);

    if (MRT_HEADER_SIZE + @as(usize, comp_len) != archive.len) {
        return error.CorruptArchive;
    }

    const comp_payload = archive[MRT_HEADER_SIZE..];
    if (computeFnv1a64(comp_payload) != comp_fnv64) {
        return error.ChecksumMismatch;
    }

    return ArchiveHeader {
        version: version,
        flags: flags,
        model_count: model_count,
        raw_len: raw_len,
        compressed_len: comp_len,
        tenant_count: tenant_count,
        raw_fnv64: raw_fnv64,
        compressed_fnv64: comp_fnv64,
    };
}

// ============================================================================
// 6. ModelRouter — Core Multi-Tenant Routing, Compliance & Fallback Engine
// ============================================================================

pub struct ModelRouter {
    alloc: std.mem.Allocator,
    config: ModelRouterConfig,
    models: std.ArrayListUnmanaged(ModelEntry),
    tenants: std.ArrayListUnmanaged(TenantPolicyEntry),
    total_route_requests: u64,
    total_route_failures: u64,
    total_residency_blocks: u64,
    total_budget_blocks: u64,
    total_outcomes_recorded: u64,
    total_circuit_trips: u64,
    total_actual_cost_micro_usd: u64,
    deinitialized: bool,

    pub static fn init(alloc: std.mem.Allocator): ModelRouter! {
        return ModelRouter.initWithConfig(alloc, ModelRouterConfig {});
    }

    pub static fn initWithConfig(alloc: std.mem.Allocator, config: ModelRouterConfig): ModelRouter! {
        config.validate()?;
        return ModelRouter {
            alloc: alloc,
            config: config,
            models: .empty,
            tenants: .empty,
            total_route_requests: 0,
            total_route_failures: 0,
            total_residency_blocks: 0,
            total_budget_blocks: 0,
            total_outcomes_recorded: 0,
            total_circuit_trips: 0,
            total_actual_cost_micro_usd: 0,
            deinitialized: false,
        };
    }

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        let i: usize = 0;
        while (i < _.models.items.len) {
            _.models.items[i].deinit(_.alloc);
            i += 1;
        }
        _.models.deinit(_.alloc);

        let j: usize = 0;
        while (j < _.tenants.items.len) {
            _.tenants.items[j].deinit(_.alloc);
            j += 1;
        }
        _.tenants.deinit(_.alloc);
        _.deinitialized = true;
    }

    ~init() {
        _.deinit();
    }

    // ------------------------------------------------------------------------
    // 6.1 Model Catalog Management
    // ------------------------------------------------------------------------

    fn findModelIndex(model_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.models.items.len) {
            if (std.mem.eql(u8, _.models.items[i].model_id, model_id)) return i;
            i += 1;
        }
        return null;
    }

    pub fn hasModel(model_id: []const u8): bool {
        return _.findModelIndex(model_id) != null;
    }

    pub fn modelCount(): usize {
        return _.models.items.len;
    }

    pub fn registerModel(*_, input: ModelProfileInput): void! {
        if (input.model_id.len == 0) return error.EmptyModelId;
        if (input.provider.len == 0) return error.EmptyProvider;
        if (input.quality_score > MAX_QUALITY_SCORE) return error.InvalidQualityScore;
        if (input.max_context_tokens == 0 or input.max_output_tokens == 0) return error.InvalidContextWindow;
        if (input.max_output_tokens > input.max_context_tokens) return error.InvalidContextWindow;

        if (_.findModelIndex(input.model_id) != null) {
            return error.ModelAlreadyExists;
        }
        if (_.models.items.len >= _.config.max_models) {
            return error.ModelCapacityExceeded;
        }

        const mid = dupStr(_.alloc, input.model_id)?;
        errdefer _.alloc.free(mid);
        const prov = dupStr(_.alloc, input.provider)?;
        errdefer _.alloc.free(prov);
        const disp_src = if (input.display_name.len > 0) input.display_name else input.model_id;
        const disp = dupStr(_.alloc, disp_src)?;
        errdefer _.alloc.free(disp);

        const entry = ModelEntry {
            model_id: mid,
            provider: prov,
            display_name: disp,
            capabilities: input.capabilities,
            max_context_tokens: input.max_context_tokens,
            max_output_tokens: input.max_output_tokens,
            input_price_micro_usd_per_m: input.input_price_micro_usd_per_m,
            output_price_micro_usd_per_m: input.output_price_micro_usd_per_m,
            cached_input_price_micro_usd_per_m: input.cached_input_price_micro_usd_per_m,
            quality_score: input.quality_score,
            residency: input.residency,
            ema_latency_ms: input.initial_latency_ms,
            health: .Healthy,
            enabled: input.enabled,
            consecutive_failures: 0,
            total_requests: 0,
            total_successes: 0,
            total_failures: 0,
            total_actual_cost_micro_usd: 0,
            circuit_opened_at_ms: 0,
            last_outcome_at_ms: 0,
            created_at_ms: input.now_ms,
            updated_at_ms: input.now_ms,
        };

        _.models.append(_.alloc, entry) catch return error.OutOfMemory;
    }

    pub fn updateModelPricing(
        *_,
        model_id: []const u8,
        input_price_per_m: u64,
        output_price_per_m: u64,
        cached_price_per_m: u64,
        now_ms: i64,
    ): void! {
        if (model_id.len == 0) return error.EmptyModelId;
        const idx = _.findModelIndex(model_id) orelse return error.ModelNotFound;
        let m = &_.models.items[idx];
        m.input_price_micro_usd_per_m = input_price_per_m;
        m.output_price_micro_usd_per_m = output_price_per_m;
        m.cached_input_price_micro_usd_per_m = cached_price_per_m;
        m.updated_at_ms = now_ms;
    }

    pub fn setModelEnabled(*_, model_id: []const u8, enabled: bool, now_ms: i64): void! {
        if (model_id.len == 0) return error.EmptyModelId;
        const idx = _.findModelIndex(model_id) orelse return error.ModelNotFound;
        let m = &_.models.items[idx];
        m.enabled = enabled;
        m.updated_at_ms = now_ms;
    }

    pub fn removeModel(*_, model_id: []const u8): void! {
        if (model_id.len == 0) return error.EmptyModelId;
        const idx = _.findModelIndex(model_id) orelse return error.ModelNotFound;
        let removed = _.models.orderedRemove(idx);
        removed.deinit(_.alloc);
    }

    pub fn getModelProfile(alloc: std.mem.Allocator, model_id: []const u8): ModelProfileView! {
        if (model_id.len == 0) return error.EmptyModelId;
        const idx = _.findModelIndex(model_id) orelse return error.ModelNotFound;
        return _.models.items[idx].toView(alloc);
    }

    pub fn listModels(alloc: std.mem.Allocator): ModelProfileList! {
        const n = _.models.items.len;
        let out = alloc.alloc(ModelProfileView, n) catch return error.OutOfMemory;
        let built: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < built) {
                out[k].deinit();
                k += 1;
            }
            alloc.free(out);
        }

        while (built < n) {
            out[built] = _.models.items[built].toView(alloc)?;
            built += 1;
        }

        return ModelProfileList {
            alloc: alloc,
            items: out,
            deinitialized: false,
        };
    }

    // ------------------------------------------------------------------------
    // 6.2 Tenant Compliance & Policy Management
    // ------------------------------------------------------------------------

    fn findTenantIndex(tenant_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            if (std.mem.eql(u8, _.tenants.items[i].tenant_id, tenant_id)) return i;
            i += 1;
        }
        return null;
    }

    pub fn hasTenant(tenant_id: []const u8): bool {
        return _.findTenantIndex(tenant_id) != null;
    }

    pub fn tenantCount(): usize {
        return _.tenants.items.len;
    }

    pub fn upsertTenantPolicy(*_, input: TenantPolicyInput): void! {
        if (input.tenant_id.len == 0) return error.EmptyTenantId;
        if (input.allowed_residency_mask == 0 or (input.allowed_residency_mask & ~REGION_MASK_ALL) != 0) {
            return error.InvalidResidencyMask;
        }

        let has_custom = false;
        let weights = _.config.default_pareto_weights;
        if (pw := input.pareto_weights) {
            pw.validate()?;
            has_custom = true;
            weights = pw;
        }

        let allow = cloneStringArrayList(_.alloc, input.allowed_models)?;
        errdefer freeOwnedArrayList(_.alloc, &allow);
        let block = cloneStringArrayList(_.alloc, input.blocked_models)?;
        errdefer freeOwnedArrayList(_.alloc, &block);
        let block_prov = cloneStringArrayList(_.alloc, input.blocked_providers)?;
        errdefer freeOwnedArrayList(_.alloc, &block_prov);

        if (idx := _.findTenantIndex(input.tenant_id)) {
            let t = &_.tenants.items[idx];
            freeOwnedArrayList(_.alloc, &t.allowed_models);
            freeOwnedArrayList(_.alloc, &t.blocked_models);
            freeOwnedArrayList(_.alloc, &t.blocked_providers);
            t.allowed_residency_mask = input.allowed_residency_mask;
            t.default_strategy = input.default_strategy;
            t.default_max_cost_micro_usd = input.default_max_cost_micro_usd;
            t.allow_degraded_fallback = input.allow_degraded_fallback;
            t.allowed_models = allow;
            t.blocked_models = block;
            t.blocked_providers = block_prov;
            t.has_custom_pareto = has_custom;
            t.pareto_weights = weights;
            t.updated_at_ms = input.now_ms;
            return;
        }

        if (_.tenants.items.len >= _.config.max_tenants) {
            return error.TenantCapacityExceeded;
        }

        const tid = dupStr(_.alloc, input.tenant_id)?;
        errdefer _.alloc.free(tid);

        const entry = TenantPolicyEntry {
            tenant_id: tid,
            allowed_residency_mask: input.allowed_residency_mask,
            default_strategy: input.default_strategy,
            default_max_cost_micro_usd: input.default_max_cost_micro_usd,
            allow_degraded_fallback: input.allow_degraded_fallback,
            allowed_models: allow,
            blocked_models: block,
            blocked_providers: block_prov,
            has_custom_pareto: has_custom,
            pareto_weights: weights,
            route_requests: 0,
            route_failures: 0,
            residency_blocks: 0,
            budget_blocks: 0,
            outcomes_recorded: 0,
            total_actual_cost_micro_usd: 0,
            created_at_ms: input.now_ms,
            updated_at_ms: input.now_ms,
        };

        _.tenants.append(_.alloc, entry) catch return error.OutOfMemory;
    }

    pub fn removeTenantPolicy(*_, tenant_id: []const u8): void! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        const idx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        let removed = _.tenants.orderedRemove(idx);
        removed.deinit(_.alloc);
    }

    pub fn getTenantPolicy(alloc: std.mem.Allocator, tenant_id: []const u8): TenantPolicyView! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        const idx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        return _.tenants.items[idx].toView(alloc);
    }

    pub fn getTenantStats(alloc: std.mem.Allocator, tenant_id: []const u8): TenantRoutingStatsView! {
        if (tenant_id.len == 0) return error.EmptyTenantId;
        const idx = _.findTenantIndex(tenant_id) orelse return error.TenantNotFound;
        return _.tenants.items[idx].toStatsView(alloc);
    }

    // ------------------------------------------------------------------------
    // 6.3 Core Routing, Pareto Scoring & Cascading Fallback Planner
    // ------------------------------------------------------------------------

    fn effectiveModelHealth(m: *const ModelEntry, now_ms: i64): ModelHealth {
        if (m.health != .CircuitOpen) return m.health;
        if (now_ms > 0 and _.config.circuit_cooldown_ms > 0) {
            if (now_ms >= m.circuit_opened_at_ms and (now_ms - m.circuit_opened_at_ms) >= _.config.circuit_cooldown_ms) {
                // Cooldown elapsed: allow half-open probe at Degraded priority
                return .Degraded;
            }
        }
        return .CircuitOpen;
    }

    fn effectiveLatencyForScoring(m: *const ModelEntry, eff_health: ModelHealth): u32 {
        const base: u64 = @as(u64, m.ema_latency_ms);
        if (eff_health == .Degraded) {
            const penalized: u64 = (base * (@as(u64, BPS_SCALE) + @as(u64, _.config.degraded_latency_penalty_bps))) / @as(u64, BPS_SCALE);
            if (penalized > @as(u64, std.math.maxInt(u32))) return std.math.maxInt(u32);
            return @as(u32, @intCast(penalized));
        }
        return m.ema_latency_ms;
    }

    fn candidateBetter(
        a: *const CandidateScratch,
        b: *const CandidateScratch,
        strategy: RoutingStrategy,
    ): bool {
        // 1. Healthy always ranks ahead of Degraded for primary/fallback safety
        if (a.effective_health != b.effective_health) {
            return @intFromEnum(a.effective_health) < @intFromEnum(b.effective_health);
        }

        // 2. Strategy-specific primary objective
        switch (strategy) {
            .CheapestQualified => {
                if (a.estimated_cost != b.estimated_cost) return a.estimated_cost < b.estimated_cost;
                if (a.effective_latency != b.effective_latency) return a.effective_latency < b.effective_latency;
                if (a.quality_score != b.quality_score) return a.quality_score > b.quality_score;
            },
            .LowestLatency => {
                if (a.effective_latency != b.effective_latency) return a.effective_latency < b.effective_latency;
                if (a.estimated_cost != b.estimated_cost) return a.estimated_cost < b.estimated_cost;
                if (a.quality_score != b.quality_score) return a.quality_score > b.quality_score;
            },
            .QualityFirst => {
                if (a.quality_score != b.quality_score) return a.quality_score > b.quality_score;
                if (a.estimated_cost != b.estimated_cost) return a.estimated_cost < b.estimated_cost;
                if (a.effective_latency != b.effective_latency) return a.effective_latency < b.effective_latency;
            },
            .BalancedPareto => {
                if (a.pareto_score != b.pareto_score) return a.pareto_score > b.pareto_score;
                if (a.estimated_cost != b.estimated_cost) return a.estimated_cost < b.estimated_cost;
                if (a.effective_latency != b.effective_latency) return a.effective_latency < b.effective_latency;
                if (a.quality_score != b.quality_score) return a.quality_score > b.quality_score;
            },
        }

        // 3. Preferred provider tie-break
        if (a.preferred_match != b.preferred_match) {
            return a.preferred_match;
        }

        // 4. Deterministic lexicographic tie-break on model_id
        const id_a = _.models.items[a.model_idx].model_id;
        const id_b = _.models.items[b.model_idx].model_id;
        return std.mem.order(u8, id_a, id_b) == .lt;
    }

    pub fn routeAndPlanFallback(*_, alloc: std.mem.Allocator, req: RouteRequest): RoutePlan! {
        if (req.tenant_id.len == 0) return error.EmptyTenantId;
        if (req.max_fallback_count > _.config.max_fallback_chain) {
            return error.InvalidFallbackLimit;
        }

        const t_idx = _.findTenantIndex(req.tenant_id);
        let allowed_mask: u32 = REGION_MASK_ALL;
        let strategy: RoutingStrategy = .BalancedPareto;
        let default_budget: u64 = 0;
        let allow_degraded: bool = true;
        let weights: ParetoWeights = _.config.default_pareto_weights;

        if (ti := t_idx) {
            const tp = &_.tenants.items[ti];
            allowed_mask = tp.allowed_residency_mask;
            strategy = tp.default_strategy;
            default_budget = tp.default_max_cost_micro_usd;
            allow_degraded = tp.allow_degraded_fallback;
            if (tp.has_custom_pareto) {
                weights = tp.pareto_weights;
            }
        }

        if (s := req.strategy) {
            strategy = s;
        }
        if (pw := req.pareto_weights) {
            pw.validate()?;
            weights = pw;
        }

        const eff_budget: u64 = if (req.max_cost_micro_usd > 0) req.max_cost_micro_usd else default_budget;
        const total_tokens: u64 = @as(u64, req.estimated_input_tokens) + @as(u64, req.estimated_output_tokens);

        _.total_route_requests += 1;
        if (ti := t_idx) {
            _.tenants.items[ti].route_requests += 1;
        }

        let qualified: std.ArrayListUnmanaged(CandidateScratch) = .empty;
        defer qualified.deinit(alloc);

        let excluded: std.ArrayListUnmanaged(ExcludedCandidate) = .empty;
        errdefer {
            let k: usize = 0;
            while (k < excluded.items.len) {
                excluded.items[k].deinit();
                k += 1;
            }
            excluded.deinit(alloc);
        }

        let residency_block_hits: u64 = 0;
        let budget_block_hits: u64 = 0;

        let i: usize = 0;
        while (i < _.models.items.len) {
            const m = &_.models.items[i];
            let reject_reason: ExclusionReason? = null;
            let reject_detail: u64 = 0;

            if (!m.enabled) {
                reject_reason = .ModelDisabled;
            } else {
                const eff_h = _.effectiveModelHealth(m, req.now_ms);
                if (eff_h == .CircuitOpen) {
                    reject_reason = .CircuitOpen;
                    reject_detail = @as(u64, m.consecutive_failures);
                } else if (!residencyMaskContains(allowed_mask, m.residency)) {
                    // Hard Data Residency boundary: NEVER bypassed under any strategy or fallback
                    reject_reason = .ResidencyViolation;
                    reject_detail = @as(u64, m.residency.bitMask());
                    residency_block_hits += 1;
                } else if (ti := t_idx) {
                    const tp = &_.tenants.items[ti];
                    if (containsStr(tp.blocked_providers.items, m.provider)) {
                        reject_reason = .ProviderBlocked;
                    } else if (containsStr(tp.blocked_models.items, m.model_id)) {
                        reject_reason = .TenantBlocked;
                    } else if (tp.allowed_models.items.len > 0 and !containsStr(tp.allowed_models.items, m.model_id)) {
                        reject_reason = .NotInTenantAllowlist;
                    }
                }

                if (reject_reason == null and (m.capabilities & req.required_capabilities) != req.required_capabilities) {
                    reject_reason = .MissingCapability;
                    reject_detail = @as(u64, req.required_capabilities & ~m.capabilities);
                }

                if (reject_reason == null) {
                    if (total_tokens > @as(u64, m.max_context_tokens) or req.estimated_output_tokens > m.max_output_tokens) {
                        reject_reason = .ContextWindowExceeded;
                        reject_detail = total_tokens;
                    }
                }

                if (reject_reason == null and !allow_degraded and eff_h == .Degraded) {
                    reject_reason = .DegradedDisallowed;
                    reject_detail = @as(u64, m.consecutive_failures);
                }

                const est_cost = estimateRequestCostMicroUsd(
                    @as(u64, req.estimated_input_tokens),
                    @as(u64, req.estimated_output_tokens),
                    @as(u64, req.estimated_cached_tokens),
                    m.input_price_micro_usd_per_m,
                    m.output_price_micro_usd_per_m,
                    m.cached_input_price_micro_usd_per_m,
                );

                if (reject_reason == null and eff_budget > 0 and est_cost > eff_budget) {
                    reject_reason = .BudgetExceeded;
                    reject_detail = est_cost;
                    budget_block_hits += 1;
                }

                if (reject_reason == null) {
                    const eff_lat = _.effectiveLatencyForScoring(m, eff_h);
                    let pref_match = false;
                    if (pp := req.preferred_provider) {
                        pref_match = std.mem.eql(u8, m.provider, pp);
                    }
                    qualified.append(alloc, CandidateScratch {
                        model_idx: i,
                        effective_health: eff_h,
                        estimated_cost: est_cost,
                        effective_latency: eff_lat,
                        raw_latency: m.ema_latency_ms,
                        quality_score: m.quality_score,
                        pareto_score: 0,
                        preferred_match: pref_match,
                    }) catch return error.OutOfMemory;
                }
            }

            if (rr := reject_reason) {
                const emid = dupStr(alloc, m.model_id)?;
                errdefer alloc.free(emid);
                const eprov = dupStr(alloc, m.provider)?;
                errdefer alloc.free(eprov);
                excluded.append(alloc, ExcludedCandidate {
                    alloc: alloc,
                    model_id: emid,
                    provider: eprov,
                    residency: m.residency,
                    reason: rr,
                    detail_value: reject_detail,
                    deinitialized: false,
                }) catch return error.OutOfMemory;
            }

            i += 1;
        }

        _.total_residency_blocks += residency_block_hits;
        _.total_budget_blocks += budget_block_hits;
        if (ti := t_idx) {
            _.tenants.items[ti].residency_blocks += residency_block_hits;
            _.tenants.items[ti].budget_blocks += budget_block_hits;
        }

        if (qualified.items.len == 0) {
            _.total_route_failures += 1;
            if (ti := t_idx) {
                _.tenants.items[ti].route_failures += 1;
            }
            // errdefer frees `excluded`
            return error.NoQualifiedModel;
        }

        // Compute min/max bounds for pure-integer Pareto normalization
        let min_cost: u64 = qualified.items[0].estimated_cost;
        let max_cost: u64 = qualified.items[0].estimated_cost;
        let min_lat: u32 = qualified.items[0].effective_latency;
        let max_lat: u32 = qualified.items[0].effective_latency;

        let q: usize = 1;
        while (q < qualified.items.len) {
            const c = &qualified.items[q];
            if (c.estimated_cost < min_cost) min_cost = c.estimated_cost;
            if (c.estimated_cost > max_cost) max_cost = c.estimated_cost;
            if (c.effective_latency < min_lat) min_lat = c.effective_latency;
            if (c.effective_latency > max_lat) max_lat = c.effective_latency;
            q += 1;
        }

        const cost_span: u64 = max_cost - min_cost;
        const lat_span: u32 = max_lat - min_lat;

        q = 0;
        while (q < qualified.items.len) {
            let c = &qualified.items[q];
            const cost_norm: u128 = if (cost_span == 0)
                @as(u128, BPS_SCALE)
            else
                (@as(u128, max_cost - c.estimated_cost) * @as(u128, BPS_SCALE)) / @as(u128, cost_span);

            const lat_norm: u128 = if (lat_span == 0)
                @as(u128, BPS_SCALE)
            else
                (@as(u128, max_lat - c.effective_latency) * @as(u128, BPS_SCALE)) / @as(u128, lat_span);

            const qual_norm: u128 = @as(u128, c.quality_score);

            let score: u128 = (cost_norm * @as(u128, weights.cost_weight_bps) +
                lat_norm * @as(u128, weights.latency_weight_bps) +
                qual_norm * @as(u128, weights.quality_weight_bps)) / @as(u128, BPS_SCALE);

            if (c.preferred_match) {
                score += @as(u128, _.config.preferred_provider_bonus_bps);
                if (score > @as(u128, BPS_SCALE)) score = @as(u128, BPS_SCALE);
            }
            c.pareto_score = @as(u32, @intCast(score));
            q += 1;
        }

        // Deterministic insertion sort (catalog size <= max_models, stable & zero extra alloc)
        let si: usize = 1;
        while (si < qualified.items.len) {
            const key = qualified.items[si];
            let sj: usize = si;
            while (sj > 0 and _.candidateBetter(&key, &qualified.items[sj - 1], strategy)) {
                qualified.items[sj] = qualified.items[sj - 1];
                sj -= 1;
            }
            qualified.items[sj] = key;
            si += 1;
        }

        const max_chain = @min(1 + req.max_fallback_count, _.config.max_fallback_chain);
        const take_n = @min(qualified.items.len, max_chain);

        let ranked = alloc.alloc(RankedCandidate, take_n) catch return error.OutOfMemory;
        let built: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < built) {
                ranked[k].deinit();
                k += 1;
            }
            alloc.free(ranked);
        }

        while (built < take_n) {
            const cs = &qualified.items[built];
            const m = &_.models.items[cs.model_idx];
            const mid = dupStr(alloc, m.model_id)?;
            errdefer alloc.free(mid);
            const prov = dupStr(alloc, m.provider)?;
            errdefer alloc.free(prov);

            ranked[built] = RankedCandidate {
                alloc: alloc,
                rank: @as(u32, @intCast(built)),
                model_id: mid,
                provider: prov,
                residency: m.residency,
                health: cs.effective_health,
                estimated_cost_micro_usd: cs.estimated_cost,
                ema_latency_ms: cs.raw_latency,
                quality_score: cs.quality_score,
                pareto_score: cs.pareto_score,
                deinitialized: false,
            };
            built += 1;
        }

        const plan_tid = dupStr(alloc, req.tenant_id)?;
        errdefer alloc.free(plan_tid);

        const excluded_slice = excluded.toOwnedSlice(alloc) catch return error.OutOfMemory;

        return RoutePlan {
            alloc: alloc,
            tenant_id: plan_tid,
            strategy_used: strategy,
            candidates: ranked,
            excluded: excluded_slice,
            deinitialized: false,
        };
    }

    pub fn routePrimary(*_, alloc: std.mem.Allocator, req: RouteRequest): RankedCandidate! {
        const single_req = RouteRequest {
            tenant_id: req.tenant_id,
            strategy: req.strategy,
            required_capabilities: req.required_capabilities,
            estimated_input_tokens: req.estimated_input_tokens,
            estimated_output_tokens: req.estimated_output_tokens,
            estimated_cached_tokens: req.estimated_cached_tokens,
            max_cost_micro_usd: req.max_cost_micro_usd,
            max_fallback_count: 0,
            preferred_provider: req.preferred_provider,
            pareto_weights: req.pareto_weights,
            now_ms: req.now_ms,
        };
        let plan = _.routeAndPlanFallback(alloc, single_req)?;
        defer plan.deinit();

        const p = plan.primary();
        const mid = dupStr(alloc, p.model_id)?;
        errdefer alloc.free(mid);
        const prov = dupStr(alloc, p.provider)?;
        errdefer alloc.free(prov);

        return RankedCandidate {
            alloc: alloc,
            rank: 0,
            model_id: mid,
            provider: prov,
            residency: p.residency,
            health: p.health,
            estimated_cost_micro_usd: p.estimated_cost_micro_usd,
            ema_latency_ms: p.ema_latency_ms,
            quality_score: p.quality_score,
            pareto_score: p.pareto_score,
            deinitialized: false,
        };
    }

    // ------------------------------------------------------------------------
    // 6.4 Dynamic Health Feedback & Circuit Breaker
    // ------------------------------------------------------------------------

    pub fn recordOutcome(*_, input: OutcomeInput): OutcomeReport! {
        if (input.model_id.len == 0) return error.EmptyModelId;
        const idx = _.findModelIndex(input.model_id) orelse return error.ModelNotFound;
        let m = &_.models.items[idx];

        const prev_health = m.health;
        let tripped = false;

        m.total_requests += 1;
        m.last_outcome_at_ms = input.now_ms;
        m.updated_at_ms = input.now_ms;
        m.total_actual_cost_micro_usd +%= input.actual_cost_micro_usd;

        _.total_outcomes_recorded += 1;
        _.total_actual_cost_micro_usd +%= input.actual_cost_micro_usd;

        if (tid := input.tenant_id) {
            if (ti := _.findTenantIndex(tid)) {
                _.tenants.items[ti].outcomes_recorded += 1;
                _.tenants.items[ti].total_actual_cost_micro_usd +%= input.actual_cost_micro_usd;
            }
        }

        if (input.success) {
            m.total_successes += 1;
            m.consecutive_failures = 0;
            m.health = .Healthy;
            m.circuit_opened_at_ms = 0;
            if (input.latency_ms > 0) {
                m.ema_latency_ms = computeEmaLatencyMs(m.ema_latency_ms, input.latency_ms, _.config.ema_alpha_bps);
            }
        } else {
            m.total_failures += 1;
            m.consecutive_failures += 1;
            if (input.latency_ms > 0) {
                m.ema_latency_ms = computeEmaLatencyMs(m.ema_latency_ms, input.latency_ms, _.config.ema_alpha_bps);
            }
            if (m.consecutive_failures >= _.config.circuit_failure_threshold) {
                if (m.health != .CircuitOpen) {
                    tripped = true;
                    _.total_circuit_trips += 1;
                }
                m.health = .CircuitOpen;
                m.circuit_opened_at_ms = input.now_ms;
            } else if (m.consecutive_failures >= _.config.degraded_failure_threshold) {
                if (m.health == .Healthy) {
                    m.health = .Degraded;
                }
            }
        }

        return OutcomeReport {
            previous_health: prev_health,
            current_health: m.health,
            ema_latency_ms: m.ema_latency_ms,
            consecutive_failures: m.consecutive_failures,
            tripped_circuit: tripped,
        };
    }

    pub fn resetModelHealth(*_, model_id: []const u8, now_ms: i64): void! {
        if (model_id.len == 0) return error.EmptyModelId;
        const idx = _.findModelIndex(model_id) orelse return error.ModelNotFound;
        let m = &_.models.items[idx];
        m.health = .Healthy;
        m.consecutive_failures = 0;
        m.circuit_opened_at_ms = 0;
        m.updated_at_ms = now_ms;
    }

    pub fn tripModelCircuit(*_, model_id: []const u8, now_ms: i64): void! {
        if (model_id.len == 0) return error.EmptyModelId;
        const idx = _.findModelIndex(model_id) orelse return error.ModelNotFound;
        let m = &_.models.items[idx];
        if (m.health != .CircuitOpen) {
            _.total_circuit_trips += 1;
        }
        m.health = .CircuitOpen;
        m.circuit_opened_at_ms = now_ms;
        m.updated_at_ms = now_ms;
    }

    // ------------------------------------------------------------------------
    // 6.5 Metrics & Production Markdown Operations Report
    // ------------------------------------------------------------------------

    pub fn getMetrics(): RouterMetrics {
        let healthy: usize = 0;
        let degraded: usize = 0;
        let open: usize = 0;
        let disabled: usize = 0;

        let i: usize = 0;
        while (i < _.models.items.len) {
            const m = &_.models.items[i];
            if (!m.enabled) {
                disabled += 1;
            } else {
                switch (m.health) {
                    .Healthy => healthy += 1,
                    .Degraded => degraded += 1,
                    .CircuitOpen => open += 1,
                }
            }
            i += 1;
        }

        return RouterMetrics {
            model_count: _.models.items.len,
            healthy_models: healthy,
            degraded_models: degraded,
            circuit_open_models: open,
            disabled_models: disabled,
            tenant_count: _.tenants.items.len,
            total_route_requests: _.total_route_requests,
            total_route_failures: _.total_route_failures,
            total_residency_blocks: _.total_residency_blocks,
            total_budget_blocks: _.total_budget_blocks,
            total_outcomes_recorded: _.total_outcomes_recorded,
            total_circuit_trips: _.total_circuit_trips,
            total_actual_cost_micro_usd: _.total_actual_cost_micro_usd,
        };
    }

    pub fn renderMarkdownReport(alloc: std.mem.Allocator, title: []const u8): []u8! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        const heading = if (title.len > 0) title else "Agent Model Router Status";
        const metrics = _.getMetrics();

        const header_line = std.fmt.allocPrint(alloc, "# {s}\n\n", .{ heading }) catch return error.OutOfMemory;
        defer alloc.free(header_line);
        out.appendSlice(alloc, header_line) catch return error.OutOfMemory;

        const summary = std.fmt.allocPrint(
            alloc,
            "## Global Summary\n\n" ++
            "- **Models**: {d} total ({d} Healthy, {d} Degraded, {d} CircuitOpen, {d} Disabled)\n" ++
            "- **Tenants**: {d}\n" ++
            "- **Route Requests**: {d} total ({d} failed)\n" ++
            "- **Compliance & Budget Blocks**: {d} residency blocks, {d} budget blocks\n" ++
            "- **Outcomes & Circuits**: {d} outcomes recorded, {d} circuit trips, {d} micro-USD billed\n\n",
            .{
                metrics.model_count,
                metrics.healthy_models,
                metrics.degraded_models,
                metrics.circuit_open_models,
                metrics.disabled_models,
                metrics.tenant_count,
                metrics.total_route_requests,
                metrics.total_route_failures,
                metrics.total_residency_blocks,
                metrics.total_budget_blocks,
                metrics.total_outcomes_recorded,
                metrics.total_circuit_trips,
                metrics.total_actual_cost_micro_usd,
            },
        ) catch return error.OutOfMemory;
        defer alloc.free(summary);
        out.appendSlice(alloc, summary) catch return error.OutOfMemory;

        out.appendSlice(
            alloc,
            "## Model Catalog\n\n" ++
            "| Model ID | Provider | Region | Health | EMA (ms) | Quality | In/Out ($/1M micro) | Requests (OK/Err) |\n" ++
            "| --- | --- | --- | --- | ---: | ---: | ---: | ---: |\n",
        ) catch return error.OutOfMemory;

        let i: usize = 0;
        while (i < _.models.items.len) {
            const m = &_.models.items[i];
            const status_str = if (!m.enabled) "Disabled" else m.health.asStr();
            const row = std.fmt.allocPrint(
                alloc,
                "| `{s}` | {s} | {s} | {s} | {d} | {d} | {d}/{d} | {d} ({d}/{d}) |\n",
                .{
                    m.model_id,
                    m.provider,
                    m.residency.asStr(),
                    status_str,
                    m.ema_latency_ms,
                    m.quality_score,
                    m.input_price_micro_usd_per_m,
                    m.output_price_micro_usd_per_m,
                    m.total_requests,
                    m.total_successes,
                    m.total_failures,
                },
            ) catch return error.OutOfMemory;
            defer alloc.free(row);
            out.appendSlice(alloc, row) catch return error.OutOfMemory;
            i += 1;
        }

        out.appendSlice(
            alloc,
            "\n## Tenant Compliance Policies\n\n" ++
            "| Tenant ID | Allowed Regions | Default Strategy | Routes (Fail) | Residency Blocks | Budget Blocks | Actual Cost (micro-USD) |\n" ++
            "| --- | --- | --- | ---: | ---: | ---: | ---: |\n",
        ) catch return error.OutOfMemory;

        let j: usize = 0;
        while (j < _.tenants.items.len) {
            const t = &_.tenants.items[j];
            const regions_str = formatResidencyMask(alloc, t.allowed_residency_mask)?;
            defer alloc.free(regions_str);

            const trow = std.fmt.allocPrint(
                alloc,
                "| `{s}` | {s} | {s} | {d} ({d}) | {d} | {d} | {d} |\n",
                .{
                    t.tenant_id,
                    regions_str,
                    t.default_strategy.asStr(),
                    t.route_requests,
                    t.route_failures,
                    t.residency_blocks,
                    t.budget_blocks,
                    t.total_actual_cost_micro_usd,
                },
            ) catch return error.OutOfMemory;
            defer alloc.free(trow);
            out.appendSlice(alloc, trow) catch return error.OutOfMemory;
            j += 1;
        }

        return out.toOwnedSlice(alloc) catch return error.OutOfMemory;
    }

    // ------------------------------------------------------------------------
    // 6.6 RFC 8878 Zstd ("MRT1") Cold Archive & Atomic Cross-Instance Restore
    // ------------------------------------------------------------------------

    static fn serializeModel(w: *BinWriter, m: *const ModelEntry): void! {
        w.writeBytes(m.model_id)?;
        w.writeBytes(m.provider)?;
        w.writeBytes(m.display_name)?;
        w.writeU32Le(m.capabilities)?;
        w.writeU32Le(m.max_context_tokens)?;
        w.writeU32Le(m.max_output_tokens)?;
        w.writeU64Le(m.input_price_micro_usd_per_m)?;
        w.writeU64Le(m.output_price_micro_usd_per_m)?;
        w.writeU64Le(m.cached_input_price_micro_usd_per_m)?;
        w.writeU32Le(m.quality_score)?;
        w.writeU8(@intFromEnum(m.residency))?;
        w.writeU32Le(m.ema_latency_ms)?;
        w.writeU8(@intFromEnum(m.health))?;
        w.writeBool(m.enabled)?;
        w.writeU32Le(m.consecutive_failures)?;
        w.writeU64Le(m.total_requests)?;
        w.writeU64Le(m.total_successes)?;
        w.writeU64Le(m.total_failures)?;
        w.writeU64Le(m.total_actual_cost_micro_usd)?;
        w.writeI64Le(m.circuit_opened_at_ms)?;
        w.writeI64Le(m.last_outcome_at_ms)?;
        w.writeI64Le(m.created_at_ms)?;
        w.writeI64Le(m.updated_at_ms)?;
    }

    static fn serializeTenant(w: *BinWriter, t: *const TenantPolicyEntry): void! {
        w.writeBytes(t.tenant_id)?;
        w.writeU32Le(t.allowed_residency_mask)?;
        w.writeU8(@intFromEnum(t.default_strategy))?;
        w.writeU64Le(t.default_max_cost_micro_usd)?;
        w.writeBool(t.allow_degraded_fallback)?;
        w.writeStringList(t.allowed_models.items)?;
        w.writeStringList(t.blocked_models.items)?;
        w.writeStringList(t.blocked_providers.items)?;
        w.writeBool(t.has_custom_pareto)?;
        w.writeU32Le(t.pareto_weights.cost_weight_bps)?;
        w.writeU32Le(t.pareto_weights.latency_weight_bps)?;
        w.writeU32Le(t.pareto_weights.quality_weight_bps)?;
        w.writeU64Le(t.route_requests)?;
        w.writeU64Le(t.route_failures)?;
        w.writeU64Le(t.residency_blocks)?;
        w.writeU64Le(t.budget_blocks)?;
        w.writeU64Le(t.outcomes_recorded)?;
        w.writeU64Le(t.total_actual_cost_micro_usd)?;
        w.writeI64Le(t.created_at_ms)?;
        w.writeI64Le(t.updated_at_ms)?;
    }

    fn exportFilteredInternal(alloc: std.mem.Allocator, tenant_filter: ([]const u8)?, level: i32): []u8! {
        if (level < 1 or level > 19) return error.InvalidConfig;

        let matched_idx: usize? = null;
        let residency_filter: u32 = REGION_MASK_ALL;
        if (tf := tenant_filter) {
            if (tf.len == 0) return error.EmptyTenantId;
            const ti = _.findTenantIndex(tf) orelse return error.TenantNotFound;
            matched_idx = ti;
            residency_filter = _.tenants.items[ti].allowed_residency_mask;
        }

        let w = BinWriter.init(alloc);
        defer w.deinit();

        // Global counters (for full export; zeroed for single-tenant isolated export)
        const is_full = matched_idx == null;
        w.writeU64Le(if (is_full) _.total_route_requests else 0)?;
        w.writeU64Le(if (is_full) _.total_route_failures else 0)?;
        w.writeU64Le(if (is_full) _.total_residency_blocks else 0)?;
        w.writeU64Le(if (is_full) _.total_budget_blocks else 0)?;
        w.writeU64Le(if (is_full) _.total_outcomes_recorded else 0)?;
        w.writeU64Le(if (is_full) _.total_circuit_trips else 0)?;
        w.writeU64Le(if (is_full) _.total_actual_cost_micro_usd else 0)?;

        // Count models to export (single-tenant export strictly includes only residency-compliant models)
        let m_cnt: usize = 0;
        let mi: usize = 0;
        while (mi < _.models.items.len) {
            if (is_full or residencyMaskContains(residency_filter, _.models.items[mi].residency)) {
                m_cnt += 1;
            }
            mi += 1;
        }
        if (m_cnt > std.math.maxInt(u16)) return error.ArchiveTooLarge;

        w.writeU32Le(@as(u32, @intCast(m_cnt)))?;
        mi = 0;
        while (mi < _.models.items.len) {
            const m = &_.models.items[mi];
            if (is_full or residencyMaskContains(residency_filter, m.residency)) {
                ModelRouter.serializeModel(&w, m)?;
            }
            mi += 1;
        }

        // Tenants
        const t_cnt: u32 = if (is_full) @as(u32, @intCast(_.tenants.items.len)) else 1;
        w.writeU32Le(t_cnt)?;
        if (ti := matched_idx) {
            ModelRouter.serializeTenant(&w, &_.tenants.items[ti])?;
        } else {
            let ti_all: usize = 0;
            while (ti_all < _.tenants.items.len) {
                ModelRouter.serializeTenant(&w, &_.tenants.items[ti_all])?;
                ti_all += 1;
            }
        }

        const raw = w.buf.items;
        if (raw.len > _.config.max_archive_bytes) return error.ArchiveTooLarge;

        const compressed = zstdCompressWithLevel(alloc, raw, level, true) catch return error.ZstdError;
        defer alloc.free(compressed);

        const total_len = MRT_HEADER_SIZE + compressed.len;
        if (total_len > _.config.max_archive_bytes) return error.ArchiveTooLarge;

        let out = alloc.alloc(u8, total_len) catch return error.OutOfMemory;
        @memcpy(out[0..4], MRT_MAGIC);
        out[4] = MRT_VERSION;
        out[5] = MRT_FLAG_ZSTD;
        std.mem.writeInt(u16, out[6..8][0..2], @as(u16, @intCast(m_cnt)), .little);
        std.mem.writeInt(u32, out[8..12][0..4], @as(u32, @intCast(raw.len)), .little);
        std.mem.writeInt(u32, out[12..16][0..4], @as(u32, @intCast(compressed.len)), .little);
        std.mem.writeInt(u32, out[16..20][0..4], t_cnt, .little);
        std.mem.writeInt(u64, out[20..28][0..8], computeFnv1a64(raw), .little);
        std.mem.writeInt(u64, out[28..36][0..8], computeFnv1a64(compressed), .little);
        @memcpy(out[MRT_HEADER_SIZE..], compressed);

        return out;
    }

    pub fn exportArchive(alloc: std.mem.Allocator): []u8! {
        return _.exportFilteredInternal(alloc, null, _.config.default_zstd_level);
    }

    pub fn exportArchiveWithLevel(alloc: std.mem.Allocator, level: i32): []u8! {
        return _.exportFilteredInternal(alloc, null, level);
    }

    pub fn exportTenantArchive(alloc: std.mem.Allocator, tenant_id: []const u8): []u8! {
        return _.exportFilteredInternal(alloc, tenant_id, _.config.default_zstd_level);
    }

    pub fn exportTenantArchiveWithLevel(alloc: std.mem.Allocator, tenant_id: []const u8, level: i32): []u8! {
        return _.exportFilteredInternal(alloc, tenant_id, level);
    }

    static fn deserializeModel(alloc: std.mem.Allocator, r: *BinReader): ModelEntry! {
        const mid = r.readDupStr(alloc)?;
        errdefer alloc.free(mid);
        if (mid.len == 0) return error.CorruptArchive;

        const prov = r.readDupStr(alloc)?;
        errdefer alloc.free(prov);
        if (prov.len == 0) return error.CorruptArchive;

        const disp = r.readDupStr(alloc)?;
        errdefer alloc.free(disp);

        const capabilities = r.readU32Le()?;
        const max_context = r.readU32Le()?;
        const max_output = r.readU32Le()?;
        if (max_context == 0 or max_output == 0 or max_output > max_context) {
            return error.CorruptArchive;
        }
        const in_price = r.readU64Le()?;
        const out_price = r.readU64Le()?;
        const cache_price = r.readU64Le()?;
        const quality = r.readU32Le()?;
        if (quality > MAX_QUALITY_SCORE) return error.CorruptArchive;

        const residency = DataResidency.fromU8(r.readU8()?)?;
        const ema_lat = r.readU32Le()?;
        const health = ModelHealth.fromU8(r.readU8()?)?;
        const enabled = r.readBool()?;
        const consec_fail = r.readU32Le()?;
        const tot_req = r.readU64Le()?;
        const tot_ok = r.readU64Le()?;
        const tot_err = r.readU64Le()?;
        const tot_cost = r.readU64Le()?;
        const opened_ms = r.readI64Le()?;
        const last_ms = r.readI64Le()?;
        const created_ms = r.readI64Le()?;
        const updated_ms = r.readI64Le()?;

        return ModelEntry {
            model_id: mid,
            provider: prov,
            display_name: disp,
            capabilities: capabilities,
            max_context_tokens: max_context,
            max_output_tokens: max_output,
            input_price_micro_usd_per_m: in_price,
            output_price_micro_usd_per_m: out_price,
            cached_input_price_micro_usd_per_m: cache_price,
            quality_score: quality,
            residency: residency,
            ema_latency_ms: ema_lat,
            health: health,
            enabled: enabled,
            consecutive_failures: consec_fail,
            total_requests: tot_req,
            total_successes: tot_ok,
            total_failures: tot_err,
            total_actual_cost_micro_usd: tot_cost,
            circuit_opened_at_ms: opened_ms,
            last_outcome_at_ms: last_ms,
            created_at_ms: created_ms,
            updated_at_ms: updated_ms,
        };
    }

    static fn deserializeTenant(alloc: std.mem.Allocator, r: *BinReader): TenantPolicyEntry! {
        const tid = r.readDupStr(alloc)?;
        errdefer alloc.free(tid);
        if (tid.len == 0) return error.CorruptArchive;

        const mask = r.readU32Le()?;
        if (mask == 0 or (mask & ~REGION_MASK_ALL) != 0) return error.CorruptArchive;

        const strategy = RoutingStrategy.fromU8(r.readU8()?)?;
        const max_cost = r.readU64Le()?;
        const allow_deg = r.readBool()?;

        let allowed_models = r.readStringList(alloc)?;
        errdefer freeOwnedArrayList(alloc, &allowed_models);
        let blocked_models = r.readStringList(alloc)?;
        errdefer freeOwnedArrayList(alloc, &blocked_models);
        let blocked_providers = r.readStringList(alloc)?;
        errdefer freeOwnedArrayList(alloc, &blocked_providers);

        const has_custom = r.readBool()?;
        const cw = r.readU32Le()?;
        const lw = r.readU32Le()?;
        const qw = r.readU32Le()?;
        const pw = ParetoWeights {
            cost_weight_bps: cw,
            latency_weight_bps: lw,
            quality_weight_bps: qw,
        };
        if (has_custom) {
            pw.validate() catch return error.CorruptArchive;
        }

        const route_req = r.readU64Le()?;
        const route_fail = r.readU64Le()?;
        const res_blk = r.readU64Le()?;
        const bud_blk = r.readU64Le()?;
        const out_rec = r.readU64Le()?;
        const tot_cost = r.readU64Le()?;
        const created_ms = r.readI64Le()?;
        const updated_ms = r.readI64Le()?;

        return TenantPolicyEntry {
            tenant_id: tid,
            allowed_residency_mask: mask,
            default_strategy: strategy,
            default_max_cost_micro_usd: max_cost,
            allow_degraded_fallback: allow_deg,
            allowed_models: allowed_models,
            blocked_models: blocked_models,
            blocked_providers: blocked_providers,
            has_custom_pareto: has_custom,
            pareto_weights: pw,
            route_requests: route_req,
            route_failures: route_fail,
            residency_blocks: res_blk,
            budget_blocks: bud_blk,
            outcomes_recorded: out_rec,
            total_actual_cost_micro_usd: tot_cost,
            created_at_ms: created_ms,
            updated_at_ms: updated_ms,
        };
    }

    pub fn importArchive(*_, archive: []const u8): ArchiveImportReport! {
        if (archive.len > _.config.max_archive_bytes) {
            return error.ArchiveTooLarge;
        }
        const hdr = inspectArchiveHeader(archive)?;
        if (@as(usize, hdr.raw_len) > _.config.max_archive_bytes) {
            return error.ArchiveTooLarge;
        }

        const comp_payload = archive[MRT_HEADER_SIZE..];
        const raw = zstdDecompress(_.alloc, comp_payload, _.config.max_archive_bytes) catch return error.ZstdError;
        defer _.alloc.free(raw);

        if (raw.len != @as(usize, hdr.raw_len)) {
            return error.CorruptArchive;
        }
        if (computeFnv1a64(raw) != hdr.raw_fnv64) {
            return error.ChecksumMismatch;
        }

        let r = BinReader.init(raw);
        const g_route_req = r.readU64Le()?;
        const g_route_fail = r.readU64Le()?;
        const g_res_blk = r.readU64Le()?;
        const g_bud_blk = r.readU64Le()?;
        const g_out_rec = r.readU64Le()?;
        const g_trips = r.readU64Le()?;
        const g_cost = r.readU64Le()?;

        const m_cnt = @as(usize, r.readU32Le()?);
        if (m_cnt != @as(usize, hdr.model_count) or m_cnt > _.config.max_models) {
            return error.CorruptArchive;
        }

        // Stage all decoded models and tenants before mutating live state (atomic, 0-leak on error)
        let staged_models: std.ArrayListUnmanaged(ModelEntry) = .empty;
        errdefer {
            let k: usize = 0;
            while (k < staged_models.items.len) {
                staged_models.items[k].deinit(_.alloc);
                k += 1;
            }
            staged_models.deinit(_.alloc);
        }

        let mi: usize = 0;
        while (mi < m_cnt) {
            let m = ModelRouter.deserializeModel(_.alloc, &r)?;
            errdefer m.deinit(_.alloc);
            staged_models.append(_.alloc, m) catch return error.OutOfMemory;
            mi += 1;
        }

        const t_cnt = @as(usize, r.readU32Le()?);
        if (t_cnt != @as(usize, hdr.tenant_count) or t_cnt > _.config.max_tenants) {
            return error.CorruptArchive;
        }

        let staged_tenants: std.ArrayListUnmanaged(TenantPolicyEntry) = .empty;
        errdefer {
            let k: usize = 0;
            while (k < staged_tenants.items.len) {
                staged_tenants.items[k].deinit(_.alloc);
                k += 1;
            }
            staged_tenants.deinit(_.alloc);
        }

        let ti: usize = 0;
        while (ti < t_cnt) {
            let t = ModelRouter.deserializeTenant(_.alloc, &r)?;
            errdefer t.deinit(_.alloc);
            staged_tenants.append(_.alloc, t) catch return error.OutOfMemory;
            ti += 1;
        }

        if (r.remaining() != 0) {
            return error.CorruptArchive;
        }

        // Commit staged models (upsert by model_id)
        let new_models: usize = 0;
        mi = 0;
        while (mi < staged_models.items.len) {
            if (_.findModelIndex(staged_models.items[mi].model_id) == null) {
                new_models += 1;
            }
            mi += 1;
        }
        if (_.models.items.len + new_models > _.config.max_models) {
            return error.ModelCapacityExceeded;
        }

        let new_tenants: usize = 0;
        ti = 0;
        while (ti < staged_tenants.items.len) {
            if (_.findTenantIndex(staged_tenants.items[ti].tenant_id) == null) {
                new_tenants += 1;
            }
            ti += 1;
        }
        if (_.tenants.items.len + new_tenants > _.config.max_tenants) {
            return error.TenantCapacityExceeded;
        }

        // Ensure capacities up front so commit loop is infallible
        _.models.ensureTotalCapacity(_.alloc, _.models.items.len + new_models) catch return error.OutOfMemory;
        _.tenants.ensureTotalCapacity(_.alloc, _.tenants.items.len + new_tenants) catch return error.OutOfMemory;

        mi = 0;
        while (mi < staged_models.items.len) {
            const incoming = staged_models.items[mi];
            if (existing_idx := _.findModelIndex(incoming.model_id)) {
                _.models.items[existing_idx].deinit(_.alloc);
                _.models.items[existing_idx] = incoming;
            } else {
                _.models.appendAssumeCapacity(incoming);
            }
            mi += 1;
        }
        staged_models.deinit(_.alloc);

        ti = 0;
        while (ti < staged_tenants.items.len) {
            const incoming = staged_tenants.items[ti];
            if (existing_idx := _.findTenantIndex(incoming.tenant_id)) {
                _.tenants.items[existing_idx].deinit(_.alloc);
                _.tenants.items[existing_idx] = incoming;
            } else {
                _.tenants.appendAssumeCapacity(incoming);
            }
            ti += 1;
        }
        staged_tenants.deinit(_.alloc);

        // Restore global counters when importing into a fresh router (or accumulate when merging)
        if (g_route_req > 0 or g_out_rec > 0 or g_trips > 0 or g_cost > 0) {
            _.total_route_requests = @max(_.total_route_requests, g_route_req);
            _.total_route_failures = @max(_.total_route_failures, g_route_fail);
            _.total_residency_blocks = @max(_.total_residency_blocks, g_res_blk);
            _.total_budget_blocks = @max(_.total_budget_blocks, g_bud_blk);
            _.total_outcomes_recorded = @max(_.total_outcomes_recorded, g_out_rec);
            _.total_circuit_trips = @max(_.total_circuit_trips, g_trips);
            _.total_actual_cost_micro_usd = @max(_.total_actual_cost_micro_usd, g_cost);
        }

        return ArchiveImportReport {
            models_imported: m_cnt,
            tenants_imported: t_cnt,
            raw_bytes: raw.len,
            compressed_bytes: comp_payload.len,
        };
    }
}
