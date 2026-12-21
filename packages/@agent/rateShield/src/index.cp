// @agent/rateShield — Pure-CP, zero-FFI multi-tenant LLM upstream rate-limit
// shield and multi-key anti-429 failover router.
//
// Architecture:
//   1. Dual-Dimension Fixed-Point Token Bucket / GCRA Limiter (`TokenBucket` / `DualRateLimiter`):
//      - Enforces both RPM (requests per minute) and TPM (tokens per minute) simultaneously
//        using u128 fixed-point scaling (1_000_000 units/token) for exact sub-millisecond
//        refill with zero floating-point drift.
//      - Supports pre-request reservation (`acquire`) with estimated tokens and post-request
//        exact settlement (`reconcile`) that refunds over-estimates or deducts extra debt on
//        under-estimates.
//      - Supports upstream header-driven local bucket calibration (`calibrateFromHeader`).
//   2. Multi-Key / Multi-Provider Weighted Failover Router (`KeyPoolRouter` / `RateShieldHub`):
//      - Separates tenant-owned BYOK keys (`KeyTier.Byok`) from shared fallback pools
//        (`KeyTier.Shared`), strictly isolating BYOK keys per tenant.
//      - Scores eligible keys by weight, RPM/TPM headroom ratio, and inverse in-flight
//        utilization, with deterministic round-robin tie-breaking.
//      - Automatically places keys into cooldown upon HTTP 429 / 503 / 529 and seamlessly
//        routes subsequent or retried requests to the next healthy key.
//   3. Upstream Rate-Limit Response Header Parser (`parseDurationMs`, `parseRetryAfterMs`,
//      `parseRateLimitHeaders`):
//      - Zero-FFI case-insensitive parser for standard `Retry-After`, `Retry-After-Ms`,
//        OpenAI `x-ratelimit-*`, and Anthropic `anthropic-ratelimit-*` headers.
//      - Parses compound duration literals (`250ms`, `12s`, `1m30s`, `2h5m10s`, `1.5s`,
//        `500us`) and numeric second values.
//   4. Adaptive AIMD Concurrency Control (`AimdController`), 3-State Circuit Breaker
//      (`ProviderCircuitBreaker`), and Retry-Storm Guard (`RetryBudget` & `computeBackoffMs`):
//      - AIMD additive increase on healthy streak, multiplicative decrease on 429/503/529
//        or severe latency spikes.
//      - Closed / Open / Half-Open circuit state machine per key with bounded probe slots.
//      - Smooth two-bucket sliding-window retry budget capping retry amplification plus
//        deterministic SplitMix64 jittered exponential backoff.
//   5. RFC 8878 Zstd ("RSH1") Full-State Snapshot Archive & Restore (`exportArchive`,
//      `importArchive`, `inspectArchiveHeader`):
//      - 36-byte dual FNV-1a64 self-verifying `"RSH1"` frame compressed via `cap:pack`.
//      - Losslessly persists & restores hub config, key pool configs, cooldown windows,
//        limiter watermarks, AIMD limits, circuit breaker states, tenant limits, retry
//        budget, and telemetry stats across restarts/hibernation.
//
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
import { OwnedBytes, ManagedVec } from "cap:col";

pub const RSH_MAGIC: []const u8 = "RSH1";
pub const RSH_VERSION: u8 = 1;
pub const RSH_HEADER_SIZE: usize = 36;
pub const RSH_FLAG_ZSTD: u8 = 1;

pub const MS_PER_SECOND: u64 = 1_000;
pub const MS_PER_MINUTE: u64 = 60_000;
pub const MS_PER_HOUR: u64 = 3_600_000;
pub const BPS_SCALE: u32 = 10_000;
pub const TOKEN_SCALE: u128 = 1_000_000;

pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 32 * 1024 * 1024;
pub const DEFAULT_COOLDOWN_MS: u64 = 15_000;
pub const MAX_COOLDOWN_MS: u64 = 3_600_000;

pub const PROVIDER_OPENAI: []const u8 = "openai";
pub const PROVIDER_ANTHROPIC: []const u8 = "anthropic";
pub const PROVIDER_DEEPSEEK: []const u8 = "deepseek";
pub const PROVIDER_GEMINI: []const u8 = "gemini";
pub const PROVIDER_BYOK: []const u8 = "byok";

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

pub err RateShieldError {
    OutOfMemory,
    InvalidConfig,
    EmptyKeyId,
    EmptyProvider,
    EmptyTenantId,
    DuplicateKeyId,
    KeyNotFound,
    TenantNotFound,
    LeaseNotFound,
    RateLimitExceeded,
    TokenLimitExceeded,
    ConcurrencyLimitExceeded,
    CircuitOpen,
    RetryBudgetExhausted,
    NoHealthyKeyAvailable,
    InvalidHeaderValue,
    InvalidZstdLevel,
    CompressionFailed,
    DecompressionFailed,
    InvalidArchive,
    UnsupportedArchiveVersion,
    ChecksumMismatch,
}

// ============================================================================
// 1. Public Enums, Configuration & Result Contracts
// ============================================================================

pub enum KeyTier {
    Shared,
    Byok,
}

pub enum KeyHealthStatus {
    Healthy,
    Cooldown,
    CircuitOpen,
    Disabled,
}

pub enum CircuitState {
    Closed,
    Open,
    HalfOpen,
}

pub enum DenyReason {
    None,
    KeyCooldown,
    KeyRpmLimited,
    KeyTpmLimited,
    TenantRpmLimited,
    TenantTpmLimited,
    ConcurrencyFull,
    CircuitOpen,
    RetryBudgetExhausted,
    NoKeyConfigured,
}

pub struct HeaderPair {
    pub name: []const u8,
    pub value: []const u8,
}

pub struct RateLimitHeaders {
    pub retry_after_ms: u64? = null,
    pub remaining_requests: u64? = null,
    pub remaining_tokens: u64? = null,
    pub limit_requests: u64? = null,
    pub limit_tokens: u64? = null,
    pub reset_requests_ms: u64? = null,
    pub reset_tokens_ms: u64? = null,

    pub fn suggestedCooldownMs(default_ms: u64): u64 {
        let best: u64 = 0;
        if (ra := _.retry_after_ms) {
            if (ra > best) best = ra;
        }
        if (rr := _.reset_requests_ms) {
            if (rr > best) best = rr;
        }
        if (rt := _.reset_tokens_ms) {
            if (rt > best) best = rt;
        }
        if (best == 0) return default_ms;
        if (best > MAX_COOLDOWN_MS) return MAX_COOLDOWN_MS;
        return best;
    }

    pub fn hasAny(): bool {
        return _.retry_after_ms != null ||
            _.remaining_requests != null ||
            _.remaining_tokens != null ||
            _.limit_requests != null ||
            _.limit_tokens != null ||
            _.reset_requests_ms != null ||
            _.reset_tokens_ms != null;
    }
}

pub struct KeyPoolConfig {
    pub key_id: []const u8,
    pub provider: []const u8,
    pub owner_tenant_id: []const u8 = "",
    pub weight: u32 = 100,
    pub rpm_limit: u64 = 60,
    pub tpm_limit: u64 = 100_000,
    pub rpm_burst: u64 = 0,
    pub tpm_burst: u64 = 0,
    pub initial_concurrency: u32 = 16,
    pub min_concurrency: u32 = 2,
    pub max_concurrency: u32 = 128,
    pub default_cooldown_ms: u64 = DEFAULT_COOLDOWN_MS,
    pub enabled: bool = true,

    pub fn validate(): void! {
        if (_.key_id.len == 0) return RateShieldError.EmptyKeyId;
        if (_.provider.len == 0) return RateShieldError.EmptyProvider;
        if (_.weight == 0) return RateShieldError.InvalidConfig;
        if (_.rpm_limit == 0 || _.tpm_limit == 0) return RateShieldError.InvalidConfig;
        if (_.min_concurrency == 0 || _.max_concurrency < _.min_concurrency) {
            return RateShieldError.InvalidConfig;
        }
        if (_.initial_concurrency < _.min_concurrency || _.initial_concurrency > _.max_concurrency) {
            return RateShieldError.InvalidConfig;
        }
        if (_.default_cooldown_ms == 0 || _.default_cooldown_ms > MAX_COOLDOWN_MS) {
            return RateShieldError.InvalidConfig;
        }
    }

    pub fn effectiveRpmBurst(): u64 {
        if (_.rpm_burst == 0) return _.rpm_limit;
        if (_.rpm_burst < _.rpm_limit) return _.rpm_limit;
        return _.rpm_burst;
    }

    pub fn effectiveTpmBurst(): u64 {
        if (_.tpm_burst == 0) return _.tpm_limit;
        if (_.tpm_burst < _.tpm_limit) return _.tpm_limit;
        return _.tpm_burst;
    }
}

pub struct TenantLimitConfig {
    pub tenant_id: []const u8,
    pub provider: []const u8,
    pub rpm_limit: u64 = 60,
    pub tpm_limit: u64 = 100_000,
    pub rpm_burst: u64 = 0,
    pub tpm_burst: u64 = 0,
    pub allow_shared_fallback: bool = true,

    pub fn validate(): void! {
        if (_.tenant_id.len == 0) return RateShieldError.EmptyTenantId;
        if (_.provider.len == 0) return RateShieldError.EmptyProvider;
        if (_.rpm_limit == 0 || _.tpm_limit == 0) return RateShieldError.InvalidConfig;
    }

    pub fn effectiveRpmBurst(): u64 {
        if (_.rpm_burst == 0) return _.rpm_limit;
        if (_.rpm_burst < _.rpm_limit) return _.rpm_limit;
        return _.rpm_burst;
    }

    pub fn effectiveTpmBurst(): u64 {
        if (_.tpm_burst == 0) return _.tpm_limit;
        if (_.tpm_burst < _.tpm_limit) return _.tpm_limit;
        return _.tpm_burst;
    }
}

pub struct CircuitBreakerConfig {
    pub failure_threshold: u32 = 5,
    pub consecutive_429_threshold: u32 = 3,
    pub open_duration_ms: u64 = 30_000,
    pub half_open_max_probes: u32 = 2,
    pub half_open_success_threshold: u32 = 2,

    pub fn validate(): void! {
        if (_.failure_threshold == 0 || _.consecutive_429_threshold == 0) {
            return RateShieldError.InvalidConfig;
        }
        if (_.open_duration_ms == 0 || _.half_open_max_probes == 0 || _.half_open_success_threshold == 0) {
            return RateShieldError.InvalidConfig;
        }
    }
}

pub struct AimdConfig {
    pub additive_increase_step: u32 = 1,
    pub successes_per_increase: u32 = 4,
    pub multiplicative_decrease_bps: u32 = 5_000,
    pub high_latency_threshold_ms: u64 = 15_000,
    pub latency_decrease_bps: u32 = 8_000,

    pub fn validate(): void! {
        if (_.additive_increase_step == 0 || _.successes_per_increase == 0) {
            return RateShieldError.InvalidConfig;
        }
        if (_.multiplicative_decrease_bps == 0 || _.multiplicative_decrease_bps > BPS_SCALE) {
            return RateShieldError.InvalidConfig;
        }
        if (_.latency_decrease_bps == 0 || _.latency_decrease_bps > BPS_SCALE) {
            return RateShieldError.InvalidConfig;
        }
    }
}

pub struct RetryBudgetConfig {
    pub window_ms: u64 = MS_PER_MINUTE,
    pub max_retry_ratio_bps: u32 = 2_000,
    pub min_free_retries_per_window: u32 = 3,
    pub base_backoff_ms: u64 = 250,
    pub max_backoff_ms: u64 = 30_000,

    pub fn validate(): void! {
        if (_.window_ms == 0) return RateShieldError.InvalidConfig;
        if (_.max_retry_ratio_bps > BPS_SCALE) return RateShieldError.InvalidConfig;
        if (_.base_backoff_ms == 0 || _.max_backoff_ms < _.base_backoff_ms) {
            return RateShieldError.InvalidConfig;
        }
    }
}

