// Multi-Provider API Key Pool, Adaptive Load Balancer, Sliding-Window RPM/TPM Trackers,
// 429/5xx Exponential Cooldown, EWMA Health Scoring, Hedged Request Planner & Quota Forecast
// (Production-grade 100% pure CP module for ai@7.1.1 migration).

import { strEq } from "cap:ascii";
import { JSONValue, JSONEntry, stringifyJson } from "./types.cp";
import {
    currentTimeMs,
    eqlIgnoreCase,
    appendEscapedJsonString,
    fnv1aHash64,
} from "./util.cp";
const std = @import("std");

import { ManagedVec, OwnedBytes } from "cap:col";

// ============================================================================
// Section 1: Enums & Core Configuration Types
// ============================================================================

pub enum KeyPoolStrategy {
    RoundRobin,
    LeastLatency,
    Weighted,
    LeastUsed,
}

pub fn keyPoolStrategyName(s: KeyPoolStrategy): string {
    switch (s) {
        .RoundRobin => return "round_robin",
        .LeastLatency => return "least_latency",
        .Weighted => return "weighted",
        .LeastUsed => return "least_used",
    }
}

pub enum KeySlotState {
    Healthy,
    Degraded,
    CoolingDown,
    Disabled,
    Exhausted,
}

pub fn keySlotStateName(s: KeySlotState): string {
    switch (s) {
        .Healthy => return "healthy",
        .Degraded => return "degraded",
        .CoolingDown => return "cooling_down",
        .Disabled => return "disabled",
        .Exhausted => return "exhausted",
    }
}

pub enum ProviderTier {
    Free,
    Tier1,
    Tier2,
    Tier3,
    Enterprise,
    Custom,
}

pub fn providerTierName(t: ProviderTier): string {
    switch (t) {
        .Free => return "free",
        .Tier1 => return "tier_1",
        .Tier2 => return "tier_2",
        .Tier3 => return "tier_3",
        .Enterprise => return "enterprise",
        .Custom => return "custom",
    }
}

pub enum RateLimitErrorKind {
    Http429,
    Http500,
    Http502,
    Http503,
    Http504,
    Timeout,
    QuotaExceeded,
    AuthFailed,
    NetworkError,
}

pub fn rateLimitErrorName(k: RateLimitErrorKind): string {
    switch (k) {
        .Http429 => return "http_429",
        .Http500 => return "http_500",
        .Http502 => return "http_502",
        .Http503 => return "http_503",
        .Http504 => return "http_504",
        .Timeout => return "timeout",
        .QuotaExceeded => return "quota_exceeded",
        .AuthFailed => return "auth_failed",
        .NetworkError => return "network_error",
    }
}

pub fn isTransientServerError(k: RateLimitErrorKind): bool {
    switch (k) {
        .Http429, .Http500, .Http502, .Http503, .Http504, .Timeout, .NetworkError => return true,
        .QuotaExceeded, .AuthFailed => return false,
    }
}

pub struct CooldownPolicy {
    base_cooldown_ms: i64 = 1000,
    max_cooldown_ms: i64 = 120000,
    backoff_multiplier: f64 = 2.0,
    jitter_ratio: f64 = 0.20,
    honor_retry_after: bool = true,
    max_retry_after_ms: i64 = 300000,
    server_error_base_ms: i64 = 2000,
    disable_after_consecutive_auth_errors: u32 = 3,
    degrade_error_rate_threshold: f64 = 0.25,

    pub static fn aggressive(): CooldownPolicy {
        return CooldownPolicy{
            base_cooldown_ms: 500,
            max_cooldown_ms: 60000,
            backoff_multiplier: 1.75,
            jitter_ratio: 0.15,
        };
    }

    pub static fn conservative(): CooldownPolicy {
        return CooldownPolicy{
            base_cooldown_ms: 2000,
            max_cooldown_ms: 300000,
            backoff_multiplier: 2.5,
            jitter_ratio: 0.25,
        };
    }
}

pub fn computeExponentialCooldownMs(
    policy: CooldownPolicy,
    consecutive_hits: u32,
    is_rate_limit: bool,
    retry_after_ms_opt: i64?,
    jitter_seed: u64
): i64 {
    if (policy.honor_retry_after) {
        if (ra := retry_after_ms_opt) {
            if (ra > 0) {
                return if (ra > policy.max_retry_after_ms) policy.max_retry_after_ms else ra;
            }
        }
    }
    let base: f64 = @floatFromInt(if (is_rate_limit) policy.base_cooldown_ms else policy.server_error_base_ms);
    let exp_power: u32 = if (consecutive_hits > 12) 12 else if (consecutive_hits > 0) consecutive_hits - 1 else 0;
    let raw: f64 = base * std.math.pow(f64, policy.backoff_multiplier, @as(f64, @floatFromInt(exp_power)));
    let max_f: f64 = @floatFromInt(policy.max_cooldown_ms);
    if (raw > max_f) raw = max_f;

    // Deterministic jitter in [-jitter_ratio, +jitter_ratio]
    let h = jitter_seed *% 6364136223846793005 +% 1442695040888963407;
    let unit: f64 = @as(f64, @floatFromInt(h & 0xFFFF)) / 65535.0;
    let signed_jitter = (unit * 2.0 - 1.0) * policy.jitter_ratio;
    let final_ms: f64 = raw * (1.0 + signed_jitter);
    if (final_ms < 100.0) return 100;
    if (final_ms > max_f) return policy.max_cooldown_ms;
    return @intFromFloat(final_ms);
}

// ============================================================================
// Section 2: Sliding-Window RPM & TPM Tracker (60 x 1s Ring Buffer)
// ============================================================================

pub const SLIDING_WINDOW_BUCKETS: usize = 60;
pub const SLIDING_WINDOW_BUCKET_MS: i64 = 1000;
pub const SLIDING_WINDOW_SPAN_MS: i64 = 60000;

pub struct WindowBucket {
    bucket_sec: i64 = 0,
    requests: u64 = 0,
    tokens: u64 = 0,
}

pub struct SlidingWindowTracker {
    buckets: [SLIDING_WINDOW_BUCKETS]WindowBucket = std.mem.zeroes([SLIDING_WINDOW_BUCKETS]WindowBucket),
    total_requests_lifetime: u64 = 0,
    total_tokens_lifetime: u64 = 0,
    last_recorded_ms: i64 = 0,

    pub static fn init(): SlidingWindowTracker {
        return SlidingWindowTracker{};
    }

    pub fn reset(*_) {
        _.buckets = std.mem.zeroes([SLIDING_WINDOW_BUCKETS]WindowBucket);
    }

    pub fn record(*_, now_ms: i64, req_delta: u64, tok_delta: u64) {
        let sec: i64 = @divFloor(now_ms, SLIDING_WINDOW_BUCKET_MS);
        let idx: usize = @intCast(@mod(sec, @as(i64, SLIDING_WINDOW_BUCKETS)));
        if (_.buckets[idx].bucket_sec != sec) {
            _.buckets[idx] = WindowBucket{
                bucket_sec: sec,
                requests: req_delta,
                tokens: tok_delta,
            };
        } else {
            _.buckets[idx].requests += req_delta;
            _.buckets[idx].tokens += tok_delta;
        }
        _.total_requests_lifetime += req_delta;
        _.total_tokens_lifetime += tok_delta;
        _.last_recorded_ms = now_ms;
    }

