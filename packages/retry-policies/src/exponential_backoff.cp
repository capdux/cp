// Exponential backoff retry policies with optional jitter and total duration limits.
// Ported 1:1 from crates.io/retry-policies@0.5.2 `src/policies/exponential_backoff.rs`.

const std = @import("std");
import {
    Duration,
    SystemTime,
    Rng,
    RetryPolicy,
    RetryDecision,
    Jitter,
    applyJitter,
} from "./retry_policy.cp";

/// Clip to the maximum allowed retry interval.
pub fn clipDuration(duration: Duration, max_duration: Duration): Duration {
    return Duration.min(duration, max_duration);
}

/// Calculate exponential using `base` and number of past retries, saturating at `u32` max.
pub fn calculateExponential(base: u32, n_past_retries: u32): u32 {
    return std.math.powi(u32, base, n_past_retries) catch std.math.maxInt(u32);
}

/// Exponential backoff with optional jitter.
pub struct ExponentialBackoff {
    /// Maximum number of allowed retry attempts.
    pub max_n_retries: u32?,
    /// Minimum waiting time between two retry attempts (can be lower due to jitter).
    pub min_retry_interval: Duration,
    /// Maximum waiting time between two retry attempts.
    pub max_retry_interval: Duration,
    /// How jitter is applied to the calculated backoff intervals.
    pub jitter: Jitter,
    /// Base of the exponential.
    pub base: u32,

    /// Returns a builder with default settings (`[1s, 30m]`, `Jitter.Full`, `base = 2`).
    pub static fn builder(): ExponentialBackoffBuilder {
        return ExponentialBackoffBuilder.default();
    }

    /// Returns true if `n_past_retries` has reached or exceeded `max_n_retries`.
    pub fn tooManyAttempts(n_past_retries: u32): bool {
        if (max_n := _.max_n_retries) {
            return max_n <= n_past_retries;
        }
        return false;
    }

    /// Determine if a task should be retried using an explicit clock timestamp and PRNG.
    pub fn shouldRetryAt(
        now_time: SystemTime,
        _request_start_time: SystemTime,
        n_past_retries: u32,
        rng: *Rng,
    ): RetryDecision {
        if (_.tooManyAttempts(n_past_retries)) {
            return RetryDecision.DoNotRetry;
        }
        const exp_factor = calculateExponential(_.base, n_past_retries);
        const unjittered_wait_for = Duration.min(
            _.max_retry_interval,
            _.min_retry_interval.saturatingMul(exp_factor),
        );
        const jittered_wait_for = applyJitter(
            _.jitter,
            unjittered_wait_for,
            _.min_retry_interval,
            rng,
        );
        const clipped = clipDuration(jittered_wait_for, _.max_retry_interval);
        const execute_after = now_time.checkedAdd(clipped) ?? now_time;
        return RetryDecision { Retry: execute_after };
    }

    /// Determine if a task should be retried using a caller-supplied PRNG and current wall clock.
    pub fn shouldRetryWithRng(
        request_start_time: SystemTime,
        n_past_retries: u32,
        rng: *Rng,
    ): RetryDecision {
        return _.shouldRetryAt(SystemTime.now(), request_start_time, n_past_retries, rng);
    }

    /// Determine if a task should be retried according to this policy (`RetryPolicy::should_retry`).
    pub fn shouldRetry(request_start_time: SystemTime, n_past_retries: u32): RetryDecision {
        let rng = Rng.fromEntropy();
        return _.shouldRetryAt(SystemTime.now(), request_start_time, n_past_retries, &rng);
    }

    /// Equality comparison matching Rust `PartialEq` for `ExponentialBackoff`.
    pub fn eql(other: ExponentialBackoff): bool {
        let same_max = false;
        if (a := _.max_n_retries) {
            if (b := other.max_n_retries) {
                same_max = a == b;
            }
        } else {
            same_max = other.max_n_retries == null;
        }
        return same_max and
            _.min_retry_interval.eql(other.min_retry_interval) and
            _.max_retry_interval.eql(other.max_retry_interval) and
            _.jitter == other.jitter and
            _.base == other.base;
    }
}

