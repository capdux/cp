// Origin: Absorbed from CapClaw src/channels/{channelRateLimiter,channelLiveBridge}.cp (MIT)
// Multi-Platform IM Rate Limiter: Dual-Tier Token Bucket (Zero-Float-Drift Micro-Token
// Arithmetic) + Sliding Window + HTTP 429 Circuit-Breaker Backoff + Per-Tenant/Per-Chat
// Isolation + Deterministic LRU Eviction + RFC 8259 Telemetry for @agent/channel.
// 100% Pure Safe CP, Zero-FFI, Strict-RAII.

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec } from "cap:col";
import { ImPlatform, ImRateQuota } from "./signature.cp";

// ============================================================================
// 1. Constants, Safety Bounds & Error Set
// ============================================================================

pub const DEFAULT_TENANT_ID: string = "default";
pub const DEFAULT_MAX_TENANTS: usize = 1_024;
pub const MIN_MAX_BUCKETS: usize = 2;
pub const DEFAULT_MAX_BUCKETS: usize = 256;
pub const MAX_BUCKETS_LIMIT: usize = 16_384;

pub const DEFAULT_MAX_RETRY_AFTER_MS: i64 = 300_000;
pub const MIN_MAX_RETRY_AFTER_MS: i64 = 1_000;
pub const MAX_RETRY_AFTER_LIMIT_MS: i64 = 3_600_000;

pub const DEFAULT_CIRCUIT_BREAKER_THRESHOLD: u32 = 3;
pub const MAX_CIRCUIT_BREAKER_THRESHOLD: u32 = 64;
pub const DEFAULT_CIRCUIT_BASE_COOLDOWN_MS: i64 = 5_000;
pub const DEFAULT_CIRCUIT_MAX_COOLDOWN_MS: i64 = 300_000;

pub const MAX_COST_PER_ACQUIRE: u32 = 100_000;
pub const MAX_TENANT_ID_LEN: usize = 64;
pub const MAX_CHAT_ID_LEN: usize = 256;
pub const MAX_SCOPE_KEY_LEN: usize = 320;
pub const MAX_SLIDING_WINDOW_ENTRIES: usize = 2_048;

pub const MILLI_SCALE: u64 = 1_000;
const MICRO_SCALE: u64 = 1_000_000;
const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

pub err ImRateLimitError {
    InvalidTenantId,
    TenantNotFound,
    TenantAlreadyExists,
    TenantLimitExceeded,
    InvalidPolicy,
    InvalidScopeKey,
    InvalidChatId,
    InvalidInput,
    OutOfMemory,
}

// ============================================================================
// 2. Structured RateLimitDecision, CircuitState & Public Snapshots
// ============================================================================

/// Structured admission outcome returned by `ImRateLimiter`.
pub enum RateLimitDecision {
    Allowed,
    Throttled: { retry_after_ms: i64 },
    CircuitOpen: { retry_after_ms: i64 },

    fn isAllowed(): bool { return switch (_) { .Allowed => true, else => false }; }
    fn isThrottled(): bool { return switch (_) { .Throttled => true, else => false }; }
    fn isCircuitOpen(): bool { return switch (_) { .CircuitOpen => true, else => false }; }

    fn retryAfterMs(): i64 {
        return switch (_) {
            .Allowed => 0,
            .Throttled { retry_after_ms } => retry_after_ms,
            .CircuitOpen { retry_after_ms } => retry_after_ms,
        };
    }

    fn label(): string {
        return switch (_) {
            .Allowed => "allowed",
            .Throttled => "throttled",
            .CircuitOpen => "circuit_open",
        };
    }
}

pub enum CircuitState: u8 {
    Closed = 0, Open = 1, HalfOpen = 2,

    fn label(): string {
        return switch (_) { .Closed => "closed", .Open => "open", .HalfOpen => "half_open" };
    }
}

pub enum ThrottleReason: u8 {
    None = 0,
    TokenBucketEmpty = 1,
    SlidingWindowFull = 2,
    PlatformGlobalEmpty = 3,
    TenantBurstCap = 4,
    UpstreamRetryAfter = 5,
    CircuitBreakerOpen = 6,

    fn label(): string {
        return switch (_) {
            .None => "none",
            .TokenBucketEmpty => "token_bucket_empty",
            .SlidingWindowFull => "sliding_window_full",
            .PlatformGlobalEmpty => "platform_global_empty",
            .TenantBurstCap => "tenant_burst_cap",
            .UpstreamRetryAfter => "upstream_retry_after",
            .CircuitBreakerOpen => "circuit_breaker_open",
        };
    }
}

/// Detailed result returned by `ImRateLimiter.tryAcquire*`.
pub struct ImRateCheckResult {
    pub decision: RateLimitDecision,
    pub reason: ThrottleReason,
    pub platform: ImPlatform,
    pub scope_key_hash: u64,
    pub tokens_remaining_milli: u64,
    pub window_used: u32,
    pub window_limit: u32,
    pub consecutive_429s: u32,

    pub fn isAllowed(): bool { return _.decision.isAllowed(); }
    pub fn retryAfterMs(): i64 { return _.decision.retryAfterMs(); }
    pub fn tokensRemainingWhole(): u64 { return _.tokens_remaining_milli / MILLI_SCALE; }
}

/// Configuration for `ImRateLimiter` and per-tenant policies.
pub struct ImRateLimiterConfig {
    pub max_tenants: usize = DEFAULT_MAX_TENANTS,
    pub max_buckets: usize = DEFAULT_MAX_BUCKETS,
    pub max_retry_after_ms: i64 = DEFAULT_MAX_RETRY_AFTER_MS,
    pub circuit_breaker_threshold: u32 = DEFAULT_CIRCUIT_BREAKER_THRESHOLD,
    pub circuit_base_cooldown_ms: i64 = DEFAULT_CIRCUIT_BASE_COOLDOWN_MS,
    pub circuit_max_cooldown_ms: i64 = DEFAULT_CIRCUIT_MAX_COOLDOWN_MS,
    pub tenant_global_refill_per_sec: u32 = 0,
    pub tenant_global_burst: u32 = 0,

    pub static fn defaultConfig(): ImRateLimiterConfig { return ImRateLimiterConfig {}; }

    pub fn validate(): void!ImRateLimitError {
        if (_.max_tenants == 0) return ImRateLimitError.InvalidPolicy;
        if (_.max_buckets < MIN_MAX_BUCKETS || _.max_buckets > MAX_BUCKETS_LIMIT) return ImRateLimitError.InvalidPolicy;
        if (_.max_retry_after_ms < MIN_MAX_RETRY_AFTER_MS || _.max_retry_after_ms > MAX_RETRY_AFTER_LIMIT_MS) return ImRateLimitError.InvalidPolicy;
        if (_.circuit_breaker_threshold == 0 || _.circuit_breaker_threshold > MAX_CIRCUIT_BREAKER_THRESHOLD) return ImRateLimitError.InvalidPolicy;
        if (_.circuit_base_cooldown_ms <= 0 || _.circuit_max_cooldown_ms < _.circuit_base_cooldown_ms) return ImRateLimitError.InvalidPolicy;
        if ((_.tenant_global_refill_per_sec > 0) != (_.tenant_global_burst > 0)) return ImRateLimitError.InvalidPolicy;
    }

    pub fn hasTenantBurstCap(): bool {
        return _.tenant_global_refill_per_sec > 0 && _.tenant_global_burst > 0;
    }

    pub fn clampRetryAfterMs(retry_after_ms: i64): i64 {
        if (retry_after_ms <= 0) return 0;
        return if (retry_after_ms > _.max_retry_after_ms) _.max_retry_after_ms else retry_after_ms;
    }
}

/// Non-owning read-only inspection view of a single per-chat/scope bucket.
pub struct ImBucketSnapshot {
    pub platform: ImPlatform,
    pub scope_key: string,
    pub chat_id: string,
    pub tokens_milli: u64,
    pub capacity_milli: u64,
    pub window_used: u32,
    pub window_limit: u32,
    pub backoff_until_ms: i64,
    pub backoff_active: bool,
    pub circuit_state: CircuitState,
    pub circuit_open_until_ms: i64,
    pub consecutive_429s: u32,
    pub last_activity_ms: i64,
    pub lru_seq: u64,
    pub allowed_count: u64,
    pub throttled_count: u64,
    pub circuit_blocked_count: u64,
}