    pub fn adjustTokens(*_, now_ms: i64, est_tokens: u64, actual_tokens: u64) {
        let sec: i64 = @divFloor(now_ms, SLIDING_WINDOW_BUCKET_MS);
        let idx: usize = @intCast(@mod(sec, @as(i64, SLIDING_WINDOW_BUCKETS)));
        if (actual_tokens >= est_tokens) {
            let diff = actual_tokens - est_tokens;
            if (_.buckets[idx].bucket_sec == sec) {
                _.buckets[idx].tokens += diff;
            }
            _.total_tokens_lifetime += diff;
        } else {
            let diff = est_tokens - actual_tokens;
            if (_.buckets[idx].bucket_sec == sec) {
                _.buckets[idx].tokens = if (_.buckets[idx].tokens >= diff) _.buckets[idx].tokens - diff else 0;
            }
            _.total_tokens_lifetime = if (_.total_tokens_lifetime >= diff) _.total_tokens_lifetime - diff else 0;
        }
    }

    pub fn currentRpm(now_ms: i64): u64 {
        let sec: i64 = @divFloor(now_ms, SLIDING_WINDOW_BUCKET_MS);
        let cutoff = sec - @as(i64, SLIDING_WINDOW_BUCKETS);
        let sum: u64 = 0;
        for (b of _.buckets) {
            if (b.bucket_sec > cutoff && b.bucket_sec <= sec) {
                sum += b.requests;
            }
        }
        return sum;
    }

    pub fn currentTpm(now_ms: i64): u64 {
        let sec: i64 = @divFloor(now_ms, SLIDING_WINDOW_BUCKET_MS);
        let cutoff = sec - @as(i64, SLIDING_WINDOW_BUCKETS);
        let sum: u64 = 0;
        for (b of _.buckets) {
            if (b.bucket_sec > cutoff && b.bucket_sec <= sec) {
                sum += b.tokens;
            }
        }
        return sum;
    }

    pub fn recentBurnRate(now_ms: i64, lookback_sec: i64): struct { rpm_rate: f64, tpm_rate: f64 } {
        let span = if (lookback_sec <= 0) 10 else if (lookback_sec > 60) 60 else lookback_sec;
        let sec: i64 = @divFloor(now_ms, SLIDING_WINDOW_BUCKET_MS);
        let cutoff = sec - span;
        let reqs: u64 = 0;
        let toks: u64 = 0;
        for (b of _.buckets) {
            if (b.bucket_sec > cutoff && b.bucket_sec <= sec) {
                reqs += b.requests;
                toks += b.tokens;
            }
        }
        let scale: f64 = 60.0 / @as(f64, @floatFromInt(span));
        return .{
            .rpm_rate = @as(f64, @floatFromInt(reqs)) * scale,
            .tpm_rate = @as(f64, @floatFromInt(toks)) * scale,
        };
    }

    pub fn oldestActiveBucketExpireMs(now_ms: i64): i64 {
        let sec: i64 = @divFloor(now_ms, SLIDING_WINDOW_BUCKET_MS);
        let cutoff = sec - @as(i64, SLIDING_WINDOW_BUCKETS);
        let oldest: i64 = sec;
        let found: bool = false;
        for (b of _.buckets) {
            if (b.bucket_sec > cutoff && b.bucket_sec <= sec && (b.requests > 0 || b.tokens > 0)) {
                if (!found || b.bucket_sec < oldest) {
                    oldest = b.bucket_sec;
                    found = true;
                }
            }
        }
        if (!found) return now_ms;
        return (oldest + @as(i64, SLIDING_WINDOW_BUCKETS) + 1) * SLIDING_WINDOW_BUCKET_MS;
    }
}

// ============================================================================
// Section 3: EWMA Latency & Error-Rate Health Scorer
// ============================================================================

pub struct EwmaHealthMetrics {
    alpha: f64 = 0.25,
    ewma_latency_ms: f64 = 250.0,
    ewma_latency_var: f64 = 0.0,
    ewma_error_rate: f64 = 0.0,
    min_latency_ms: f64 = 0.0,
    max_latency_ms: f64 = 0.0,
    sample_count: u64 = 0,
    total_successes: u64 = 0,
    total_errors: u64 = 0,
    total_rate_limits: u64 = 0,
    consecutive_errors: u32 = 0,
    consecutive_rate_limits: u32 = 0,
    consecutive_auth_errors: u32 = 0,
    consecutive_successes: u32 = 0,

    pub static fn init(alpha: f64): EwmaHealthMetrics {
        let a = if (alpha <= 0.01) 0.01 else if (alpha >= 0.99) 0.99 else alpha;
        return EwmaHealthMetrics{ alpha: a };
    }

    pub fn recordSuccess(*_, latency_ms: f64) {
        let lat = if (latency_ms < 0.0) 0.0 else latency_ms;
        if (_.sample_count == 0) {
            _.ewma_latency_ms = lat;
            _.ewma_latency_var = 0.0;
            _.min_latency_ms = lat;
            _.max_latency_ms = lat;
        } else {
            let diff = lat - _.ewma_latency_ms;
            _.ewma_latency_ms = _.ewma_latency_ms + _.alpha * diff;
            _.ewma_latency_var = (1.0 - _.alpha) * (_.ewma_latency_var + _.alpha * diff * diff);
            if (lat < _.min_latency_ms) _.min_latency_ms = lat;
            if (lat > _.max_latency_ms) _.max_latency_ms = lat;
        }
        _.ewma_error_rate = (1.0 - _.alpha) * _.ewma_error_rate;
        _.sample_count += 1;
        _.total_successes += 1;
        _.consecutive_errors = 0;
        _.consecutive_rate_limits = 0;
        _.consecutive_auth_errors = 0;
        _.consecutive_successes += 1;
    }

    pub fn recordError(*_, kind: RateLimitErrorKind) {
        _.ewma_error_rate = _.alpha * 1.0 + (1.0 - _.alpha) * _.ewma_error_rate;
        _.sample_count += 1;
        _.total_errors += 1;
        _.consecutive_errors += 1;
        _.consecutive_successes = 0;
        if (kind == .Http429 || kind == .QuotaExceeded) {
            _.total_rate_limits += 1;
            _.consecutive_rate_limits += 1;
        }
        if (kind == .AuthFailed) {
            _.consecutive_auth_errors += 1;
        }
    }

    pub fn estimatedP95LatencyMs(): f64 {
        let stddev = std.math.sqrt(if (_.ewma_latency_var > 0.0) _.ewma_latency_var else 0.0);
        return _.ewma_latency_ms + 1.645 * stddev;
    }

    pub fn healthScore(): f64 {
        let err_factor = 1.0 - _.ewma_error_rate;
        if (err_factor < 0.0) err_factor = 0.0;

        // Latency score: 1.0 at <=200ms, smoothly decays toward 0.1 at >=10000ms
        let lat_penalty = if (_.ewma_latency_ms <= 200.0) 0.0 else
            (@min(_.ewma_latency_ms, 10000.0) - 200.0) / 10800.0;
        let lat_factor = 1.0 - lat_penalty;

        // Consecutive error damping
        let streak_factor: f64 = if (_.consecutive_errors == 0) 1.0 else
            1.0 / (1.0 + 0.5 * @as(f64, @floatFromInt(_.consecutive_errors)));

        let combined = (err_factor * 0.55 + lat_factor * 0.45) * streak_factor;
        if (combined < 0.0) return 0.0;
        if (combined > 1.0) return 1.0;
        return combined;
    }
}

