// Retry with exponential backoff, AbortSignal, timeout, rate-limit header parsing,
// and circuit breaker (1:1 port of ai@7.1.1 src/util/retry-with-exponential-backoff.ts & delay.ts).

import { ManagedVec } from "cap:col";
import { AIError, ErrorHeader, RetryErrorReason, isRetryableError, isHttpStatusRetryable, retryError, abortError } from "./errors.cp";
import { eqlIgnoreCase, trimWhitespace, currentTimeMs } from "./util.cp";
const std = @import("std");

// ============================================================================
// AbortSignal & AbortController
// ============================================================================

pub struct AbortSignal {
    aborted: bool = false,
    reason: string = "",
    deadline_ms: i64? = null,

    pub static fn none(): AbortSignal {
        return AbortSignal{};
    }

    pub static fn withTimeout(timeout_ms: i64): AbortSignal {
        return AbortSignal{
            aborted: false,
            reason: "",
            deadline_ms: currentTimeMs() + timeout_ms,
        };
    }

    pub fn isAborted(): bool {
        if (_.aborted) return true;
        if (dl := _.deadline_ms) {
            if (currentTimeMs() >= dl) return true;
        }
        return false;
    }

    pub fn getReason(): string {
        if (_.reason.len > 0) return _.reason;
        if (dl := _.deadline_ms) {
            if (currentTimeMs() >= dl) return "TimeoutError: operation timed out";
        }
        if (_.aborted) return "AbortError: operation aborted";
        return "";
    }

    pub fn checkAborted(): !void {
        if (_.isAborted()) return error.OperationAborted;
    }
}

pub struct AbortController {
    signal: AbortSignal = AbortSignal{},

    pub static fn init(): AbortController {
        return AbortController{};
    }

    pub fn abort(*_, reason: string) {
        _.signal.aborted = true;
        _.signal.reason = if (reason.len > 0) reason else "The operation was aborted.";
    }

    pub fn isAborted(): bool {
        return _.signal.isAborted();
    }

    pub fn getSignal(): AbortSignal {
        return _.signal;
    }
}

pub fn combineAbortSignals(signals: []const AbortSignal): AbortSignal {
    let combined = AbortSignal{};
    let earliest_deadline: i64? = null;
    for (s of signals) {
        if (s.aborted) {
            combined.aborted = true;
            if (combined.reason.len == 0) combined.reason = s.reason;
        }
        if (dl := s.deadline_ms) {
            if (cur := earliest_deadline) {
                if (dl < cur) earliest_deadline = dl;
            } else {
                earliest_deadline = dl;
            }
        }
    }
    combined.deadline_ms = earliest_deadline;
    return combined;
}

// ============================================================================
// Rate-Limit & Retry-After Header Parsing
// ============================================================================

pub struct RateLimitInfo {
    limit_requests: u64? = null,
    remaining_requests: u64? = null,
    reset_requests_ms: u64? = null,
    limit_tokens: u64? = null,
    remaining_tokens: u64? = null,
    reset_tokens_ms: u64? = null,
    retry_after_ms: u64? = null,
}

pub fn parseRetryAfterMs(header_value: string): u64? {
    let trimmed = trimWhitespace(header_value);
    if (trimmed.len == 0) return null;
    // Try integer seconds first (e.g. "5", "120")
    if (secs := std.fmt.parseInt(u64, trimmed, 10) catch null) {
        return secs * 1000;
    }
    // Try float seconds (e.g. "1.5")
    if (fsecs := std.fmt.parseFloat(f64, trimmed) catch null) {
        if (fsecs >= 0.0) {
            return @intFromFloat(fsecs * 1000.0);
        }
    }
    // Try duration suffix: "500ms", "2s", "1m"
    if (trimmed.len > 2 && eqlIgnoreCase(trimmed[trimmed.len - 2 ..], "ms")) {
        let num_part = trimmed[0 .. trimmed.len - 2];
        if (ms := std.fmt.parseInt(u64, num_part, 10) catch null) {
            return ms;
        }
    }
    if (trimmed.len > 1 && (trimmed[trimmed.len - 1] == 's' || trimmed[trimmed.len - 1] == 'S')) {
        let num_part = trimmed[0 .. trimmed.len - 1];
        if (fsecs := std.fmt.parseFloat(f64, num_part) catch null) {
            if (fsecs >= 0.0) return @intFromFloat(fsecs * 1000.0);
        }
    }
    if (trimmed.len > 1 && (trimmed[trimmed.len - 1] == 'm' || trimmed[trimmed.len - 1] == 'M')) {
        let num_part = trimmed[0 .. trimmed.len - 1];
        if (fmins := std.fmt.parseFloat(f64, num_part) catch null) {
            if (fmins >= 0.0) return @intFromFloat(fmins * 60000.0);
        }
    }
    return null;
}

