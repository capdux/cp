// @cap/llm-router — Pure-CP multi-provider LLM failover router, circuit breaker,
// Retry-After backoff manager, and per-tenant token/cost budget tracker.
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");
import { OwnedStr, ManagedVec } from "cap:col";

pub const DEFAULT_BASE_BACKOFF_MS: i64 = 1_000;
pub const DEFAULT_MAX_BACKOFF_MS: i64 = 60_000;
pub const DEFAULT_OPEN_COOLDOWN_MS: i64 = 30_000;
pub const DEFAULT_EWMA_ALPHA: f64 = 0.25;
pub const MAX_RETRY_AFTER_MS: i64 = 86_400_000; // 24 hours
pub const DEFAULT_SPEND_WINDOW_MS: i64 = 86_400_000; // 24 hours

pub err LlmRouterError {
    OutOfMemory,
    InvalidRoute,
    InvalidRouteIndex,
    DuplicateRouteId,
    EmptyTenantId,
    InvalidQuotaConfig,
}

pub enum CircuitState {
    Closed,
    Open,
    HalfOpen,
}

pub enum FailureKind {
    RateLimited429,
    Server5xx,
    Auth401_403,
    BadRequest400,
    Timeout,
    Unknown,
}

pub enum QuotaVerdict {
    Allow,
    RateLimited: i64,
    BudgetExceeded,
}

/// Classifies an HTTP status code into a router `FailureKind`.
/// Status `0` and `408` represent transport/request timeouts.
pub fn classifyHttpStatus(http_status: u16): FailureKind {
    if (http_status == 429) {
        return FailureKind.RateLimited429;
    }
    if (http_status == 401 || http_status == 403) {
        return FailureKind.Auth401_403;
    }
    if (http_status == 0 || http_status == 408) {
        return FailureKind.Timeout;
    }
    if (http_status >= 500 && http_status <= 599) {
        return FailureKind.Server5xx;
    }
    if (http_status == 400 || http_status == 404 || http_status == 422) {
        return FailureKind.BadRequest400;
    }
    return FailureKind.Unknown;
}

/// Parses an HTTP `Retry-After` delta-seconds header (integer or decimal seconds)
/// into milliseconds, clamped to `[0, MAX_RETRY_AFTER_MS]`.
/// Returns `null` if the header is empty or not a valid non-negative number.
pub fn parseRetryAfterMs(header: []const u8): i64? {
    let start: usize = 0;
    let end: usize = header.len;
    while (start < end && isAsciiSpace(header[start])) {
        start += 1;
    }
    while (end > start && isAsciiSpace(header[end - 1])) {
        end -= 1;
    }
    if (start >= end) {
        return null;
    }

    const trimmed = header[start..end];
    let whole_secs: u64 = 0;
    let frac_ms: u64 = 0;
    let frac_scale: u64 = 100;
    let seen_digit = false;
    let in_frac = false;
    let i: usize = 0;

    while (i < trimmed.len) {
        const ch = trimmed[i];
        if (ch == '.') {
            if (in_frac) {
                return null;
            }
            in_frac = true;
            i += 1;
            continue;
        }
        if (ch < '0' || ch > '9') {
            return null;
        }
        seen_digit = true;
        const digit: u64 = (ch - '0') as u64;
        if (!in_frac) {
            if (whole_secs < 100_000_000) {
                whole_secs = whole_secs * 10 + digit;
            }
        } else if (frac_scale > 0) {
            frac_ms += digit * frac_scale;
            frac_scale /= 10;
        }
        i += 1;
    }

    if (!seen_digit) {
        return null;
    }

    const total_ms: u64 = whole_secs *| 1000 +| frac_ms;
    if (total_ms >= (MAX_RETRY_AFTER_MS as u64)) {
        return MAX_RETRY_AFTER_MS;
    }
    return total_ms as i64;
}

fn isAsciiSpace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\r' || b == '\n';
}