// ============================================================================
// Section 4: ApiKeySlot
// ============================================================================

pub struct ApiKeySlotConfig {
    slot_id: string = "",
    provider: string = "openai",
    label: string = "",
    api_key: string = "",
    region: string = "us-east-1",
    tier: ProviderTier = .Tier1,
    weight: u32 = 100,
    rpm_limit: u64 = 500,
    tpm_limit: u64 = 200000,
    daily_token_limit: u64 = 0,
    max_concurrency: u32 = 64,
    ewma_alpha: f64 = 0.25,
    cooldown_policy: CooldownPolicy = CooldownPolicy{},
}

pub fn maskApiKeyValue(allocator: std.mem.Allocator, raw_key: string): !string {
    if (raw_key.len <= 8) return try unsafe { allocator.dupe(u8, "****") };
    let head_len: usize = if (raw_key.len >= 12) 6 else 3;
    let tail_start = raw_key.len - 4;
    return try std.fmt.allocPrint(allocator, "{s}...{s}", .{
        raw_key[0..head_len],
        raw_key[tail_start..],
    });
}

pub struct ApiKeySlot {
    slot_id: string = "",
    provider: string = "openai",
    label: string = "",
    api_key: string = "",
    region: string = "us-east-1",
    tier: ProviderTier = .Tier1,
    weight: u32 = 100,
    rpm_limit: u64 = 500,
    tpm_limit: u64 = 200000,
    daily_token_limit: u64 = 0,
    daily_tokens_used: u64 = 0,
    daily_window_start_ms: i64 = 0,
    max_concurrency: u32 = 64,
    active_inflight: u32 = 0,
    state: KeySlotState = .Healthy,
    enabled: bool = true,
    cooldown_until_ms: i64 = 0,
    last_used_ms: i64 = 0,
    last_error_kind: RateLimitErrorKind? = null,
    tracker: SlidingWindowTracker = SlidingWindowTracker.init(),
    metrics: EwmaHealthMetrics = EwmaHealthMetrics.init(0.25),
    cooldown_policy: CooldownPolicy = CooldownPolicy{},

    pub static fn init(cfg: ApiKeySlotConfig, now_ms: i64): ApiKeySlot {
        return ApiKeySlot{
            slot_id: cfg.slot_id,
            provider: cfg.provider,
            label: if (cfg.label.len > 0) cfg.label else cfg.slot_id,
            api_key: cfg.api_key,
            region: cfg.region,
            tier: cfg.tier,
            weight: if (cfg.weight == 0) 1 else cfg.weight,
            rpm_limit: cfg.rpm_limit,
            tpm_limit: cfg.tpm_limit,
            daily_token_limit: cfg.daily_token_limit,
            daily_window_start_ms: now_ms,
            max_concurrency: if (cfg.max_concurrency == 0) 1 else cfg.max_concurrency,
            tracker: SlidingWindowTracker.init(),
            metrics: EwmaHealthMetrics.init(cfg.ewma_alpha),
            cooldown_policy: cfg.cooldown_policy,
        };
    }

    pub fn refreshState(*_, now_ms: i64) {
        if (!_.enabled) {
            _.state = .Disabled;
            return;
        }
        // Reset daily counter every 24h (86400000 ms)
        if (now_ms - _.daily_window_start_ms >= 86400000) {
            _.daily_tokens_used = 0;
            _.daily_window_start_ms = now_ms;
        }
        if (_.daily_token_limit > 0 && _.daily_tokens_used >= _.daily_token_limit) {
            _.state = .Exhausted;
            return;
        }
        if (_.cooldown_until_ms > now_ms) {
            _.state = .CoolingDown;
            return;
        }
        _.cooldown_until_ms = 0;
        if (_.metrics.ewma_error_rate >= _.cooldown_policy.degrade_error_rate_threshold) {
            _.state = .Degraded;
        } else {
            _.state = .Healthy;
        }
    }

    pub fn currentRpm(now_ms: i64): u64 {
        return _.tracker.currentRpm(now_ms);
    }

    pub fn currentTpm(now_ms: i64): u64 {
        return _.tracker.currentTpm(now_ms);
    }

    pub fn remainingRpm(now_ms: i64): u64 {
        let used = _.tracker.currentRpm(now_ms);
        return if (_.rpm_limit > used) _.rpm_limit - used else 0;
    }

    pub fn remainingTpm(now_ms: i64): u64 {
        let used = _.tracker.currentTpm(now_ms);
        return if (_.tpm_limit > used) _.tpm_limit - used else 0;
    }

    pub fn rpmUtilization(now_ms: i64): f64 {
        if (_.rpm_limit == 0) return 0.0;
        return @as(f64, @floatFromInt(_.tracker.currentRpm(now_ms))) / @as(f64, @floatFromInt(_.rpm_limit));
    }

    pub fn tpmUtilization(now_ms: i64): f64 {
        if (_.tpm_limit == 0) return 0.0;
        return @as(f64, @floatFromInt(_.tracker.currentTpm(now_ms))) / @as(f64, @floatFromInt(_.tpm_limit));
    }

    pub fn maxUtilization(now_ms: i64): f64 {
        let r = _.rpmUtilization(now_ms);
        let t = _.tpmUtilization(now_ms);
        return if (r > t) r else t;
    }

    pub fn canAccept(*_, now_ms: i64, est_tokens: u64): bool {
        _.refreshState(now_ms);
        if (_.state == .Disabled || _.state == .CoolingDown || _.state == .Exhausted) return false;
        if (_.active_inflight >= _.max_concurrency) return false;
        if (_.rpm_limit > 0 && _.tracker.currentRpm(now_ms) + 1 > _.rpm_limit) return false;
        if (_.tpm_limit > 0 && _.tracker.currentTpm(now_ms) + est_tokens > _.tpm_limit) return false;
        if (_.daily_token_limit > 0 && _.daily_tokens_used + est_tokens > _.daily_token_limit) return false;
        return true;
    }

    pub fn nextAvailableMs(now_ms: i64): i64 {
        if (!_.enabled) return now_ms + 86400000;
        if (_.cooldown_until_ms > now_ms) return _.cooldown_until_ms;
        if (_.daily_token_limit > 0 && _.daily_tokens_used >= _.daily_token_limit) {
            return _.daily_window_start_ms + 86400000;
        }
        if ((_.rpm_limit > 0 && _.tracker.currentRpm(now_ms) >= _.rpm_limit) ||
            (_.tpm_limit > 0 && _.tracker.currentTpm(now_ms) >= _.tpm_limit))
        {
            return _.tracker.oldestActiveBucketExpireMs(now_ms);
        }
        return now_ms;
    }

    pub fn recordAcquire(*_, now_ms: i64, est_tokens: u64) {
        _.tracker.record(now_ms, 1, est_tokens);
        _.daily_tokens_used += est_tokens;
        _.active_inflight += 1;
        _.last_used_ms = now_ms;
    }

    pub fn recordSuccess(*_, now_ms: i64, latency_ms: f64, est_tokens: u64, actual_tokens: u64) {
        if (_.active_inflight > 0) _.active_inflight -= 1;
        _.metrics.recordSuccess(latency_ms);
        if (actual_tokens != est_tokens) {
            _.tracker.adjustTokens(now_ms, est_tokens, actual_tokens);
            if (actual_tokens > est_tokens) {
                _.daily_tokens_used += actual_tokens - est_tokens;
            } else {
                let diff = est_tokens - actual_tokens;
                _.daily_tokens_used = if (_.daily_tokens_used >= diff) _.daily_tokens_used - diff else 0;
            }
        }
        _.refreshState(now_ms);
    }