/// Aggregated metrics snapshot for a tenant inside `ImRateLimiter`.
pub struct ImRateLimiterStats {
    pub tenant_id: string,
    pub active_buckets: usize,
    pub active_platform_buckets: usize,
    pub custom_overrides_count: usize,
    pub allowed_total: u64,
    pub throttled_token_total: u64,
    pub throttled_window_total: u64,
    pub throttled_global_total: u64,
    pub throttled_tenant_burst_total: u64,
    pub throttled_retry_after_total: u64,
    pub circuit_open_total: u64,
    pub circuit_trips_total: u64,
    pub upstream_429_total: u64,
    pub evictions_total: u64,
    pub active_backoff_buckets: usize,
    pub open_circuit_buckets: usize,
}

// ============================================================================
// 3. HTTP Retry-After Parser & Scope Key Helpers
// ============================================================================

/// Parses an HTTP `Retry-After` delta-seconds header (`"2"`, `"0.5"`, `"120"`) into ms.
pub fn parseRetryAfterHeaderMs(raw: string): i64? {
    const clean = trimAscii(raw);
    if (clean.len == 0 || clean.len > 24) return null;
    let whole_secs: u64 = 0;
    let frac_ms: u64 = 0;
    let frac_scale: u64 = 100;
    let seen_dot = false;
    let seen_digit = false;
    let i: usize = 0;
    while (i < clean.len) : (i += 1) {
        const c = clean[i];
        if (c == '.') {
            if (seen_dot) return null;
            seen_dot = true;
            continue;
        }
        if (c < '0' || c > '9') return null;
        seen_digit = true;
        const digit: u64 = (c - '0') as u64;
        if (!seen_dot) {
            if (whole_secs > 1_000_000_000) return MAX_RETRY_AFTER_LIMIT_MS;
            whole_secs = whole_secs * 10 + digit;
        } else if (frac_scale > 0) {
            frac_ms += digit * frac_scale;
            frac_scale /= 10;
        }
    }
    if (!seen_digit) return null;
    const max_secs: u64 = (MAX_RETRY_AFTER_LIMIT_MS / 1000) as u64;
    if (whole_secs > max_secs) return MAX_RETRY_AFTER_LIMIT_MS;
    const total_ms: u64 = whole_secs * 1000 + frac_ms;
    const max_ms_u64: u64 = MAX_RETRY_AFTER_LIMIT_MS as u64;
    return (if (total_ms > max_ms_u64) max_ms_u64 else total_ms) as i64;
}

/// Builds a canonical scope key `"<platform>:<chat_id>"` inside an RAII `OwnedStr`.
pub fn formatScopeKey(alloc: std.mem.Allocator, platform: ImPlatform, chat_id: string): OwnedStr!ImRateLimitError {
    const clean_chat = try validateChatIdStrict(chat_id);
    const pname = platform.asName();
    let out = OwnedStr.init(alloc);
    out.reserve(pname.len + 1 + clean_chat.len) catch return ImRateLimitError.OutOfMemory;
    out.appendSlice(pname) catch return ImRateLimitError.OutOfMemory;
    out.appendByte(':') catch return ImRateLimitError.OutOfMemory;
    out.appendSlice(clean_chat) catch return ImRateLimitError.OutOfMemory;
    return out;
}

struct ParsedScope {
    platform: ImPlatform,
    chat_id: string,
}

fn parseScopeKey(scope_key: string): ParsedScope!ImRateLimitError {
    const clean = trimAscii(scope_key);
    if (clean.len == 0 || clean.len > MAX_SCOPE_KEY_LEN || hasControlChar(clean)) return ImRateLimitError.InvalidScopeKey;
    let colon_idx: usize? = null;
    let i: usize = 0;
    while (i < clean.len) : (i += 1) {
        if (clean[i] == ':') { colon_idx = i; break; }
    }
    if (idx := colon_idx) {
        const prefix = clean[0..idx];
        const rest = clean[idx + 1 ..];
        if (plat := ImPlatform.fromName(prefix)) {
            if (rest.len == 0 || rest.len > MAX_CHAT_ID_LEN) return ImRateLimitError.InvalidScopeKey;
            return ParsedScope { platform: plat, chat_id: rest };
        }
    }
    if (clean.len > MAX_CHAT_ID_LEN) return ImRateLimitError.InvalidScopeKey;
    return ParsedScope { platform: ImPlatform.GenericWebhook, chat_id: clean };
}

// ============================================================================
// 4. Internal Bucket & Tenant State Structures (Strict-RAII)
// ============================================================================

struct PlatformRuleOverride {
    platform: ImPlatform,
    quota: ImRateQuota,
}

struct SlidingWindowLog {
    timestamps: ManagedVec<i64>,

    static fn init(alloc: std.mem.Allocator): SlidingWindowLog {
        return SlidingWindowLog { timestamps: ManagedVec<i64>.init(alloc) };
    }

    fn deinit(*_) { _.timestamps.deinit(); }

    fn pruneExpired(*_, window_ms: i64, now_ms: i64) {
        if (window_ms <= 0 || _.timestamps.items.len == 0) return;
        const cutoff: i64 = saturatingSubI64(now_ms, window_ms);
        let drop_count: usize = 0;
        while (drop_count < _.timestamps.items.len && _.timestamps.items[drop_count] <= cutoff) drop_count += 1;
        if (drop_count == 0) return;
        if (drop_count >= _.timestamps.items.len) {
            _.timestamps.clearRetainingCapacity();
            return;
        }
        let dst: usize = 0;
        let src: usize = drop_count;
        while (src < _.timestamps.items.len) {
            _.timestamps.buf[dst] = _.timestamps.buf[src];
            dst += 1;
            src += 1;
        }
        _.timestamps.truncate(dst);
    }

    fn countActive(window_ms: i64, now_ms: i64): u32 {
        if (window_ms <= 0 || _.timestamps.items.len == 0) return 0;
        const cutoff: i64 = saturatingSubI64(now_ms, window_ms);
        let active: u32 = 0;
        let i: usize = 0;
        while (i < _.timestamps.items.len) : (i += 1) {
            if (_.timestamps.items[i] > cutoff) active += 1;
        }
        return active;
    }

    fn waitUntilSlotFreeMs(window_ms: i64, limit: u32, cost: u32, now_ms: i64): i64 {
        if (limit == 0 || window_ms <= 0) return 0;
        const cur: usize = _.timestamps.items.len;
        const need: usize = cost as usize;
        const lim: usize = limit as usize;
        if (cur + need <= lim) return 0;
        if (need > lim) return window_ms;
        const release_idx: usize = cur + need - lim - 1;
        const free_at = saturatingAddI64(_.timestamps.items[release_idx], window_ms);
        if (free_at <= now_ms) return 1;
        return saturatingSubI64(free_at, now_ms);
    }

    fn recordN(*_, count: u32, now_ms: i64): void!ImRateLimitError {
        const cap_n: u32 = if (count > (MAX_SLIDING_WINDOW_ENTRIES as u32)) (MAX_SLIDING_WINDOW_ENTRIES as u32) else count;
        _.timestamps.ensureUnusedCapacity(cap_n as usize) catch return ImRateLimitError.OutOfMemory;
        let k: u32 = 0;
        while (k < cap_n) : (k += 1) {
            if (_.timestamps.items.len >= MAX_SLIDING_WINDOW_ENTRIES) * = _.timestamps.orderedRemove(0);
            _.timestamps.appendAssumeCapacity(now_ms);
        }
    }
}

struct PlatformGlobalBucket {
    platform: ImPlatform,
    tokens_micro: u64,
    last_refill_ms: i64,
    last_activity_ms: i64,
    backoff_until_ms: i64,
    circuit_state: CircuitState,
    circuit_open_until_ms: i64,
    consecutive_429s: u32,
    half_open_probe_in_flight: bool,

