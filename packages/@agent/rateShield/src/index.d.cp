// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error RateShieldError { OutOfMemory, InvalidConfig, EmptyKeyId, EmptyProvider, EmptyTenantId, DuplicateKeyId, KeyNotFound, TenantNotFound, LeaseNotFound, RateLimitExceeded, TokenLimitExceeded, ConcurrencyLimitExceeded, CircuitOpen, RetryBudgetExhausted, NoHealthyKeyAvailable, InvalidHeaderValue, InvalidZstdLevel, CompressionFailed, DecompressionFailed, InvalidArchive, UnsupportedArchiveVersion, ChecksumMismatch }

export enum KeyTier {
    Shared,
    Byok
}

export enum KeyHealthStatus {
    Healthy,
    Cooldown,
    CircuitOpen,
    Disabled
}

export enum CircuitState {
    Closed,
    Open,
    HalfOpen
}

export enum DenyReason {
    None,
    KeyCooldown,
    KeyRpmLimited,
    KeyTpmLimited,
    TenantRpmLimited,
    TenantTpmLimited,
    ConcurrencyFull,
    CircuitOpen,
    RetryBudgetExhausted,
    NoKeyConfigured
}

export class HeaderPair {
    name: &[]u8,
    value: &[]u8,
}

export class RateLimitHeaders {
    retry_after_ms: u64?,
    remaining_requests: u64?,
    remaining_tokens: u64?,
    limit_requests: u64?,
    limit_tokens: u64?,
    reset_requests_ms: u64?,
    reset_tokens_ms: u64?,
    fn suggestedCooldownMs(default_ms: u64): u64;
    fn hasAny(): bool;
}

export class KeyPoolConfig {
    key_id: &[]u8,
    provider: &[]u8,
    owner_tenant_id: &[]u8,
    weight: u32,
    rpm_limit: u64,
    tpm_limit: u64,
    rpm_burst: u64,
    tpm_burst: u64,
    initial_concurrency: u32,
    min_concurrency: u32,
    max_concurrency: u32,
    default_cooldown_ms: u64,
    enabled: bool,
    fn validate(): !void;
    fn effectiveRpmBurst(): u64;
    fn effectiveTpmBurst(): u64;
}

export class TenantLimitConfig {
    tenant_id: &[]u8,
    provider: &[]u8,
    rpm_limit: u64,
    tpm_limit: u64,
    rpm_burst: u64,
    tpm_burst: u64,
    allow_shared_fallback: bool,
    fn validate(): !void;
    fn effectiveRpmBurst(): u64;
    fn effectiveTpmBurst(): u64;
}

export class CircuitBreakerConfig {
    failure_threshold: u32,
    consecutive_429_threshold: u32,
    open_duration_ms: u64,
    half_open_max_probes: u32,
    half_open_success_threshold: u32,
    fn validate(): !void;
}

export class AimdConfig {
    additive_increase_step: u32,
    successes_per_increase: u32,
    multiplicative_decrease_bps: u32,
    high_latency_threshold_ms: u64,
    latency_decrease_bps: u32,
    fn validate(): !void;
}

export class RetryBudgetConfig {
    window_ms: u64,
    max_retry_ratio_bps: u32,
    min_free_retries_per_window: u32,
    base_backoff_ms: u64,
    max_backoff_ms: u64,
    fn validate(): !void;
}

export class RateShieldConfig {
    circuit: CircuitBreakerConfig,
    aimd: AimdConfig,
    retry_budget: RetryBudgetConfig,
    zstd_level: i32,
    max_archive_bytes: usize,
    fn validate(): !void;
}

export class AcquireRequest {
    tenant_id: &[]u8,
    provider: &[]u8,
    estimated_tokens: u64,
    now_ms: u64,
    is_retry: bool,
    prefer_byok: bool,
    allow_shared_fallback: bool,
    exclude_key_id: &[]u8,
}

export class AcquireGrant {
    lease_id: u64,
    key_index: usize,
    key_id: &[]u8,
    provider: &[]u8,
    key_tier: KeyTier,
    estimated_tokens: u64,
    effective_concurrency_limit: u32,
    in_flight_after: u32,
    remaining_rpm_approx: u64,
    remaining_tpm_approx: u64,
}

export class ReconcileReport {
    lease_id: u64,
    estimated_tokens: u64,
    actual_tokens: u64,
    tokens_refunded: u64,
    tokens_extra_deducted: u64,
    http_status: u16,
    cooldown_applied_ms: u64,
    new_concurrency_limit: u32,
    circuit_state: CircuitState,
    headers_calibrated: bool,
}

