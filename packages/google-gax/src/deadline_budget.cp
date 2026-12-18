// packages/google-gax/src/deadline_budget.cp
// gRPC Retry Throttling token bucket (gRFC A6) and hierarchical RPC deadline propagation.

const std = @import("std");

/// gRPC Retry Throttling token bucket (`retryThrottling` in gRFC A6):
/// Prevents retry storms by throttling retries once token balance drops to `<= maxTokens / 2`.
pub struct RetryThrottleBucket {
    pub maxTokens: f64;
    pub tokenRatio: f64;
    pub tokens: f64;
    pub throttledCount: u64;

    pub static fn init(maxTokens: f64, tokenRatio: f64): RetryThrottleBucket {
        const mt = if (maxTokens > 0.0) maxTokens else 10.0;
        const tr = if (tokenRatio > 0.0) tokenRatio else 0.1;
        return RetryThrottleBucket{
            maxTokens: mt,
            tokenRatio: tr,
            tokens: mt,
            throttledCount: 0,
        };
    }

    /// Record a successful RPC (adds `tokenRatio` up to `maxTokens`).
    pub fn recordSuccess(*_) {
        _.tokens += _.tokenRatio;
        if (_.tokens > _.maxTokens) _.tokens = _.maxTokens;
    }

    /// Record a retryable RPC failure (decrements by 1.0 down to 0.0).
    pub fn recordFailure(*_) {
        if (_.tokens >= 1.0) {
            _.tokens -= 1.0;
        } else {
            _.tokens = 0.0;
        }
    }

    /// Returns `true` if a retry is permitted (`tokens > maxTokens / 2.0`).
    pub fn allowRetry(*_): bool {
        if (_.tokens > _.maxTokens / 2.0) return true;
        _.throttledCount += 1;
        return false;
    }

    pub fn isThrottled(): bool {
        return _.tokens <= _.maxTokens / 2.0;
    }
}

/// Hierarchical deadline budget propagated across nested/chained RPC calls.
pub struct DeadlineBudget {
    pub absoluteDeadlineMs: u64 = 0,
    pub parentTimeoutMs: u64 = 0,

    pub static fn fromTimeout(nowMs: u64, timeoutMs: u64): DeadlineBudget {
        return DeadlineBudget{
            absoluteDeadlineMs: if (timeoutMs > 0) nowMs + timeoutMs else 0,
            parentTimeoutMs: timeoutMs,
        };
    }

    /// Compute remaining milliseconds at `nowMs` (`0` if expired).
    pub fn remainingMs(nowMs: u64): u64 {
        if (_.absoluteDeadlineMs == 0) return _.parentTimeoutMs;
        if (nowMs >= _.absoluteDeadlineMs) return 0;
        return _.absoluteDeadlineMs - nowMs;
    }

    pub fn isExpired(nowMs: u64): bool {
        return _.absoluteDeadlineMs > 0 && nowMs >= _.absoluteDeadlineMs;
    }

    /// Derive a child RPC timeout clamped so it never exceeds the parent's remaining deadline.
    pub fn deriveChildTimeoutMs(nowMs: u64, requestedChildMs: u64): u64 {
        if (_.absoluteDeadlineMs == 0) return requestedChildMs;
        const rem = _.remainingMs(nowMs);
        if (requestedChildMs == 0 || rem < requestedChildMs) return rem;
        return requestedChildMs;
    }
}