    fn refill(*_, refill_milli_per_sec: u32, capacity_micro: u64, now_ms: i64) {
        if (_.tokens_micro > capacity_micro) _.tokens_micro = capacity_micro;
        if (now_ms <= _.last_refill_ms) return;
        const elapsed_u64: u64 = ((now_ms as i128) - (_.last_refill_ms as i128)) as u64;
        _.tokens_micro = computeRefilledMicro(_.tokens_micro, capacity_micro, refill_milli_per_sec, elapsed_u64);
        _.last_refill_ms = now_ms;
    }

    fn remainingBackoffMs(now_ms: i64): i64 {
        return if (_.backoff_until_ms > now_ms) saturatingSubI64(_.backoff_until_ms, now_ms) else 0;
    }

    fn remainingCircuitMs(now_ms: i64): i64 {
        return if (_.circuit_state == .Open && _.circuit_open_until_ms > now_ms) saturatingSubI64(_.circuit_open_until_ms, now_ms) else 0;
    }
}

struct ScopeBucket {
    scope_key: OwnedStr,
    platform: ImPlatform,
    chat_id: OwnedStr,
    scope_hash: u64,
    tokens_micro: u64,
    last_refill_ms: i64,
    last_activity_ms: i64,
    lru_seq: u64,
    backoff_until_ms: i64,
    circuit_state: CircuitState,
    circuit_open_until_ms: i64,
    consecutive_429s: u32,
    half_open_probe_in_flight: bool,
    window: SlidingWindowLog,
    allowed_count: u64,
    throttled_count: u64,
    circuit_blocked_count: u64,

    fn deinit(*_) {
        _.scope_key.deinit();
        _.chat_id.deinit();
        _.window.deinit();
    }

    fn matches(platform: ImPlatform, chat_id: string): bool {
        return _.platform == platform && std.mem.eql(u8, _.chat_id.asSlice(), chat_id);
    }

    fn refill(*_, refill_milli_per_sec: u32, capacity_micro: u64, now_ms: i64) {
        if (_.tokens_micro > capacity_micro) _.tokens_micro = capacity_micro;
        if (now_ms <= _.last_refill_ms) return;
        const elapsed_u64: u64 = ((now_ms as i128) - (_.last_refill_ms as i128)) as u64;
        _.tokens_micro = computeRefilledMicro(_.tokens_micro, capacity_micro, refill_milli_per_sec, elapsed_u64);
        _.last_refill_ms = now_ms;
    }

    fn remainingBackoffMs(now_ms: i64): i64 {
        return if (_.backoff_until_ms > now_ms) saturatingSubI64(_.backoff_until_ms, now_ms) else 0;
    }

    fn remainingCircuitMs(now_ms: i64): i64 {
        return if (_.circuit_state == .Open && _.circuit_open_until_ms > now_ms) saturatingSubI64(_.circuit_open_until_ms, now_ms) else 0;
    }

    fn hasActiveGuard(now_ms: i64): bool {
        return _.backoff_until_ms > now_ms || (_.circuit_state == .Open && _.circuit_open_until_ms > now_ms);
    }
}

struct TenantLimiterState {
    tenant_id: OwnedStr,
    config: ImRateLimiterConfig,
    overrides: ManagedVec<PlatformRuleOverride>,
    platform_buckets: ManagedVec<PlatformGlobalBucket>,
    scope_buckets: ManagedVec<ScopeBucket>,
    next_lru_seq: u64,
    global_tokens_micro: u64,
    global_last_refill_ms: i64,
    global_initialized: bool,
    last_observed_ms: i64,
    allowed_total: u64,
    throttled_token_total: u64,
    throttled_window_total: u64,
    throttled_global_total: u64,
    throttled_tenant_burst_total: u64,
    throttled_retry_after_total: u64,
    circuit_open_total: u64,
    circuit_trips_total: u64,
    upstream_429_total: u64,
    evictions_total: u64,

    fn deinit(*_) {
        let i: usize = 0;
        while (i < _.scope_buckets.items.len) : (i += 1) _.scope_buckets.items[i].deinit();
        _.scope_buckets.deinit();
        _.platform_buckets.deinit();
        _.overrides.deinit();
        _.tenant_id.deinit();
    }

    fn observeTime(*_, now_ms: i64) {
        if (now_ms > _.last_observed_ms) _.last_observed_ms = now_ms;
    }

    fn nextSeq(*_): u64 {
        _.next_lru_seq += 1;
        return _.next_lru_seq;
    }

    fn findOverrideIndex(platform: ImPlatform): usize? {
        let i: usize = 0;
        while (i < _.overrides.items.len) : (i += 1) {
            if (_.overrides.items[i].platform == platform) return i;
        }
        return null;
    }

    fn resolveQuota(platform: ImPlatform): ImRateQuota {
        if (idx := _.findOverrideIndex(platform)) return _.overrides.items[idx].quota;
        return platform.defaultRateQuota();
    }

    fn findPlatformBucketIndex(platform: ImPlatform): usize? {
        let i: usize = 0;
        while (i < _.platform_buckets.items.len) : (i += 1) {
            if (_.platform_buckets.items[i].platform == platform) return i;
        }
        return null;
    }

    fn findScopeBucketIndex(platform: ImPlatform, chat_id: string): usize? {
        let i: usize = 0;
        while (i < _.scope_buckets.items.len) : (i += 1) {
            if (_.scope_buckets.items[i].matches(platform, chat_id)) return i;
        }
        return null;
    }

    fn hasScopeOnPlatform(platform: ImPlatform): bool {
        let i: usize = 0;
        while (i < _.scope_buckets.items.len) : (i += 1) {
            if (_.scope_buckets.items[i].platform == platform) return true;
        }
        return false;
    }

    fn refillTenantGlobal(*_, now_ms: i64) {
        if (!_.config.hasTenantBurstCap()) return;
        const cap_micro: u64 = (_.config.tenant_global_burst as u64) * MICRO_SCALE;
        if (!_.global_initialized) {
            _.global_tokens_micro = cap_micro;
            _.global_last_refill_ms = now_ms;
            _.global_initialized = true;
            return;
        }
        if (_.global_tokens_micro > cap_micro) _.global_tokens_micro = cap_micro;
        if (now_ms <= _.global_last_refill_ms) return;
        const elapsed_u64: u64 = ((now_ms as i128) - (_.global_last_refill_ms as i128)) as u64;
        _.global_tokens_micro = computeRefilledMicro(_.global_tokens_micro, cap_micro, _.config.tenant_global_refill_per_sec * 1_000, elapsed_u64);
        _.global_last_refill_ms = now_ms;
    }

    fn pickLruEvictionIndex(now_ms: i64): usize? {
        if (_.scope_buckets.items.len == 0) return null;
        let best_unguarded: usize? = null;
        let best_unguarded_seq: u64 = std.math.maxInt(u64);
        let best_any: usize = 0;
        let best_any_seq: u64 = _.scope_buckets.items[0].lru_seq;
        let i: usize = 0;
        while (i < _.scope_buckets.items.len) : (i += 1) {
            const b = _.scope_buckets.items[i];
            if (b.lru_seq < best_any_seq) { best_any_seq = b.lru_seq; best_any = i; }
            if (!b.hasActiveGuard(now_ms) && b.lru_seq < best_unguarded_seq) {
                best_unguarded_seq = b.lru_seq;
                best_unguarded = i;
            }
        }
        if (idx := best_unguarded) return idx;
        return best_any;
    }