pub struct RateShieldConfig {
    pub circuit: CircuitBreakerConfig = CircuitBreakerConfig {},
    pub aimd: AimdConfig = AimdConfig {},
    pub retry_budget: RetryBudgetConfig = RetryBudgetConfig {},
    pub zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
    pub max_archive_bytes: usize = DEFAULT_MAX_ARCHIVE_BYTES,

    pub fn validate(): void! {
        _.circuit.validate()?;
        _.aimd.validate()?;
        _.retry_budget.validate()?;
        if (_.zstd_level < 1 || _.zstd_level > 22) return RateShieldError.InvalidZstdLevel;
        if (_.max_archive_bytes < RSH_HEADER_SIZE) return RateShieldError.InvalidConfig;
    }
}

pub struct AcquireRequest {
    pub tenant_id: []const u8,
    pub provider: []const u8,
    pub estimated_tokens: u64 = 0,
    pub now_ms: u64 = 0,
    pub is_retry: bool = false,
    pub prefer_byok: bool = true,
    pub allow_shared_fallback: bool = true,
    pub exclude_key_id: []const u8 = "",
}

pub struct AcquireGrant {
    pub lease_id: u64,
    pub key_index: usize,
    pub key_id: []const u8,
    pub provider: []const u8,
    pub key_tier: KeyTier,
    pub estimated_tokens: u64,
    pub effective_concurrency_limit: u32,
    pub in_flight_after: u32,
    pub remaining_rpm_approx: u64,
    pub remaining_tpm_approx: u64,
}

pub struct ReconcileReport {
    pub lease_id: u64,
    pub estimated_tokens: u64,
    pub actual_tokens: u64,
    pub tokens_refunded: u64,
    pub tokens_extra_deducted: u64,
    pub http_status: u16,
    pub cooldown_applied_ms: u64,
    pub new_concurrency_limit: u32,
    pub circuit_state: CircuitState,
    pub headers_calibrated: bool,
}

pub struct KeyStats {
    pub total_acquired: u64 = 0,
    pub total_succeeded: u64 = 0,
    pub total_429: u64 = 0,
    pub total_5xx: u64 = 0,
    pub total_tokens_estimated: u64 = 0,
    pub total_tokens_actual: u64 = 0,
    pub total_tokens_refunded: u64 = 0,
    pub total_tokens_extra_deducted: u64 = 0,
    pub total_cooldowns: u64 = 0,
}

pub struct KeySnapshot {
    pub key_id: []const u8,
    pub provider: []const u8,
    pub owner_tenant_id: []const u8,
    pub tier: KeyTier,
    pub weight: u32,
    pub enabled: bool,
    pub health: KeyHealthStatus,
    pub circuit_state: CircuitState,
    pub cooldown_until_ms: u64,
    pub concurrency_limit: u32,
    pub in_flight: u32,
    pub rpm_limit: u64,
    pub tpm_limit: u64,
    pub remaining_rpm: u64,
    pub remaining_tpm: u64,
    pub tpm_debt: u64,
    pub stats: KeyStats,
}

pub struct TenantLimitSnapshot {
    pub tenant_id: []const u8,
    pub provider: []const u8,
    pub allow_shared_fallback: bool,
    pub rpm_limit: u64,
    pub tpm_limit: u64,
    pub remaining_rpm: u64,
    pub remaining_tpm: u64,
    pub tpm_debt: u64,
}

pub struct ShieldStats {
    pub total_acquire_attempts: u64 = 0,
    pub total_acquire_granted: u64 = 0,
    pub total_acquire_denied: u64 = 0,
    pub total_retry_attempts: u64 = 0,
    pub total_retry_denied: u64 = 0,
    pub total_reconciled: u64 = 0,
    pub total_429_events: u64 = 0,
    pub total_5xx_events: u64 = 0,
    pub total_failover_switches: u64 = 0,
    pub total_circuit_trips: u64 = 0,
    pub total_tokens_refunded: u64 = 0,
    pub total_tokens_extra_deducted: u64 = 0,
}

pub struct RouteDiagnostic {
    pub eligible_key_count: usize = 0,
    pub best_key_index: usize? = null,
    pub best_score: u64 = 0,
    pub last_deny_reason: DenyReason = .None,
    pub suggested_wait_ms: u64 = 0,
}

pub struct ArchiveHeader {
    pub version: u8,
    pub flags: u8,
    pub raw_size: u32,
    pub compressed_size: u32,
    pub key_count: u16,
    pub tenant_limit_count: u16,
    pub raw_fnv1a64: u64,
    pub comp_fnv1a64: u64,

    pub fn compressionRatioBps(): u32 {
        if (_.raw_size == 0) return BPS_SCALE;
        const num: u64 = (_.compressed_size as u64) * (BPS_SCALE as u64);
        return (num / (_.raw_size as u64)) as u32;
    }
}

pub struct RestoreReport {
    pub keys_restored: usize,
    pub tenant_limits_restored: usize,
    pub total_acquire_granted_restored: u64,
    pub total_429_events_restored: u64,
    pub raw_size: usize,
    pub compressed_size: usize,
    pub compression_ratio_bps: u32,
}

// ============================================================================
// 2. Dual-Dimension Fixed-Point Token Bucket / GCRA Rate Limiter
// ============================================================================

pub struct TokenBucket {
    pub limit_per_minute: u64,
    pub burst_capacity: u64,
    pub tokens_scaled: u128,
    pub debt_scaled: u128,
    pub last_refill_ms: u64,

    pub static fn init(limit_per_minute: u64, burst_capacity: u64, now_ms: u64): TokenBucket {
        const cap = if (burst_capacity < limit_per_minute) limit_per_minute else burst_capacity;
        return TokenBucket {
            limit_per_minute: limit_per_minute,
            burst_capacity: cap,
            tokens_scaled: (cap as u128) * TOKEN_SCALE,
            debt_scaled: 0,
            last_refill_ms: now_ms,
        };
    }

    pub fn maxScaled(): u128 {
        return (_.burst_capacity as u128) * TOKEN_SCALE;
    }

    pub fn refill(*_, now_ms: u64) {
        if (now_ms <= _.last_refill_ms) return;
        const elapsed: u128 = (now_ms - _.last_refill_ms) as u128;
        _.last_refill_ms = now_ms;

        if (_.limit_per_minute == 0) return;

        // Refill amount in fixed-point units: elapsed_ms * limit_per_min * TOKEN_SCALE / 60_000
        const added: u128 = (elapsed * (_.limit_per_minute as u128) * TOKEN_SCALE) / (MS_PER_MINUTE as u128);
        if (added == 0) return;

        let rem = added;
        if (_.debt_scaled > 0) {
            if (rem >= _.debt_scaled) {
                rem -= _.debt_scaled;
                _.debt_scaled = 0;
            } else {
                _.debt_scaled -= rem;
                return;
            }
        }

        const cap = _.maxScaled();
        if (_.tokens_scaled >= cap) {
            _.tokens_scaled = cap;
            return;
        }
        const headroom = cap - _.tokens_scaled;
        if (rem >= headroom) {
            _.tokens_scaled = cap;
        } else {
            _.tokens_scaled += rem;
        }
    }

    pub fn availableTokens(*_, now_ms: u64): u64 {
        _.refill(now_ms);
        if (_.debt_scaled > 0) return 0;
        return (_.tokens_scaled / TOKEN_SCALE) as u64;
    }

    pub fn debtTokens(*_, now_ms: u64): u64 {
        _.refill(now_ms);
        if (_.debt_scaled == 0) return 0;
        return ((_.debt_scaled + TOKEN_SCALE - 1) / TOKEN_SCALE) as u64;
    }

    pub fn headroomBps(*_, now_ms: u64): u32 {
        _.refill(now_ms);
        if (_.debt_scaled > 0 || _.burst_capacity == 0) return 0;
        const cap = _.maxScaled();
        if (cap == 0) return 0;
        const ratio = (_.tokens_scaled * (BPS_SCALE as u128)) / cap;
        if (ratio > (BPS_SCALE as u128)) return BPS_SCALE;
        return ratio as u32;
    }

    pub fn canConsume(*_, cost: u64, now_ms: u64): bool {
        _.refill(now_ms);
        if (_.debt_scaled > 0) return false;
        const need: u128 = (cost as u128) * TOKEN_SCALE;
        return _.tokens_scaled >= need;
    }

    pub fn tryConsume(*_, cost: u64, now_ms: u64): bool {
        if (!_.canConsume(cost, now_ms)) return false;
        const need: u128 = (cost as u128) * TOKEN_SCALE;
        _.tokens_scaled -= need;
        return true;
    }

    pub fn refund(*_, amount: u64, now_ms: u64) {
        _.refill(now_ms);
        if (amount == 0) return;
        let rem: u128 = (amount as u128) * TOKEN_SCALE;
        if (_.debt_scaled > 0) {
            if (rem >= _.debt_scaled) {
                rem -= _.debt_scaled;
                _.debt_scaled = 0;
            } else {
                _.debt_scaled -= rem;
                return;
            }
        }
        const cap = _.maxScaled();
        if (_.tokens_scaled >= cap) {
            _.tokens_scaled = cap;
            return;
        }
        const headroom = cap - _.tokens_scaled;
        if (rem >= headroom) {
            _.tokens_scaled = cap;
        } else {
            _.tokens_scaled += rem;
        }
    }

    pub fn deductExtra(*_, amount: u64, now_ms: u64) {
        _.refill(now_ms);
        if (amount == 0) return;
        const extra: u128 = (amount as u128) * TOKEN_SCALE;
        if (_.tokens_scaled >= extra) {
            _.tokens_scaled -= extra;
        } else {
            const overflow = extra - _.tokens_scaled;
            _.tokens_scaled = 0;
            _.debt_scaled += overflow;
        }
    }

    pub fn calibrateFromRemaining(*_, remaining: u64, now_ms: u64) {
        _.refill(now_ms);
        const clamped = if (remaining > _.burst_capacity) _.burst_capacity else remaining;
        _.tokens_scaled = (clamped as u128) * TOKEN_SCALE;
        if (clamped > 0) {
            _.debt_scaled = 0;
        }
    }

    pub fn retryAfterMs(*_, cost: u64, now_ms: u64): u64 {
        _.refill(now_ms);
        if (_.limit_per_minute == 0) return MS_PER_MINUTE;
        const need: u128 = (cost as u128) * TOKEN_SCALE;
        let deficit: u128 = _.debt_scaled;
        if (need > _.tokens_scaled) {
            deficit += (need - _.tokens_scaled);
        }
        if (deficit == 0) return 0;

        // ceil(deficit * 60_000 / (limit_per_minute * TOKEN_SCALE))
        const denom: u128 = (_.limit_per_minute as u128) * TOKEN_SCALE;
        const ms: u128 = (deficit * (MS_PER_MINUTE as u128) + denom - 1) / denom;
        if (ms > (MAX_COOLDOWN_MS as u128)) return MAX_COOLDOWN_MS;
        return ms as u64;
    }
}

pub struct DualRateLimiter {
    pub rpm: TokenBucket,
    pub tpm: TokenBucket,

    pub static fn init(
        rpm_limit: u64,
        rpm_burst: u64,
        tpm_limit: u64,
        tpm_burst: u64,
        now_ms: u64,
    ): DualRateLimiter {
        return DualRateLimiter {
            rpm: TokenBucket.init(rpm_limit, rpm_burst, now_ms),
            tpm: TokenBucket.init(tpm_limit, tpm_burst, now_ms),
        };
    }

    pub fn checkAvailable(*_, estimated_tokens: u64, now_ms: u64): DenyReason {
        if (!_.rpm.canConsume(1, now_ms)) return .KeyRpmLimited;
        if (estimated_tokens > 0 && !_.tpm.canConsume(estimated_tokens, now_ms)) {
            return .KeyTpmLimited;
        }
        return .None;
    }