export class KeyStats {
    total_acquired: u64,
    total_succeeded: u64,
    total_429: u64,
    total_5xx: u64,
    total_tokens_estimated: u64,
    total_tokens_actual: u64,
    total_tokens_refunded: u64,
    total_tokens_extra_deducted: u64,
    total_cooldowns: u64,
}

export class KeySnapshot {
    key_id: &[]u8,
    provider: &[]u8,
    owner_tenant_id: &[]u8,
    tier: KeyTier,
    weight: u32,
    enabled: bool,
    health: KeyHealthStatus,
    circuit_state: CircuitState,
    cooldown_until_ms: u64,
    concurrency_limit: u32,
    in_flight: u32,
    rpm_limit: u64,
    tpm_limit: u64,
    remaining_rpm: u64,
    remaining_tpm: u64,
    tpm_debt: u64,
    stats: KeyStats,
}

export class TenantLimitSnapshot {
    tenant_id: &[]u8,
    provider: &[]u8,
    allow_shared_fallback: bool,
    rpm_limit: u64,
    tpm_limit: u64,
    remaining_rpm: u64,
    remaining_tpm: u64,
    tpm_debt: u64,
}

export class ShieldStats {
    total_acquire_attempts: u64,
    total_acquire_granted: u64,
    total_acquire_denied: u64,
    total_retry_attempts: u64,
    total_retry_denied: u64,
    total_reconciled: u64,
    total_429_events: u64,
    total_5xx_events: u64,
    total_failover_switches: u64,
    total_circuit_trips: u64,
    total_tokens_refunded: u64,
    total_tokens_extra_deducted: u64,
}

export class RouteDiagnostic {
    eligible_key_count: usize,
    best_key_index: usize?,
    best_score: u64,
    last_deny_reason: DenyReason,
    suggested_wait_ms: u64,
}

export class ArchiveHeader {
    version: u8,
    flags: u8,
    raw_size: u32,
    compressed_size: u32,
    key_count: u16,
    tenant_limit_count: u16,
    raw_fnv1a64: u64,
    comp_fnv1a64: u64,
    fn compressionRatioBps(): u32;
}

export class RestoreReport {
    keys_restored: usize,
    tenant_limits_restored: usize,
    total_acquire_granted_restored: u64,
    total_429_events_restored: u64,
    raw_size: usize,
    compressed_size: usize,
    compression_ratio_bps: u32,
}

export class TokenBucket {
    limit_per_minute: u64,
    burst_capacity: u64,
    tokens_scaled: u128,
    debt_scaled: u128,
    last_refill_ms: u64,
    fn init(limit_per_minute: u64, burst_capacity: u64, now_ms: u64): TokenBucket;
    fn maxScaled(): u128;
    fn refill(_: auto, now_ms: u64);
    fn availableTokens(_: auto, now_ms: u64): u64;
    fn debtTokens(_: auto, now_ms: u64): u64;
    fn headroomBps(_: auto, now_ms: u64): u32;
    fn canConsume(_: auto, cost: u64, now_ms: u64): bool;
    fn tryConsume(_: auto, cost: u64, now_ms: u64): bool;
    fn refund(_: auto, amount: u64, now_ms: u64);
    fn deductExtra(_: auto, amount: u64, now_ms: u64);
    fn calibrateFromRemaining(_: auto, remaining: u64, now_ms: u64);
    fn retryAfterMs(_: auto, cost: u64, now_ms: u64): u64;
}

export class DualRateLimiter {
    rpm: TokenBucket,
    tpm: TokenBucket,
    fn init(rpm_limit: u64, rpm_burst: u64, tpm_limit: u64, tpm_burst: u64, now_ms: u64): DualRateLimiter;
    fn checkAvailable(_: auto, estimated_tokens: u64, now_ms: u64): DenyReason;
    fn tryAcquire(_: auto, estimated_tokens: u64, now_ms: u64): bool;
    fn reconcileTokens(_: auto, estimated_tokens: u64, actual_tokens: u64, now_ms: u64): u64;
    fn retryAfterMs(_: auto, estimated_tokens: u64, now_ms: u64): u64;
    fn combinedHeadroomBps(_: auto, now_ms: u64): u32;
}