    fn countActiveBackoffs(now_ms: i64): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.scope_buckets.items.len) : (i += 1) { if (_.scope_buckets.items[i].backoff_until_ms > now_ms) count += 1; }
        let p: usize = 0;
        while (p < _.platform_buckets.items.len) : (p += 1) { if (_.platform_buckets.items[p].backoff_until_ms > now_ms) count += 1; }
        return count;
    }

    fn countOpenCircuits(now_ms: i64): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.scope_buckets.items.len) : (i += 1) {
            if (_.scope_buckets.items[i].circuit_state == .Open && _.scope_buckets.items[i].circuit_open_until_ms > now_ms) count += 1;
        }
        let p: usize = 0;
        while (p < _.platform_buckets.items.len) : (p += 1) {
            if (_.platform_buckets.items[p].circuit_state == .Open && _.platform_buckets.items[p].circuit_open_until_ms > now_ms) count += 1;
        }
        return count;
    }

    fn computeStats(now_ms: i64): ImRateLimiterStats {
        return ImRateLimiterStats {
            tenant_id: _.tenant_id.asSlice(),
            active_buckets: _.scope_buckets.items.len,
            active_platform_buckets: _.platform_buckets.items.len,
            custom_overrides_count: _.overrides.items.len,
            allowed_total: _.allowed_total,
            throttled_token_total: _.throttled_token_total,
            throttled_window_total: _.throttled_window_total,
            throttled_global_total: _.throttled_global_total,
            throttled_tenant_burst_total: _.throttled_tenant_burst_total,
            throttled_retry_after_total: _.throttled_retry_after_total,
            circuit_open_total: _.circuit_open_total,
            circuit_trips_total: _.circuit_trips_total,
            upstream_429_total: _.upstream_429_total,
            evictions_total: _.evictions_total,
            active_backoff_buckets: _.countActiveBackoffs(now_ms),
            open_circuit_buckets: _.countOpenCircuits(now_ms),
        };
    }

    fn clearAllBuckets(*_): usize {
        const removed = _.scope_buckets.items.len;
        let i: usize = 0;
        while (i < _.scope_buckets.items.len) : (i += 1) _.scope_buckets.items[i].deinit();
        _.scope_buckets.clearRetainingCapacity();
        _.platform_buckets.clearRetainingCapacity();
        _.global_initialized = false;
        _.global_tokens_micro = 0;
        return removed;
    }
}

// ============================================================================
// 5. Multi-Platform IM Rate Limiter Engine (`ImRateLimiter`)
// ============================================================================

/// Multi-platform, multi-tenant IM outbound rate limiter combining dual-tier token
/// buckets, per-chat sliding windows, HTTP 429 `Retry-After` backoff with automatic
/// circuit breaker, and deterministic LRU eviction under `max_buckets`.
pub struct ImRateLimiter {
    alloc: std.mem.Allocator,
    released: bool,
    default_config: ImRateLimiterConfig,
    tenants: ManagedVec<TenantLimiterState>,

    pub static fn init(alloc: std.mem.Allocator): ImRateLimiter {
        return ImRateLimiter {
            alloc: alloc, released: false,
            default_config: ImRateLimiterConfig.defaultConfig(),
            tenants: ManagedVec<TenantLimiterState>.init(alloc),
        };
    }