    pub fn tryAcquire(*_, estimated_tokens: u64, now_ms: u64): bool {
        if (!_.rpm.canConsume(1, now_ms)) return false;
        if (estimated_tokens > 0 && !_.tpm.canConsume(estimated_tokens, now_ms)) {
            return false;
        }
        * = _.rpm.tryConsume(1, now_ms);
        if (estimated_tokens > 0) {
            * = _.tpm.tryConsume(estimated_tokens, now_ms);
        }
        return true;
    }

    pub fn reconcileTokens(*_, estimated_tokens: u64, actual_tokens: u64, now_ms: u64): u64 {
        if (actual_tokens < estimated_tokens) {
            const diff = estimated_tokens - actual_tokens;
            _.tpm.refund(diff, now_ms);
            return diff;
        }
        if (actual_tokens > estimated_tokens) {
            const extra = actual_tokens - estimated_tokens;
            _.tpm.deductExtra(extra, now_ms);
        }
        return 0;
    }

    pub fn retryAfterMs(*_, estimated_tokens: u64, now_ms: u64): u64 {
        const rpm_wait = _.rpm.retryAfterMs(1, now_ms);
        const tpm_wait = if (estimated_tokens > 0) _.tpm.retryAfterMs(estimated_tokens, now_ms) else 0;
        return if (rpm_wait >= tpm_wait) rpm_wait else tpm_wait;
    }

    pub fn combinedHeadroomBps(*_, now_ms: u64): u32 {
        const r = _.rpm.headroomBps(now_ms);
        const t = _.tpm.headroomBps(now_ms);
        return if (r <= t) r else t;
    }
}

// ============================================================================
// 3. Upstream Response Header Parsers (Retry-After & x-ratelimit-*)
// ============================================================================

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) {
        start += 1;
    }
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) {
        end -= 1;
    }
    return s[start..end];
}

fn asciiEqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return false;
        i += 1;
    }
    return true;
}

fn parseUint64(raw: []const u8): u64! {
    const s = trimAscii(raw);
    if (s.len == 0) return RateShieldError.InvalidHeaderValue;
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c < '0' || c > '9') return RateShieldError.InvalidHeaderValue;
        const digit: u64 = (c - '0') as u64;
        if (acc > (0xffff_ffff_ffff_ffff - digit) / 10) {
            return RateShieldError.InvalidHeaderValue;
        }
        acc = acc * 10 + digit;
        i += 1;
    }
    return acc;
}

/// Parses compound duration strings used by OpenAI/Anthropic/Go rate-limit headers:
/// Examples: `"250ms"`, `"12s"`, `"1.5s"`, `"1m30s"`, `"2h5m10s"`, `"500us"`, `"6m0s"`, `"45"`.
/// Plain numeric values without a unit suffix are interpreted as seconds.
pub fn parseDurationMs(raw: []const u8): u64! {
    const s = trimAscii(raw);
    if (s.len == 0) return RateShieldError.InvalidHeaderValue;

    let pos: usize = 0;
    let total_ms: u128 = 0;
    let segments: usize = 0;

    while (pos < s.len) {
        // Parse integer part
        let int_part: u128 = 0;
        let has_digits = false;
        while (pos < s.len && s[pos] >= '0' && s[pos] <= '9') {
            has_digits = true;
            int_part = int_part * 10 + ((s[pos] - '0') as u128);
            if (int_part > 10_000_000_000) return RateShieldError.InvalidHeaderValue;
            pos += 1;
        }

        // Optional fractional part (up to 6 digits precision)
        let frac_part: u128 = 0;
        let frac_scale: u128 = 1;
        if (pos < s.len && s[pos] == '.') {
            pos += 1;
            let frac_digits: usize = 0;
            while (pos < s.len && s[pos] >= '0' && s[pos] <= '9') {
                has_digits = true;
                if (frac_digits < 6) {
                    frac_part = frac_part * 10 + ((s[pos] - '0') as u128);
                    frac_scale *= 10;
                    frac_digits += 1;
                }
                pos += 1;
            }
        }

        if (!has_digits) return RateShieldError.InvalidHeaderValue;

        // Parse unit suffix
        const unit_start = pos;
        while (pos < s.len && ((s[pos] >= 'a' && s[pos] <= 'z') || (s[pos] >= 'A' && s[pos] <= 'Z'))) {
            pos += 1;
        }
        const unit = s[unit_start..pos];

        let seg_ms: u128 = 0;
        if (unit.len == 0) {
            // Plain numeric string => seconds (must consume entire input)
            if (segments > 0 || pos != s.len) return RateShieldError.InvalidHeaderValue;
            seg_ms = int_part * 1_000 + (frac_part * 1_000) / frac_scale;
        } else if (asciiEqlIgnoreCase(unit, "ms")) {
            seg_ms = int_part + (frac_part / frac_scale);
        } else if (asciiEqlIgnoreCase(unit, "us")) {
            // Round up sub-millisecond microseconds to 1ms if non-zero
            seg_ms = if (int_part == 0 && frac_part == 0) 0 else ((int_part + 999) / 1_000);
        } else if (asciiEqlIgnoreCase(unit, "ns")) {
            seg_ms = if (int_part == 0 && frac_part == 0) 0 else ((int_part + 999_999) / 1_000_000);
        } else if (asciiEqlIgnoreCase(unit, "s")) {
            seg_ms = int_part * 1_000 + (frac_part * 1_000) / frac_scale;
        } else if (asciiEqlIgnoreCase(unit, "m")) {
            seg_ms = int_part * 60_000 + (frac_part * 60_000) / frac_scale;
        } else if (asciiEqlIgnoreCase(unit, "h")) {
            seg_ms = int_part * 3_600_000 + (frac_part * 3_600_000) / frac_scale;
        } else {
            return RateShieldError.InvalidHeaderValue;
        }

        total_ms += seg_ms;
        if (total_ms > 0xffff_ffff_ffff_ffff) return RateShieldError.InvalidHeaderValue;
        segments += 1;
    }

    if (segments == 0) return RateShieldError.InvalidHeaderValue;
    return total_ms as u64;
}

/// Parses HTTP `Retry-After` header values (plain seconds like `"12"`, fractional seconds
/// like `"0.5"`, or explicit duration literals like `"250ms"` / `"1m30s"`).
pub fn parseRetryAfterMs(raw: []const u8): u64! {
    return parseDurationMs(raw);
}

/// Parses standard, OpenAI, and Anthropic rate-limit response headers into `RateLimitHeaders`.
/// Malformed individual header values are safely ignored so partial headers still calibrate.
pub fn parseRateLimitHeaders(headers: []const HeaderPair): RateLimitHeaders {
    let out = RateLimitHeaders {};
    let i: usize = 0;
    while (i < headers.len) {
        const h = headers[i];
        if (asciiEqlIgnoreCase(h.name, "retry-after")) {
            if (ms := parseRetryAfterMs(h.value) catch null) {
                out.retry_after_ms = ms;
            }
        } else if (asciiEqlIgnoreCase(h.name, "retry-after-ms")) {
            if (ms := parseUint64(h.value) catch null) {
                out.retry_after_ms = ms;
            }
        } else if (
            asciiEqlIgnoreCase(h.name, "x-ratelimit-remaining-requests") ||
            asciiEqlIgnoreCase(h.name, "anthropic-ratelimit-requests-remaining")
        ) {
            if (v := parseUint64(h.value) catch null) {
                out.remaining_requests = v;
            }
        } else if (
            asciiEqlIgnoreCase(h.name, "x-ratelimit-remaining-tokens") ||
            asciiEqlIgnoreCase(h.name, "anthropic-ratelimit-tokens-remaining")
        ) {
            if (v := parseUint64(h.value) catch null) {
                out.remaining_tokens = v;
            }
        } else if (
            asciiEqlIgnoreCase(h.name, "x-ratelimit-limit-requests") ||
            asciiEqlIgnoreCase(h.name, "anthropic-ratelimit-requests-limit")
        ) {
            if (v := parseUint64(h.value) catch null) {
                out.limit_requests = v;
            }
        } else if (
            asciiEqlIgnoreCase(h.name, "x-ratelimit-limit-tokens") ||
            asciiEqlIgnoreCase(h.name, "anthropic-ratelimit-tokens-limit")
        ) {
            if (v := parseUint64(h.value) catch null) {
                out.limit_tokens = v;
            }
        } else if (
            asciiEqlIgnoreCase(h.name, "x-ratelimit-reset-requests") ||
            asciiEqlIgnoreCase(h.name, "anthropic-ratelimit-requests-reset")
        ) {
            if (ms := parseDurationMs(h.value) catch null) {
                out.reset_requests_ms = ms;
            }
        } else if (
            asciiEqlIgnoreCase(h.name, "x-ratelimit-reset-tokens") ||
            asciiEqlIgnoreCase(h.name, "anthropic-ratelimit-tokens-reset")
        ) {
            if (ms := parseDurationMs(h.value) catch null) {
                out.reset_tokens_ms = ms;
            }
        }
        i += 1;
    }
    return out;
}

// ============================================================================
// 4. Adaptive AIMD Concurrency Controller, Circuit Breaker & Retry Budget
// ============================================================================

pub struct AimdController {
    pub limit: u32,
    pub min_limit: u32,
    pub max_limit: u32,
    pub in_flight: u32 = 0,
    pub success_streak: u32 = 0,

    pub static fn init(initial: u32, min_limit: u32, max_limit: u32): AimdController {
        return AimdController {
            limit: initial,
            min_limit: min_limit,
            max_limit: max_limit,
            in_flight: 0,
            success_streak: 0,
        };
    }

    pub fn canAcquire(): bool {
        return _.in_flight < _.limit;
    }

    pub fn onAcquire(*_) {
        _.in_flight += 1;
    }

    pub fn freeRatioBps(): u32 {
        if (_.limit == 0 || _.in_flight >= _.limit) return 0;
        const free: u64 = (_.limit - _.in_flight) as u64;
        return ((free * (BPS_SCALE as u64)) / (_.limit as u64)) as u32;
    }

    pub fn onReleaseNeutral(*_) {
        if (_.in_flight > 0) _.in_flight -= 1;
    }

    pub fn onReleaseSuccess(*_, latency_ms: u64, cfg: AimdConfig) {
        if (_.in_flight > 0) _.in_flight -= 1;

        if (cfg.high_latency_threshold_ms > 0 && latency_ms >= cfg.high_latency_threshold_ms) {
            _.success_streak = 0;
            const scaled: u64 = ((_.limit as u64) * (cfg.latency_decrease_bps as u64)) / (BPS_SCALE as u64);
            const next: u32 = if (scaled < (_.min_limit as u64)) _.min_limit else (scaled as u32);
            _.limit = next;
            return;
        }

        _.success_streak += 1;
        if (_.success_streak >= cfg.successes_per_increase) {
            _.success_streak = 0;
            const next: u64 = (_.limit as u64) + (cfg.additive_increase_step as u64);
            _.limit = if (next > (_.max_limit as u64)) _.max_limit else (next as u32);
        }
    }

    pub fn onReleaseCongestion(*_, cfg: AimdConfig) {
        if (_.in_flight > 0) _.in_flight -= 1;
        _.success_streak = 0;
        const scaled: u64 = ((_.limit as u64) * (cfg.multiplicative_decrease_bps as u64)) / (BPS_SCALE as u64);
        const next: u32 = if (scaled < (_.min_limit as u64)) _.min_limit else (scaled as u32);
        _.limit = next;
    }
}

pub struct ProviderCircuitBreaker {
    pub state: CircuitState = .Closed,
    pub consecutive_failures: u32 = 0,
    pub consecutive_429s: u32 = 0,
    pub open_until_ms: u64 = 0,
    pub half_open_in_flight: u32 = 0,
    pub half_open_successes: u32 = 0,
    pub trip_count: u64 = 0,

    pub static fn init(): ProviderCircuitBreaker {
        return ProviderCircuitBreaker {};
    }

    pub fn effectiveState(now_ms: u64): CircuitState {
        if (_.state == .Open && now_ms >= _.open_until_ms) {
            return .HalfOpen;
        }
        return _.state;
    }