/// Estimates request cost in micro-USD (1 USD = 1_000_000 micro-USD)
/// given token counts and per-1k-token rates. Uses 128-bit intermediate
/// arithmetic to prevent overflow.
pub fn estimateCostMicroUsd(
    input_tokens: u64,
    output_tokens: u64,
    in_rate_per_1k: u64,
    out_rate_per_1k: u64,
): u64 {
    const in_part: u128 = (input_tokens as u128) * (in_rate_per_1k as u128);
    const out_part: u128 = (output_tokens as u128) * (out_rate_per_1k as u128);
    const total_micro: u128 = (in_part + out_part) / 1000;
    const max_u64: u128 = std.math.maxInt(u64) as u128;
    if (total_micro > max_u64) {
        return std.math.maxInt(u64);
    }
    return total_micro as u64;
}

/// Public route configuration / read-only view.
pub struct ProviderRoute {
    id: []const u8 = "",
    provider_name: []const u8 = "",
    model: []const u8 = "",
    priority: u16 = 0,
    weight: u16 = 100,
    max_failures: u32 = 3,
    open_cooldown_ms: i64 = DEFAULT_OPEN_COOLDOWN_MS,
    input_micro_usd_per_1k: u64 = 0,
    output_micro_usd_per_1k: u64 = 0,
    enabled: bool = true,
}

/// Observable runtime statistics and circuit breaker state for a route.
pub struct RouteStats {
    circuit_state: CircuitState = CircuitState.Closed,
    permanently_open: bool = false,
    consecutive_failures: u32 = 0,
    total_requests: u64 = 0,
    total_successes: u64 = 0,
    total_failures: u64 = 0,
    total_input_tokens: u64 = 0,
    total_output_tokens: u64 = 0,
    total_cost_micro_usd: u64 = 0,
    ewma_latency_ms: f64 = 0.0,
    last_latency_ms: u64 = 0,
    cooldown_until_ms: i64 = 0,
    open_until_ms: i64 = 0,
    last_failure_kind: FailureKind? = null,
    last_http_status: u16 = 0,
}

/// Structured result returned by `LlmRouter.recordFailure`.
pub struct FailureOutcome {
    kind: FailureKind = FailureKind.Unknown,
    circuit_state: CircuitState = CircuitState.Closed,
    permanently_open: bool = false,
    backoff_ms: i64 = 0,
    cooldown_until_ms: i64 = 0,
}

struct StoredRoute {
    id: OwnedStr,
    provider_name: OwnedStr,
    model: OwnedStr,
    priority: u16,
    weight: u16,
    max_failures: u32,
    open_cooldown_ms: i64,
    input_micro_usd_per_1k: u64,
    output_micro_usd_per_1k: u64,
    enabled: bool,

    circuit_state: CircuitState = CircuitState.Closed,
    permanently_open: bool = false,
    consecutive_failures: u32 = 0,
    total_requests: u64 = 0,
    total_successes: u64 = 0,
    total_failures: u64 = 0,
    total_input_tokens: u64 = 0,
    total_output_tokens: u64 = 0,
    total_cost_micro_usd: u64 = 0,
    ewma_latency_ms: f64 = 0.0,
    last_latency_ms: u64 = 0,
    cooldown_until_ms: i64 = 0,
    open_until_ms: i64 = 0,
    last_failure_kind: FailureKind? = null,
    last_http_status: u16 = 0,

    fn deinit(*_) {
        _.id.deinit();
        _.provider_name.deinit();
        _.model.deinit();
    }

    fn asView(): ProviderRoute {
        return ProviderRoute {
            id: _.id.asSlice(),
            provider_name: _.provider_name.asSlice(),
            model: _.model.asSlice(),
            priority: _.priority,
            weight: _.weight,
            max_failures: _.max_failures,
            open_cooldown_ms: _.open_cooldown_ms,
            input_micro_usd_per_1k: _.input_micro_usd_per_1k,
            output_micro_usd_per_1k: _.output_micro_usd_per_1k,
            enabled: _.enabled,
        };
    }