    pub static fn initWithConfig(alloc: std.mem.Allocator, cfg: ImRateLimiterConfig): ImRateLimiter!ImRateLimitError {
        try cfg.validate();
        return ImRateLimiter {
            alloc: alloc, released: false, default_config: cfg,
            tenants: ManagedVec<TenantLimiterState>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        if (_.released) return;
        _.released = true;
        let i: usize = 0;
        while (i < _.tenants.items.len) : (i += 1) _.tenants.items[i].deinit();
        _.tenants.deinit();
    }

    ~init() { _.deinit(); }

    pub fn tenantCount(): usize { return _.tenants.items.len; }
    pub fn hasTenant(tenant_id: string): bool { return _.findTenantIndex(tenant_id) != null; }

    // ------------------------------------------------------------------------
    // Tenant & Policy Management
    // ------------------------------------------------------------------------

    pub fn registerTenant(*_, tenant_id: string, cfg: ImRateLimiterConfig): void!ImRateLimitError {
        try validateTenantIdStrict(tenant_id);
        try cfg.validate();
        if (_.findTenantIndex(tenant_id) != null) return ImRateLimitError.TenantAlreadyExists;
        if (_.tenants.items.len >= _.default_config.max_tenants) return ImRateLimitError.TenantLimitExceeded;
        _.tenants.ensureUnusedCapacity(1) catch return ImRateLimitError.OutOfMemory;
        let tid = OwnedStr.fromSlice(_.alloc, tenant_id) catch return ImRateLimitError.OutOfMemory;
        let overrides = ManagedVec<PlatformRuleOverride>.init(_.alloc);
        let p_buckets = ManagedVec<PlatformGlobalBucket>.init(_.alloc);
        let s_buckets = ManagedVec<ScopeBucket>.init(_.alloc);
        _.tenants.appendAssumeCapacity(TenantLimiterState {
            tenant_id: move tid, config: cfg,
            overrides: move overrides, platform_buckets: move p_buckets, scope_buckets: move s_buckets,
            next_lru_seq: 0, global_tokens_micro: 0, global_last_refill_ms: 0,
            global_initialized: false, last_observed_ms: 0, allowed_total: 0,
            throttled_token_total: 0, throttled_window_total: 0, throttled_global_total: 0,
            throttled_tenant_burst_total: 0, throttled_retry_after_total: 0,
            circuit_open_total: 0, circuit_trips_total: 0, upstream_429_total: 0, evictions_total: 0,
        });
    }

    pub fn updateTenantConfig(*_, tenant_id: string, cfg: ImRateLimiterConfig): void!ImRateLimitError {
        try cfg.validate();
        let tenant = try _.requireTenantMut(tenant_id);
        tenant.config = cfg;
        if (cfg.hasTenantBurstCap()) {
            const cap_micro: u64 = (cfg.tenant_global_burst as u64) * MICRO_SCALE;
            if (tenant.global_initialized && tenant.global_tokens_micro > cap_micro) tenant.global_tokens_micro = cap_micro;
        } else {
            tenant.global_initialized = false;
            tenant.global_tokens_micro = 0;
        }
        while (tenant.scope_buckets.items.len > cfg.max_buckets) {
            if (evict_idx := tenant.pickLruEvictionIndex(tenant.last_observed_ms)) {
                if (removed := tenant.scope_buckets.orderedRemove(evict_idx)) {
                    let item = removed;
                    item.deinit();
                    tenant.evictions_total += 1;
                }
            } else { break; }
        }
    }

    pub fn removeTenant(*_, tenant_id: string): void!ImRateLimitError {
        try validateTenantIdStrict(tenant_id);
        const idx = _.findTenantIndex(tenant_id) orelse return ImRateLimitError.TenantNotFound;
        if (removed := _.tenants.orderedRemove(idx)) {
            let t = removed;
            t.deinit();
        }
    }

    pub fn setPlatformQuota(*_, platform: ImPlatform, quota: ImRateQuota): void!ImRateLimitError {
        * = try _.ensureDefaultTenant();
        try _.setTenantPlatformQuota(DEFAULT_TENANT_ID, platform, quota);
    }

    pub fn setTenantPlatformQuota(*_, tenant_id: string, platform: ImPlatform, quota: ImRateQuota): void!ImRateLimitError {
        quota.validate() catch return ImRateLimitError.InvalidPolicy;
        let tenant = try _.requireTenantMut(tenant_id);
        if (idx := tenant.findOverrideIndex(platform)) {
            tenant.overrides.items[idx].quota = quota;
            return;
        }
        tenant.overrides.push(PlatformRuleOverride { platform: platform, quota: quota }) catch return ImRateLimitError.OutOfMemory;
    }

    pub fn removeTenantPlatformQuota(*_, tenant_id: string, platform: ImPlatform): bool!ImRateLimitError {
        let tenant = try _.requireTenantMut(tenant_id);
        const idx = tenant.findOverrideIndex(platform) orelse return false;
        * = tenant.overrides.orderedRemove(idx);
        return true;
    }

    pub fn getEffectiveQuota(tenant_id: string, platform: ImPlatform): ImRateQuota!ImRateLimitError {
        const idx = try _.requireTenantIndex(tenant_id);
        return _.tenants.items[idx].resolveQuota(platform);
    }

    // ------------------------------------------------------------------------
    // Core Token Acquisition (Dual-Tier Token Bucket + Sliding Window + Circuit)
    // ------------------------------------------------------------------------

    pub fn tryAcquire(*_, platform: ImPlatform, chat_id: string, now_ms: i64): ImRateCheckResult!ImRateLimitError {
        * = try _.ensureDefaultTenant();
        return try _.tryAcquireForTenant(DEFAULT_TENANT_ID, platform, chat_id, 1, now_ms);
    }

    pub fn checkDecision(*_, platform: ImPlatform, chat_id: string, now_ms: i64): RateLimitDecision!ImRateLimitError {
        const res = try _.tryAcquire(platform, chat_id, now_ms);
        return res.decision;
    }

    pub fn tryAcquireCost(*_, platform: ImPlatform, chat_id: string, cost: u32, now_ms: i64): ImRateCheckResult!ImRateLimitError {
        * = try _.ensureDefaultTenant();
        return try _.tryAcquireForTenant(DEFAULT_TENANT_ID, platform, chat_id, cost, now_ms);
    }

    pub fn tryAcquireForTenant(
        *_,
        tenant_id: string,
        platform: ImPlatform,
        chat_id: string,
        cost: u32,
        now_ms: i64,
    ): ImRateCheckResult!ImRateLimitError {
        const clean_chat = try validateChatIdStrict(chat_id);
        if (cost == 0 || cost > MAX_COST_PER_ACQUIRE) return ImRateLimitError.InvalidInput;

        let tenant = try _.requireTenantMut(tenant_id);
        tenant.observeTime(now_ms);
        const quota = tenant.resolveQuota(platform);

        const s_idx = try _.getOrCreateScopeBucketIndex(tenant, platform, clean_chat, quota, now_ms);
        const p_idx = try _.getOrCreatePlatformBucketIndex(tenant, platform, quota, now_ms);
        let sb = &tenant.scope_buckets.items[s_idx];
        let pb = &tenant.platform_buckets.items[p_idx];

        sb.lru_seq = tenant.nextSeq();
        sb.last_activity_ms = now_ms;
        pb.last_activity_ms = now_ms;

        // 1. Circuit breaker guard (scope-level & platform-global).
        if (sb.circuit_state == .Open) {
            const rem = sb.remainingCircuitMs(now_ms);
            if (rem > 0) {
                sb.circuit_blocked_count += 1;
                tenant.circuit_open_total += 1;
                return makeResult(.CircuitOpen { retry_after_ms: rem }, .CircuitBreakerOpen, platform, sb, pb, quota, now_ms);
            }
            sb.circuit_state = .HalfOpen;
            sb.half_open_probe_in_flight = false;
        }
        if (pb.circuit_state == .Open) {
            const rem = pb.remainingCircuitMs(now_ms);
            if (rem > 0) {
                sb.circuit_blocked_count += 1;
                tenant.circuit_open_total += 1;
                return makeResult(.CircuitOpen { retry_after_ms: rem }, .CircuitBreakerOpen, platform, sb, pb, quota, now_ms);
            }
            pb.circuit_state = .HalfOpen;
            pb.half_open_probe_in_flight = false;
        }
        if (sb.circuit_state == .HalfOpen && sb.half_open_probe_in_flight) {
            const probe_wait = if (tenant.config.circuit_base_cooldown_ms > 1_000) 1_000 else tenant.config.circuit_base_cooldown_ms;
            sb.circuit_blocked_count += 1;
            tenant.circuit_open_total += 1;
            return makeResult(.CircuitOpen { retry_after_ms: probe_wait }, .CircuitBreakerOpen, platform, sb, pb, quota, now_ms);
        }

        // 2. Active upstream HTTP 429 Retry-After backoff guard.
        const s_backoff = sb.remainingBackoffMs(now_ms);
        const p_backoff = pb.remainingBackoffMs(now_ms);
        const max_backoff = if (s_backoff >= p_backoff) s_backoff else p_backoff;
        if (max_backoff > 0) {
            sb.throttled_count += 1;
            tenant.throttled_retry_after_total += 1;
            return makeResult(.Throttled { retry_after_ms: max_backoff }, .UpstreamRetryAfter, platform, sb, pb, quota, now_ms);
        }
        if (sb.backoff_until_ms > 0 && sb.backoff_until_ms <= now_ms) sb.backoff_until_ms = 0;
        if (pb.backoff_until_ms > 0 && pb.backoff_until_ms <= now_ms) pb.backoff_until_ms = 0;

        // 3. Exact micro-token refill on all active tiers.
        sb.refill(quota.per_chat_refill_milli_per_sec, (quota.per_chat_burst as u64) * MICRO_SCALE, now_ms);
        pb.refill(quota.global_refill_milli_per_sec, (quota.global_burst as u64) * MICRO_SCALE, now_ms);
        tenant.refillTenantGlobal(now_ms);

        // 4. Per-chat sliding window enforcement (Feishu 50/min, DingTalk/WeCom 20/min, Discord 5/5s).
        if (quota.hasSlidingWindow()) {
            sb.window.pruneExpired(quota.per_chat_window_ms, now_ms);
            const win_wait = sb.window.waitUntilSlotFreeMs(quota.per_chat_window_ms, quota.per_chat_window_limit, cost, now_ms);
            if (win_wait > 0) {
                sb.throttled_count += 1;
                tenant.throttled_window_total += 1;
                return makeResult(.Throttled { retry_after_ms: win_wait }, .SlidingWindowFull, platform, sb, pb, quota, now_ms);
            }
        }

        const cost_micro: u64 = (cost as u64) * MICRO_SCALE;

        // 5. Optional tenant-wide aggregate burst cap.
        if (tenant.config.hasTenantBurstCap() && tenant.global_tokens_micro < cost_micro) {
            const wait_tenant = computeWaitMsMicro(tenant.global_tokens_micro, cost_micro, tenant.config.tenant_global_refill_per_sec * 1_000);
            sb.throttled_count += 1;
            tenant.throttled_tenant_burst_total += 1;
            return makeResult(.Throttled { retry_after_ms: wait_tenant }, .TenantBurstCap, platform, sb, pb, quota, now_ms);
        }

        // 6. Atomic dual-tier token balance check.
        const chat_short = sb.tokens_micro < cost_micro;
        const glob_short = pb.tokens_micro < cost_micro;
        if (chat_short || glob_short) {
            let wait_ms: i64 = 0;
            let reason = ThrottleReason.TokenBucketEmpty;
            if (chat_short) {
                const w = computeWaitMsMicro(sb.tokens_micro, cost_micro, quota.per_chat_refill_milli_per_sec);
                if (w > wait_ms) wait_ms = w;
            }
            if (glob_short) {
                const w = computeWaitMsMicro(pb.tokens_micro, cost_micro, quota.global_refill_milli_per_sec);
                if (w > wait_ms || !chat_short) {
                    if (w > wait_ms) wait_ms = w;
                    reason = ThrottleReason.PlatformGlobalEmpty;
                }
            }
            sb.throttled_count += 1;
            if (reason == .PlatformGlobalEmpty) tenant.throttled_global_total += 1;
            else tenant.throttled_token_total += 1;
            return makeResult(.Throttled { retry_after_ms: wait_ms }, reason, platform, sb, pb, quota, now_ms);
        }

        // 7. Commit sliding window & deduct tokens atomically.
        if (quota.hasSlidingWindow()) try sb.window.recordN(cost, now_ms);
        sb.tokens_micro -= cost_micro;
        pb.tokens_micro -= cost_micro;
        if (tenant.config.hasTenantBurstCap()) tenant.global_tokens_micro -= cost_micro;
        if (sb.circuit_state == .HalfOpen) sb.half_open_probe_in_flight = true;
        if (pb.circuit_state == .HalfOpen) pb.half_open_probe_in_flight = true;
        sb.allowed_count += 1;
        tenant.allowed_total += 1;
        return makeResult(.Allowed, .None, platform, sb, pb, quota, now_ms);
    }

    // ------------------------------------------------------------------------
    // HTTP 429 Retry-After Backoff & Circuit Breaker Control
    // ------------------------------------------------------------------------

    pub fn recordRetryAfterMs(*_, scope_key: string, retry_after_ms: i64, now_ms: i64): void!ImRateLimitError {
        * = try _.ensureDefaultTenant();
        const parsed = try parseScopeKey(scope_key);
        try _.recordTenantRetryAfterMs(DEFAULT_TENANT_ID, parsed.platform, parsed.chat_id, retry_after_ms, now_ms);
    }

    pub fn recordPlatformRetryAfterMs(*_, platform: ImPlatform, chat_id: string, retry_after_ms: i64, now_ms: i64): void!ImRateLimitError {
        * = try _.ensureDefaultTenant();
        try _.recordTenantRetryAfterMs(DEFAULT_TENANT_ID, platform, chat_id, retry_after_ms, now_ms);
    }

    pub fn recordTenantRetryAfterMs(
        *_,
        tenant_id: string,
        platform: ImPlatform,
        chat_id: string,
        retry_after_ms: i64,
        now_ms: i64,
    ): void!ImRateLimitError {
        const clean_chat = try validateChatIdStrict(chat_id);
        if (retry_after_ms < 0) return ImRateLimitError.InvalidInput;

        let tenant = try _.requireTenantMut(tenant_id);
        tenant.observeTime(now_ms);
        const quota = tenant.resolveQuota(platform);
        const clamped_ms = tenant.config.clampRetryAfterMs(retry_after_ms);
        const deadline_ms = saturatingAddI64(now_ms, clamped_ms);

        if (std.mem.eql(u8, clean_chat, "*")) {
            const p_idx = try _.getOrCreatePlatformBucketIndex(tenant, platform, quota, now_ms);
            let pb = &tenant.platform_buckets.items[p_idx];
            if (deadline_ms > pb.backoff_until_ms) pb.backoff_until_ms = deadline_ms;
            pb.tokens_micro = 0;
            pb.last_refill_ms = now_ms;
            pb.last_activity_ms = now_ms;
            pb.consecutive_429s +|= 1;
            pb.half_open_probe_in_flight = false;
            tenant.upstream_429_total += 1;
            if (pb.consecutive_429s >= tenant.config.circuit_breaker_threshold) {
                const open_until = saturatingAddI64(now_ms, computeCircuitCooldownMs(tenant.config, pb.consecutive_429s, clamped_ms));
                if (pb.circuit_state != .Open) tenant.circuit_trips_total += 1;
                pb.circuit_state = .Open;
                if (open_until > pb.circuit_open_until_ms) pb.circuit_open_until_ms = open_until;
            }
            return;
        }

        const s_idx = try _.getOrCreateScopeBucketIndex(tenant, platform, clean_chat, quota, now_ms);
        let sb = &tenant.scope_buckets.items[s_idx];
        sb.lru_seq = tenant.nextSeq();
        if (deadline_ms > sb.backoff_until_ms) sb.backoff_until_ms = deadline_ms;
        sb.tokens_micro = 0;
        sb.last_refill_ms = now_ms;
        sb.last_activity_ms = now_ms;
        sb.consecutive_429s +|= 1;
        sb.half_open_probe_in_flight = false;
        tenant.upstream_429_total += 1;
        if (sb.consecutive_429s >= tenant.config.circuit_breaker_threshold) {
            const open_until = saturatingAddI64(now_ms, computeCircuitCooldownMs(tenant.config, sb.consecutive_429s, clamped_ms));
            if (sb.circuit_state != .Open) tenant.circuit_trips_total += 1;
            sb.circuit_state = .Open;
            if (open_until > sb.circuit_open_until_ms) sb.circuit_open_until_ms = open_until;
        }
    }

    pub fn recordSuccess(*_, platform: ImPlatform, chat_id: string, now_ms: i64) {
        _.recordTenantSuccess(DEFAULT_TENANT_ID, platform, chat_id, now_ms);
    }

    pub fn recordTenantSuccess(*_, tenant_id: string, platform: ImPlatform, chat_id: string, now_ms: i64) {
        const t_idx = _.findTenantIndex(tenant_id) orelse return;
        let tenant = &_.tenants.items[t_idx];
        tenant.observeTime(now_ms);
        if (s_idx := tenant.findScopeBucketIndex(platform, chat_id)) {
            let sb = &tenant.scope_buckets.items[s_idx];
            sb.consecutive_429s = 0;
            sb.circuit_state = .Closed;
            sb.circuit_open_until_ms = 0;
            sb.half_open_probe_in_flight = false;
            sb.last_activity_ms = now_ms;
        }
        if (p_idx := tenant.findPlatformBucketIndex(platform)) {
            let pb = &tenant.platform_buckets.items[p_idx];
            pb.consecutive_429s = 0;
            pb.circuit_state = .Closed;
            pb.circuit_open_until_ms = 0;
            pb.half_open_probe_in_flight = false;
            pb.last_activity_ms = now_ms;
        }
    }

    pub fn clearBackoff(*_, tenant_id: string, platform: ImPlatform, chat_id: string): bool!ImRateLimitError {
        const clean_chat = try validateChatIdStrict(chat_id);
        let tenant = try _.requireTenantMut(tenant_id);
        if (std.mem.eql(u8, clean_chat, "*")) {
            const p_idx = tenant.findPlatformBucketIndex(platform) orelse return false;
            let pb = &tenant.platform_buckets.items[p_idx];
            const had = pb.backoff_until_ms > 0 || pb.circuit_state != .Closed;
            pb.backoff_until_ms = 0;
            pb.circuit_state = .Closed;
            pb.circuit_open_until_ms = 0;
            pb.consecutive_429s = 0;
            pb.half_open_probe_in_flight = false;
            return had;
        }
        const s_idx = tenant.findScopeBucketIndex(platform, clean_chat) orelse return false;
        let sb = &tenant.scope_buckets.items[s_idx];
        const had = sb.backoff_until_ms > 0 || sb.circuit_state != .Closed;
        sb.backoff_until_ms = 0;
        sb.circuit_state = .Closed;
        sb.circuit_open_until_ms = 0;
        sb.consecutive_429s = 0;
        sb.half_open_probe_in_flight = false;
        return had;
    }

    // ------------------------------------------------------------------------
    // Maintenance, Inspection & RFC 8259 Stats Telemetry
    // ------------------------------------------------------------------------

    pub fn pruneIdleBuckets(*_, tenant_id: string, idle_before_ms: i64): usize!ImRateLimitError {
        let tenant = try _.requireTenantMut(tenant_id);
        let pruned: usize = 0;
        let i: usize = 0;
        while (i < tenant.scope_buckets.items.len) {
            const b = tenant.scope_buckets.items[i];
            if (b.last_activity_ms < idle_before_ms && !b.hasActiveGuard(idle_before_ms)) {
                if (removed := tenant.scope_buckets.orderedRemove(i)) {
                    let item = removed;
                    item.deinit();
                    pruned += 1;
                }
            } else { i += 1; }
        }
        let p: usize = 0;
        while (p < tenant.platform_buckets.items.len) {
            const pb = tenant.platform_buckets.items[p];
            const guarded = pb.backoff_until_ms > idle_before_ms || (pb.circuit_state == .Open && pb.circuit_open_until_ms > idle_before_ms);
            if (pb.last_activity_ms < idle_before_ms && !guarded && !tenant.hasScopeOnPlatform(pb.platform)) {
                * = tenant.platform_buckets.orderedRemove(p);
            } else { p += 1; }
        }
        return pruned;
    }

    pub fn resetTenantBuckets(*_, tenant_id: string): usize!ImRateLimitError {
        let tenant = try _.requireTenantMut(tenant_id);
        return tenant.clearAllBuckets();
    }

    pub fn peekBucket(tenant_id: string, platform: ImPlatform, chat_id: string, now_ms: i64): (ImBucketSnapshot?)!ImRateLimitError {
        const clean_chat = try validateChatIdStrict(chat_id);
        const t_idx = try _.requireTenantIndex(tenant_id);
        const tenant = _.tenants.items[t_idx];
        const s_idx = tenant.findScopeBucketIndex(platform, clean_chat) orelse return null;
        const sb = tenant.scope_buckets.items[s_idx];
        const quota = tenant.resolveQuota(platform);
        const cap_micro: u64 = (quota.per_chat_burst as u64) * MICRO_SCALE;
        let proj_micro = if (sb.tokens_micro > cap_micro) cap_micro else sb.tokens_micro;
        if (now_ms > sb.last_refill_ms) {
            const elapsed_u64: u64 = ((now_ms as i128) - (sb.last_refill_ms as i128)) as u64;
            proj_micro = computeRefilledMicro(proj_micro, cap_micro, quota.per_chat_refill_milli_per_sec, elapsed_u64);
        }
        const eff_circuit: CircuitState = if (sb.circuit_state == .Open && sb.circuit_open_until_ms <= now_ms) .HalfOpen else sb.circuit_state;
        return ImBucketSnapshot {
            platform: sb.platform, scope_key: sb.scope_key.asSlice(), chat_id: sb.chat_id.asSlice(),
            tokens_milli: proj_micro / 1_000, capacity_milli: quota.perChatCapacityMilli(),
            window_used: sb.window.countActive(quota.per_chat_window_ms, now_ms), window_limit: quota.per_chat_window_limit,
            backoff_until_ms: sb.backoff_until_ms, backoff_active: sb.backoff_until_ms > now_ms,
            circuit_state: eff_circuit, circuit_open_until_ms: sb.circuit_open_until_ms,
            consecutive_429s: sb.consecutive_429s, last_activity_ms: sb.last_activity_ms,
            lru_seq: sb.lru_seq, allowed_count: sb.allowed_count,
            throttled_count: sb.throttled_count, circuit_blocked_count: sb.circuit_blocked_count,
        };
    }

    pub fn stats(now_ms: i64): ImRateLimiterStats {
        if (idx := _.findTenantIndex(DEFAULT_TENANT_ID)) {
            return _.tenants.items[idx].computeStats(now_ms);
        }
        return ImRateLimiterStats {
            tenant_id: DEFAULT_TENANT_ID, active_buckets: 0, active_platform_buckets: 0,
            custom_overrides_count: 0, allowed_total: 0, throttled_token_total: 0,
            throttled_window_total: 0, throttled_global_total: 0, throttled_tenant_burst_total: 0,
            throttled_retry_after_total: 0, circuit_open_total: 0, circuit_trips_total: 0,
            upstream_429_total: 0, evictions_total: 0, active_backoff_buckets: 0, open_circuit_buckets: 0,
        };
    }

    pub fn tenantStats(tenant_id: string, now_ms: i64): ImRateLimiterStats!ImRateLimitError {
        const idx = try _.requireTenantIndex(tenant_id);
        return _.tenants.items[idx].computeStats(now_ms);
    }

    pub fn statsJson(alloc: std.mem.Allocator, tenant_id: string, now_ms: i64): OwnedStr!ImRateLimitError {
        const st = try _.tenantStats(tenant_id, now_ms);
        let out = OwnedStr.init(alloc);
        try rlAppend(&out, "{");
        try rlAppendJsonStr(&out, "\"tenant_id\":", st.tenant_id);
        try rlAppendJsonU64(&out, ",\"active_buckets\":", st.active_buckets as u64);
        try rlAppendJsonU64(&out, ",\"active_platform_buckets\":", st.active_platform_buckets as u64);
        try rlAppendJsonU64(&out, ",\"custom_overrides_count\":", st.custom_overrides_count as u64);
        try rlAppendJsonU64(&out, ",\"allowed_total\":", st.allowed_total);
        try rlAppendJsonU64(&out, ",\"throttled_token_total\":", st.throttled_token_total);
        try rlAppendJsonU64(&out, ",\"throttled_window_total\":", st.throttled_window_total);
        try rlAppendJsonU64(&out, ",\"throttled_global_total\":", st.throttled_global_total);
        try rlAppendJsonU64(&out, ",\"throttled_tenant_burst_total\":", st.throttled_tenant_burst_total);
        try rlAppendJsonU64(&out, ",\"throttled_retry_after_total\":", st.throttled_retry_after_total);
        try rlAppendJsonU64(&out, ",\"circuit_open_total\":", st.circuit_open_total);
        try rlAppendJsonU64(&out, ",\"circuit_trips_total\":", st.circuit_trips_total);
        try rlAppendJsonU64(&out, ",\"upstream_429_total\":", st.upstream_429_total);
        try rlAppendJsonU64(&out, ",\"evictions_total\":", st.evictions_total);
        try rlAppendJsonU64(&out, ",\"active_backoff_buckets\":", st.active_backoff_buckets as u64);
        try rlAppendJsonU64(&out, ",\"open_circuit_buckets\":", st.open_circuit_buckets as u64);
        try rlAppend(&out, "}");
        return out;
    }

    // ------------------------------------------------------------------------
    // Internal Bucket Lookup & LRU Allocation
    // ------------------------------------------------------------------------

    fn ensureDefaultTenant(*_): (*TenantLimiterState)!ImRateLimitError {
        if (idx := _.findTenantIndex(DEFAULT_TENANT_ID)) return &_.tenants.items[idx];
        try _.registerTenant(DEFAULT_TENANT_ID, _.default_config);
        const idx = _.findTenantIndex(DEFAULT_TENANT_ID) orelse return ImRateLimitError.TenantNotFound;
        return &_.tenants.items[idx];
    }

    fn getOrCreateScopeBucketIndex(
        *_,
        tenant: *TenantLimiterState,
        platform: ImPlatform,
        chat_id: string,
        quota: ImRateQuota,
        now_ms: i64,
    ): usize!ImRateLimitError {
        if (idx := tenant.findScopeBucketIndex(platform, chat_id)) return idx;
        while (tenant.scope_buckets.items.len >= tenant.config.max_buckets) {
            if (evict_idx := tenant.pickLruEvictionIndex(now_ms)) {
                if (removed := tenant.scope_buckets.orderedRemove(evict_idx)) {
                    let item = removed;
                    item.deinit();
                    tenant.evictions_total += 1;
                }
            } else { break; }
        }
        tenant.scope_buckets.ensureUnusedCapacity(1) catch return ImRateLimitError.OutOfMemory;
        let sk = try formatScopeKey(_.alloc, platform, chat_id);
        let cid = OwnedStr.fromSlice(_.alloc, chat_id) catch return ImRateLimitError.OutOfMemory;
        let win = SlidingWindowLog.init(_.alloc);
        const sh = fnv1a64(sk.asSlice());
        const new_idx = tenant.scope_buckets.items.len;
        tenant.scope_buckets.appendAssumeCapacity(ScopeBucket {
            scope_key: move sk, platform: platform, chat_id: move cid, scope_hash: sh,
            tokens_micro: (quota.per_chat_burst as u64) * MICRO_SCALE,
            last_refill_ms: now_ms, last_activity_ms: now_ms, lru_seq: tenant.nextSeq(),
            backoff_until_ms: 0, circuit_state: .Closed, circuit_open_until_ms: 0,
            consecutive_429s: 0, half_open_probe_in_flight: false, window: move win,
            allowed_count: 0, throttled_count: 0, circuit_blocked_count: 0,
        });
        return new_idx;
    }

    fn getOrCreatePlatformBucketIndex(
        *_,
        tenant: *TenantLimiterState,
        platform: ImPlatform,
        quota: ImRateQuota,
        now_ms: i64,
    ): usize!ImRateLimitError {
        if (idx := tenant.findPlatformBucketIndex(platform)) return idx;
        const new_idx = tenant.platform_buckets.items.len;
        tenant.platform_buckets.push(PlatformGlobalBucket {
            platform: platform,
            tokens_micro: (quota.global_burst as u64) * MICRO_SCALE,
            last_refill_ms: now_ms, last_activity_ms: now_ms, backoff_until_ms: 0,
            circuit_state: .Closed, circuit_open_until_ms: 0,
            consecutive_429s: 0, half_open_probe_in_flight: false,
        }) catch return ImRateLimitError.OutOfMemory;
        return new_idx;
    }

    fn findTenantIndex(tenant_id: string): usize? {
        let i: usize = 0;
        while (i < _.tenants.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.tenants.items[i].tenant_id.asSlice(), tenant_id)) return i;
        }
        return null;
    }

    fn requireTenantIndex(tenant_id: string): usize!ImRateLimitError {
        try validateTenantIdStrict(tenant_id);
        return _.findTenantIndex(tenant_id) orelse return ImRateLimitError.TenantNotFound;
    }

    fn requireTenantMut(*_, tenant_id: string): (*TenantLimiterState)!ImRateLimitError {
        const idx = try _.requireTenantIndex(tenant_id);
        return &_.tenants.items[idx];
    }
}

