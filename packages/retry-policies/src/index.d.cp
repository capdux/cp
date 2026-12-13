// Type definitions for CP

export class Duration {
    nanos: u128,
    fn zero(): Duration;
    fn fromSecs(secs: u64): Duration;
    fn fromMillis(millis: u64): Duration;
    fn fromMicros(micros: u64): Duration;
    fn fromNanos(ns: u128): Duration;
    fn asSecs(): u64;
    fn asMillis(): u128;
    fn asNanos(): u128;
    fn asSecsF64(): f64;
    fn isZero(): bool;
    fn saturatingAdd(other: Duration): Duration;
    fn saturatingSub(other: Duration): Duration;
    fn saturatingMul(rhs: u32): Duration;
    fn mulF64(rhs: f64): Duration;
    fn min(a: Duration, b: Duration): Duration;
    fn eql(other: Duration): bool;
    fn lte(other: Duration): bool;
    fn lt(other: Duration): bool;
    fn gte(other: Duration): bool;
}

export class SystemTime {
    nanos_since_epoch: i128,
    fn now(): SystemTime;
    fn fromNanos(ns: i128): SystemTime;
    fn eql(other: SystemTime): bool;
    fn checkedAdd(dur: Duration): SystemTime?;
    fn checkedSub(dur: Duration): SystemTime?;
    fn durationSince(earlier: SystemTime): Duration?;
}

export class Rng {
    state: u64,
    fn fromSeed(seed: u64): Rng;
    fn fromEntropy(): Rng;
    fn nextU64(_: auto): u64;
    fn nextF64(_: auto): f64;
}

export trait RetryPolicy {
    fn shouldRetry(request_start_time: SystemTime, n_past_retries: u32): RetryDecision;
}

export enum RetryDecision {
    Retry,
    DoNotRetry
}

export fn isRetryDecision(decision: RetryDecision): bool;
export fn retryExecuteAfter(decision: RetryDecision): SystemTime?;
export enum Jitter {
    None,
    Full,
    Bounded
}

export fn applyJitter(jitter: Jitter, interval: Duration, min_interval: Duration, rng: &mut Rng): Duration;
export fn clipDuration(duration: Duration, max_duration: Duration): Duration;
export fn calculateExponential(base: u32, n_past_retries: u32): u32;
export class ExponentialBackoff {
    max_n_retries: u32?,
    min_retry_interval: Duration,
    max_retry_interval: Duration,
    jitter: Jitter,
    base: u32,
    fn builder(): ExponentialBackoffBuilder;
    fn tooManyAttempts(n_past_retries: u32): bool;
    fn shouldRetryAt(now_time: SystemTime, _request_start_time: SystemTime, n_past_retries: u32, rng: &mut Rng): RetryDecision;
    fn shouldRetryWithRng(request_start_time: SystemTime, n_past_retries: u32, rng: &mut Rng): RetryDecision;
    fn shouldRetry(request_start_time: SystemTime, n_past_retries: u32): RetryDecision;
    fn eql(other: ExponentialBackoff): bool;
}

export class ExponentialBackoffTimed {
    max_total_retry_duration: Duration,
    backoff: ExponentialBackoff,
    fn maxRetries(): u32?;
    fn elapsedAt(now_time: SystemTime, started_at: SystemTime): Duration;
    fn elapsed(started_at: SystemTime): Duration;
    fn tryingForTooLongAt(now_time: SystemTime, started_at: SystemTime): bool;
    fn tryingForTooLong(started_at: SystemTime): bool;
    fn shouldRetryAt(now_time: SystemTime, request_start_time: SystemTime, n_past_retries: u32, rng: &mut Rng): RetryDecision;
    fn shouldRetryWithRng(request_start_time: SystemTime, n_past_retries: u32, rng: &mut Rng): RetryDecision;
    fn shouldRetry(request_start_time: SystemTime, n_past_retries: u32): RetryDecision;
    fn eql(other: ExponentialBackoffTimed): bool;
}

export class ExponentialBackoffBuilder {
    min_retry_interval: Duration,
    max_retry_interval: Duration,
    jitter_kind: Jitter,
    exp_base: u32,
    fn default(): ExponentialBackoffBuilder;
    fn retryBounds(min_interval: Duration, max_interval: Duration): ExponentialBackoffBuilder;
    fn tryRetryBounds(min_interval: Duration, max_interval: Duration): !ExponentialBackoffBuilder;
    fn jitter(kind: Jitter): ExponentialBackoffBuilder;
    fn base(b: u32): ExponentialBackoffBuilder;
    fn makeBackoff(max_n: u32?): ExponentialBackoff;
    fn buildWithMaxRetries(n: u32): ExponentialBackoff;
    fn buildWithTotalRetryDuration(total_duration: Duration): ExponentialBackoffTimed;
    fn buildWithTotalRetryDurationAndLimitRetries(total_duration: Duration): ExponentialBackoffTimed;
    fn buildWithTotalRetryDurationAndMaxRetries(total_duration: Duration, max_n_retries: u32): ExponentialBackoffTimed;
}