    fn stats(): RouteStats {
        return RouteStats {
            circuit_state: _.circuit_state,
            permanently_open: _.permanently_open,
            consecutive_failures: _.consecutive_failures,
            total_requests: _.total_requests,
            total_successes: _.total_successes,
            total_failures: _.total_failures,
            total_input_tokens: _.total_input_tokens,
            total_output_tokens: _.total_output_tokens,
            total_cost_micro_usd: _.total_cost_micro_usd,
            ewma_latency_ms: _.ewma_latency_ms,
            last_latency_ms: _.last_latency_ms,
            cooldown_until_ms: _.cooldown_until_ms,
            open_until_ms: _.open_until_ms,
            last_failure_kind: _.last_failure_kind,
            last_http_status: _.last_http_status,
        };
    }
}

/// Multi-provider LLM failover router with per-route circuit breaker,
/// `Retry-After` / capped exponential backoff, latency EWMA, and cost accounting.
pub struct LlmRouter {
    alloc: std.mem.Allocator,
    routes: ManagedVec<StoredRoute>,
    base_backoff_ms: i64 = DEFAULT_BASE_BACKOFF_MS,
    max_backoff_ms: i64 = DEFAULT_MAX_BACKOFF_MS,
    ewma_alpha: f64 = DEFAULT_EWMA_ALPHA,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): LlmRouter {
        return LlmRouter {
            alloc: alloc,
            routes: ManagedVec<StoredRoute>.init(alloc),
            base_backoff_ms: DEFAULT_BASE_BACKOFF_MS,
            max_backoff_ms: DEFAULT_MAX_BACKOFF_MS,
            ewma_alpha: DEFAULT_EWMA_ALPHA,
            active: true,
        };
    }

    pub static fn initWithBackoff(
        alloc: std.mem.Allocator,
        base_backoff_ms: i64,
        max_backoff_ms: i64,
    ): LlmRouter {
        const safe_base: i64 = if (base_backoff_ms > 0) base_backoff_ms else DEFAULT_BASE_BACKOFF_MS;
        const safe_max: i64 = if (max_backoff_ms >= safe_base) max_backoff_ms else safe_base;
        return LlmRouter {
            alloc: alloc,
            routes: ManagedVec<StoredRoute>.init(alloc),
            base_backoff_ms: safe_base,
            max_backoff_ms: safe_max,
            ewma_alpha: DEFAULT_EWMA_ALPHA,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.routes.items.len) {
                _.routes.items[i].deinit();
                i += 1;
            }
            _.routes.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn routeCount(): usize {
        return _.routes.items.len;
    }

    /// Registers a provider route, cloning its string identifiers into router-owned memory.
    /// Returns the assigned route index.
    pub fn addRoute(*_, route: ProviderRoute): usize! {
        if (route.id.len == 0 || route.provider_name.len == 0 || route.model.len == 0) {
            return LlmRouterError.InvalidRoute;
        }
        let i: usize = 0;
        while (i < _.routes.items.len) {
            if (std.mem.eql(u8, _.routes.items[i].id.asSlice(), route.id)) {
                return LlmRouterError.DuplicateRouteId;
            }
            i += 1;
        }

        let id_copy = OwnedStr.fromSlice(_.alloc, route.id) catch {
            return LlmRouterError.OutOfMemory;
        };
        errdefer id_copy.deinit();

        let prov_copy = OwnedStr.fromSlice(_.alloc, route.provider_name) catch {
            return LlmRouterError.OutOfMemory;
        };
        errdefer prov_copy.deinit();

        let model_copy = OwnedStr.fromSlice(_.alloc, route.model) catch {
            return LlmRouterError.OutOfMemory;
        };
        errdefer model_copy.deinit();

        const stored = StoredRoute {
            id: id_copy,
            provider_name: prov_copy,
            model: model_copy,
            priority: route.priority,
            weight: route.weight,
            max_failures: route.max_failures,
            open_cooldown_ms: if (route.open_cooldown_ms > 0) route.open_cooldown_ms else DEFAULT_OPEN_COOLDOWN_MS,
            input_micro_usd_per_1k: route.input_micro_usd_per_1k,
            output_micro_usd_per_1k: route.output_micro_usd_per_1k,
            enabled: route.enabled,
        };

        _.routes.push(stored) catch {
            return LlmRouterError.OutOfMemory;
        };
        return _.routes.items.len - 1;
    }

    pub fn getRoute(route_idx: usize): ProviderRoute? {
        if (route_idx >= _.routes.items.len) {
            return null;
        }
        return _.routes.items[route_idx].asView();
    }

    pub fn getStats(route_idx: usize): RouteStats? {
        if (route_idx >= _.routes.items.len) {
            return null;
        }
        return _.routes.items[route_idx].stats();
    }

    pub fn setEnabled(*_, route_idx: usize, enabled: bool): void! {
        if (route_idx >= _.routes.items.len) {
            return LlmRouterError.InvalidRouteIndex;
        }
        _.routes.items[route_idx].enabled = enabled;
    }

    /// Manually resets a route's circuit breaker (e.g., after rotating credentials for a 401 route).
    pub fn resetCircuit(*_, route_idx: usize): void! {
        if (route_idx >= _.routes.items.len) {
            return LlmRouterError.InvalidRouteIndex;
        }
        let r = &_.routes.items[route_idx];
        r.circuit_state = CircuitState.Closed;
        r.permanently_open = false;
        r.consecutive_failures = 0;
        r.cooldown_until_ms = 0;
        r.open_until_ms = 0;
    }

    /// Selects the highest-priority healthy (`Closed` or cooldown-elapsed `HalfOpen`) route
    /// respecting `excluded_mask` (bitmask of already-tried route indices) and per-route
    /// `cooldown_until_ms` (`Retry-After` / exponential backoff).
    ///
    /// Tie-breaking order for equal `priority`:
    /// 1. `Closed` before `HalfOpen`
    /// 2. Higher `weight`
    /// 3. Lower route index
    pub fn selectNextRoute(*_, now_ms: i64, excluded_mask: u64): usize? {
        let best_idx: usize? = null;
        let best_priority: u16 = std.math.maxInt(u16);
        let best_is_closed: bool = false;
        let best_weight: u16 = 0;

        let i: usize = 0;
        while (i < _.routes.items.len) {
            let r = &_.routes.items[i];

            if (!r.enabled) {
                i += 1;
                continue;
            }
            if (i < 64) {
                const bit: u64 = (1 as u64) << (i as u6);
                if ((excluded_mask & bit) != 0) {
                    i += 1;
                    continue;
                }
            }
            if (r.permanently_open) {
                i += 1;
                continue;
            }

            if (r.circuit_state == CircuitState.Open) {
                if (now_ms >= r.open_until_ms) {
                    r.circuit_state = CircuitState.HalfOpen;
                } else {
                    i += 1;
                    continue;
                }
            }

            if (now_ms < r.cooldown_until_ms) {
                i += 1;
                continue;
            }

            const is_closed = r.circuit_state == CircuitState.Closed;
            let better = false;
            if (best_idx == null) {
                better = true;
            } else if (r.priority < best_priority) {
                better = true;
            } else if (r.priority == best_priority) {
                if (is_closed && !best_is_closed) {
                    better = true;
                } else if (is_closed == best_is_closed && r.weight > best_weight) {
                    better = true;
                }
            }

            if (better) {
                best_idx = i;
                best_priority = r.priority;
                best_is_closed = is_closed;
                best_weight = r.weight;
            }
            i += 1;
        }

        return best_idx;
    }

    /// Records a successful LLM invocation on `route_idx`:
    /// resets consecutive failures, closes the circuit breaker, updates EWMA latency,
    /// and accumulates token usage and micro-USD cost. Returns this request's micro-USD cost.
    pub fn recordSuccess(
        *_,
        route_idx: usize,
        latency_ms: u64,
        input_tokens: u64,
        output_tokens: u64,
    ): u64! {
        if (route_idx >= _.routes.items.len) {
            return LlmRouterError.InvalidRouteIndex;
        }
        let r = &_.routes.items[route_idx];
        r.consecutive_failures = 0;
        r.circuit_state = CircuitState.Closed;
        r.permanently_open = false;
        r.cooldown_until_ms = 0;
        r.open_until_ms = 0;

        r.total_requests += 1;
        r.total_successes += 1;
        r.total_input_tokens +|= input_tokens;
        r.total_output_tokens +|= output_tokens;

        const cost = estimateCostMicroUsd(
            input_tokens,
            output_tokens,
            r.input_micro_usd_per_1k,
            r.output_micro_usd_per_1k,
        );
        r.total_cost_micro_usd +|= cost;

        r.last_latency_ms = latency_ms;
        if (r.total_successes == 1) {
            r.ewma_latency_ms = @floatFromInt(latency_ms);
        } else {
            const lat_f: f64 = @floatFromInt(latency_ms);
            r.ewma_latency_ms = _.ewma_alpha * lat_f + (1.0 - _.ewma_alpha) * r.ewma_latency_ms;
        }

        return cost;
    }

    /// Records a failed LLM invocation on `route_idx`:
    /// classifies the HTTP error, parses `Retry-After` if present, applies capped
    /// exponential backoff, and opens the circuit on threshold or auth (`401`/`403`) failure.
    pub fn recordFailure(
        *_,
        route_idx: usize,
        http_status: u16,
        retry_after_header: []const u8,
        now_ms: i64,
    ): FailureOutcome! {
        if (route_idx >= _.routes.items.len) {
            return LlmRouterError.InvalidRouteIndex;
        }
        let r = &_.routes.items[route_idx];
        const kind = classifyHttpStatus(http_status);

        r.total_requests += 1;
        r.total_failures += 1;
        r.last_failure_kind = kind;
        r.last_http_status = http_status;

        if (kind == FailureKind.Auth401_403) {
            r.consecutive_failures += 1;
            r.circuit_state = CircuitState.Open;
            r.permanently_open = true;
            r.open_until_ms = std.math.maxInt(i64);
            r.cooldown_until_ms = std.math.maxInt(i64);
            return FailureOutcome {
                kind: kind,
                circuit_state: r.circuit_state,
                permanently_open: true,
                backoff_ms: 0,
                cooldown_until_ms: r.cooldown_until_ms,
            };
        }

        if (kind == FailureKind.BadRequest400) {
            // Client-side invalid payload: do not trip provider circuit or add cooldown.
            return FailureOutcome {
                kind: kind,
                circuit_state: r.circuit_state,
                permanently_open: r.permanently_open,
                backoff_ms: 0,
                cooldown_until_ms: r.cooldown_until_ms,
            };
        }

        // Transient / provider-side failure: RateLimited429, Server5xx, Timeout, Unknown.
        r.consecutive_failures += 1;

        let backoff_ms: i64 = 0;
        const parsed_ra = parseRetryAfterMs(retry_after_header);
        if (ra_ms := parsed_ra) {
            backoff_ms = ra_ms;
        } else {
            backoff_ms = _.computeExpBackoffMs(r.consecutive_failures);
        }

        const new_cooldown = now_ms +| backoff_ms;
        if (new_cooldown > r.cooldown_until_ms) {
            r.cooldown_until_ms = new_cooldown;
        }

        if (r.circuit_state == CircuitState.HalfOpen) {
            // Probe failed: immediately re-open circuit.
            r.circuit_state = CircuitState.Open;
            const open_dur = if (r.open_cooldown_ms > backoff_ms) r.open_cooldown_ms else backoff_ms;
            r.open_until_ms = now_ms +| open_dur;
        } else if (r.max_failures > 0 && r.consecutive_failures >= r.max_failures) {
            r.circuit_state = CircuitState.Open;
            const open_dur = if (r.open_cooldown_ms > backoff_ms) r.open_cooldown_ms else backoff_ms;
            r.open_until_ms = now_ms +| open_dur;
        }

        return FailureOutcome {
            kind: kind,
            circuit_state: r.circuit_state,
            permanently_open: r.permanently_open,
            backoff_ms: backoff_ms,
            cooldown_until_ms: r.cooldown_until_ms,
        };
    }

    /// Computes capped exponential backoff: `min(base * 2^(failures - 1), max)`.
    fn computeExpBackoffMs(consecutive_failures: u32): i64 {
        const exp: u32 = if (consecutive_failures > 0) consecutive_failures - 1 else 0;
        const clamped_exp: u6 = if (exp > 20) 20 as u6 else (exp as u6);
        const mult: i64 = (1 as i64) << clamped_exp;
        const raw: i64 = _.base_backoff_ms *| mult;
        if (raw > _.max_backoff_ms || raw < 0) {
            return _.max_backoff_ms;
        }
        return raw;
    }

    /// Returns cumulative micro-USD cost across all registered routes.
    pub fn totalCostMicroUsd(): u64 {
        let sum: u64 = 0;
        let i: usize = 0;
        while (i < _.routes.items.len) {
            sum +|= _.routes.items[i].total_cost_micro_usd;
            i += 1;
        }
        return sum;
    }
}