// ============================================================================
// 6. Exact Micro-Token Arithmetic, Circuit Cooldown & Validation Helpers
// ============================================================================

fn makeResult(
    decision: RateLimitDecision,
    reason: ThrottleReason,
    platform: ImPlatform,
    sb: *const ScopeBucket,
    pb: *const PlatformGlobalBucket,
    quota: ImRateQuota,
    now_ms: i64,
): ImRateCheckResult {
    const min_micro = if (sb.tokens_micro <= pb.tokens_micro) sb.tokens_micro else pb.tokens_micro;
    const max_429 = if (sb.consecutive_429s >= pb.consecutive_429s) sb.consecutive_429s else pb.consecutive_429s;
    return ImRateCheckResult {
        decision: decision, reason: reason, platform: platform, scope_key_hash: sb.scope_hash,
        tokens_remaining_milli: min_micro / 1_000,
        window_used: sb.window.countActive(quota.per_chat_window_ms, now_ms),
        window_limit: quota.per_chat_window_limit, consecutive_429s: max_429,
    };
}

/// Exact integer refill in micro-tokens (1 token = 1_000_000 micro-tokens).
fn computeRefilledMicro(current_micro: u64, capacity_micro: u64, refill_milli_per_sec: u32, elapsed_ms: u64): u64 {
    if (current_micro >= capacity_micro || elapsed_ms == 0 || refill_milli_per_sec == 0) {
        return if (current_micro > capacity_micro) capacity_micro else current_micro;
    }
    const total: u128 = (current_micro as u128) + (elapsed_ms as u128) * (refill_milli_per_sec as u128);
    if (total >= (capacity_micro as u128)) return capacity_micro;
    return total as u64;
}