/// Exponential backoff with a maximum retry duration.
pub struct ExponentialBackoffTimed {
    /// Maximum duration the retries can continue for, after which retries will stop.
    pub max_total_retry_duration: Duration,
    /// Underlying exponential backoff policy.
    pub backoff: ExponentialBackoff,

    /// Maximum number of allowed retry attempts.
    pub fn maxRetries(): u32? {
        return _.backoff.max_n_retries;
    }

    /// Computes elapsed time since `started_at` relative to `now_time`.
    /// If `started_at` is in the future, returns zero duration.
    pub static fn elapsedAt(now_time: SystemTime, started_at: SystemTime): Duration {
        return now_time.durationSince(started_at) ?? Duration.zero();
    }

    /// Computes elapsed time since `started_at` relative to `SystemTime.now()`.
    pub static fn elapsed(started_at: SystemTime): Duration {
        return ExponentialBackoffTimed.elapsedAt(SystemTime.now(), started_at);
    }

    /// Returns true if the elapsed duration since `started_at` has reached `max_total_retry_duration`.
    pub fn tryingForTooLongAt(now_time: SystemTime, started_at: SystemTime): bool {
        return _.max_total_retry_duration.lte(ExponentialBackoffTimed.elapsedAt(now_time, started_at));
    }

    /// Returns true if the elapsed duration since `started_at` has reached `max_total_retry_duration`.
    pub fn tryingForTooLong(started_at: SystemTime): bool {
        return _.tryingForTooLongAt(SystemTime.now(), started_at);
    }

    /// Determine if a task should be retried using an explicit clock timestamp and PRNG.
    pub fn shouldRetryAt(
        now_time: SystemTime,
        request_start_time: SystemTime,
        n_past_retries: u32,
        rng: *Rng,
    ): RetryDecision {
        if (_.tryingForTooLongAt(now_time, request_start_time)) {
            return RetryDecision.DoNotRetry;
        }
        return _.backoff.shouldRetryAt(now_time, request_start_time, n_past_retries, rng);
    }

    /// Determine if a task should be retried using a caller-supplied PRNG and current wall clock.
    pub fn shouldRetryWithRng(
        request_start_time: SystemTime,
        n_past_retries: u32,
        rng: *Rng,
    ): RetryDecision {
        return _.shouldRetryAt(SystemTime.now(), request_start_time, n_past_retries, rng);
    }

    /// Determine if a task should be retried according to this policy (`RetryPolicy::should_retry`).
    pub fn shouldRetry(request_start_time: SystemTime, n_past_retries: u32): RetryDecision {
        let rng = Rng.fromEntropy();
        return _.shouldRetryAt(SystemTime.now(), request_start_time, n_past_retries, &rng);
    }

    /// Equality comparison matching Rust `PartialEq` for `ExponentialBackoffTimed`.
    pub fn eql(other: ExponentialBackoffTimed): bool {
        return _.max_total_retry_duration.eql(other.max_total_retry_duration) and
            _.backoff.eql(other.backoff);
    }
}

/// Builds an exponential backoff policy.
pub struct ExponentialBackoffBuilder {
    pub min_retry_interval: Duration,
    pub max_retry_interval: Duration,
    pub jitter_kind: Jitter,
    pub exp_base: u32,

    /// Default builder: `min_retry_interval = 1s`, `max_retry_interval = 30m`,
    /// `jitter = Jitter.Full`, `base = 2`.
    pub static fn default(): ExponentialBackoffBuilder {
        return ExponentialBackoffBuilder {
            min_retry_interval: Duration.fromSecs(1),
            max_retry_interval: Duration.fromSecs(30 * 60),
            jitter_kind: Jitter.Full,
            exp_base: 2,
        };
    }

    /// Add min & max retry interval bounds. Default `[1s, 30m]`.
    ///
    /// Panics if `min_interval > max_interval`.
    pub fn retryBounds(
        min_interval: Duration,
        max_interval: Duration,
    ): ExponentialBackoffBuilder {
        if (!min_interval.lte(max_interval)) {
            std.debug.panic(
                "The maximum interval between retries should be greater or equal than the minimum retry interval.",
                .{},
            );
        }
        return ExponentialBackoffBuilder {
            min_retry_interval: min_interval,
            max_retry_interval: max_interval,
            jitter_kind: _.jitter_kind,
            exp_base: _.exp_base,
        };
    }