export fn trimAscii(s: &[]u8): &[]u8;
export fn asciiEqlIgnoreCase(a: &[]u8, b: &[]u8): bool;
export fn parseUint64(raw: &[]u8): !u64;
export fn parseDurationMs(raw: &[]u8): !u64;
export fn parseRetryAfterMs(raw: &[]u8): !u64;
export fn parseRateLimitHeaders(headers: &[]HeaderPair): RateLimitHeaders;
export class AimdController {
    limit: u32,
    min_limit: u32,
    max_limit: u32,
    in_flight: u32,
    success_streak: u32,
    fn init(initial: u32, min_limit: u32, max_limit: u32): AimdController;
    fn canAcquire(): bool;
    fn onAcquire(_: auto);
    fn freeRatioBps(): u32;
    fn onReleaseNeutral(_: auto);
    fn onReleaseSuccess(_: auto, latency_ms: u64, cfg: AimdConfig);
    fn onReleaseCongestion(_: auto, cfg: AimdConfig);
}

export class ProviderCircuitBreaker {
    state: CircuitState,
    consecutive_failures: u32,
    consecutive_429s: u32,
    open_until_ms: u64,
    half_open_in_flight: u32,
    half_open_successes: u32,
    trip_count: u64,
    fn init(): ProviderCircuitBreaker;
    fn effectiveState(now_ms: u64): CircuitState;
    fn canAllow(now_ms: u64, cfg: CircuitBreakerConfig): bool;
    fn onAcquire(_: auto, now_ms: u64, cfg: CircuitBreakerConfig): bool;
    fn recordSuccess(_: auto, cfg: CircuitBreakerConfig);
    fn recordNeutral(_: auto);
    fn recordFailure(_: auto, http_status: u16, now_ms: u64, cfg: CircuitBreakerConfig): bool;
    fn forceClose(_: auto);
}

export class RetryBudget {
    window_start_ms: u64,
    prev_total: u64,
    prev_retries: u64,
    curr_total: u64,
    curr_retries: u64,
    fn init(now_ms: u64): RetryBudget;
    fn advance(_: auto, now_ms: u64, cfg: RetryBudgetConfig);
    fn effectiveCounts(_: auto, now_ms: u64, cfg: RetryBudgetConfig): [2]u64;
    fn canRetry(_: auto, now_ms: u64, cfg: RetryBudgetConfig): bool;
    fn recordRequest(_: auto, is_retry: bool, now_ms: u64, cfg: RetryBudgetConfig);
    fn currentRetryRatioBps(_: auto, now_ms: u64, cfg: RetryBudgetConfig): u32;
}

export fn splitMix64(x_in: u64): u64;
export fn computeBackoffMs(attempt: u32, base_ms: u64, max_ms: u64, jitter_seed: u64): u64;
export fn dupSlice(alloc: std.mem.Allocator, src: &[]u8): ![]u8;
export fn freeSlice(alloc: std.mem.Allocator, s: []u8);
export fn fnv1a64(data: &[]u8): u64;
export class KeyEntry {
    key_id: []u8,
    provider: []u8,
    owner_tenant_id: []u8,
    weight: u32,
    default_cooldown_ms: u64,
    enabled: bool,
    cooldown_until_ms: u64,
    last_used_ms: u64,
    limiter: DualRateLimiter,
    aimd: AimdController,
    circuit: ProviderCircuitBreaker,
    stats: KeyStats,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn tier(): KeyTier;
    fn isInCooldown(now_ms: u64): bool;
    fn healthStatus(now_ms: u64): KeyHealthStatus;
    fn snapshot(_: auto, now_ms: u64): KeySnapshot;
}

export class TenantLimitEntry {
    tenant_id: []u8,
    provider: []u8,
    allow_shared_fallback: bool,
    limiter: DualRateLimiter,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn snapshot(_: auto, now_ms: u64): TenantLimitSnapshot;
}

export class ActiveLease {
    lease_id: u64,
    key_index: usize,
    tenant_limit_index: usize?,
    estimated_tokens: u64,
    acquired_at_ms: u64,
}

export class BinWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(alloc: std.mem.Allocator): BinWriter;
    fn deinit(_: auto);
    fn writeU8(_: auto, v: u8): !void;
    fn writeU16(_: auto, v: u16): !void;
    fn writeU32(_: auto, v: u32): !void;
    fn writeU64(_: auto, v: u64): !void;
    fn writeU128(_: auto, v: u128): !void;
    fn writeSlice(_: auto, s: &[]u8): !void;
    fn writeBucket(_: auto, b: TokenBucket): !void;
}

export class BinReader {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): BinReader;
    fn readU8(_: auto): !u8;
    fn readU16(_: auto): !u16;
    fn readU32(_: auto): !u32;
    fn readU64(_: auto): !u64;
    fn readU128(_: auto): !u128;
    fn readSlice(_: auto): !&[]u8;
    fn readBucket(_: auto): !TokenBucket;
}

