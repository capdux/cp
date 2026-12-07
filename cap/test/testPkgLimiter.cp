// Tests for limiter (npm/limiter@4.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Interval,
    TokenBucket,
    TokenBucketOpts,
    RateLimiter,
    RateLimiterOpts,
    validateTokens,
    clampWaitMs,
    LimiterError,
} from "limiter";

let g_virtual_clock_ms: f64 = 1000.0;

fn virtualClock(): f64 {
    return g_virtual_clock_ms;
}

test("limiter: Interval parsing and validateTokens", () => {
    expect((try (Interval { .sec = {} }).toMilliseconds()) == 1000.0).toBe(true);
    expect((try (Interval { .minute = {} }).toMilliseconds()) == 60000.0).toBe(true);
    expect((try (Interval { .hr = {} }).toMilliseconds()) == 3600000.0).toBe(true);
    expect((try (Interval { .day = {} }).toMilliseconds()) == 86400000.0).toBe(true);
    expect((try (Interval { .named = "second" }).toMilliseconds()) == 1000.0).toBe(true);
    expect((Interval { .named = "bogus" }).toMilliseconds() == LimiterError.InvalidInterval).toBe(true);
    expect((Interval { .ms = 0.0 }).toMilliseconds() == LimiterError.InvalidInterval).toBe(true);

    try validateTokens(0.0, "count");
    try validateTokens(100.0, "count");
    expect(validateTokens(-1.0, "count") == LimiterError.InvalidTokens).toBe(true);
    expect(clampWaitMs(0.2) == 1).toBe(true);
    expect(clampWaitMs(3000000000.0) == 2147483647).toBe(true);
});

test("limiter: TokenBucket drip, tryRemoveTokens, and parent hierarchy", () => {
    g_virtual_clock_ms = 1000.0;
    let parent = try TokenBucket.init(TokenBucketOpts {
        bucketSize: 10.0,
        tokensPerInterval: 10.0,
        interval: Interval { .ms = 1000.0 },
        clockFn: virtualClock,
    });
    let child = try TokenBucket.init(TokenBucketOpts {
        bucketSize: 5.0,
        tokensPerInterval: 5.0,
        interval: Interval { .ms = 1000.0 },
        parentBucket: &parent,
        clockFn: virtualClock,
    });

    // Starts empty
    expect((try child.tryRemoveTokens(1.0)) == false).toBe(true);
    expect((try child.getWaitTime(1.0)) == 200.0).toBe(true);

    // Advance 600ms -> parent gets 6, child gets 3
    g_virtual_clock_ms = 1600.0;
    expect((try child.tryRemoveTokens(3.0)) == true).toBe(true);
    expect((try child.remainingTokens()) == 0.0).toBe(true);
    expect(parent.content == 3.0).toBe(true);
});

test("limiter: RateLimiter fireImmediately and interval window reset", () => {
    g_virtual_clock_ms = 5000.0;
    let limiter = try RateLimiter.init(RateLimiterOpts {
        tokensPerInterval: 3.0,
        interval: Interval { .second = {} },
        fireImmediately: true,
        clockFn: virtualClock,
    });

    expect(limiter.getTokensRemaining() == 3.0).toBe(true);
    expect((try limiter.removeTokens(2.0)) == 1.0).toBe(true);
    expect((try limiter.removeTokens(1.0)) == 0.0).toBe(true);
    // Exceeds interval allowance -> fireImmediately returns -1
    expect((try limiter.removeTokens(1.0)) == -1.0).toBe(true);
    expect((try limiter.getWaitTime(1.0)) == 1000.0).toBe(true);

    // Advance past interval -> resets window and refills bucket
    g_virtual_clock_ms = 6000.0;
    expect((try limiter.tryRemoveTokens(2.0)) == true).toBe(true);
    expect(limiter.getTokensRemaining() == 1.0).toBe(true);
});