    /// Fallible version of `retryBounds` returning `error.InvalidBounds` if `min_interval > max_interval`.
    pub fn tryRetryBounds(
        min_interval: Duration,
        max_interval: Duration,
    ): ExponentialBackoffBuilder! {
        if (!min_interval.lte(max_interval)) {
            return error.InvalidBounds;
        }
        return ExponentialBackoffBuilder {
            min_retry_interval: min_interval,
            max_retry_interval: max_interval,
            jitter_kind: _.jitter_kind,
            exp_base: _.exp_base,
        };
    }

    /// Set what type of jitter to apply.
    pub fn jitter(kind: Jitter): ExponentialBackoffBuilder {
        return ExponentialBackoffBuilder {
            min_retry_interval: _.min_retry_interval,
            max_retry_interval: _.max_retry_interval,
            jitter_kind: kind,
            exp_base: _.exp_base,
        };
    }

    /// Set what base to use for the exponential.
    pub fn base(b: u32): ExponentialBackoffBuilder {
        return ExponentialBackoffBuilder {
            min_retry_interval: _.min_retry_interval,
            max_retry_interval: _.max_retry_interval,
            jitter_kind: _.jitter_kind,
            exp_base: b,
        };
    }

    /// Builds an `ExponentialBackoff` with the given maximum retries.
    pub fn buildWithMaxRetries(n: u32): ExponentialBackoff {
        return ExponentialBackoff {
            min_retry_interval: _.min_retry_interval,
            max_retry_interval: _.max_retry_interval,
            max_n_retries: n,
            jitter: _.jitter_kind,
            base: _.exp_base,
        };
    }

    /// Builds an `ExponentialBackoffTimed` with the given maximum total duration
    /// for which retries will continue to be performed.
    pub fn buildWithTotalRetryDuration(total_duration: Duration): ExponentialBackoffTimed {
        return ExponentialBackoffTimed {
            max_total_retry_duration: total_duration,
            backoff: ExponentialBackoff {
                min_retry_interval: _.min_retry_interval,
                max_retry_interval: _.max_retry_interval,
                max_n_retries: null,
                jitter: _.jitter_kind,
                base: _.exp_base,
            },
        };
    }

    /// Builds an `ExponentialBackoffTimed` with the given maximum total duration and limits
    /// the number of retries to a calculated maximum based on unjittered exponential delays.
    pub fn buildWithTotalRetryDurationAndLimitRetries(
        total_duration: Duration,
    ): ExponentialBackoffTimed {
        let max_n_retries: u32? = null;
        let total = Duration.zero();
        let n: u32 = 0;
        while (true) {
            const delay = Duration.min(
                _.max_retry_interval,
                _.min_retry_interval.saturatingMul(calculateExponential(_.exp_base, n)),
            );
            total = total.saturatingAdd(delay);
            if (total.gte(total_duration)) {
                max_n_retries = n;
                break;
            }
            if (n == std.math.maxInt(u32)) {
                break;
            }
            n += 1;
        }
        return ExponentialBackoffTimed {
            max_total_retry_duration: total_duration,
            backoff: ExponentialBackoff {
                min_retry_interval: _.min_retry_interval,
                max_retry_interval: _.max_retry_interval,
                max_n_retries: max_n_retries,
                jitter: _.jitter_kind,
                base: _.exp_base,
            },
        };
    }

    /// Builds an `ExponentialBackoffTimed` with the given maximum total duration and maximum retries.
    pub fn buildWithTotalRetryDurationAndMaxRetries(
        total_duration: Duration,
        max_n_retries: u32,
    ): ExponentialBackoffTimed {
        return ExponentialBackoffTimed {
            max_total_retry_duration: total_duration,
            backoff: ExponentialBackoff {
                min_retry_interval: _.min_retry_interval,
                max_retry_interval: _.max_retry_interval,
                max_n_retries: max_n_retries,
                jitter: _.jitter_kind,
                base: _.exp_base,
            },
        };
    }
}