export fn circuitStateToU8(st: CircuitState): u8;
export fn u8ToCircuitState(v: u8): !CircuitState;
export fn inspectArchiveHeader(archive: &[]u8): !ArchiveHeader;
export class RateShieldHub {
    alloc: std.mem.Allocator,
    config: RateShieldConfig,
    keys: std.ArrayListUnmanaged(KeyEntry),
    tenant_limits: std.ArrayListUnmanaged(TenantLimitEntry),
    active_leases: std.ArrayListUnmanaged(ActiveLease),
    retry_budget: RetryBudget,
    stats: ShieldStats,
    next_lease_id: u64,
    rr_cursor: u64,
    fn init(alloc: std.mem.Allocator): RateShieldHub;
    fn initWithConfig(alloc: std.mem.Allocator, cfg: RateShieldConfig): !RateShieldHub;
    fn __cp_deinit(_: &mut RateShieldHub);
    fn deinit(_: auto);
    fn findKeyIndex(key_id: &[]u8): usize?;
    fn findTenantLimitIndex(tenant_id: &[]u8, provider: &[]u8): usize?;
    fn findLeaseIndex(lease_id: u64): usize?;
    fn registerKey(_: auto, cfg: KeyPoolConfig, now_ms: u64): !void;
    fn setKeyEnabled(_: auto, key_id: &[]u8, enabled: bool): !void;
    fn setKeyWeight(_: auto, key_id: &[]u8, weight: u32): !void;
    fn clearKeyCooldown(_: auto, key_id: &[]u8): !void;
    fn registerTenantLimit(_: auto, cfg: TenantLimitConfig, now_ms: u64): !void;
    fn keyCount(): usize;
    fn tenantLimitCount(): usize;
    fn activeLeaseCount(): usize;
    fn getStats(): ShieldStats;
    fn getConfig(): RateShieldConfig;
    fn getKeySnapshot(_: auto, key_id: &[]u8, now_ms: u64): !KeySnapshot;
    fn getTenantLimitSnapshot(_: auto, tenant_id: &[]u8, provider: &[]u8, now_ms: u64): !TenantLimitSnapshot;
    fn retryRatioBps(_: auto, now_ms: u64): u32;
    fn scoreKeyCandidate(_: auto, idx: usize, now_ms: u64): u64;
    fn selectBestKeyInTier(_: auto, req: AcquireRequest, want_byok: bool): RouteDiagnostic;
    fn previewRoute(_: auto, req: AcquireRequest): RouteDiagnostic;
    fn acquire(_: auto, req: AcquireRequest): !AcquireGrant;
    fn reconcile(_: auto, lease_id: u64, actual_tokens: u64, http_status: u16, latency_ms: u64, headers: RateLimitHeaders, now_ms: u64): !ReconcileReport;
    fn reconcileWithRawHeaders(_: auto, lease_id: u64, actual_tokens: u64, http_status: u16, latency_ms: u64, raw_headers: &[]HeaderPair, now_ms: u64): !ReconcileReport;
    fn computeRetryDelayMs(attempt: u32, headers: RateLimitHeaders, jitter_seed: u64): u64;
    fn exportArchive(out_alloc: std.mem.Allocator): ![]u8;
    fn importArchive(_: auto, archive: &[]u8): !RestoreReport;
}

export class KeyPoolRouter {
    hub: RateShieldHub,
    fn init(alloc: std.mem.Allocator): KeyPoolRouter;
    fn initWithConfig(alloc: std.mem.Allocator, cfg: RateShieldConfig): !KeyPoolRouter;
    fn __cp_deinit(_: &mut KeyPoolRouter);
    fn deinit(_: auto);
    fn addKey(_: auto, cfg: KeyPoolConfig, now_ms: u64): !void;
    fn setTenantLimit(_: auto, cfg: TenantLimitConfig, now_ms: u64): !void;
    fn route(_: auto, req: AcquireRequest): !AcquireGrant;
    fn reportOutcome(_: auto, lease_id: u64, actual_tokens: u64, http_status: u16, latency_ms: u64, raw_headers: &[]HeaderPair, now_ms: u64): !ReconcileReport;
    fn exportSnapshot(out_alloc: std.mem.Allocator): ![]u8;
    fn importSnapshot(_: auto, archive: &[]u8): !RestoreReport;
}

export enum ToolBreakerState {
    closed = 0,
    open = 1,
    half_open = 2
}

export enum ToolGovDecisionKind {
    allowed = 0,
    reject_unknown_tool = 1,
    reject_circuit_open = 2,
    reject_duplicate_call = 3,
    reject_concurrency_limit = 4,
    reject_rate_limit = 5,
    reject_cost_limit = 6,
    reject_lease_table_full = 7
}

