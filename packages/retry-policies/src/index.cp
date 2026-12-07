// Source: crates.io/retry-policies@0.5.2 (https://github.com/TrueLayer/retry-policies, MIT OR Apache-2.0) | Upstream LOC: 408 -> CP LOC: 618 (151.5%)
//
// A collection of plug-and-play retry policies.
//
// Ported 1:1 from Rust `retry-policies` 0.5.2 to pure CP.

export {
    NANOS_PER_SEC,
    NANOS_PER_MILLI,
    NANOS_PER_MICRO,
    Duration,
    SystemTime,
    Rng,
    RetryPolicy,
    RetryDecision,
    isRetryDecision,
    retryExecuteAfter,
    BOUNDED_MIN_BOUND_FRACTION,
    Jitter,
    applyJitter,
} from "./retry_policy.cp";

export {
    clipDuration,
    calculateExponential,
    ExponentialBackoff,
    ExponentialBackoffTimed,
    ExponentialBackoffBuilder,
} from "./exponential_backoff.cp";
