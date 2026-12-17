// Source: cp/cap/test/test_rate_token_bucket_production_deep.cp
const std = @import("std");
import { test, expect_eq } from "cap:test";
import cap from "cap";
import { RateLimitError, TokenBucket, BucketGcraLimiter } from "cap:rate";

test("rate_token_bucket: burst consumption, refill, and retryAfterNs", () => {
    let tb = TokenBucket.init(10.0, 5.0, 0) catch unreachable; // 10 req/s => 1 token per 100ms, burst=5
    let i: usize = 0;
    while (i < 5) : (i += 1) {
        expect_eq(tb.allow(1.0, 0) catch unreachable, true);
    }
    // 6th immediate request denied
    expect_eq(tb.allow(1.0, 0) catch unreachable, false);
    const wait = tb.retryAfterNs(1.0, 0);
    expect_eq(wait, 100_000_000 as u64);

    // Advance 100ms -> 1 token refilled
    expect_eq(tb.allow(1.0, 100_000_000) catch unreachable, true);
    expect_eq(tb.allow(1.0, 100_000_000) catch unreachable, false);
});

test("rate_token_bucket: capacity cap prevents unbounded accumulation", () => {
    let tb = TokenBucket.init(100.0, 10.0, 0) catch unreachable;
    // Advance 10 seconds -> capped at 10.0
    const avail = tb.available(10_000_000_000);
    expect_eq(avail, 10.0);
    // Request exceeding burst capacity is always denied
    expect_eq(tb.allow(11.0, 10_000_000_000) catch unreachable, false);
});

test("rate_token_bucket: GCRA leaky-bucket burst & sustained pacing", () => {
    let gcra = BucketGcraLimiter.init(10.0, 3) catch unreachable; // 100ms per request, burst 3
    expect_eq(gcra.allow(1_000_000_000), true);
    expect_eq(gcra.allow(1_000_000_000), true);
    expect_eq(gcra.allow(1_000_000_000), true);
    expect_eq(gcra.allow(1_000_000_000), false);

    // After 100ms, 1 slot opens
    expect_eq(gcra.allow(1_100_000_000), true);
    expect_eq(gcra.allow(1_100_000_000), false);
});

test("rate_token_bucket: error guards for invalid rate, burst, cost", () => {
    let err_rate = false;
    * = TokenBucket.init(0.0, 5.0, 0) catch |e| {
        if (e == RateLimitError.InvalidRate) err_rate = true;
    };
    expect_eq(err_rate, true);

    let err_burst = false;
    * = TokenBucket.init(5.0, -1.0, 0) catch |e| {
        if (e == RateLimitError.InvalidBurst) err_burst = true;
    };
    expect_eq(err_burst, true);

    let err_gcra_burst = false;
    * = BucketGcraLimiter.init(5.0, 0) catch |e| {
        if (e == RateLimitError.InvalidBurst) err_gcra_burst = true;
    };
    expect_eq(err_gcra_burst, true);

    let tb = TokenBucket.init(5.0, 5.0, 0) catch unreachable;
    let err_cost = false;
    * = tb.allow(0.0, 0) catch |e| {
        if (e == RateLimitError.InvalidCost) err_cost = true;
    };
    expect_eq(err_cost, true);
});

test("rate_token_bucket: cap.rate dynamic mount", () => {
    let tb = cap.rate.TokenBucket.init(1.0, 2.0, 0) catch unreachable;
    expect_eq(tb.allow(2.0, 0) catch unreachable, true);
    expect_eq(tb.allow(1.0, 0) catch unreachable, false);
});