    pub fn canAllow(now_ms: u64, cfg: CircuitBreakerConfig): bool {
        if (_.state == .Closed) return true;
        if (_.state == .Open) {
            return now_ms >= _.open_until_ms;
        }
        return _.half_open_in_flight < cfg.half_open_max_probes;
    }

    pub fn onAcquire(*_, now_ms: u64, cfg: CircuitBreakerConfig): bool {
        if (_.state == .Closed) return true;
        if (_.state == .Open) {
            if (now_ms < _.open_until_ms) return false;
            _.state = .HalfOpen;
            _.half_open_in_flight = 1;
            _.half_open_successes = 0;
            return true;
        }
        if (_.half_open_in_flight >= cfg.half_open_max_probes) return false;
        _.half_open_in_flight += 1;
        return true;
    }

    pub fn recordSuccess(*_, cfg: CircuitBreakerConfig) {
        if (_.state == .HalfOpen) {
            if (_.half_open_in_flight > 0) _.half_open_in_flight -= 1;
            _.half_open_successes += 1;
            if (_.half_open_successes >= cfg.half_open_success_threshold) {
                _.state = .Closed;
                _.consecutive_failures = 0;
                _.consecutive_429s = 0;
                _.half_open_in_flight = 0;
                _.half_open_successes = 0;
                _.open_until_ms = 0;
            }
            return;
        }
        _.consecutive_failures = 0;
        _.consecutive_429s = 0;
    }

    pub fn recordNeutral(*_) {
        if (_.state == .HalfOpen && _.half_open_in_flight > 0) {
            _.half_open_in_flight -= 1;
        }
    }

    /// Returns true if this failure caused the circuit to trip into `Open`.
    pub fn recordFailure(*_, http_status: u16, now_ms: u64, cfg: CircuitBreakerConfig): bool {
        const is_429 = (http_status == 429 || http_status == 529);
        if (_.state == .HalfOpen) {
            _.state = .Open;
            _.open_until_ms = now_ms + cfg.open_duration_ms;
            _.half_open_in_flight = 0;
            _.half_open_successes = 0;
            _.trip_count += 1;
            return true;
        }

        _.consecutive_failures += 1;
        if (is_429) {
            _.consecutive_429s += 1;
        }

        if (_.consecutive_failures >= cfg.failure_threshold || _.consecutive_429s >= cfg.consecutive_429_threshold) {
            _.state = .Open;
            _.open_until_ms = now_ms + cfg.open_duration_ms;
            _.half_open_in_flight = 0;
            _.half_open_successes = 0;
            _.trip_count += 1;
            return true;
        }
        return false;
    }

    pub fn forceClose(*_) {
        _.state = .Closed;
        _.consecutive_failures = 0;
        _.consecutive_429s = 0;
        _.open_until_ms = 0;
        _.half_open_in_flight = 0;
        _.half_open_successes = 0;
    }
}

pub struct RetryBudget {
    pub window_start_ms: u64 = 0,
    pub prev_total: u64 = 0,
    pub prev_retries: u64 = 0,
    pub curr_total: u64 = 0,
    pub curr_retries: u64 = 0,

    pub static fn init(now_ms: u64): RetryBudget {
        return RetryBudget {
            window_start_ms: now_ms,
        };
    }

    pub fn advance(*_, now_ms: u64, cfg: RetryBudgetConfig) {
        if (_.window_start_ms == 0) {
            _.window_start_ms = now_ms;
            return;
        }
        if (now_ms <= _.window_start_ms) return;
        const elapsed = now_ms - _.window_start_ms;
        if (elapsed >= cfg.window_ms * 2) {
            _.prev_total = 0;
            _.prev_retries = 0;
            _.curr_total = 0;
            _.curr_retries = 0;
            _.window_start_ms = now_ms;
        } else if (elapsed >= cfg.window_ms) {
            _.prev_total = _.curr_total;
            _.prev_retries = _.curr_retries;
            _.curr_total = 0;
            _.curr_retries = 0;
            _.window_start_ms += cfg.window_ms;
        }
    }

    fn effectiveCounts(*_, now_ms: u64, cfg: RetryBudgetConfig): [2]u64 {
        _.advance(now_ms, cfg);
        const elapsed = if (now_ms > _.window_start_ms) (now_ms - _.window_start_ms) else 0;
        const prev_weight: u64 = if (elapsed >= cfg.window_ms) 0 else (cfg.window_ms - elapsed);
        const eff_total: u64 = _.curr_total + (_.prev_total * prev_weight) / cfg.window_ms;
        const eff_retries: u64 = _.curr_retries + (_.prev_retries * prev_weight) / cfg.window_ms;
        return .{ eff_total, eff_retries };
    }

    pub fn canRetry(*_, now_ms: u64, cfg: RetryBudgetConfig): bool {
        const counts = _.effectiveCounts(now_ms, cfg);
        const eff_total = counts[0];
        const eff_retries = counts[1];

        if (eff_retries < (cfg.min_free_retries_per_window as u64)) {
            return true;
        }
        const next_retries = eff_retries + 1;
        const next_total = eff_total + 1;
        return next_retries * (BPS_SCALE as u64) <= next_total * (cfg.max_retry_ratio_bps as u64);
    }

    pub fn recordRequest(*_, is_retry: bool, now_ms: u64, cfg: RetryBudgetConfig) {
        _.advance(now_ms, cfg);
        _.curr_total += 1;
        if (is_retry) {
            _.curr_retries += 1;
        }
    }

    pub fn currentRetryRatioBps(*_, now_ms: u64, cfg: RetryBudgetConfig): u32 {
        const counts = _.effectiveCounts(now_ms, cfg);
        if (counts[0] == 0) return 0;
        const ratio = (counts[1] * (BPS_SCALE as u64)) / counts[0];
        if (ratio > (BPS_SCALE as u64)) return BPS_SCALE;
        return ratio as u32;
    }
}

fn splitMix64(x_in: u64): u64 {
    let z = x_in +% 0x9e3779b97f4a7c15;
    z = (z ^ (z >> 30)) *% 0xbf58476d1ce4e5b9;
    z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
    return z ^ (z >> 31);
}

/// Computes deterministic full-jitter exponential backoff in milliseconds.
/// Uses SplitMix64 mixing on `(jitter_seed, attempt)` so backoff stays bounded in
/// `[base_ms / 2, min(max_ms, base_ms * 2^attempt)]` and is 100% reproducible.
pub fn computeBackoffMs(attempt: u32, base_ms: u64, max_ms: u64, jitter_seed: u64): u64 {
    if (base_ms == 0 || max_ms == 0) return 0;
    const clamped_base = if (base_ms > max_ms) max_ms else base_ms;
    const shift: u6 = if (attempt >= 20) 20 else (attempt as u6);
    let cap: u64 = clamped_base;
    let i: u6 = 0;
    while (i < shift) {
        if (cap >= max_ms / 2) {
            cap = max_ms;
            break;
        }
        cap *= 2;
        i += 1;
    }
    if (cap > max_ms) cap = max_ms;

    // Equal-jitter window: [cap / 2, cap]
    const half = cap / 2;
    const span = cap - half;
    if (span == 0) return cap;
    const rnd = splitMix64(jitter_seed ^ ((attempt as u64) *% 0x517cc1b727220a95));
    return half + (rnd % (span + 1));
}

// ============================================================================
// 5. Internal Storage Entries & Binary Codec Helpers
// ============================================================================

fn dupSlice(alloc: std.mem.Allocator, src: []const u8): []u8! {
    if (src.len == 0) return &.{};
    const out = unsafe { alloc.alloc(u8, src.len) } catch return RateShieldError.OutOfMemory;
    @memcpy(out, src);
    return out;
}

fn freeSlice(alloc: std.mem.Allocator, s: []u8) {
    if (s.len > 0) {
        unsafe {
            alloc.free(s);
        }
    }
}

fn fnv1a64(data: []const u8): u64 {
    let h: u64 = FNV_OFFSET_BASIS;
    let i: usize = 0;
    while (i < data.len) {
        h ^= data[i] as u64;
        h *%= FNV_PRIME;
        i += 1;
    }
    return h;
}

struct KeyEntry {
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

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeSlice(alloc, _.key_id);
        freeSlice(alloc, _.provider);
        freeSlice(alloc, _.owner_tenant_id);
        _.key_id = &.{};
        _.provider = &.{};
        _.owner_tenant_id = &.{};
    }

    fn tier(): KeyTier {
        return if (_.owner_tenant_id.len > 0) .Byok else .Shared;
    }

    fn isInCooldown(now_ms: u64): bool {
        return now_ms < _.cooldown_until_ms;
    }

    fn healthStatus(now_ms: u64): KeyHealthStatus {
        if (!_.enabled) return .Disabled;
        if (_.isInCooldown(now_ms)) return .Cooldown;
        if (_.circuit.effectiveState(now_ms) == .Open) return .CircuitOpen;
        return .Healthy;
    }

    fn snapshot(*_, now_ms: u64): KeySnapshot {
        return KeySnapshot {
            key_id: _.key_id,
            provider: _.provider,
            owner_tenant_id: _.owner_tenant_id,
            tier: _.tier(),
            weight: _.weight,
            enabled: _.enabled,
            health: _.healthStatus(now_ms),
            circuit_state: _.circuit.effectiveState(now_ms),
            cooldown_until_ms: _.cooldown_until_ms,
            concurrency_limit: _.aimd.limit,
            in_flight: _.aimd.in_flight,
            rpm_limit: _.limiter.rpm.limit_per_minute,
            tpm_limit: _.limiter.tpm.limit_per_minute,
            remaining_rpm: _.limiter.rpm.availableTokens(now_ms),
            remaining_tpm: _.limiter.tpm.availableTokens(now_ms),
            tpm_debt: _.limiter.tpm.debtTokens(now_ms),
            stats: _.stats,
        };
    }
}

struct TenantLimitEntry {
    tenant_id: []u8,
    provider: []u8,
    allow_shared_fallback: bool,
    limiter: DualRateLimiter,

    fn deinit(*_, alloc: std.mem.Allocator) {
        freeSlice(alloc, _.tenant_id);
        freeSlice(alloc, _.provider);
        _.tenant_id = &.{};
        _.provider = &.{};
    }

    fn snapshot(*_, now_ms: u64): TenantLimitSnapshot {
        return TenantLimitSnapshot {
            tenant_id: _.tenant_id,
            provider: _.provider,
            allow_shared_fallback: _.allow_shared_fallback,
            rpm_limit: _.limiter.rpm.limit_per_minute,
            tpm_limit: _.limiter.tpm.limit_per_minute,
            remaining_rpm: _.limiter.rpm.availableTokens(now_ms),
            remaining_tpm: _.limiter.tpm.availableTokens(now_ms),
            tpm_debt: _.limiter.tpm.debtTokens(now_ms),
        };
    }
}

struct ActiveLease {
    lease_id: u64,
    key_index: usize,
    tenant_limit_index: usize?,
    estimated_tokens: u64,
    acquired_at_ms: u64,
}

struct BinWriter {
    alloc: std.mem.Allocator,
    buf: OwnedBytes,

    static fn init(alloc: std.mem.Allocator): BinWriter {
        return BinWriter {
            alloc: alloc,
            buf: OwnedBytes.init(alloc),
        };
    }

    fn deinit(*_) {
        _.buf.deinit();
    }

    fn writeU8(*_, v: u8): void! {
        _.buf.appendByte(v) catch return RateShieldError.OutOfMemory;
    }

    fn writeU16(*_, v: u16): void! {
        let tmp: [2]u8 = undefined;
        std.mem.writeInt(u16, &tmp, v, .little);
        _.buf.appendSlice(&tmp) catch return RateShieldError.OutOfMemory;
    }

    fn writeU32(*_, v: u32): void! {
        let tmp: [4]u8 = undefined;
        std.mem.writeInt(u32, &tmp, v, .little);
        _.buf.appendSlice(&tmp) catch return RateShieldError.OutOfMemory;
    }

    fn writeU64(*_, v: u64): void! {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(u64, &tmp, v, .little);
        _.buf.appendSlice(&tmp) catch return RateShieldError.OutOfMemory;
    }