fn computeWaitMsMicro(current_micro: u64, cost_micro: u64, refill_milli_per_sec: u32): i64 {
    if (current_micro >= cost_micro) return 0;
    const deficit: u64 = cost_micro - current_micro;
    const rate: u64 = if (refill_milli_per_sec == 0) 1 else (refill_milli_per_sec as u64);
    const wait_w: u128 = ((deficit as u128) + (rate as u128) - 1) / (rate as u128);
    if (wait_w >= (std.math.maxInt(i64) as u128)) return std.math.maxInt(i64);
    const w_i64: i64 = wait_w as i64;
    return if (w_i64 < 1) 1 else w_i64;
}

fn computeCircuitCooldownMs(cfg: ImRateLimiterConfig, consecutive_429s: u32, upstream_retry_after_ms: i64): i64 {
    const excess: u32 = if (consecutive_429s > cfg.circuit_breaker_threshold) (consecutive_429s - cfg.circuit_breaker_threshold) else 0;
    const shift: u6 = if (excess > 10) 10 else (excess as u6);
    const exp_cd = cfg.circuit_base_cooldown_ms *| ((1 as i64) << shift);
    let cd = if (exp_cd > cfg.circuit_max_cooldown_ms || exp_cd < cfg.circuit_base_cooldown_ms) cfg.circuit_max_cooldown_ms else exp_cd;
    if (upstream_retry_after_ms > cd) cd = upstream_retry_after_ms;
    if (cd > cfg.circuit_max_cooldown_ms) cd = cfg.circuit_max_cooldown_ms;
    return cd;
}

