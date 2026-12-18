// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error ModelRouterError { OutOfMemory, InvalidConfig, EmptyModelId, EmptyProvider, EmptyTenantId, InvalidQualityScore, InvalidContextWindow, InvalidParetoWeights, InvalidResidencyMask, InvalidFallbackLimit, ModelAlreadyExists, ModelNotFound, ModelCapacityExceeded, TenantNotFound, TenantCapacityExceeded, NoQualifiedModel, ArchiveTooSmall, ArchiveTooLarge, InvalidArchiveMagic, UnsupportedArchiveVersion, UnsupportedArchiveFlags, ChecksumMismatch, CorruptArchive, ZstdError }

export enum DataResidency {
    US = 0,
    EU = 1,
    CN = 2,
    APAC = 3,
    Local = 4
}

export enum ModelHealth {
    Healthy = 0,
    Degraded = 1,
    CircuitOpen = 2
}

export enum RoutingStrategy {
    CheapestQualified = 0,
    LowestLatency = 1,
    QualityFirst = 2,
    BalancedPareto = 3
}

export enum ExclusionReason {
    ModelDisabled = 0,
    CircuitOpen = 1,
    ResidencyViolation = 2,
    MissingCapability = 3,
    ContextWindowExceeded = 4,
    TenantBlocked = 5,
    NotInTenantAllowlist = 6,
    BudgetExceeded = 7,
    ProviderBlocked = 8,
    DegradedDisallowed = 9
}

export class ParetoWeights {
    cost_weight_bps: u32,
    latency_weight_bps: u32,
    quality_weight_bps: u32,
    fn validate(): !void;
}

export class ModelRouterConfig {
    max_models: usize,
    max_tenants: usize,
    max_fallback_chain: usize,
    degraded_failure_threshold: u32,
    circuit_failure_threshold: u32,
    circuit_cooldown_ms: i64,
    ema_alpha_bps: u32,
    degraded_latency_penalty_bps: u32,
    preferred_provider_bonus_bps: u32,
    default_pareto_weights: ParetoWeights,
    default_zstd_level: i32,
    max_archive_bytes: usize,
    fn validate(): !void;
}

export fn computeFnv1a64(data: &[]u8): u64;
export fn residencyMaskContains(mask: u32, region: DataResidency): bool;
export fn estimateRequestCostMicroUsd(input_tokens: u64, output_tokens: u64, cached_input_tokens: u64, input_price_per_m: u64, output_price_per_m: u64, cached_price_per_m: u64): u64;
export fn computeEmaLatencyMs(prev_ema_ms: u32, sample_ms: u32, alpha_bps: u32): u32;
export fn appendDelimited(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), first: &mut bool, label: &[]u8): !void;
export fn formatCapabilityMask(alloc: std.mem.Allocator, mask: u32): ![]u8;
export fn formatResidencyMask(alloc: std.mem.Allocator, mask: u32): ![]u8;
export class ModelProfileInput {
    model_id: &[]u8,
    provider: &[]u8,
    display_name: &[]u8,
    capabilities: u32,
    max_context_tokens: u32,
    max_output_tokens: u32,
    input_price_micro_usd_per_m: u64,
    output_price_micro_usd_per_m: u64,
    cached_input_price_micro_usd_per_m: u64,
    quality_score: u32,
    residency: DataResidency,
    initial_latency_ms: u32,
    enabled: bool,
    now_ms: i64,
}

export class ModelProfileView {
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
    deinitialized: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut ModelProfileView);
}

export class ModelProfileList {
    alloc: std.mem.Allocator,
    items: []ModelProfileView,
    deinitialized: bool,
    fn len(): usize;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut ModelProfileList);
}

export class TenantPolicyInput {
    tenant_id: &[]u8,
    allowed_residency_mask: u32,
    default_strategy: RoutingStrategy,
    default_max_cost_micro_usd: u64,
    allow_degraded_fallback: bool,
    allowed_models: &[]&[]u8,
    blocked_models: &[]&[]u8,
    blocked_providers: &[]&[]u8,
    pareto_weights: ParetoWeights?,
    now_ms: i64,
}