    pub fn recordRateLimit(*_, now_ms: i64, retry_after_ms_opt: i64?) {
        if (_.active_inflight > 0) _.active_inflight -= 1;
        _.metrics.recordError(.Http429);
        _.last_error_kind = .Http429;
        let seed = fnv1aHash64(_.slot_id) ^ @as(u64, @bitCast(now_ms));
        let cd = computeExponentialCooldownMs(
            _.cooldown_policy,
            _.metrics.consecutive_rate_limits,
            true,
            retry_after_ms_opt,
            seed
        );
        _.cooldown_until_ms = now_ms + cd;
        _.state = .CoolingDown;
    }

    pub fn recordError(*_, now_ms: i64, kind: RateLimitErrorKind) {
        if (_.active_inflight > 0) _.active_inflight -= 1;
        _.metrics.recordError(kind);
        _.last_error_kind = kind;

        if (kind == .AuthFailed) {
            if (_.metrics.consecutive_auth_errors >= _.cooldown_policy.disable_after_consecutive_auth_errors) {
                _.enabled = false;
                _.state = .Disabled;
                return;
            }
        }
        if (kind == .QuotaExceeded) {
            _.state = .Exhausted;
            _.cooldown_until_ms = now_ms + 60000;
            return;
        }
        if (kind == .Http429) {
            let seed = fnv1aHash64(_.slot_id) ^ @as(u64, @bitCast(now_ms));
            let cd = computeExponentialCooldownMs(_.cooldown_policy, _.metrics.consecutive_rate_limits, true, null, seed);
            _.cooldown_until_ms = now_ms + cd;
            _.state = .CoolingDown;
            return;
        }
        if (isTransientServerError(kind)) {
            let seed = fnv1aHash64(_.slot_id) ^ @as(u64, @bitCast(now_ms));
            let cd = computeExponentialCooldownMs(_.cooldown_policy, _.metrics.consecutive_errors, false, null, seed);
            _.cooldown_until_ms = now_ms + cd;
            _.state = .CoolingDown;
            return;
        }
        _.refreshState(now_ms);
    }
}

// ============================================================================
// Section 5: RateLimitPool (Multi-Provider Adaptive Load Balancer)
// ============================================================================

pub struct AcquiredKeyLease {
    slot_id: string = "",
    provider: string = "",
    api_key: string = "",
    region: string = "",
    estimated_tokens: u64 = 0,
    acquired_at_ms: i64 = 0,
    strategy_used: KeyPoolStrategy = .RoundRobin,
    slot_health_score: f64 = 1.0,
    slot_utilization: f64 = 0.0,
}

pub struct PoolSummary {
    total_keys: usize = 0,
    healthy_keys: usize = 0,
    degraded_keys: usize = 0,
    cooling_down_keys: usize = 0,
    disabled_keys: usize = 0,
    exhausted_keys: usize = 0,
    total_inflight: u32 = 0,
    total_rpm_used: u64 = 0,
    total_rpm_limit: u64 = 0,
    total_tpm_used: u64 = 0,
    total_tpm_limit: u64 = 0,
    avg_ewma_latency_ms: f64 = 0.0,
    avg_health_score: f64 = 0.0,
    rpm_utilization: f64 = 0.0,
    tpm_utilization: f64 = 0.0,
    strategy: KeyPoolStrategy = .RoundRobin,
}

pub struct RateLimitPool {
    strategy: KeyPoolStrategy = .RoundRobin,
    slots: ManagedVec<ApiKeySlot> = ManagedVec<ApiKeySlot>.init(std.heap.page_allocator),
    rr_cursor: usize = 0,
    total_acquisitions: u64 = 0,
    total_rejections: u64 = 0,

    pub static fn init(strategy: KeyPoolStrategy): RateLimitPool {
        return RateLimitPool{ strategy: strategy };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.slots.deinit();
    }

    pub fn setStrategy(*_, strategy: KeyPoolStrategy) {
        _.strategy = strategy;
    }

    pub fn addKey(*_, allocator: std.mem.Allocator, cfg: ApiKeySlotConfig): !void {
        let now = currentTimeMs();
        let i: usize = 0;
        while (i < _.slots.items.len) {
            if (strEq(_.slots.items[i].slot_id, cfg.slot_id)) {
                _.slots.items[i] = ApiKeySlot.init(cfg, now);
                return;
            }
            i += 1;
        }
        if (_.slots.buf.len == 0) _.slots.alloc = allocator;
        try _.slots.push(ApiKeySlot.init(cfg, now));
    }