fn saturatingAddI64(a: i64, b: i64): i64 {
    if (b > 0 && a > std.math.maxInt(i64) - b) return std.math.maxInt(i64);
    if (b < 0 && a < std.math.minInt(i64) - b) return std.math.minInt(i64);
    return a + b;
}

fn saturatingSubI64(a: i64, b: i64): i64 {
    if (b < 0 && a > std.math.maxInt(i64) + b) return std.math.maxInt(i64);
    if (b > 0 && a < std.math.minInt(i64) + b) return std.math.minInt(i64);
    return a - b;
}

fn fnv1a64(bytes: []const u8): u64 {
    let h: u64 = FNV_OFFSET_BASIS;
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        h ^= bytes[i] as u64;
        h *%= FNV_PRIME;
    }
    return h;
}

fn validateTenantIdStrict(tenant_id: string): void!ImRateLimitError {
    if (tenant_id.len == 0 || tenant_id.len > MAX_TENANT_ID_LEN) return ImRateLimitError.InvalidTenantId;
    const first = tenant_id[0];
    const last = tenant_id[tenant_id.len - 1];
    if (first == '-' || first == '_' || last == '-' || last == '_') return ImRateLimitError.InvalidTenantId;
    let i: usize = 0;
    while (i < tenant_id.len) : (i += 1) {
        const c = tenant_id[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_')) {
            return ImRateLimitError.InvalidTenantId;
        }
    }
    if (std.mem.eql(u8, tenant_id, "system") || std.mem.eql(u8, tenant_id, "admin") || std.mem.eql(u8, tenant_id, "root")) {
        return ImRateLimitError.InvalidTenantId;
    }
}

fn validateChatIdStrict(raw: string): string!ImRateLimitError {
    const clean = trimAscii(raw);
    if (clean.len == 0 || clean.len > MAX_CHAT_ID_LEN || hasControlChar(clean)) return ImRateLimitError.InvalidChatId;
    return clean;
}

fn isAsciiSpace(c: u8): bool { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

fn hasControlChar(s: string): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) { if (s[i] < 0x20 || s[i] == 0x7F) return true; }
    return false;
}

fn trimAscii(raw: string): string {
    let start: usize = 0;
    let end: usize = raw.len;
    while (start < end && isAsciiSpace(raw[start])) start += 1;
    while (end > start && isAsciiSpace(raw[end - 1])) end -= 1;
    return raw[start..end];
}

// ============================================================================
// 7. RFC 8259 JSON Serialization Helpers
// ============================================================================

fn rlAppend(out: *OwnedStr, s: []const u8): void!ImRateLimitError {
    out.appendSlice(s) catch return ImRateLimitError.OutOfMemory;
}

fn rlAppendJsonStr(out: *OwnedStr, prefix: []const u8, val: []const u8): void!ImRateLimitError {
    const hex = "0123456789abcdef";
    try rlAppend(out, prefix);
    out.appendByte('"') catch return ImRateLimitError.OutOfMemory;
    let i: usize = 0;
    while (i < val.len) : (i += 1) {
        const c = val[i];
        if (c == '"') try rlAppend(out, "\\\"");
        else if (c == '\\') try rlAppend(out, "\\\\");
        else if (c == '\n') try rlAppend(out, "\\n");
        else if (c == '\r') try rlAppend(out, "\\r");
        else if (c == '\t') try rlAppend(out, "\\t");
        else if (c < 0x20 || c == 0x7F) {
            let esc: [6]u8 = ['\\', 'u', '0', '0', hex[(c >> 4) & 0x0F], hex[c & 0x0F]];
            try rlAppend(out, esc[0..6]);
        } else out.appendByte(c) catch return ImRateLimitError.OutOfMemory;
    }
    out.appendByte('"') catch return ImRateLimitError.OutOfMemory;
}

fn rlAppendJsonU64(out: *OwnedStr, prefix: []const u8, val: u64): void!ImRateLimitError {
    try rlAppend(out, prefix);
    let buf: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return ImRateLimitError.OutOfMemory;
    try rlAppend(out, s);
}