export class TenantPolicyView {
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
    deinitialized: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut TenantPolicyView);
}

export class RouteRequest {
    tenant_id: &[]u8,
    strategy: RoutingStrategy?,
    required_capabilities: u32,
    estimated_input_tokens: u32,
    estimated_output_tokens: u32,
    estimated_cached_tokens: u32,
    max_cost_micro_usd: u64,
    max_fallback_count: usize,
    preferred_provider: (&[]u8)?,
    pareto_weights: ParetoWeights?,
    now_ms: i64,
}

export class RankedCandidate {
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
    deinitialized: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut RankedCandidate);
}

export class ExcludedCandidate {
    alloc: std.mem.Allocator,
    model_id: []u8,
    provider: []u8,
    residency: DataResidency,
    reason: ExclusionReason,
    detail_value: u64,
    deinitialized: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut ExcludedCandidate);
}

export class RoutePlan {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    strategy_used: RoutingStrategy,
    candidates: []RankedCandidate,
    excluded: []ExcludedCandidate,
    deinitialized: bool,
    fn primary(_: auto): &RankedCandidate;
    fn fallbackCount(): usize;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut RoutePlan);
}

export class OutcomeInput {
    tenant_id: (&[]u8)?,
    model_id: &[]u8,
    success: bool,
    latency_ms: u32,
    actual_cost_micro_usd: u64,
    now_ms: i64,
}

export class OutcomeReport {
    previous_health: ModelHealth,
    current_health: ModelHealth,
    ema_latency_ms: u32,
    consecutive_failures: u32,
    tripped_circuit: bool,
}

export class RouterMetrics {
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

export class TenantRoutingStatsView {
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
    deinitialized: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut TenantRoutingStatsView);
}

export class ArchiveHeader {
    version: u8,
    flags: u8,
    model_count: u16,
    raw_len: u32,
    compressed_len: u32,
    tenant_count: u32,
    raw_fnv64: u64,
    compressed_fnv64: u64,
    fn compressionRatioBps(): u32;
}

export class ArchiveImportReport {
    models_imported: usize,
    tenants_imported: usize,
    raw_bytes: usize,
    compressed_bytes: usize,
}

export fn dupStr(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn freeStringSlice(alloc: std.mem.Allocator, list: [][]u8);
export fn cloneStringArrayList(alloc: std.mem.Allocator, src: &[]&[]u8): !std.ArrayListUnmanaged([]u8);
export fn cloneOwnedStringSlice(alloc: std.mem.Allocator, src: &[][]u8): ![][]u8;
export fn containsStr(list: &[][]u8, needle: &[]u8): bool;
export fn freeOwnedArrayList(alloc: std.mem.Allocator, list: &mut std.ArrayListUnmanaged([]u8));
export class ModelEntry {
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
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toView(alloc: std.mem.Allocator): !ModelProfileView;
}

export class TenantPolicyEntry {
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
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toView(alloc: std.mem.Allocator): !TenantPolicyView;
    fn toStatsView(alloc: std.mem.Allocator): !TenantRoutingStatsView;
}

export class CandidateScratch {
    model_idx: usize,
    effective_health: ModelHealth,
    estimated_cost: u64,
    effective_latency: u32,
    raw_latency: u32,
    quality_score: u32,
    pareto_score: u32,
    preferred_match: bool,
}

export class BinWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(alloc: std.mem.Allocator): BinWriter;
    fn deinit(_: auto);
    fn writeU8(_: auto, v: u8): !void;
    fn writeBool(_: auto, v: bool): !void;
    fn writeU32Le(_: auto, v: u32): !void;
    fn writeU64Le(_: auto, v: u64): !void;
    fn writeI64Le(_: auto, v: i64): !void;
    fn writeBytes(_: auto, s: &[]u8): !void;
    fn writeStringList(_: auto, list: &[][]u8): !void;
}

