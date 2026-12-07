// cap/test/testPkgRetryPolicies.cp — Tests for retry-policies package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Duration,
    SystemTime,
    Rng,
    RetryDecision,
    isRetryDecision,
    retryExecuteAfter,
    BOUNDED_MIN_BOUND_FRACTION,
    Jitter,
    applyJitter,
    clipDuration,
    calculateExponential,
    ExponentialBackoff,
    ExponentialBackoffTimed,
    ExponentialBackoffBuilder,
} from "retry-policies";

test("retry-policies: Jitter None, Full, Bounded", () => {
    let rng = Rng.fromSeed(3097268606784207815);
    const min_interval = Duration.fromSecs(5);
    const interval = Duration.fromSecs(10);

    const none_res = applyJitter(Jitter.None, interval, min_interval, &rng);
    expect(none_res.eql(interval)).toBe(true);

    const full_res = applyJitter(Jitter.Full, interval, min_interval, &rng);
    expect(full_res.gte(Duration.zero())).toBe(true);
    expect(full_res.lte(interval)).toBe(true);

    const bounded_res = applyJitter(Jitter.Bounded, interval, min_interval, &rng);
    const lower = min_interval.mulF64(BOUNDED_MIN_BOUND_FRACTION);
    expect(bounded_res.gte(lower)).toBe(true);
    expect(bounded_res.lte(interval)).toBe(true);
});

test("retry-policies: ExponentialBackoff builder and max retries", () => {
    const backoff = ExponentialBackoff.builder().buildWithMaxRetries(5);
    expect(backoff.min_retry_interval.eql(Duration.fromSecs(1))).toBe(true);
    expect(backoff.max_retry_interval.eql(Duration.fromSecs(30 * 60))).toBe(true);
    expect(backoff.max_n_retries.? == 5).toBe(true);
    expect(backoff.base == 2).toBe(true);

    let rng = Rng.fromSeed(42);
    const now_time = SystemTime.fromNanos(1_000_000_000_000);

    // Below max retries -> Retry
    const d0 = backoff.shouldRetryAt(now_time, now_time, 0, &rng);
    expect(isRetryDecision(d0)).toBe(true);
    const exec0 = retryExecuteAfter(d0).?;
    const wait0 = exec0.durationSince(now_time).?;
    expect(wait0.lte(backoff.max_retry_interval)).toBe(true);

    // At or above max retries -> DoNotRetry
    const d5 = backoff.shouldRetryAt(now_time, now_time, 5, &rng);
    expect(!isRetryDecision(d5)).toBe(true);

    const d99 = backoff.shouldRetryAt(now_time, now_time, 99, &rng);
    expect(!isRetryDecision(d99)).toBe(true);
});

test("retry-policies: ExponentialBackoff no jitter exact schedule", () => {
    const backoff = ExponentialBackoff.builder()
        .retryBounds(Duration.fromSecs(1), Duration.fromSecs(10))
        .jitter(Jitter.None)
        .base(2)
        .buildWithMaxRetries(6);

    let rng = Rng.fromSeed(1);
    const t0 = SystemTime.fromNanos(500_000_000_000);

    // Attempt 0: 1 * 2^0 = 1s
    const w0 = retryExecuteAfter(backoff.shouldRetryAt(t0, t0, 0, &rng)).?.durationSince(t0).?;
    expect(w0.eql(Duration.fromSecs(1))).toBe(true);

    // Attempt 2: 1 * 2^2 = 4s
    const w2 = retryExecuteAfter(backoff.shouldRetryAt(t0, t0, 2, &rng)).?.durationSince(t0).?;
    expect(w2.eql(Duration.fromSecs(4))).toBe(true);

    // Attempt 4: min(10s, 1 * 2^4 = 16s) = 10s
    const w4 = retryExecuteAfter(backoff.shouldRetryAt(t0, t0, 4, &rng)).?.durationSince(t0).?;
    expect(w4.eql(Duration.fromSecs(10))).toBe(true);
});

test("retry-policies: ExponentialBackoffTimed total duration and limit retries", () => {
    const timed = ExponentialBackoff.builder()
        .retryBounds(Duration.fromSecs(1), Duration.fromSecs(6 * 60 * 60))
        .buildWithTotalRetryDurationAndLimitRetries(Duration.fromSecs(24 * 60 * 60));

    expect(timed.maxRetries().? == 17).toBe(true);

    let rng = Rng.fromSeed(7);
    const now_time = SystemTime.fromNanos(200_000_000_000_000);

    // Started 25h ago -> DoNotRetry
    const started_25h_ago = now_time.checkedSub(Duration.fromSecs(25 * 60 * 60)).?;
    expect(!isRetryDecision(timed.shouldRetryAt(now_time, started_25h_ago, 0, &rng))).toBe(true);

    // Started 1h ago, 18 past retries -> DoNotRetry
    const started_1h_ago = now_time.checkedSub(Duration.fromSecs(1 * 60 * 60)).?;
    expect(!isRetryDecision(timed.shouldRetryAt(now_time, started_1h_ago, 18, &rng))).toBe(true);

    // Started 1h ago, 3 past retries -> Retry
    expect(isRetryDecision(timed.shouldRetryAt(now_time, started_1h_ago, 3, &rng))).toBe(true);

    // Invalid bounds check
    const bad = ExponentialBackoff.builder().tryRetryBounds(Duration.fromSecs(10), Duration.fromSecs(5));
    expect(std.meta.isError(bad)).toBe(true);

    // Saturation check
    expect(calculateExponential(2, 100) == std.math.maxInt(u32)).toBe(true);
    expect(clipDuration(Duration.fromSecs(20), Duration.fromSecs(10)).eql(Duration.fromSecs(10))).toBe(true);
});