pub fn parseRateLimitHeaders(headers: []const ErrorHeader): RateLimitInfo {
    let info = RateLimitInfo{};
    for (h of headers) {
        if (eqlIgnoreCase(h.name, "retry-after-ms")) {
            info.retry_after_ms = std.fmt.parseInt(u64, trimWhitespace(h.value), 10) catch null;
        } else if (eqlIgnoreCase(h.name, "retry-after")) {
            if (info.retry_after_ms == null) {
                info.retry_after_ms = parseRetryAfterMs(h.value);
            }
        } else if (eqlIgnoreCase(h.name, "x-ratelimit-limit-requests")) {
            info.limit_requests = std.fmt.parseInt(u64, trimWhitespace(h.value), 10) catch null;
        } else if (eqlIgnoreCase(h.name, "x-ratelimit-remaining-requests")) {
            info.remaining_requests = std.fmt.parseInt(u64, trimWhitespace(h.value), 10) catch null;
        } else if (eqlIgnoreCase(h.name, "x-ratelimit-reset-requests")) {
            info.reset_requests_ms = parseRetryAfterMs(h.value);
        } else if (eqlIgnoreCase(h.name, "x-ratelimit-limit-tokens")) {
            info.limit_tokens = std.fmt.parseInt(u64, trimWhitespace(h.value), 10) catch null;
        } else if (eqlIgnoreCase(h.name, "x-ratelimit-remaining-tokens")) {
            info.remaining_tokens = std.fmt.parseInt(u64, trimWhitespace(h.value), 10) catch null;
        } else if (eqlIgnoreCase(h.name, "x-ratelimit-reset-tokens")) {
            info.reset_tokens_ms = parseRetryAfterMs(h.value);
        }
    }
    return info;
}

// ============================================================================
// Backoff Calculation & Retry Engine
// ============================================================================

pub enum BackoffStrategy {
    Exponential,
    Linear,
    Constant,
}

pub struct RetryOptions {
    max_retries: usize = 2,
    initial_delay_ms: u64 = 2000,
    backoff_factor: f64 = 2.0,
    max_delay_ms: u64 = 60000,
    strategy: BackoffStrategy = .Exponential,
    jitter_ratio: f64 = 0.0,
    abort_signal: AbortSignal? = null,
    sleep_enabled: bool = false,
}

pub fn calculateBackoffDelay(opts: RetryOptions, attempt: usize, retry_after_ms: u64?): u64 {
    if (ra := retry_after_ms) {
        if (ra <= opts.max_delay_ms) return ra;
        return opts.max_delay_ms;
    }
    let base: f64 = @floatFromInt(opts.initial_delay_ms);
    let computed: f64 = base;
    switch (opts.strategy) {
        .Constant => computed = base,
        .Linear => computed = base * @as(f64, @floatFromInt(attempt + 1)),
        .Exponential => {
            let mult: f64 = 1.0;
            let i: usize = 0;
            while (i < attempt) {
                mult *= opts.backoff_factor;
                i += 1;
            }
            computed = base * mult;
        },
    }
    if (opts.jitter_ratio > 0.0 && opts.jitter_ratio <= 1.0) {
        // Deterministic pseudo-jitter based on attempt for reproducible testing
        let frac: f64 = @as(f64, @floatFromInt(((attempt * 73 + 19) % 100))) / 100.0;
        let delta = computed * opts.jitter_ratio * (frac * 2.0 - 1.0);
        computed += delta;
        if (computed < 0.0) computed = 0.0;
    }
    let max_f: f64 = @floatFromInt(opts.max_delay_ms);
    if (computed > max_f) computed = max_f;
    return @intFromFloat(computed);
}

pub fn delayMs(ms: u64, signal: AbortSignal?): !void {
    if (sig := signal) {
        if (sig.isAborted()) return error.OperationAborted;
    }
    if (ms == 0) return;
    let req: std.os.linux.timespec = .{
        .sec = @intCast(ms / 1000),
        .nsec = @intCast((ms % 1000) * 1_000_000),
    };
    * = std.os.linux.nanosleep(&req, null);
    if (sig := signal) {
        if (sig.isAborted()) return error.OperationAborted;
    }
}

pub struct RetryAttemptRecord {
    attempt: usize = 0,
    delay_ms: u64 = 0,
    error_message: string = "",
    status_code: u16? = null,
    was_retryable: bool = false,
}