    pub fn removeKey(*_, slot_id: string): bool {
        let i: usize = 0;
        while (i < _.slots.items.len) {
            if (strEq(_.slots.items[i].slot_id, slot_id)) {
                * = _.slots.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn setKeyEnabled(*_, slot_id: string, enabled: bool): bool {
        let now = currentTimeMs();
        let i: usize = 0;
        while (i < _.slots.items.len) {
            if (strEq(_.slots.items[i].slot_id, slot_id)) {
                _.slots.items[i].enabled = enabled;
                if (enabled) {
                    _.slots.items[i].metrics.consecutive_auth_errors = 0;
                    _.slots.items[i].cooldown_until_ms = 0;
                }
                _.slots.items[i].refreshState(now);
                return true;
            }
            i += 1;
        }
        return false;
    }

    fn findSlotIndex(slot_id: string): usize? {
        let i: usize = 0;
        while (i < _.slots.items.len) {
            if (strEq(_.slots.items[i].slot_id, slot_id)) return i;
            i += 1;
        }
        return null;
    }

    pub fn getSlot(slot_id: string): ApiKeySlot? {
        if (idx := _.findSlotIndex(slot_id)) {
            return _.slots.items[idx];
        }
        return null;
    }

    fn matchesProvider(slot: ApiKeySlot, provider_opt: string?): bool {
        if (p := provider_opt) {
            if (p.len == 0) return true;
            return eqlIgnoreCase(slot.provider, p);
        }
        return true;
    }

    pub fn acquireKey(
        *_,
        provider_opt: string?,
        est_tokens: u64,
        now_ms_opt: i64?
    ): AcquiredKeyLease? {
        if (_.slots.items.len == 0) {
            _.total_rejections += 1;
            return null;
        }
        let now = if (now_ms_opt != null) now_ms_opt.? else currentTimeMs();
        let chosen_idx: usize? = null;

        switch (_.strategy) {
            .RoundRobin => {
                let n = _.slots.items.len;
                let checked: usize = 0;
                while (checked < n) {
                    let idx = (_.rr_cursor + checked) % n;
                    if (_.matchesProvider(_.slots.items[idx], provider_opt) &&
                        _.slots.items[idx].canAccept(now, est_tokens))
                    {
                        chosen_idx = idx;
                        _.rr_cursor = (idx + 1) % n;
                        break;
                    }
                    checked += 1;
                }
            },
            .LeastLatency => {
                let best_score: f64 = 1.0e18;
                let i: usize = 0;
                while (i < _.slots.items.len) {
                    if (_.matchesProvider(_.slots.items[i], provider_opt) &&
                        _.slots.items[i].canAccept(now, est_tokens))
                    {
                        let health = _.slots.items[i].metrics.healthScore();
                        let lat = _.slots.items[i].metrics.ewma_latency_ms;
                        // Penalize degraded slots and high concurrency
                        let inflight_bias: f64 = @as(f64, @floatFromInt(_.slots.items[i].active_inflight)) * 15.0;
                        let eff_lat = (lat + inflight_bias) / @max(health, 0.10);
                        if (eff_lat < best_score) {
                            best_score = eff_lat;
                            chosen_idx = i;
                        }
                    }
                    i += 1;
                }
            },
            .Weighted => {
                let best_score: f64 = -1.0;
                let i: usize = 0;
                while (i < _.slots.items.len) {
                    if (_.matchesProvider(_.slots.items[i], provider_opt) &&
                        _.slots.items[i].canAccept(now, est_tokens))
                    {
                        let w: f64 = @floatFromInt(_.slots.items[i].weight);
                        let headroom = 1.0 - _.slots.items[i].maxUtilization(now);
                        let health = _.slots.items[i].metrics.healthScore();
                        let score = w * @max(headroom, 0.05) * health;
                        if (score > best_score) {
                            best_score = score;
                            chosen_idx = i;
                        }
                    }
                    i += 1;
                }
            },
            .LeastUsed => {
                let best_util: f64 = 1.0e9;
                let i: usize = 0;
                while (i < _.slots.items.len) {
                    if (_.matchesProvider(_.slots.items[i], provider_opt) &&
                        _.slots.items[i].canAccept(now, est_tokens))
                    {
                        let util = _.slots.items[i].maxUtilization(now);
                        let conc_ratio: f64 = @as(f64, @floatFromInt(_.slots.items[i].active_inflight)) /
                            @as(f64, @floatFromInt(_.slots.items[i].max_concurrency));
                        let load = util * 0.70 + conc_ratio * 0.30;
                        if (load < best_util) {
                            best_util = load;
                            chosen_idx = i;
                        }
                    }
                    i += 1;
                }
            },
        }

        if (idx := chosen_idx) {
            _.slots.items[idx].recordAcquire(now, est_tokens);
            _.total_acquisitions += 1;
            let s = _.slots.items[idx];
            return AcquiredKeyLease{
                slot_id: s.slot_id,
                provider: s.provider,
                api_key: s.api_key,
                region: s.region,
                estimated_tokens: est_tokens,
                acquired_at_ms: now,
                strategy_used: _.strategy,
                slot_health_score: s.metrics.healthScore(),
                slot_utilization: s.maxUtilization(now),
            };
        }

        _.total_rejections += 1;
        return null;
    }

    pub fn acquireKeyWithFallback(
        *_,
        providers: []const string,
        est_tokens: u64,
        now_ms_opt: i64?
    ): AcquiredKeyLease? {
        for (p of providers) {
            if (lease := _.acquireKey(p, est_tokens, now_ms_opt)) {
                return lease;
            }
        }
        return null;
    }

    pub fn recordSuccess(
        *_,
        slot_id: string,
        latency_ms: f64,
        est_tokens: u64,
        actual_tokens: u64,
        now_ms_opt: i64?
    ): bool {
        if (idx := _.findSlotIndex(slot_id)) {
            let now = if (now_ms_opt != null) now_ms_opt.? else currentTimeMs();
            _.slots.items[idx].recordSuccess(now, latency_ms, est_tokens, actual_tokens);
            return true;
        }
        return false;
    }

    pub fn recordRateLimit(
        *_,
        slot_id: string,
        retry_after_ms_opt: i64?,
        now_ms_opt: i64?
    ): bool {
        if (idx := _.findSlotIndex(slot_id)) {
            let now = if (now_ms_opt != null) now_ms_opt.? else currentTimeMs();
            _.slots.items[idx].recordRateLimit(now, retry_after_ms_opt);
            return true;
        }
        return false;
    }

    pub fn recordError(
        *_,
        slot_id: string,
        kind: RateLimitErrorKind,
        now_ms_opt: i64?
    ): bool {
        if (idx := _.findSlotIndex(slot_id)) {
            let now = if (now_ms_opt != null) now_ms_opt.? else currentTimeMs();
            _.slots.items[idx].recordError(now, kind);
            return true;
        }
        return false;
    }

    pub fn healthyKeyCount(*_, provider_opt: string?, now_ms_opt: i64?): usize {
        let now = if (now_ms_opt != null) now_ms_opt.? else currentTimeMs();
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.slots.items.len) {
            if (_.matchesProvider(_.slots.items[i], provider_opt)) {
                _.slots.items[i].refreshState(now);
                if (_.slots.items[i].state == .Healthy) count += 1;
            }
            i += 1;
        }
        return count;
    }

    pub fn availableKeyCount(*_, provider_opt: string?, est_tokens: u64, now_ms_opt: i64?): usize {
        let now = if (now_ms_opt != null) now_ms_opt.? else currentTimeMs();
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.slots.items.len) {
            if (_.matchesProvider(_.slots.items[i], provider_opt) &&
                _.slots.items[i].canAccept(now, est_tokens))
            {
                count += 1;
            }
            i += 1;
        }
        return count;
    }

    pub fn nextAvailableTimeMs(*_, provider_opt: string?, now_ms_opt: i64?): i64? {
        let now = if (now_ms_opt != null) now_ms_opt.? else currentTimeMs();
        let earliest: i64? = null;
        let i: usize = 0;
        while (i < _.slots.items.len) {
            if (_.matchesProvider(_.slots.items[i], provider_opt) && _.slots.items[i].enabled) {
                let t = _.slots.items[i].nextAvailableMs(now);
                if (cur := earliest) {
                    if (t < cur) earliest = t;
                } else {
                    earliest = t;
                }
            }
            i += 1;
        }
        return earliest;
    }

    pub fn poolSummary(*_, provider_opt: string?, now_ms_opt: i64?): PoolSummary {
        let now = if (now_ms_opt != null) now_ms_opt.? else currentTimeMs();
        let summary = PoolSummary{ strategy: _.strategy };
        let lat_sum: f64 = 0.0;
        let health_sum: f64 = 0.0;

        let i: usize = 0;
        while (i < _.slots.items.len) {
            if (!_.matchesProvider(_.slots.items[i], provider_opt)) {
                i += 1;
                continue;
            }
            _.slots.items[i].refreshState(now);
            let s = _.slots.items[i];
            summary.total_keys += 1;
            switch (s.state) {
                .Healthy => summary.healthy_keys += 1,
                .Degraded => summary.degraded_keys += 1,
                .CoolingDown => summary.cooling_down_keys += 1,
                .Disabled => summary.disabled_keys += 1,
                .Exhausted => summary.exhausted_keys += 1,
            }
            summary.total_inflight += s.active_inflight;
            summary.total_rpm_used += s.currentRpm(now);
            summary.total_rpm_limit += s.rpm_limit;
            summary.total_tpm_used += s.currentTpm(now);
            summary.total_tpm_limit += s.tpm_limit;
            lat_sum += s.metrics.ewma_latency_ms;
            health_sum += s.metrics.healthScore();
            i += 1;
        }

        if (summary.total_keys > 0) {
            let n_f: f64 = @floatFromInt(summary.total_keys);
            summary.avg_ewma_latency_ms = lat_sum / n_f;
            summary.avg_health_score = health_sum / n_f;
        }
        if (summary.total_rpm_limit > 0) {
            summary.rpm_utilization = @as(f64, @floatFromInt(summary.total_rpm_used)) /
                @as(f64, @floatFromInt(summary.total_rpm_limit));
        }
        if (summary.total_tpm_limit > 0) {
            summary.tpm_utilization = @as(f64, @floatFromInt(summary.total_tpm_used)) /
                @as(f64, @floatFromInt(summary.total_tpm_limit));
        }
        return summary;
    }

    pub fn exportStatusJson(*_, allocator: std.mem.Allocator, now_ms_opt: i64?): !string {
        let now = if (now_ms_opt != null) now_ms_opt.? else currentTimeMs();
        let sum = _.poolSummary(null, now);
        let buf = OwnedBytes.init(allocator);

        let head = try std.fmt.allocPrint(
            allocator,
            "{{\"strategy\":\"{s}\",\"total_keys\":{d},\"healthy_keys\":{d},\"degraded_keys\":{d},\"cooling_down_keys\":{d},\"rpm_utilization\":{d:.4},\"tpm_utilization\":{d:.4},\"avg_latency_ms\":{d:.2},\"slots\":[",
            .{
                keyPoolStrategyName(sum.strategy),
                sum.total_keys,
                sum.healthy_keys,
                sum.degraded_keys,
                sum.cooling_down_keys,
                sum.rpm_utilization,
                sum.tpm_utilization,
                sum.avg_ewma_latency_ms,
            }
        );
        defer { unsafe { allocator.free(head); } }
        try buf.appendSlice(head);

        let i: usize = 0;
        while (i < _.slots.items.len) {
            if (i > 0) try buf.appendByte(',');
            let s = _.slots.items[i];
            try buf.appendSlice("{\"slot_id\":");
            try appendEscapedJsonOwned(&buf, s.slot_id);
            try buf.appendSlice(",\"provider\":");
            try appendEscapedJsonOwned(&buf, s.provider);
            try buf.appendSlice(",\"state\":");
            try appendEscapedJsonOwned(&buf, keySlotStateName(s.state));
            let metrics = try std.fmt.allocPrint(
                allocator,
                ",\"rpm\":{d},\"rpm_limit\":{d},\"tpm\":{d},\"tpm_limit\":{d},\"inflight\":{d},\"ewma_ms\":{d:.2},\"health\":{d:.3}}}",
                .{
                    s.currentRpm(now),
                    s.rpm_limit,
                    s.currentTpm(now),
                    s.tpm_limit,
                    s.active_inflight,
                    s.metrics.ewma_latency_ms,
                    s.metrics.healthScore(),
                }
            );
            defer { unsafe { allocator.free(metrics); } }
            try buf.appendSlice(metrics);
            i += 1;
        }
        try buf.appendSlice("]}");
        return try buf.toOwnedSlice();
    }
}

fn appendEscapedJsonOwned(buf: *OwnedBytes, s: string)! {
    try buf.appendByte('"');
    for (c of s) {
        switch (c) {
            '"' => try buf.appendSlice("\\\""),
            '\\' => try buf.appendSlice("\\\\"),
            '\n' => try buf.appendSlice("\\n"),
            '\r' => try buf.appendSlice("\\r"),
            '\t' => try buf.appendSlice("\\t"),
            0x08 => try buf.appendSlice("\\b"),
            0x0C => try buf.appendSlice("\\f"),
            else => {
                if (c < 0x20) {
                    try buf.appendFmt("\\u{x:0>4}", .{@as(u16, c)});
                } else {
                    try buf.appendByte(c);
                }
            },
        }
    }
    try buf.appendByte('"');
}

// ============================================================================
// Section 6: Hedged Request Planner & Quota Exhaustion Forecast
// ============================================================================

pub struct HedgePolicy {
    enable_hedging: bool = true,
    max_hedges: usize = 1,
    p95_trigger_ms: f64 = 1500.0,
    min_hedge_delay_ms: i64 = 250,
    max_hedge_delay_ms: i64 = 5000,
    max_pool_utilization_for_hedge: f64 = 0.70,
    prefer_different_region: bool = true,
    prefer_different_provider: bool = false,
}

pub struct HedgeLeg {
    leg_index: usize = 0,
    slot_id: string = "",
    provider: string = "",
    region: string = "",
    delay_ms: i64 = 0,
    expected_latency_ms: f64 = 0.0,
    health_score: f64 = 1.0,
    rationale: string = "",
}

pub struct HedgePlan {
    should_hedge: bool = false,
    legs: []HedgeLeg = [],
    estimated_tail_latency_ms: f64 = 0.0,
    estimated_extra_cost_ratio: f64 = 0.0,
    rationale: string = "",
}

pub fn planHedgedRequest(
    allocator: std.mem.Allocator,
    pool: *RateLimitPool,
    provider_opt: string?,
    est_tokens: u64,
    now_ms: i64,
    policy: HedgePolicy
): !HedgePlan {
    let legs = ManagedVec<HedgeLeg>.init(allocator);

    // Collect candidate available slots sorted by effective latency
    let candidates = ManagedVec<usize>.init(allocator);

    let i: usize = 0;
    while (i < pool.slots.items.len) {
        let s_match = if (provider_opt != null) (provider_opt.?.len == 0 || eqlIgnoreCase(pool.slots.items[i].provider, provider_opt.?)) else true;
        if (s_match && pool.slots.items[i].canAccept(now_ms, est_tokens)) {
            try candidates.push(i);
        }
        i += 1;
    }

    if (candidates.items.len == 0) {
        return HedgePlan{
            should_hedge: false,
            legs: [],
            rationale: "no_available_slots",
        };
    }

    // Insertion-sort candidate indices by ascending ewma_latency_ms / healthScore
    let a: usize = 1;
    while (a < candidates.items.len) {
        let cur_idx = candidates.items[a];
        let cur_slot = pool.slots.items[cur_idx];
        let cur_cost = cur_slot.metrics.ewma_latency_ms / @max(cur_slot.metrics.healthScore(), 0.1);
        let b = a;
        while (b > 0) {
            let prev_idx = candidates.items[b - 1];
            let prev_slot = pool.slots.items[prev_idx];
            let prev_cost = prev_slot.metrics.ewma_latency_ms / @max(prev_slot.metrics.healthScore(), 0.1);
            if (cur_cost >= prev_cost) break;
            candidates.items[b] = prev_idx;
            b -= 1;
        }
        candidates.items[b] = cur_idx;
        a += 1;
    }

    let primary = pool.slots.items[candidates.items[0]];
    try legs.push(HedgeLeg{
        leg_index: 0,
        slot_id: primary.slot_id,
        provider: primary.provider,
        region: primary.region,
        delay_ms: 0,
        expected_latency_ms: primary.metrics.ewma_latency_ms,
        health_score: primary.metrics.healthScore(),
        rationale: "primary_fastest_healthy_slot",
    });

    let summary = pool.poolSummary(provider_opt, now_ms);
    let pool_util = @max(summary.rpm_utilization, summary.tpm_utilization);
    let primary_p95 = primary.metrics.estimatedP95LatencyMs();

    if (!policy.enable_hedging || policy.max_hedges == 0 || candidates.items.len < 2) {
        return HedgePlan{
            should_hedge: false,
            legs: try legs.toOwnedSlice(),
            estimated_tail_latency_ms: primary_p95,
            estimated_extra_cost_ratio: 0.0,
            rationale: "hedging_disabled_or_single_slot",
        };
    }

    if (pool_util > policy.max_pool_utilization_for_hedge) {
        return HedgePlan{
            should_hedge: false,
            legs: try legs.toOwnedSlice(),
            estimated_tail_latency_ms: primary_p95,
            estimated_extra_cost_ratio: 0.0,
            rationale: "pool_utilization_above_hedge_budget",
        };
    }

    let trigger_needed = primary_p95 >= policy.p95_trigger_ms || primary.state == .Degraded;
    if (!trigger_needed) {
        return HedgePlan{
            should_hedge: false,
            legs: try legs.toOwnedSlice(),
            estimated_tail_latency_ms: primary_p95,
            estimated_extra_cost_ratio: 0.0,
            rationale: "primary_tail_latency_within_slo",
        };
    }

    // Choose hedge legs preferring region/provider diversity
    let raw_delay: i64 = @intFromFloat(primary.metrics.ewma_latency_ms * 1.15);
    let delay_ms = if (raw_delay < policy.min_hedge_delay_ms) policy.min_hedge_delay_ms
        else if (raw_delay > policy.max_hedge_delay_ms) policy.max_hedge_delay_ms
        else raw_delay;

    let added: usize = 0;
    let ci: usize = 1;
    while (ci < candidates.items.len && added < policy.max_hedges) {
        let cand = pool.slots.items[candidates.items[ci]];
        let diff_region = !strEq(cand.region, primary.region);
        let diff_prov = !eqlIgnoreCase(cand.provider, primary.provider);
        let diversity_ok = (!policy.prefer_different_provider || diff_prov) &&
            (!policy.prefer_different_region || diff_region || candidates.items.len <= 2);

        if (diversity_ok) {
            added += 1;
            try legs.push(HedgeLeg{
                leg_index: added,
                slot_id: cand.slot_id,
                provider: cand.provider,
                region: cand.region,
                delay_ms: delay_ms * @as(i64, @intCast(added)),
                expected_latency_ms: cand.metrics.ewma_latency_ms,
                health_score: cand.metrics.healthScore(),
                rationale: if (diff_region) "cross_region_tail_hedge" else "secondary_slot_tail_hedge",
            });
        }
        ci += 1;
    }

    // If strict diversity skipped all, fall back to second best candidate
    if (added == 0 && candidates.items.len >= 2) {
        let cand = pool.slots.items[candidates.items[1]];
        added = 1;
        try legs.push(HedgeLeg{
            leg_index: 1,
            slot_id: cand.slot_id,
            provider: cand.provider,
            region: cand.region,
            delay_ms: delay_ms,
            expected_latency_ms: cand.metrics.ewma_latency_ms,
            health_score: cand.metrics.healthScore(),
            rationale: "fallback_secondary_hedge",
        });
    }

    let est_tail = @min(primary_p95, @as(f64, @floatFromInt(delay_ms)) + primary.metrics.ewma_latency_ms);
    let extra_cost = 0.15 * @as(f64, @floatFromInt(added));

    return HedgePlan{
        should_hedge: added > 0,
        legs: try legs.toOwnedSlice(),
        estimated_tail_latency_ms: est_tail,
        estimated_extra_cost_ratio: extra_cost,
        rationale: "hedged_tail_latency_mitigation",
    };
}

pub enum QuotaRiskLevel {
    Healthy,
    Watch,
    Warning,
    Critical,
}

pub fn quotaRiskLevelName(r: QuotaRiskLevel): string {
    switch (r) {
        .Healthy => return "healthy",
        .Watch => return "watch",
        .Warning => return "warning",
        .Critical => return "critical",
    }
}

pub enum QuotaBottleneck {
    None,
    Rpm,
    Tpm,
    DailyTokens,
    Concurrency,
}

pub fn quotaBottleneckName(b: QuotaBottleneck): string {
    switch (b) {
        .None => return "none",
        .Rpm => return "rpm",
        .Tpm => return "tpm",
        .DailyTokens => return "daily_tokens",
        .Concurrency => return "concurrency",
    }
}

pub struct QuotaForecast {
    provider: string = "all",
    current_rpm: u64 = 0,
    rpm_limit: u64 = 0,
    current_tpm: u64 = 0,
    tpm_limit: u64 = 0,
    rpm_burn_rate_per_min: f64 = 0.0,
    tpm_burn_rate_per_min: f64 = 0.0,
    daily_tokens_used: u64 = 0,
    daily_token_limit: u64 = 0,
    seconds_until_rpm_exhaustion: f64 = -1.0,
    seconds_until_tpm_exhaustion: f64 = -1.0,
    seconds_until_daily_exhaustion: f64 = -1.0,
    bottleneck: QuotaBottleneck = .None,
    risk_level: QuotaRiskLevel = .Healthy,
    recommended_scale_factor: f64 = 1.0,
}

pub fn forecastQuotaExhaustion(
    pool: *RateLimitPool,
    provider_opt: string?,
    now_ms: i64,
    lookback_sec: i64
): QuotaForecast {
    let fc = QuotaForecast{
        provider: if (provider_opt != null && provider_opt.?.len > 0) provider_opt.? else "all",
    };

    let total_conc: u32 = 0;
    let max_conc: u32 = 0;
    let i: usize = 0;
    while (i < pool.slots.items.len) {
        let s_match = if (provider_opt != null) (provider_opt.?.len == 0 || eqlIgnoreCase(pool.slots.items[i].provider, provider_opt.?)) else true;
        if (!s_match) {
            i += 1;
            continue;
        }
        pool.slots.items[i].refreshState(now_ms);
        let s = pool.slots.items[i];
        if (!s.enabled) {
            i += 1;
            continue;
        }
        fc.current_rpm += s.currentRpm(now_ms);
        fc.rpm_limit += s.rpm_limit;
        fc.current_tpm += s.currentTpm(now_ms);
        fc.tpm_limit += s.tpm_limit;
        fc.daily_tokens_used += s.daily_tokens_used;
        fc.daily_token_limit += s.daily_token_limit;
        total_conc += s.active_inflight;
        max_conc += s.max_concurrency;
        let br = s.tracker.recentBurnRate(now_ms, lookback_sec);
        fc.rpm_burn_rate_per_min += br.rpm_rate;
        fc.tpm_burn_rate_per_min += br.tpm_rate;
        i += 1;
    }

    // Compute time-to-exhaustion in seconds for each dimension
    if (fc.rpm_limit > 0 && fc.rpm_burn_rate_per_min > 0.001) {
        let rem_rpm: f64 = if (fc.rpm_limit > fc.current_rpm) @floatFromInt(fc.rpm_limit - fc.current_rpm) else 0.0;
        fc.seconds_until_rpm_exhaustion = (rem_rpm / fc.rpm_burn_rate_per_min) * 60.0;
    }
    if (fc.tpm_limit > 0 && fc.tpm_burn_rate_per_min > 0.001) {
        let rem_tpm: f64 = if (fc.tpm_limit > fc.current_tpm) @floatFromInt(fc.tpm_limit - fc.current_tpm) else 0.0;
        fc.seconds_until_tpm_exhaustion = (rem_tpm / fc.tpm_burn_rate_per_min) * 60.0;
    }
    if (fc.daily_token_limit > 0 && fc.tpm_burn_rate_per_min > 0.001) {
        let rem_daily: f64 = if (fc.daily_token_limit > fc.daily_tokens_used)
            @floatFromInt(fc.daily_token_limit - fc.daily_tokens_used) else 0.0;
        fc.seconds_until_daily_exhaustion = (rem_daily / fc.tpm_burn_rate_per_min) * 60.0;
    }

    // Determine primary bottleneck & peak utilization
    let rpm_u: f64 = if (fc.rpm_limit > 0) @as(f64, @floatFromInt(fc.current_rpm)) / @as(f64, @floatFromInt(fc.rpm_limit)) else 0.0;
    let tpm_u: f64 = if (fc.tpm_limit > 0) @as(f64, @floatFromInt(fc.current_tpm)) / @as(f64, @floatFromInt(fc.tpm_limit)) else 0.0;
    let daily_u: f64 = if (fc.daily_token_limit > 0)
        @as(f64, @floatFromInt(fc.daily_tokens_used)) / @as(f64, @floatFromInt(fc.daily_token_limit)) else 0.0;
    let conc_u: f64 = if (max_conc > 0) @as(f64, @floatFromInt(total_conc)) / @as(f64, @floatFromInt(max_conc)) else 0.0;

    let peak: f64 = rpm_u;
    fc.bottleneck = if (rpm_u > 0.0) .Rpm else .None;
    if (tpm_u > peak) {
        peak = tpm_u;
        fc.bottleneck = .Tpm;
    }
    if (daily_u > peak) {
        peak = daily_u;
        fc.bottleneck = .DailyTokens;
    }
    if (conc_u > peak) {
        peak = conc_u;
        fc.bottleneck = .Concurrency;
    }

    // Also escalate risk if projected burn rate exceeds limit
    let rpm_burn_ratio: f64 = if (fc.rpm_limit > 0) fc.rpm_burn_rate_per_min / @as(f64, @floatFromInt(fc.rpm_limit)) else 0.0;
    let tpm_burn_ratio: f64 = if (fc.tpm_limit > 0) fc.tpm_burn_rate_per_min / @as(f64, @floatFromInt(fc.tpm_limit)) else 0.0;
    let max_pressure = @max(peak, @max(rpm_burn_ratio, tpm_burn_ratio));

    if (max_pressure >= 0.95) {
        fc.risk_level = .Critical;
        fc.recommended_scale_factor = @max(1.5, max_pressure * 1.35);
    } else if (max_pressure >= 0.80) {
        fc.risk_level = .Warning;
        fc.recommended_scale_factor = @max(1.25, max_pressure * 1.25);
    } else if (max_pressure >= 0.60) {
        fc.risk_level = .Watch;
        fc.recommended_scale_factor = 1.10;
    } else {
        fc.risk_level = .Healthy;
        fc.recommended_scale_factor = 1.0;
    }

    return fc;
}

// ============================================================================
// Section 7: Token Bucket Pacer & Provider Budget Allocator
// ============================================================================

pub struct TokenBucketPacer {
    capacity: f64 = 60.0,
    tokens: f64 = 60.0,
    refill_per_sec: f64 = 1.0,
    last_refill_ms: i64 = 0,