export class BinReader {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): BinReader;
    fn remaining(): usize;
    fn readU8(_: auto): !u8;
    fn readBool(_: auto): !bool;
    fn readU32Le(_: auto): !u32;
    fn readU64Le(_: auto): !u64;
    fn readI64Le(_: auto): !i64;
    fn readSlice(_: auto): !&[]u8;
    fn readDupStr(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn readStringList(_: auto, alloc: std.mem.Allocator): !std.ArrayListUnmanaged([]u8);
}

export fn inspectArchiveHeader(archive: &[]u8): !ArchiveHeader;
export class ModelRouter {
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
    fn init(alloc: std.mem.Allocator): !ModelRouter;
    fn initWithConfig(alloc: std.mem.Allocator, config: ModelRouterConfig): !ModelRouter;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut ModelRouter);
    fn findModelIndex(model_id: &[]u8): usize?;
    fn hasModel(model_id: &[]u8): bool;
    fn modelCount(): usize;
    fn registerModel(_: auto, input: ModelProfileInput): !void;
    fn updateModelPricing(_: auto, model_id: &[]u8, input_price_per_m: u64, output_price_per_m: u64, cached_price_per_m: u64, now_ms: i64): !void;
    fn setModelEnabled(_: auto, model_id: &[]u8, enabled: bool, now_ms: i64): !void;
    fn removeModel(_: auto, model_id: &[]u8): !void;
    fn getModelProfile(alloc: std.mem.Allocator, model_id: &[]u8): !ModelProfileView;
    fn listModels(alloc: std.mem.Allocator): !ModelProfileList;
    fn findTenantIndex(tenant_id: &[]u8): usize?;
    fn hasTenant(tenant_id: &[]u8): bool;
    fn tenantCount(): usize;
    fn upsertTenantPolicy(_: auto, input: TenantPolicyInput): !void;
    fn removeTenantPolicy(_: auto, tenant_id: &[]u8): !void;
    fn getTenantPolicy(alloc: std.mem.Allocator, tenant_id: &[]u8): !TenantPolicyView;
    fn getTenantStats(alloc: std.mem.Allocator, tenant_id: &[]u8): !TenantRoutingStatsView;
    fn effectiveModelHealth(m: &ModelEntry, now_ms: i64): ModelHealth;
    fn effectiveLatencyForScoring(m: &ModelEntry, eff_health: ModelHealth): u32;
    fn candidateBetter(a: &CandidateScratch, b: &CandidateScratch, strategy: RoutingStrategy): bool;
    fn routeAndPlanFallback(_: auto, alloc: std.mem.Allocator, req: RouteRequest): !RoutePlan;
    fn routePrimary(_: auto, alloc: std.mem.Allocator, req: RouteRequest): !RankedCandidate;
    fn recordOutcome(_: auto, input: OutcomeInput): !OutcomeReport;
    fn resetModelHealth(_: auto, model_id: &[]u8, now_ms: i64): !void;
    fn tripModelCircuit(_: auto, model_id: &[]u8, now_ms: i64): !void;
    fn getMetrics(): RouterMetrics;
    fn renderMarkdownReport(alloc: std.mem.Allocator, title: &[]u8): ![]u8;
    fn serializeModel(w: &mut BinWriter, m: &ModelEntry): !void;
    fn serializeTenant(w: &mut BinWriter, t: &TenantPolicyEntry): !void;
    fn exportFilteredInternal(alloc: std.mem.Allocator, tenant_filter: (&[]u8)?, level: i32): ![]u8;
    fn exportArchive(alloc: std.mem.Allocator): ![]u8;
    fn exportArchiveWithLevel(alloc: std.mem.Allocator, level: i32): ![]u8;
    fn exportTenantArchive(alloc: std.mem.Allocator, tenant_id: &[]u8): ![]u8;
    fn exportTenantArchiveWithLevel(alloc: std.mem.Allocator, tenant_id: &[]u8, level: i32): ![]u8;
    fn deserializeModel(alloc: std.mem.Allocator, r: &mut BinReader): !ModelEntry;
    fn deserializeTenant(alloc: std.mem.Allocator, r: &mut BinReader): !TenantPolicyEntry;
    fn importArchive(_: auto, archive: &[]u8): !ArchiveImportReport;
}