pub struct RetryOutcome {
    succeeded: bool = false,
    attempts: usize = 0,
    total_delay_ms: u64 = 0,
    final_error: AIError? = null,
    history: ManagedVec<RetryAttemptRecord> = ManagedVec<RetryAttemptRecord>.init(std.heap.page_allocator),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.history.deinit();
    }
}

pub type RetryAttemptFn = fn (usize, usize) AIError?;

pub fn executeWithRetry(
    allocator: std.mem.Allocator,
    opts: RetryOptions,
    ctx: usize,
    attempt_fn: RetryAttemptFn
): !RetryOutcome {
    let outcome = RetryOutcome{};
    errdefer outcome.deinit(allocator);

    let attempt: usize = 0;
    while (true) {
        if (sig := opts.abort_signal) {
            if (sig.isAborted()) {
                outcome.final_error = abortError(sig.getReason());
                return outcome;
            }
        }
        outcome.attempts = attempt + 1;
        let maybe_err = attempt_fn(attempt, ctx);
        if (maybe_err == null) {
            outcome.succeeded = true;
            return outcome;
        }
        let err_val = maybe_err.?;
        let retryable = isRetryableError(err_val);
        let rl = parseRateLimitHeaders(err_val.response_headers);
        let next_delay: u64 = if (retryable && attempt < opts.max_retries)
            calculateBackoffDelay(opts, attempt, rl.retry_after_ms)
        else
            0;

        if (outcome.history.buf.len == 0) outcome.history.alloc = allocator;
        try outcome.history.push(RetryAttemptRecord{
            attempt: attempt,
            delay_ms: next_delay,
            error_message: err_val.message,
            status_code: err_val.status_code,
            was_retryable: retryable,
        });

        if (!retryable) {
            outcome.final_error = try retryError(
                allocator,
                "",
                .ErrorNotRetryable,
                attempt + 1,
                err_val.message
            );
            return outcome;
        }

        if (attempt >= opts.max_retries) {
            outcome.final_error = try retryError(
                allocator,
                "",
                .MaxRetriesExceeded,
                attempt + 1,
                err_val.message
            );
            return outcome;
        }

        outcome.total_delay_ms += next_delay;
        if (opts.sleep_enabled && next_delay > 0) {
            delayMs(next_delay, opts.abort_signal) catch {
                outcome.final_error = try retryError(
                    allocator,
                    "",
                    .Abort,
                    attempt + 1,
                    "Aborted during retry delay"
                );
                return outcome;
            };
        }
        attempt += 1;
    }
}

pub fn shouldRetryHttpStatus(status_code: u16): bool {
    return isHttpStatusRetryable(status_code);
}

// ============================================================================
// Circuit Breaker for Provider Resilience
// ============================================================================

pub enum CircuitState {
    Closed,
    Open,
    HalfOpen,
}

pub struct CircuitBreakerConfig {
    failure_threshold: usize = 5,
    success_threshold: usize = 2,
    reset_timeout_ms: i64 = 30000,
}

pub struct CircuitBreaker {
    config: CircuitBreakerConfig = CircuitBreakerConfig{},
    state: CircuitState = .Closed,
    failure_count: usize = 0,
    success_count: usize = 0,
    last_failure_ms: i64 = 0,

    pub static fn init(cfg: CircuitBreakerConfig): CircuitBreaker {
        return CircuitBreaker{ config: cfg };
    }

    pub fn allowRequest(*_, now_ms: i64): bool {
        switch (_.state) {
            .Closed => return true,
            .HalfOpen => return true,
            .Open => {
                if (now_ms - _.last_failure_ms >= _.config.reset_timeout_ms) {
                    _.state = .HalfOpen;
                    _.success_count = 0;
                    return true;
                }
                return false;
            },
        }
    }

    pub fn recordSuccess(*_) {
        switch (_.state) {
            .Closed => {
                _.failure_count = 0;
            },
            .HalfOpen => {
                _.success_count += 1;
                if (_.success_count >= _.config.success_threshold) {
                    _.state = .Closed;
                    _.failure_count = 0;
                    _.success_count = 0;
                }
            },
            .Open => {},
        }
    }

    pub fn recordFailure(*_, now_ms: i64) {
        _.last_failure_ms = now_ms;
        switch (_.state) {
            .Closed => {
                _.failure_count += 1;
                if (_.failure_count >= _.config.failure_threshold) {
                    _.state = .Open;
                }
            },
            .HalfOpen => {
                _.state = .Open;
                _.success_count = 0;
            },
            .Open => {},
        }
    }

    pub fn reset(*_) {
        _.state = .Closed;
        _.failure_count = 0;
        _.success_count = 0;
        _.last_failure_ms = 0;
    }
}