/// Per-tenant rate limit (RPM token bucket) and spend ceiling configuration.
pub struct TenantQuotaConfig {
    /// Requests per minute (0 = unlimited RPM).
    rpm_limit: u32 = 60,
    /// Maximum burst capacity in tokens (0 = defaults to `rpm_limit`).
    burst_capacity: u32 = 0,
    /// Maximum spend ceiling per window in micro-USD (0 = unlimited spend).
    max_micro_usd: u64 = 0,
    /// Spend window duration in milliseconds (default 24h; 0 = never auto-resets).
    window_ms: i64 = DEFAULT_SPEND_WINDOW_MS,
}

/// Observable per-tenant quota & spend usage snapshot.
pub struct TenantUsageSnapshot {
    available_tokens: f64 = 0.0,
    spent_micro_usd: u64 = 0,
    total_requests: u64 = 0,
    rate_limited_count: u64 = 0,
    budget_exceeded_count: u64 = 0,
    window_start_ms: i64 = 0,
}

struct StoredTenant {
    tenant_id: OwnedStr,
    config: TenantQuotaConfig,
    tokens: f64,
    last_refill_ms: i64,
    spent_micro_usd: u64 = 0,
    window_start_ms: i64 = 0,
    total_requests: u64 = 0,
    rate_limited_count: u64 = 0,
    budget_exceeded_count: u64 = 0,