export enum ToolReleaseStatus {
    ok = 0,
    invalid_lease = 1,
    already_released = 2
}

export class ToolGovPolicy {
    tool_id: u32,
    max_concurrency: u32,
    max_calls_per_window: u32,
    window_ms: u64,
    dedupe_window_ms: u64,
    failure_trip_threshold: u32,
    cooldown_ms: u64,
    max_cost_micro_usd_per_window: u64,
    fn defaults(tool_id: u32): ToolGovPolicy;
    fn isValid(): bool;
}

export class ToolLeaseHandle {
    lease_id: u64,
    tool_id: u32,
    slot_idx: u16,
    is_probe: bool,
    fn isValid(): bool;
}

export class ToolAcquireDecision {
    kind: ToolGovDecisionKind,
    lease: ToolLeaseHandle,
    breaker_state: ToolBreakerState,
    active_concurrency: u32,
    window_calls_used: u32,
    window_cost_used_micro_usd: u64,
}

export class ToolGovToolSnapshot {
    tool_id: u32,
    breaker_state: ToolBreakerState,
    active_concurrency: u32,
    consecutive_failures: u32,
    window_calls_used: u32,
    window_cost_used_micro_usd: u64,
    total_allowed: u64,
    total_rejected: u64,
    total_trips: u64,
}

export class ToolGovernorStats {
    registered_tools: usize,
    active_leases: usize,
    total_acquires: u64,
    total_allowed: u64,
    total_releases: u64,
    rejected_unknown: u64,
    rejected_circuit_open: u64,
    rejected_duplicate: u64,
    rejected_concurrency: u64,
    rejected_rate_limit: u64,
    rejected_cost_limit: u64,
    duplicate_release_rejects: u64,
}

export class AgentToolGovernor {
    tools: [TOOL_GOV_MAX_TOOLS]ToolGovSlot,
    tool_count: usize,
    dedupe: [TOOL_GOV_MAX_DEDUPE_ENTRIES]DedupeSlot,
    dedupe_cursor: usize,
    leases: [TOOL_GOV_MAX_ACTIVE_LEASES]ActiveLeaseSlot,
    active_leases: usize,
    next_lease_id: u64,
    last_now_ms: u64,
    total_acquires: u64,
    total_allowed: u64,
    total_releases: u64,
    rejected_unknown: u64,
    rejected_circuit_open: u64,
    rejected_duplicate: u64,
    rejected_concurrency: u64,
    rejected_rate_limit: u64,
    rejected_cost_limit: u64,
    duplicate_release_rejects: u64,
    fn init(): AgentToolGovernor;
    fn monotonicNow(_: auto, now_ms: u64): u64;
    fn findToolSlot(tool_id: u32): usize?;
    fn pruneAndSumWindow(_: auto, t_idx: usize, eff_now_ms: u64): [2]u64;
    fn isDuplicateInWindow(tool_id: u32, args_hash: u64, eff_now_ms: u64): bool;
    fn recordDedupe(_: auto, tool_id: u32, args_hash: u64, expires_at_ms: u64);
    fn registerTool(_: auto, policy: ToolGovPolicy): bool;
    fn acquireToolCall(_: auto, tool_id: u32, args_hash: u64, est_cost_micro_usd: u64, now_ms: u64): ToolAcquireDecision;
    fn releaseToolCall(_: auto, lease: ToolLeaseHandle, succeeded: bool, actual_cost_micro_usd: u64, now_ms: u64): ToolReleaseStatus;
    fn getToolSnapshot(_: auto, tool_id: u32, now_ms: u64): ToolGovToolSnapshot?;
    fn stats(): ToolGovernorStats;
}

export enum LoopAction {
    Allow,
    RepeatLoop,
    PingPongLoop
}

export class CallSignature {
    tool_hash: u64,
    args_hash: u64,
    fn fromBytes(tool_name: &[]u8, args: &[]u8): CallSignature;
    fn eql(other: CallSignature): bool;
}

export class LoopGuard {
    ring: []CallSignature,
    write_pos: usize,
    count: usize,
    max_consecutive_repeats: usize,
    max_ping_pong_cycles: usize,
    fn init(ring_buf: &mut []CallSignature, max_consecutive_repeats: usize, max_ping_pong_cycles: usize): LoopGuard?;
    fn reset(_: auto);
    fn recentAt(ago: usize): CallSignature;
    fn recordAndCheck(_: auto, sig: CallSignature): LoopAction;
}


// Re-exported constants from ./toolGovernor.cp
export const TOOL_GOV_MAX_WINDOW_EVENTS: usize = 64;
export const TOOL_GOV_INVALID_LEASE: u64 = 0;