    pub static fn init(capacity: f64, refill_per_sec: f64, now_ms: i64): TokenBucketPacer {
        let cap = if (capacity < 1.0) 1.0 else capacity;
        let rate = if (refill_per_sec <= 0.0) 0.1 else refill_per_sec;
        return TokenBucketPacer{
            capacity: cap,
            tokens: cap,
            refill_per_sec: rate,
            last_refill_ms: now_ms,
        };
    }

    pub fn refill(*_, now_ms: i64) {
        if (now_ms <= _.last_refill_ms) return;
        let elapsed_sec: f64 = @as(f64, @floatFromInt(now_ms - _.last_refill_ms)) / 1000.0;
        _.tokens = @min(_.capacity, _.tokens + elapsed_sec * _.refill_per_sec);
        _.last_refill_ms = now_ms;
    }

    pub fn tryConsume(*_, cost: f64, now_ms: i64): bool {
        _.refill(now_ms);
        if (_.tokens >= cost) {
            _.tokens -= cost;
            return true;
        }
        return false;
    }

    pub fn waitTimeMs(*_, cost: f64, now_ms: i64): i64 {
        _.refill(now_ms);
        if (_.tokens >= cost) return 0;
        let deficit = cost - _.tokens;
        let sec = deficit / _.refill_per_sec;
        return @intFromFloat(@ceil(sec * 1000.0));
    }
}

pub struct ProviderBudgetShare {
    provider: string = "",
    allocated_tokens: u64 = 0,
    share_ratio: f64 = 0.0,
    healthy_slots: usize = 0,
}

pub fn allocateProviderTokenBudget(
    allocator: std.mem.Allocator,
    pool: *RateLimitPool,
    providers: []const string,
    total_token_budget: u64,
    now_ms: i64
): ![]ProviderBudgetShare {
    let out = try unsafe { allocator.alloc(ProviderBudgetShare, providers.len) };
    errdefer { unsafe { allocator.free(out); } }

    let scores = try unsafe { allocator.alloc(f64, providers.len) };
    defer { unsafe { allocator.free(scores); } }

    let score_sum: f64 = 0.0;
    let i: usize = 0;
    while (i < providers.len) {
        let sum = pool.poolSummary(providers[i], now_ms);
        let rem_tpm: f64 = if (sum.total_tpm_limit > sum.total_tpm_used)
            @floatFromInt(sum.total_tpm_limit - sum.total_tpm_used) else 0.0;
        let sc = rem_tpm * @max(sum.avg_health_score, 0.05);
        scores[i] = sc;
        score_sum += sc;
        out[i] = ProviderBudgetShare{
            provider: providers[i],
            allocated_tokens: 0,
            share_ratio: 0.0,
            healthy_slots: sum.healthy_keys,
        };
        i += 1;
    }

    if (score_sum > 0.0) {
        let k: usize = 0;
        while (k < providers.len) {
            let ratio = scores[k] / score_sum;
            out[k].share_ratio = ratio;
            out[k].allocated_tokens = @intFromFloat(@as(f64, @floatFromInt(total_token_budget)) * ratio);
            k += 1;
        }
    }
    return out;
}

pub fn formatQuotaForecastJson(allocator: std.mem.Allocator, fc: QuotaForecast): !string {
    let buf = OwnedBytes.init(allocator);
    try buf.appendSlice("{\"provider\":");
    try appendEscapedJsonOwned(&buf, fc.provider);
    let body = try std.fmt.allocPrint(
        allocator,
        ",\"current_rpm\":{d},\"rpm_limit\":{d},\"current_tpm\":{d},\"tpm_limit\":{d},\"rpm_burn_rate\":{d:.2},\"tpm_burn_rate\":{d:.2},\"sec_until_rpm_exhaust\":{d:.1},\"sec_until_tpm_exhaust\":{d:.1},\"bottleneck\":\"{s}\",\"risk_level\":\"{s}\",\"recommended_scale_factor\":{d:.2}}}",
        .{
            fc.current_rpm,
            fc.rpm_limit,
            fc.current_tpm,
            fc.tpm_limit,
            fc.rpm_burn_rate_per_min,
            fc.tpm_burn_rate_per_min,
            fc.seconds_until_rpm_exhaustion,
            fc.seconds_until_tpm_exhaustion,
            quotaBottleneckName(fc.bottleneck),
            quotaRiskLevelName(fc.risk_level),
            fc.recommended_scale_factor,
        }
    );
    defer { unsafe { allocator.free(body); } }
    try buf.appendSlice(body);
    return try buf.toOwnedSlice();
}