    fn deinit(*_) {
        _.tenant_id.deinit();
    }

    fn effectiveBurst(): f64 {
        const cap: u32 = if (_.config.burst_capacity > 0) _.config.burst_capacity else _.config.rpm_limit;
        return @floatFromInt(cap);
    }

    fn maybeRollWindow(*_, now_ms: i64) {
        if (_.config.window_ms > 0) {
            const window_end = _.window_start_ms +| _.config.window_ms;
            if (now_ms >= window_end) {
                _.window_start_ms = now_ms;
                _.spent_micro_usd = 0;
            }
        }
    }

    fn refillTokens(*_, now_ms: i64) {
        if (_.config.rpm_limit == 0) {
            return;
        }
        if (now_ms > _.last_refill_ms) {
            const elapsed_ms: f64 = @floatFromInt(now_ms - _.last_refill_ms);
            const rpm_f: f64 = @floatFromInt(_.config.rpm_limit);
            const rate_per_ms: f64 = rpm_f / 60000.0;
            const burst = _.effectiveBurst();
            let next_tokens = _.tokens + elapsed_ms * rate_per_ms;
            if (next_tokens > burst) {
                next_tokens = burst;
            }
            _.tokens = next_tokens;
            _.last_refill_ms = now_ms;
        }
    }