    fn writeU128(*_, v: u128): void! {
        let tmp: [16]u8 = undefined;
        std.mem.writeInt(u128, &tmp, v, .little);
        _.buf.appendSlice(&tmp) catch return RateShieldError.OutOfMemory;
    }

    fn writeSlice(*_, s: []const u8): void! {
        if (s.len > 0xffff) return RateShieldError.InvalidArchive;
        _.writeU16(s.len as u16)?;
        if (s.len > 0) {
            _.buf.appendSlice(s) catch return RateShieldError.OutOfMemory;
        }
    }

    fn writeBucket(*_, b: TokenBucket): void! {
        _.writeU64(b.limit_per_minute)?;
        _.writeU64(b.burst_capacity)?;
        _.writeU128(b.tokens_scaled)?;
        _.writeU128(b.debt_scaled)?;
        _.writeU64(b.last_refill_ms)?;
    }
}

struct BinReader {
    data: []const u8,
    pos: usize,

    static fn init(data: []const u8): BinReader {
        return BinReader { data: data, pos: 0 };
    }

    fn readU8(*_): u8! {
        if (_.pos + 1 > _.data.len) return RateShieldError.InvalidArchive;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readU16(*_): u16! {
        if (_.pos + 2 > _.data.len) return RateShieldError.InvalidArchive;
        const v = std.mem.readInt(u16, _.data[_.pos.._.pos + 2][0..2], .little);
        _.pos += 2;
        return v;
    }

    fn readU32(*_): u32! {
        if (_.pos + 4 > _.data.len) return RateShieldError.InvalidArchive;
        const v = std.mem.readInt(u32, _.data[_.pos.._.pos + 4][0..4], .little);
        _.pos += 4;
        return v;
    }

    fn readU64(*_): u64! {
        if (_.pos + 8 > _.data.len) return RateShieldError.InvalidArchive;
        const v = std.mem.readInt(u64, _.data[_.pos.._.pos + 8][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readU128(*_): u128! {
        if (_.pos + 16 > _.data.len) return RateShieldError.InvalidArchive;
        const v = std.mem.readInt(u128, _.data[_.pos.._.pos + 16][0..16], .little);
        _.pos += 16;
        return v;
    }

    fn readSlice(*_): []const u8! {
        const len = (_.readU16()?) as usize;
        if (_.pos + len > _.data.len) return RateShieldError.InvalidArchive;
        const out = _.data[_.pos.._.pos + len];
        _.pos += len;
        return out;
    }

    fn readBucket(*_): TokenBucket! {
        const limit = _.readU64()?;
        const burst = _.readU64()?;
        const tokens = _.readU128()?;
        const debt = _.readU128()?;
        const last = _.readU64()?;
        if (limit == 0 || burst < limit) return RateShieldError.InvalidArchive;
        return TokenBucket {
            limit_per_minute: limit,
            burst_capacity: burst,
            tokens_scaled: tokens,
            debt_scaled: debt,
            last_refill_ms: last,
        };
    }
}

fn circuitStateToU8(st: CircuitState): u8 {
    return switch (st) {
        .Closed => 0,
        .Open => 1,
        .HalfOpen => 2,
    };
}

fn u8ToCircuitState(v: u8): CircuitState! {
    return switch (v) {
        0 => .Closed,
        1 => .Open,
        2 => .HalfOpen,
        else => RateShieldError.InvalidArchive,
    };
}

// ============================================================================
// 6. Archive Header Inspection (Zero-Allocation)
// ============================================================================

pub fn inspectArchiveHeader(archive: []const u8): ArchiveHeader! {
    if (archive.len < RSH_HEADER_SIZE) return RateShieldError.InvalidArchive;
    if (!std.mem.eql(u8, archive[0..4], RSH_MAGIC)) return RateShieldError.InvalidArchive;

    const version = archive[4];
    if (version != RSH_VERSION) return RateShieldError.UnsupportedArchiveVersion;

    const flags = archive[5];
    if ((flags & RSH_FLAG_ZSTD) == 0) return RateShieldError.InvalidArchive;

    const raw_size = std.mem.readInt(u32, archive[8..12], .little);
    const comp_size = std.mem.readInt(u32, archive[12..16], .little);
    const key_count = std.mem.readInt(u16, archive[16..18], .little);
    const tenant_count = std.mem.readInt(u16, archive[18..20], .little);
    const raw_hash = std.mem.readInt(u64, archive[20..28], .little);
    const comp_hash = std.mem.readInt(u64, archive[28..36], .little);

    if (archive.len != RSH_HEADER_SIZE + (comp_size as usize)) {
        return RateShieldError.InvalidArchive;
    }
    const payload = archive[RSH_HEADER_SIZE..];
    if (fnv1a64(payload) != comp_hash) {
        return RateShieldError.ChecksumMismatch;
    }

    return ArchiveHeader {
        version: version,
        flags: flags,
        raw_size: raw_size,
        compressed_size: comp_size,
        key_count: key_count,
        tenant_limit_count: tenant_count,
        raw_fnv1a64: raw_hash,
        comp_fnv1a64: comp_hash,
    };
}

// ============================================================================
// 7. RateShieldHub & KeyPoolRouter — Core Multi-Tenant Shield Engine
// ============================================================================

pub struct RateShieldHub {
    alloc: std.mem.Allocator,
    config: RateShieldConfig,
    keys: ManagedVec<KeyEntry>,
    tenant_limits: ManagedVec<TenantLimitEntry>,
    active_leases: ManagedVec<ActiveLease>,
    retry_budget: RetryBudget,
    stats: ShieldStats,
    next_lease_id: u64,
    rr_cursor: u64,

    pub static fn init(alloc: std.mem.Allocator): RateShieldHub {
        return RateShieldHub {
            alloc: alloc,
            config: RateShieldConfig {},
            keys: ManagedVec<KeyEntry>.init(alloc),
            tenant_limits: ManagedVec<TenantLimitEntry>.init(alloc),
            active_leases: ManagedVec<ActiveLease>.init(alloc),
            retry_budget: RetryBudget.init(0),
            stats: ShieldStats {},
            next_lease_id: 1,
            rr_cursor: 0,
        };
    }

    pub static fn initWithConfig(alloc: std.mem.Allocator, cfg: RateShieldConfig): RateShieldHub! {
        cfg.validate()?;
        return RateShieldHub {
            alloc: alloc,
            config: cfg,
            keys: ManagedVec<KeyEntry>.init(alloc),
            tenant_limits: ManagedVec<TenantLimitEntry>.init(alloc),
            active_leases: ManagedVec<ActiveLease>.init(alloc),
            retry_budget: RetryBudget.init(0),
            stats: ShieldStats {},
            next_lease_id: 1,
            rr_cursor: 0,
        };
    }

    ~init() {
        _.deinit();
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.keys.items.len) {
            _.keys.items[i].deinit(_.alloc);
            i += 1;
        }
        _.keys.deinit();

        let j: usize = 0;
        while (j < _.tenant_limits.items.len) {
            _.tenant_limits.items[j].deinit(_.alloc);
            j += 1;
        }
        _.tenant_limits.deinit();

        _.active_leases.deinit();
    }

    // ------------------------------------------------------------------------
    // Key Pool & Tenant Limit Registration / Management
    // ------------------------------------------------------------------------

    fn findKeyIndex(key_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.keys.items.len) {
            if (std.mem.eql(u8, _.keys.items[i].key_id, key_id)) return i;
            i += 1;
        }
        return null;
    }

    fn findTenantLimitIndex(tenant_id: []const u8, provider: []const u8): usize? {
        let i: usize = 0;
        while (i < _.tenant_limits.items.len) {
            const tl = _.tenant_limits.items[i];
            if (std.mem.eql(u8, tl.tenant_id, tenant_id) && std.mem.eql(u8, tl.provider, provider)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn findLeaseIndex(lease_id: u64): usize? {
        let i: usize = 0;
        while (i < _.active_leases.items.len) {
            if (_.active_leases.items[i].lease_id == lease_id) return i;
            i += 1;
        }
        return null;
    }

    pub fn registerKey(*_, cfg: KeyPoolConfig, now_ms: u64): void! {
        cfg.validate()?;
        if (_.findKeyIndex(cfg.key_id) != null) return RateShieldError.DuplicateKeyId;

        const id_dup = dupSlice(_.alloc, cfg.key_id)?;
        errdefer freeSlice(_.alloc, id_dup);

        const prov_dup = dupSlice(_.alloc, cfg.provider)?;
        errdefer freeSlice(_.alloc, prov_dup);

        const owner_dup = dupSlice(_.alloc, cfg.owner_tenant_id)?;
        errdefer freeSlice(_.alloc, owner_dup);

        let entry = KeyEntry {
            key_id: id_dup,
            provider: prov_dup,
            owner_tenant_id: owner_dup,
            weight: cfg.weight,
            default_cooldown_ms: cfg.default_cooldown_ms,
            enabled: cfg.enabled,
            cooldown_until_ms: 0,
            last_used_ms: 0,
            limiter: DualRateLimiter.init(
                cfg.rpm_limit,
                cfg.effectiveRpmBurst(),
                cfg.tpm_limit,
                cfg.effectiveTpmBurst(),
                now_ms,
            ),
            aimd: AimdController.init(cfg.initial_concurrency, cfg.min_concurrency, cfg.max_concurrency),
            circuit: ProviderCircuitBreaker.init(),
            stats: KeyStats {},
        };

        _.keys.push(entry) catch {
            entry.deinit(_.alloc);
            return RateShieldError.OutOfMemory;
        };
    }

    pub fn setKeyEnabled(*_, key_id: []const u8, enabled: bool): void! {
        const idx = _.findKeyIndex(key_id) orelse return RateShieldError.KeyNotFound;
        _.keys.items[idx].enabled = enabled;
    }

    pub fn setKeyWeight(*_, key_id: []const u8, weight: u32): void! {
        if (weight == 0) return RateShieldError.InvalidConfig;
        const idx = _.findKeyIndex(key_id) orelse return RateShieldError.KeyNotFound;
        _.keys.items[idx].weight = weight;
    }

    pub fn clearKeyCooldown(*_, key_id: []const u8): void! {
        const idx = _.findKeyIndex(key_id) orelse return RateShieldError.KeyNotFound;
        _.keys.items[idx].cooldown_until_ms = 0;
        _.keys.items[idx].circuit.forceClose();
    }

    pub fn registerTenantLimit(*_, cfg: TenantLimitConfig, now_ms: u64): void! {
        cfg.validate()?;
        if (idx := _.findTenantLimitIndex(cfg.tenant_id, cfg.provider)) {
            _.tenant_limits.items[idx].allow_shared_fallback = cfg.allow_shared_fallback;
            _.tenant_limits.items[idx].limiter = DualRateLimiter.init(
                cfg.rpm_limit,
                cfg.effectiveRpmBurst(),
                cfg.tpm_limit,
                cfg.effectiveTpmBurst(),
                now_ms,
            );
            return;
        }

        const tid_dup = dupSlice(_.alloc, cfg.tenant_id)?;
        errdefer freeSlice(_.alloc, tid_dup);

        const prov_dup = dupSlice(_.alloc, cfg.provider)?;
        errdefer freeSlice(_.alloc, prov_dup);

        let entry = TenantLimitEntry {
            tenant_id: tid_dup,
            provider: prov_dup,
            allow_shared_fallback: cfg.allow_shared_fallback,
            limiter: DualRateLimiter.init(
                cfg.rpm_limit,
                cfg.effectiveRpmBurst(),
                cfg.tpm_limit,
                cfg.effectiveTpmBurst(),
                now_ms,
            ),
        };

        _.tenant_limits.push(entry) catch {
            entry.deinit(_.alloc);
            return RateShieldError.OutOfMemory;
        };
    }

    pub fn keyCount(): usize {
        return _.keys.items.len;
    }

    pub fn tenantLimitCount(): usize {
        return _.tenant_limits.items.len;
    }

    pub fn activeLeaseCount(): usize {
        return _.active_leases.items.len;
    }

    pub fn getStats(): ShieldStats {
        return _.stats;
    }

    pub fn getConfig(): RateShieldConfig {
        return _.config;
    }

    pub fn getKeySnapshot(*_, key_id: []const u8, now_ms: u64): KeySnapshot! {
        const idx = _.findKeyIndex(key_id) orelse return RateShieldError.KeyNotFound;
        return _.keys.items[idx].snapshot(now_ms);
    }

    pub fn getTenantLimitSnapshot(*_, tenant_id: []const u8, provider: []const u8, now_ms: u64): TenantLimitSnapshot! {
        const idx = _.findTenantLimitIndex(tenant_id, provider) orelse return RateShieldError.TenantNotFound;
        return _.tenant_limits.items[idx].snapshot(now_ms);
    }

    pub fn retryRatioBps(*_, now_ms: u64): u32 {
        return _.retry_budget.currentRetryRatioBps(now_ms, _.config.retry_budget);
    }

    // ------------------------------------------------------------------------
    // Weighted Key Pool Selection & Anti-429 Routing
    // ------------------------------------------------------------------------

    fn scoreKeyCandidate(*_, idx: usize, now_ms: u64): u64 {
        let k = &_.keys.items[idx];
        const headroom_bps: u64 = k.limiter.combinedHeadroomBps(now_ms) as u64;
        const free_conc_bps: u64 = k.aimd.freeRatioBps() as u64;
        // Effective capacity factor: average of rate headroom and concurrency headroom (min 1)
        const capacity_bps: u64 = (headroom_bps + free_conc_bps) / 2;
        const effective_cap: u64 = if (capacity_bps == 0) 1 else capacity_bps;
        return (k.weight as u64) * effective_cap;
    }

    fn selectBestKeyInTier(
        *_,
        req: AcquireRequest,
        want_byok: bool,
    ): RouteDiagnostic {
        let diag = RouteDiagnostic {};
        let min_wait: u64 = 0xffff_ffff_ffff_ffff;

        let i: usize = 0;
        while (i < _.keys.items.len) {
            let k = &_.keys.items[i];
            if (!std.mem.eql(u8, k.provider, req.provider)) {
                i += 1;
                continue;
            }
            if (want_byok) {
                if (k.owner_tenant_id.len == 0 || !std.mem.eql(u8, k.owner_tenant_id, req.tenant_id)) {
                    i += 1;
                    continue;
                }
            } else {
                if (k.owner_tenant_id.len != 0) {
                    i += 1;
                    continue;
                }
            }

            if (!k.enabled) {
                i += 1;
                continue;
            }
            if (req.exclude_key_id.len > 0 && std.mem.eql(u8, k.key_id, req.exclude_key_id)) {
                i += 1;
                continue;
            }

            if (k.isInCooldown(req.now_ms)) {
                diag.last_deny_reason = .KeyCooldown;
                const w = k.cooldown_until_ms - req.now_ms;
                if (w < min_wait) min_wait = w;
                i += 1;
                continue;
            }

            if (!k.circuit.canAllow(req.now_ms, _.config.circuit)) {
                diag.last_deny_reason = .CircuitOpen;
                if (k.circuit.open_until_ms > req.now_ms) {
                    const w = k.circuit.open_until_ms - req.now_ms;
                    if (w < min_wait) min_wait = w;
                }
                i += 1;
                continue;
            }

            if (!k.aimd.canAcquire()) {
                diag.last_deny_reason = .ConcurrencyFull;
                i += 1;
                continue;
            }

            const lim_deny = k.limiter.checkAvailable(req.estimated_tokens, req.now_ms);
            if (lim_deny != .None) {
                diag.last_deny_reason = lim_deny;
                const w = k.limiter.retryAfterMs(req.estimated_tokens, req.now_ms);
                if (w < min_wait) min_wait = w;
                i += 1;
                continue;
            }

            // Eligible candidate!
            diag.eligible_key_count += 1;
            const score = _.scoreKeyCandidate(i, req.now_ms);
            if (best_idx := diag.best_key_index) {
                if (score > diag.best_score) {
                    diag.best_key_index = i;
                    diag.best_score = score;
                } else if (score == diag.best_score) {
                    // Deterministic LRU / round-robin tie-breaker
                    if (k.last_used_ms < _.keys.items[best_idx].last_used_ms) {
                        diag.best_key_index = i;
                    }
                }
            } else {
                diag.best_key_index = i;
                diag.best_score = score;
            }
            i += 1;
        }

        if (min_wait != 0xffff_ffff_ffff_ffff) {
            diag.suggested_wait_ms = min_wait;
        }
        return diag;
    }

    /// Diagnoses the best candidate key without mutating buckets or allocating a lease.
    pub fn previewRoute(*_, req: AcquireRequest): RouteDiagnostic {
        let allow_shared = req.allow_shared_fallback;
        if (tl_idx := _.findTenantLimitIndex(req.tenant_id, req.provider)) {
            if (!_.tenant_limits.items[tl_idx].allow_shared_fallback) {
                allow_shared = false;
            }
        }

        if (req.prefer_byok) {
            const byok_diag = _.selectBestKeyInTier(req, true);
            if (byok_diag.best_key_index != null) return byok_diag;
            if (!allow_shared) {
                if (byok_diag.last_deny_reason == .None) {
                    let out = byok_diag;
                    out.last_deny_reason = .NoKeyConfigured;
                    return out;
                }
                return byok_diag;
            }
            const shared_diag = _.selectBestKeyInTier(req, false);
            if (shared_diag.best_key_index != null) return shared_diag;
            return if (shared_diag.last_deny_reason != .None) shared_diag else byok_diag;
        }

        if (allow_shared) {
            const shared_diag = _.selectBestKeyInTier(req, false);
            if (shared_diag.best_key_index != null) return shared_diag;
        }
        return _.selectBestKeyInTier(req, true);
    }

    /// Acquires a dual-dimension (RPM + TPM) & AIMD concurrency lease for an upstream LLM call.
    /// Enforces retry budget, per-(tenant, provider) limits, BYOK isolation, key cooldowns,
    /// circuit breakers, and weighted healthy-key selection.
    pub fn acquire(*_, req: AcquireRequest): AcquireGrant! {
        if (req.tenant_id.len == 0) return RateShieldError.EmptyTenantId;
        if (req.provider.len == 0) return RateShieldError.EmptyProvider;

        _.stats.total_acquire_attempts += 1;

        // 1. Retry storm protection
        if (req.is_retry) {
            _.stats.total_retry_attempts += 1;
            if (!_.retry_budget.canRetry(req.now_ms, _.config.retry_budget)) {
                _.stats.total_retry_denied += 1;
                _.stats.total_acquire_denied += 1;
                return RateShieldError.RetryBudgetExhausted;
            }
        }

        // 2. Tenant-level (tenant_id, provider) dual-dimension limit pre-check
        const tl_idx = _.findTenantLimitIndex(req.tenant_id, req.provider);
        let allow_shared = req.allow_shared_fallback;
        if (idx := tl_idx) {
            let tl = &_.tenant_limits.items[idx];
            if (!tl.allow_shared_fallback) allow_shared = false;
            const tl_deny = tl.limiter.checkAvailable(req.estimated_tokens, req.now_ms);
            if (tl_deny == .KeyRpmLimited) {
                _.stats.total_acquire_denied += 1;
                return RateShieldError.RateLimitExceeded;
            }
            if (tl_deny == .KeyTpmLimited) {
                _.stats.total_acquire_denied += 1;
                return RateShieldError.TokenLimitExceeded;
            }
        }

        // 3. Select best healthy key (BYOK first if preferred, then shared fallback)
        let selected_idx: usize? = null;
        let last_deny: DenyReason = .NoKeyConfigured;

        if (req.prefer_byok) {
            const byok_diag = _.selectBestKeyInTier(req, true);
            if (b_idx := byok_diag.best_key_index) {
                selected_idx = b_idx;
            } else {
                if (byok_diag.last_deny_reason != .None) last_deny = byok_diag.last_deny_reason;
                if (allow_shared) {
                    const shared_diag = _.selectBestKeyInTier(req, false);
                    if (s_idx := shared_diag.best_key_index) {
                        selected_idx = s_idx;
                    } else if (shared_diag.last_deny_reason != .None) {
                        last_deny = shared_diag.last_deny_reason;
                    }
                }
            }
        } else {
            if (allow_shared) {
                const shared_diag = _.selectBestKeyInTier(req, false);
                if (s_idx := shared_diag.best_key_index) {
                    selected_idx = s_idx;
                } else if (shared_diag.last_deny_reason != .None) {
                    last_deny = shared_diag.last_deny_reason;
                }
            }
            if (selected_idx == null) {
                const byok_diag = _.selectBestKeyInTier(req, true);
                if (b_idx := byok_diag.best_key_index) {
                    selected_idx = b_idx;
                } else if (byok_diag.last_deny_reason != .None) {
                    last_deny = byok_diag.last_deny_reason;
                }
            }
        }

        const key_idx = selected_idx orelse {
            _.stats.total_acquire_denied += 1;
            return switch (last_deny) {
                .KeyRpmLimited => RateShieldError.RateLimitExceeded,
                .KeyTpmLimited => RateShieldError.TokenLimitExceeded,
                .ConcurrencyFull => RateShieldError.ConcurrencyLimitExceeded,
                .CircuitOpen => RateShieldError.CircuitOpen,
                else => RateShieldError.NoHealthyKeyAvailable,
            };
        };

        // 4. Commit reservations atomically
        const lease_id = _.next_lease_id;
        _.active_leases.push(ActiveLease {
            lease_id: lease_id,
            key_index: key_idx,
            tenant_limit_index: tl_idx,
            estimated_tokens: req.estimated_tokens,
            acquired_at_ms: req.now_ms,
        }) catch return RateShieldError.OutOfMemory;

        _.next_lease_id += 1;
        _.rr_cursor += 1;

        if (idx := tl_idx) {
            * = _.tenant_limits.items[idx].limiter.tryAcquire(req.estimated_tokens, req.now_ms);
        }

        let k = &_.keys.items[key_idx];
        * = k.limiter.tryAcquire(req.estimated_tokens, req.now_ms);
        * = k.circuit.onAcquire(req.now_ms, _.config.circuit);
        k.aimd.onAcquire();
        k.last_used_ms = req.now_ms + _.rr_cursor;
        k.stats.total_acquired += 1;
        k.stats.total_tokens_estimated += req.estimated_tokens;

        _.retry_budget.recordRequest(req.is_retry, req.now_ms, _.config.retry_budget);
        _.stats.total_acquire_granted += 1;
        if (req.exclude_key_id.len > 0 && !std.mem.eql(u8, req.exclude_key_id, k.key_id)) {
            _.stats.total_failover_switches += 1;
        }

        return AcquireGrant {
            lease_id: lease_id,
            key_index: key_idx,
            key_id: k.key_id,
            provider: k.provider,
            key_tier: k.tier(),
            estimated_tokens: req.estimated_tokens,
            effective_concurrency_limit: k.aimd.limit,
            in_flight_after: k.aimd.in_flight,
            remaining_rpm_approx: k.limiter.rpm.availableTokens(req.now_ms),
            remaining_tpm_approx: k.limiter.tpm.availableTokens(req.now_ms),
        };
    }

    /// Settles an active lease after upstream response (or transport error).
    /// Performs exact TPM refund/extra-deduction, calibrates local buckets from response
    /// headers, updates AIMD concurrency, drives the 3-state circuit breaker, and applies
    /// 429/503/529 cooldowns.
    pub fn reconcile(
        *_,
        lease_id: u64,
        actual_tokens: u64,
        http_status: u16,
        latency_ms: u64,
        headers: RateLimitHeaders,
        now_ms: u64,
    ): ReconcileReport! {
        const l_idx = _.findLeaseIndex(lease_id) orelse return RateShieldError.LeaseNotFound;
        const lease = _.active_leases.swapRemove(l_idx) orelse return RateShieldError.LeaseNotFound;

        if (lease.key_index >= _.keys.items.len) return RateShieldError.KeyNotFound;
        let k = &_.keys.items[lease.key_index];

        // 1. Exact token accounting (refund over-estimate or deduct extra overage)
        let refunded: u64 = 0;
        let extra_deducted: u64 = 0;
        if (actual_tokens < lease.estimated_tokens) {
            refunded = lease.estimated_tokens - actual_tokens;
            k.limiter.tpm.refund(refunded, now_ms);
            if (tl_idx := lease.tenant_limit_index) {
                if (tl_idx < _.tenant_limits.items.len) {
                    _.tenant_limits.items[tl_idx].limiter.tpm.refund(refunded, now_ms);
                }
            }
        } else if (actual_tokens > lease.estimated_tokens) {
            extra_deducted = actual_tokens - lease.estimated_tokens;
            k.limiter.tpm.deductExtra(extra_deducted, now_ms);
            if (tl_idx := lease.tenant_limit_index) {
                if (tl_idx < _.tenant_limits.items.len) {
                    _.tenant_limits.items[tl_idx].limiter.tpm.deductExtra(extra_deducted, now_ms);
                }
            }
        }

        k.stats.total_tokens_actual += actual_tokens;
        k.stats.total_tokens_refunded += refunded;
        k.stats.total_tokens_extra_deducted += extra_deducted;
        _.stats.total_tokens_refunded += refunded;
        _.stats.total_tokens_extra_deducted += extra_deducted;

        // 2. Calibrate local token buckets from upstream x-ratelimit-remaining-* headers
        let calibrated = false;
        if (rem_req := headers.remaining_requests) {
            k.limiter.rpm.calibrateFromRemaining(rem_req, now_ms);
            calibrated = true;
        }
        if (rem_tok := headers.remaining_tokens) {
            k.limiter.tpm.calibrateFromRemaining(rem_tok, now_ms);
            calibrated = true;
        }

        // 3. Drive AIMD, Circuit Breaker, and Cooldown based on HTTP status
        let cooldown_applied: u64 = 0;
        if (http_status >= 200 && http_status < 300) {
            k.stats.total_succeeded += 1;
            k.aimd.onReleaseSuccess(latency_ms, _.config.aimd);
            k.circuit.recordSuccess(_.config.circuit);
        } else if (http_status == 429 || http_status == 503 || http_status == 529) {
            if (http_status == 429 || http_status == 529) {
                k.stats.total_429 += 1;
                _.stats.total_429_events += 1;
            } else {
                k.stats.total_5xx += 1;
                _.stats.total_5xx_events += 1;
            }
            cooldown_applied = headers.suggestedCooldownMs(k.default_cooldown_ms);
            const until = now_ms + cooldown_applied;
            if (until > k.cooldown_until_ms) {
                k.cooldown_until_ms = until;
            }
            k.stats.total_cooldowns += 1;
            k.aimd.onReleaseCongestion(_.config.aimd);
            const tripped = k.circuit.recordFailure(http_status, now_ms, _.config.circuit);
            if (tripped) _.stats.total_circuit_trips += 1;
        } else if (http_status >= 500 || http_status == 0) {
            k.stats.total_5xx += 1;
            _.stats.total_5xx_events += 1;
            k.aimd.onReleaseCongestion(_.config.aimd);
            const tripped = k.circuit.recordFailure(http_status, now_ms, _.config.circuit);
            if (tripped) _.stats.total_circuit_trips += 1;
        } else {
            // Client 4xx (non-429): release concurrency slot without penalizing upstream health
            k.aimd.onReleaseNeutral();
            k.circuit.recordNeutral();
        }

        _.stats.total_reconciled += 1;

        return ReconcileReport {
            lease_id: lease_id,
            estimated_tokens: lease.estimated_tokens,
            actual_tokens: actual_tokens,
            tokens_refunded: refunded,
            tokens_extra_deducted: extra_deducted,
            http_status: http_status,
            cooldown_applied_ms: cooldown_applied,
            new_concurrency_limit: k.aimd.limit,
            circuit_state: k.circuit.effectiveState(now_ms),
            headers_calibrated: calibrated,
        };
    }

    /// Convenience wrapper that parses raw HTTP header pairs and settles the lease.
    pub fn reconcileWithRawHeaders(
        *_,
        lease_id: u64,
        actual_tokens: u64,
        http_status: u16,
        latency_ms: u64,
        raw_headers: []const HeaderPair,
        now_ms: u64,
    ): ReconcileReport! {
        const parsed = parseRateLimitHeaders(raw_headers);
        return _.reconcile(lease_id, actual_tokens, http_status, latency_ms, parsed, now_ms);
    }

    /// Computes recommended retry backoff for a tenant/provider attempt, respecting any
    /// server-supplied `Retry-After` / reset hint as a lower bound.
    pub fn computeRetryDelayMs(
        attempt: u32,
        headers: RateLimitHeaders,
        jitter_seed: u64,
    ): u64 {
        const exp_ms = computeBackoffMs(
            attempt,
            _.config.retry_budget.base_backoff_ms,
            _.config.retry_budget.max_backoff_ms,
            jitter_seed,
        );
        const hint = if (headers.hasAny()) headers.suggestedCooldownMs(0) else 0;
        return if (hint > exp_ms) hint else exp_ms;
    }

    // ------------------------------------------------------------------------
    // RFC 8878 Zstd ("RSH1") Full-State Archive & Restore
    // ------------------------------------------------------------------------

    pub fn exportArchive(out_alloc: std.mem.Allocator): []u8! {
        if (_.keys.items.len > 0xffff || _.tenant_limits.items.len > 0xffff) {
            return RateShieldError.InvalidArchive;
        }

        let w = BinWriter.init(_.alloc);
        defer w.deinit();

        // 1. Hub configuration
        w.writeU32(_.config.circuit.failure_threshold)?;
        w.writeU32(_.config.circuit.consecutive_429_threshold)?;
        w.writeU64(_.config.circuit.open_duration_ms)?;
        w.writeU32(_.config.circuit.half_open_max_probes)?;
        w.writeU32(_.config.circuit.half_open_success_threshold)?;

        w.writeU32(_.config.aimd.additive_increase_step)?;
        w.writeU32(_.config.aimd.successes_per_increase)?;
        w.writeU32(_.config.aimd.multiplicative_decrease_bps)?;
        w.writeU64(_.config.aimd.high_latency_threshold_ms)?;
        w.writeU32(_.config.aimd.latency_decrease_bps)?;

        w.writeU64(_.config.retry_budget.window_ms)?;
        w.writeU32(_.config.retry_budget.max_retry_ratio_bps)?;
        w.writeU32(_.config.retry_budget.min_free_retries_per_window)?;
        w.writeU64(_.config.retry_budget.base_backoff_ms)?;
        w.writeU64(_.config.retry_budget.max_backoff_ms)?;

        // 2. Global counters & retry budget state
        w.writeU64(_.next_lease_id)?;
        w.writeU64(_.rr_cursor)?;
        w.writeU64(_.retry_budget.window_start_ms)?;
        w.writeU64(_.retry_budget.prev_total)?;
        w.writeU64(_.retry_budget.prev_retries)?;
        w.writeU64(_.retry_budget.curr_total)?;
        w.writeU64(_.retry_budget.curr_retries)?;

        w.writeU64(_.stats.total_acquire_attempts)?;
        w.writeU64(_.stats.total_acquire_granted)?;
        w.writeU64(_.stats.total_acquire_denied)?;
        w.writeU64(_.stats.total_retry_attempts)?;
        w.writeU64(_.stats.total_retry_denied)?;
        w.writeU64(_.stats.total_reconciled)?;
        w.writeU64(_.stats.total_429_events)?;
        w.writeU64(_.stats.total_5xx_events)?;
        w.writeU64(_.stats.total_failover_switches)?;
        w.writeU64(_.stats.total_circuit_trips)?;
        w.writeU64(_.stats.total_tokens_refunded)?;
        w.writeU64(_.stats.total_tokens_extra_deducted)?;

        // 3. Key pool entries
        const key_count = _.keys.items.len as u16;
        w.writeU16(key_count)?;
        let ki: usize = 0;
        while (ki < _.keys.items.len) {
            const k = _.keys.items[ki];
            w.writeSlice(k.key_id)?;
            w.writeSlice(k.provider)?;
            w.writeSlice(k.owner_tenant_id)?;
            w.writeU32(k.weight)?;
            w.writeU64(k.default_cooldown_ms)?;
            w.writeU8(if (k.enabled) 1 else 0)?;
            w.writeU64(k.cooldown_until_ms)?;
            w.writeU64(k.last_used_ms)?;

            w.writeBucket(k.limiter.rpm)?;
            w.writeBucket(k.limiter.tpm)?;

            w.writeU32(k.aimd.limit)?;
            w.writeU32(k.aimd.min_limit)?;
            w.writeU32(k.aimd.max_limit)?;
            w.writeU32(k.aimd.success_streak)?;

            w.writeU8(circuitStateToU8(k.circuit.state))?;
            w.writeU32(k.circuit.consecutive_failures)?;
            w.writeU32(k.circuit.consecutive_429s)?;
            w.writeU64(k.circuit.open_until_ms)?;
            w.writeU32(k.circuit.half_open_successes)?;
            w.writeU64(k.circuit.trip_count)?;

            w.writeU64(k.stats.total_acquired)?;
            w.writeU64(k.stats.total_succeeded)?;
            w.writeU64(k.stats.total_429)?;
            w.writeU64(k.stats.total_5xx)?;
            w.writeU64(k.stats.total_tokens_estimated)?;
            w.writeU64(k.stats.total_tokens_actual)?;
            w.writeU64(k.stats.total_tokens_refunded)?;
            w.writeU64(k.stats.total_tokens_extra_deducted)?;
            w.writeU64(k.stats.total_cooldowns)?;
            ki += 1;
        }

        // 4. Tenant limit entries
        const tenant_count = _.tenant_limits.items.len as u16;
        w.writeU16(tenant_count)?;
        let ti: usize = 0;
        while (ti < _.tenant_limits.items.len) {
            const tl = _.tenant_limits.items[ti];
            w.writeSlice(tl.tenant_id)?;
            w.writeSlice(tl.provider)?;
            w.writeU8(if (tl.allow_shared_fallback) 1 else 0)?;
            w.writeBucket(tl.limiter.rpm)?;
            w.writeBucket(tl.limiter.tpm)?;
            ti += 1;
        }

        const raw = w.buf.items;
        if (raw.len > _.config.max_archive_bytes || raw.len > 0xffff_ffff) {
            return RateShieldError.InvalidArchive;
        }

        const raw_hash = fnv1a64(raw);
        const compressed = zstdCompressWithLevel(_.alloc, raw, _.config.zstd_level, true) catch {
            return RateShieldError.CompressionFailed;
        };
        defer {
            unsafe {
                _.alloc.free(compressed);
            }
        }

        if (compressed.len > 0xffff_ffff) return RateShieldError.CompressionFailed;
        const comp_hash = fnv1a64(compressed);

        let frame = unsafe { out_alloc.alloc(u8, RSH_HEADER_SIZE + compressed.len) } catch {
            return RateShieldError.OutOfMemory;
        };
        @memcpy(frame[0..4], RSH_MAGIC);
        frame[4] = RSH_VERSION;
        frame[5] = RSH_FLAG_ZSTD;
        frame[6] = 0;
        frame[7] = 0;
        std.mem.writeInt(u32, frame[8..12], raw.len as u32, .little);
        std.mem.writeInt(u32, frame[12..16], compressed.len as u32, .little);
        std.mem.writeInt(u16, frame[16..18], key_count, .little);
        std.mem.writeInt(u16, frame[18..20], tenant_count, .little);
        std.mem.writeInt(u64, frame[20..28], raw_hash, .little);
        std.mem.writeInt(u64, frame[28..36], comp_hash, .little);
        @memcpy(frame[RSH_HEADER_SIZE..], compressed);

        return frame;
    }

    pub fn importArchive(*_, archive: []const u8): RestoreReport! {
        const hdr = inspectArchiveHeader(archive)?;
        if ((hdr.raw_size as usize) > _.config.max_archive_bytes) {
            return RateShieldError.InvalidArchive;
        }

        const raw = zstdDecompress(_.alloc, archive[RSH_HEADER_SIZE..], _.config.max_archive_bytes) catch {
            return RateShieldError.DecompressionFailed;
        };
        defer {
            unsafe {
                _.alloc.free(raw);
            }
        }

        if (raw.len != (hdr.raw_size as usize)) return RateShieldError.InvalidArchive;
        if (fnv1a64(raw) != hdr.raw_fnv1a64) return RateShieldError.ChecksumMismatch;

        let rd = BinReader.init(raw);

        // 1. Config
        let new_cfg = _.config;
        new_cfg.circuit.failure_threshold = rd.readU32()?;
        new_cfg.circuit.consecutive_429_threshold = rd.readU32()?;
        new_cfg.circuit.open_duration_ms = rd.readU64()?;
        new_cfg.circuit.half_open_max_probes = rd.readU32()?;
        new_cfg.circuit.half_open_success_threshold = rd.readU32()?;

        new_cfg.aimd.additive_increase_step = rd.readU32()?;
        new_cfg.aimd.successes_per_increase = rd.readU32()?;
        new_cfg.aimd.multiplicative_decrease_bps = rd.readU32()?;
        new_cfg.aimd.high_latency_threshold_ms = rd.readU64()?;
        new_cfg.aimd.latency_decrease_bps = rd.readU32()?;

        new_cfg.retry_budget.window_ms = rd.readU64()?;
        new_cfg.retry_budget.max_retry_ratio_bps = rd.readU32()?;
        new_cfg.retry_budget.min_free_retries_per_window = rd.readU32()?;
        new_cfg.retry_budget.base_backoff_ms = rd.readU64()?;
        new_cfg.retry_budget.max_backoff_ms = rd.readU64()?;
        new_cfg.validate()?;

        // 2. Global counters & retry budget
        const next_lease_id = rd.readU64()?;
        const rr_cursor = rd.readU64()?;
        let new_rb = RetryBudget {};
        new_rb.window_start_ms = rd.readU64()?;
        new_rb.prev_total = rd.readU64()?;
        new_rb.prev_retries = rd.readU64()?;
        new_rb.curr_total = rd.readU64()?;
        new_rb.curr_retries = rd.readU64()?;

        let new_stats = ShieldStats {};
        new_stats.total_acquire_attempts = rd.readU64()?;
        new_stats.total_acquire_granted = rd.readU64()?;
        new_stats.total_acquire_denied = rd.readU64()?;
        new_stats.total_retry_attempts = rd.readU64()?;
        new_stats.total_retry_denied = rd.readU64()?;
        new_stats.total_reconciled = rd.readU64()?;
        new_stats.total_429_events = rd.readU64()?;
        new_stats.total_5xx_events = rd.readU64()?;
        new_stats.total_failover_switches = rd.readU64()?;
        new_stats.total_circuit_trips = rd.readU64()?;
        new_stats.total_tokens_refunded = rd.readU64()?;
        new_stats.total_tokens_extra_deducted = rd.readU64()?;

        // 3. Stage key entries with full errdefer rollback
        const key_count = (rd.readU16()?) as usize;
        if (key_count != (hdr.key_count as usize)) return RateShieldError.InvalidArchive;

        let staged_keys = ManagedVec<KeyEntry>.init(_.alloc);
        errdefer {
            let k: usize = 0;
            while (k < staged_keys.items.len) {
                staged_keys.items[k].deinit(_.alloc);
                k += 1;
            }
            staged_keys.deinit();
        }

        let ki: usize = 0;
        while (ki < key_count) {
            const key_id = rd.readSlice()?;
            const provider = rd.readSlice()?;
            const owner = rd.readSlice()?;
            if (key_id.len == 0 || provider.len == 0) return RateShieldError.InvalidArchive;

            const weight = rd.readU32()?;
            const default_cd = rd.readU64()?;
            const enabled_byte = rd.readU8()?;
            const cd_until = rd.readU64()?;
            const last_used = rd.readU64()?;

            const rpm_b = rd.readBucket()?;
            const tpm_b = rd.readBucket()?;

            const aimd_limit = rd.readU32()?;
            const aimd_min = rd.readU32()?;
            const aimd_max = rd.readU32()?;
            const aimd_streak = rd.readU32()?;
            if (weight == 0 || aimd_min == 0 || aimd_max < aimd_min || aimd_limit < aimd_min || aimd_limit > aimd_max) {
                return RateShieldError.InvalidArchive;
            }

            const cb_state = u8ToCircuitState(rd.readU8()?)?;
            const cb_fail = rd.readU32()?;
            const cb_429 = rd.readU32()?;
            const cb_open_until = rd.readU64()?;
            const cb_ho_succ = rd.readU32()?;
            const cb_trips = rd.readU64()?;

            let kstats = KeyStats {};
            kstats.total_acquired = rd.readU64()?;
            kstats.total_succeeded = rd.readU64()?;
            kstats.total_429 = rd.readU64()?;
            kstats.total_5xx = rd.readU64()?;
            kstats.total_tokens_estimated = rd.readU64()?;
            kstats.total_tokens_actual = rd.readU64()?;
            kstats.total_tokens_refunded = rd.readU64()?;
            kstats.total_tokens_extra_deducted = rd.readU64()?;
            kstats.total_cooldowns = rd.readU64()?;

            const id_dup = dupSlice(_.alloc, key_id)?;
            errdefer freeSlice(_.alloc, id_dup);
            const prov_dup = dupSlice(_.alloc, provider)?;
            errdefer freeSlice(_.alloc, prov_dup);
            const owner_dup = dupSlice(_.alloc, owner)?;
            errdefer freeSlice(_.alloc, owner_dup);

            let entry = KeyEntry {
                key_id: id_dup,
                provider: prov_dup,
                owner_tenant_id: owner_dup,
                weight: weight,
                default_cooldown_ms: default_cd,
                enabled: enabled_byte != 0,
                cooldown_until_ms: cd_until,
                last_used_ms: last_used,
                limiter: DualRateLimiter { rpm: rpm_b, tpm: tpm_b },
                aimd: AimdController {
                    limit: aimd_limit,
                    min_limit: aimd_min,
                    max_limit: aimd_max,
                    in_flight: 0,
                    success_streak: aimd_streak,
                },
                circuit: ProviderCircuitBreaker {
                    state: cb_state,
                    consecutive_failures: cb_fail,
                    consecutive_429s: cb_429,
                    open_until_ms: cb_open_until,
                    half_open_in_flight: 0,
                    half_open_successes: cb_ho_succ,
                    trip_count: cb_trips,
                },
                stats: kstats,
            };

            staged_keys.push(entry) catch {
                entry.deinit(_.alloc);
                return RateShieldError.OutOfMemory;
            };
            ki += 1;
        }

        // 4. Stage tenant limit entries with full errdefer rollback
        const tenant_count = (rd.readU16()?) as usize;
        if (tenant_count != (hdr.tenant_limit_count as usize)) return RateShieldError.InvalidArchive;

        let staged_tenants = ManagedVec<TenantLimitEntry>.init(_.alloc);
        errdefer {
            let t: usize = 0;
            while (t < staged_tenants.items.len) {
                staged_tenants.items[t].deinit(_.alloc);
                t += 1;
            }
            staged_tenants.deinit();
        }

        let ti: usize = 0;
        while (ti < tenant_count) {
            const tid = rd.readSlice()?;
            const prov = rd.readSlice()?;
            if (tid.len == 0 || prov.len == 0) return RateShieldError.InvalidArchive;
            const allow_fb = rd.readU8()? != 0;
            const rpm_b = rd.readBucket()?;
            const tpm_b = rd.readBucket()?;

            const tid_dup = dupSlice(_.alloc, tid)?;
            errdefer freeSlice(_.alloc, tid_dup);
            const prov_dup = dupSlice(_.alloc, prov)?;
            errdefer freeSlice(_.alloc, prov_dup);

            let tl = TenantLimitEntry {
                tenant_id: tid_dup,
                provider: prov_dup,
                allow_shared_fallback: allow_fb,
                limiter: DualRateLimiter { rpm: rpm_b, tpm: tpm_b },
            };

            staged_tenants.push(tl) catch {
                tl.deinit(_.alloc);
                return RateShieldError.OutOfMemory;
            };
            ti += 1;
        }

        if (rd.pos != raw.len) return RateShieldError.InvalidArchive;

        // 5. Atomic state swap (discard previous in-flight leases and replace tables)
        _.deinit();
        _.config = new_cfg;
        _.keys = staged_keys;
        staged_keys = ManagedVec<KeyEntry>.init(_.alloc);
        _.tenant_limits = staged_tenants;
        staged_tenants = ManagedVec<TenantLimitEntry>.init(_.alloc);
        _.active_leases = ManagedVec<ActiveLease>.init(_.alloc);
        _.retry_budget = new_rb;
        _.stats = new_stats;
        _.next_lease_id = if (next_lease_id == 0) 1 else next_lease_id;
        _.rr_cursor = rr_cursor;

        return RestoreReport {
            keys_restored: key_count,
            tenant_limits_restored: tenant_count,
            total_acquire_granted_restored: new_stats.total_acquire_granted,
            total_429_events_restored: new_stats.total_429_events,
            raw_size: raw.len,
            compressed_size: hdr.compressed_size as usize,
            compression_ratio_bps: hdr.compressionRatioBps(),
        };
    }
}

/// Ergonomic router facade over `RateShieldHub` for callers integrating directly into
/// outbound LLM proxy middleware (`@agent/egressRelay`).
pub struct KeyPoolRouter {
    pub hub: RateShieldHub,

    pub static fn init(alloc: std.mem.Allocator): KeyPoolRouter {
        return KeyPoolRouter {
            hub: RateShieldHub.init(alloc),
        };
    }

    pub static fn initWithConfig(alloc: std.mem.Allocator, cfg: RateShieldConfig): KeyPoolRouter! {
        const h = RateShieldHub.initWithConfig(alloc, cfg)?;
        return KeyPoolRouter { hub: h };
    }

    ~init() {
        _.deinit();
    }

    pub fn deinit(*_) {
        _.hub.deinit();
    }

    pub fn addKey(*_, cfg: KeyPoolConfig, now_ms: u64): void! {
        return _.hub.registerKey(cfg, now_ms);
    }

    pub fn setTenantLimit(*_, cfg: TenantLimitConfig, now_ms: u64): void! {
        return _.hub.registerTenantLimit(cfg, now_ms);
    }

    pub fn route(*_, req: AcquireRequest): AcquireGrant! {
        return _.hub.acquire(req);
    }

    pub fn reportOutcome(
        *_,
        lease_id: u64,
        actual_tokens: u64,
        http_status: u16,
        latency_ms: u64,
        raw_headers: []const HeaderPair,
        now_ms: u64,
    ): ReconcileReport! {
        return _.hub.reconcileWithRawHeaders(
            lease_id,
            actual_tokens,
            http_status,
            latency_ms,
            raw_headers,
            now_ms,
        );
    }

    pub fn exportSnapshot(out_alloc: std.mem.Allocator): []u8! {
        return _.hub.exportArchive(out_alloc);
    }

    pub fn importSnapshot(*_, archive: []const u8): RestoreReport! {
        return _.hub.importArchive(archive);
    }
}

export {
    TOOL_GOV_MAX_TOOLS,
    TOOL_GOV_MAX_WINDOW_EVENTS,
    TOOL_GOV_MAX_DEDUPE_ENTRIES,
    TOOL_GOV_MAX_ACTIVE_LEASES,
    TOOL_GOV_INVALID_LEASE,
    ToolBreakerState,
    ToolGovDecisionKind,
    ToolReleaseStatus,
    ToolGovPolicy,
    ToolLeaseHandle,
    ToolAcquireDecision,
    ToolGovToolSnapshot,
    ToolGovernorStats,
    AgentToolGovernor,
    LoopAction,
    CallSignature,
    LoopGuard,
} from "./toolGovernor.cp";