    fn snapshot(): TenantUsageSnapshot {
        return TenantUsageSnapshot {
            available_tokens: _.tokens,
            spent_micro_usd: _.spent_micro_usd,
            total_requests: _.total_requests,
            rate_limited_count: _.rate_limited_count,
            budget_exceeded_count: _.budget_exceeded_count,
            window_start_ms: _.window_start_ms,
        };
    }
}

/// Per-tenant RPM token bucket and spend budget guard with strict tenant isolation
/// and deterministic `~init()` / `deinit()` RAII.
pub struct TenantQuotaGuard {
    alloc: std.mem.Allocator,
    tenants: ManagedVec<StoredTenant>,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): TenantQuotaGuard {
        return TenantQuotaGuard {
            alloc: alloc,
            tenants: ManagedVec<StoredTenant>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.tenants.items.len) {
                _.tenants.items[i].deinit();
                i += 1;
            }
            _.tenants.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn tenantCount(): usize {
        return _.tenants.items.len;
    }

    fn findTenantIndex(tenant_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            if (std.mem.eql(u8, _.tenants.items[i].tenant_id.asSlice(), tenant_id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Configures or updates quota limits for `tenant_id`.
    pub fn configureTenant(
        *_,
        tenant_id: []const u8,
        config: TenantQuotaConfig,
        now_ms: i64,
    ): void! {
        if (tenant_id.len == 0) {
            return LlmRouterError.EmptyTenantId;
        }
        if (config.window_ms < 0) {
            return LlmRouterError.InvalidQuotaConfig;
        }

        if (idx := _.findTenantIndex(tenant_id)) {
            let t = &_.tenants.items[idx];
            t.config = config;
            const burst = t.effectiveBurst();
            if (t.tokens > burst) {
                t.tokens = burst;
            }
            return;
        }

        let id_copy = OwnedStr.fromSlice(_.alloc, tenant_id) catch {
            return LlmRouterError.OutOfMemory;
        };
        errdefer id_copy.deinit();

        const initial_cap: u32 = if (config.burst_capacity > 0) config.burst_capacity else config.rpm_limit;
        const entry = StoredTenant {
            tenant_id: id_copy,
            config: config,
            tokens: @floatFromInt(initial_cap),
            last_refill_ms: now_ms,
            spent_micro_usd: 0,
            window_start_ms: now_ms,
        };

        _.tenants.push(entry) catch {
            return LlmRouterError.OutOfMemory;
        };
    }

    /// Evaluates whether `tenant_id` is allowed to issue a request with
    /// `estimated_cost_micro_usd` at `now_ms`.
    /// Checks spend budget first, then consumes 1 RPM token if allowed.
    /// Unconfigured tenants are allowed by default.
    pub fn checkAndConsume(
        *_,
        tenant_id: []const u8,
        estimated_cost_micro_usd: u64,
        now_ms: i64,
    ): QuotaVerdict! {
        if (tenant_id.len == 0) {
            return LlmRouterError.EmptyTenantId;
        }
        const maybe_idx = _.findTenantIndex(tenant_id);
        if (maybe_idx == null) {
            return QuotaVerdict.Allow;
        }
        let t = &_.tenants.items[maybe_idx.?];
        t.maybeRollWindow(now_ms);

        // 1. Spend ceiling check
        if (t.config.max_micro_usd > 0) {
            if (t.spent_micro_usd >= t.config.max_micro_usd || (t.spent_micro_usd +| estimated_cost_micro_usd) > t.config.max_micro_usd) {
                t.budget_exceeded_count += 1;
                return QuotaVerdict.BudgetExceeded;
            }
        }

        // 2. RPM token bucket refill & consume
        if (t.config.rpm_limit > 0) {
            t.refillTokens(now_ms);
            if (t.tokens < 1.0) {
                const deficit: f64 = 1.0 - t.tokens;
                const rpm_f: f64 = @floatFromInt(t.config.rpm_limit);
                const wait_f: f64 = @ceil(deficit * 60000.0 / rpm_f);
                const retry_ms: i64 = if (wait_f < 1.0) 1 as i64 else @intFromFloat(wait_f);
                t.rate_limited_count += 1;
                return QuotaVerdict.RateLimited(retry_ms);
            }
            t.tokens -= 1.0;
        }

        t.total_requests += 1;
        return QuotaVerdict.Allow;
    }

    /// Records actual spend in micro-USD for `tenant_id` after a request completes.
    pub fn recordSpend(
        *_,
        tenant_id: []const u8,
        cost_micro_usd: u64,
        now_ms: i64,
    ): void! {
        if (tenant_id.len == 0) {
            return LlmRouterError.EmptyTenantId;
        }
        if (idx := _.findTenantIndex(tenant_id)) {
            let t = &_.tenants.items[idx];
            t.maybeRollWindow(now_ms);
            t.spent_micro_usd +|= cost_micro_usd;
        }
    }

    pub fn getTenantUsage(tenant_id: []const u8): TenantUsageSnapshot? {
        if (idx := _.findTenantIndex(tenant_id)) {
            return _.tenants.items[idx].snapshot();
        }
        return null;
    }
}
