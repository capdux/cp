// Source: npm/limiter@4.1.0 (https://github.com/jhurliman/node-rate-limiter, MIT) | Upstream LOC: 366 -> CP LOC: 477 (130.3%)

const std = @import("std");
const builtin = @import("builtin");

/// Maximum safe integer in JavaScript (`Number.MAX_SAFE_INTEGER = 2^53 - 1`).
pub const MAX_SAFE_INTEGER: f64 = 9007199254740991.0;

/// Maximum timer wait in milliseconds (`2^31 - 1`), mirroring `clock.ts` clamp.
pub const MAX_WAIT_MS: f64 = 2147483647.0;

/// Maximum parent hierarchy depth supported without heap allocation.
pub const MAX_HIERARCHY_DEPTH: usize = 64;

/// Error set for `TokenBucket`, `RateLimiter`, and `Interval` validation.
pub const LimiterError = error {
    InvalidInterval,
    InvalidTokens,
    ExceedsBucketSize,
    CircularParentBucket,
    HierarchyTooDeep,
};

/// Monotonic clock callback returning elapsed milliseconds (defaults to `getMilliseconds`).
pub const ClockFn = *const fn () f64;

/// Return monotonic elapsed milliseconds, mirroring `performance.now()` in `src/clock.ts`.
pub fn getMilliseconds(): f64 {
    if (comptime builtin.os.tag == .linux) {
        let ts: std.os.linux.timespec = undefined;
        * = std.os.linux.clock_gettime(.MONOTONIC, &ts);
        const sec_ms: f64 = @as(f64, @floatFromInt(ts.sec)) * 1000.0;
        const nsec_ms: f64 = @as(f64, @floatFromInt(ts.nsec)) / 1_000_000.0;
        return sec_ms + nsec_ms;
    }
    let ts: std.c.timespec = undefined;
    * = std.c.clock_gettime(.MONOTONIC, &ts);
    const sec_ms: f64 = @as(f64, @floatFromInt(ts.sec)) * 1000.0;
    const nsec_ms: f64 = @as(f64, @floatFromInt(ts.nsec)) / 1_000_000.0;
    return sec_ms + nsec_ms;
}

/// Clamp long waits to `[1, 2^31 - 1]` milliseconds, mirroring `wait()` in `src/clock.ts`.
/// Callers recheck availability after waking, including after a capped wait.
pub fn clampWaitMs(ms: f64): u64 {
    const ceiled = @ceil(ms);
    const floored = if (ceiled < 1.0) 1.0 else ceiled;
    const clamped = if (floored > MAX_WAIT_MS) MAX_WAIT_MS else floored;
    return @as(u64, @intFromFloat(clamped));
}

/// Sleep for `clampWaitMs(ms)` milliseconds, mirroring `wait(ms)` in `src/clock.ts`.
pub fn wait(ms: f64) {
    const clamped_ms = clampWaitMs(ms);
    const sec: i64 = @as(i64, @intCast(clamped_ms / 1000));
    const nsec: i64 = @as(i64, @intCast((clamped_ms % 1000) * 1_000_000));
    if (comptime builtin.os.tag == .linux) {
        let ts: std.os.linux.timespec = undefined;
        ts.sec = sec;
        ts.nsec = nsec;
        * = std.os.linux.nanosleep(&ts, null);
        return;
    }
    let ts: std.c.timespec = undefined;
    ts.sec = sec;
    ts.nsec = nsec;
    * = std.c.nanosleep(&ts, null);
}

/// Serialize waiting requests so a backlog needs only one active timer.
/// 1:1 port of `RequestQueue` in `src/RequestQueue.ts`.
pub struct RequestQueue {
    pub pending: usize = 0,
    pub total_processed: u64 = 0,

    pub static fn init(): RequestQueue {
        return RequestQueue {
            pending: 0,
            total_processed: 0,
        };
    }

    /// Returns true if no requests are currently queued or executing.
    pub fn isIdle(): bool {
        return _.pending == 0;
    }

    /// Record entry of a serialized request.
    pub fn begin(*_) {
        _.pending += 1;
    }

    /// Record completion of a serialized request, clearing tail when drained.
    pub fn end(*_) {
        if (_.pending > 0) {
            _.pending -= 1;
        }
        _.total_processed += 1;
    }
}

/// Interval specification accepted by `TokenBucket` and `RateLimiter`:
/// a positive finite number of milliseconds, or `'second' | 'sec' | 'minute' | 'min' | 'hour' | 'hr' | 'day'`.
pub union(enum) Interval {
    ms: f64,
    second,
    sec,
    minute,
    min,
    hour,
    hr,
    day,
    named: []const u8,

    /// Convert an `Interval` into positive finite milliseconds, matching `TokenBucket` constructor.
    pub fn toMilliseconds(): LimiterError!f64 {
        const result: f64 = switch (_) {
            .ms => |v| v,
            .sec, .second => 1000.0,
            .min, .minute => 1000.0 * 60.0,
            .hr, .hour => 1000.0 * 60.0 * 60.0,
            .day => 1000.0 * 60.0 * 60.0 * 24.0,
            .named => |s| blk: {
                if (std.mem.eql(u8, s, "sec") || std.mem.eql(u8, s, "second")) {
                    break :blk 1000.0;
                }
                if (std.mem.eql(u8, s, "min") || std.mem.eql(u8, s, "minute")) {
                    break :blk 1000.0 * 60.0;
                }
                if (std.mem.eql(u8, s, "hr") || std.mem.eql(u8, s, "hour")) {
                    break :blk 1000.0 * 60.0 * 60.0;
                }
                if (std.mem.eql(u8, s, "day")) {
                    break :blk 1000.0 * 60.0 * 60.0 * 24.0;
                }
                return LimiterError.InvalidInterval;
            },
        };
        if (!std.math.isFinite(result) || result <= 0.0) {
            return LimiterError.InvalidInterval;
        }
        return result;
    }
}

/// Validate that a token count is finite, non-negative, and `<= MAX_SAFE_INTEGER`.
/// 1:1 port of `validateTokens(value, name)` in `src/TokenBucket.ts`.
pub fn validateTokens(value: f64, name: []const u8): LimiterError!void {
    * = name;
    if (!std.math.isFinite(value) || value < 0.0 || value > MAX_SAFE_INTEGER) {
        return LimiterError.InvalidTokens;
    }
}

/// Options for constructing a `TokenBucket`.
pub struct TokenBucketOpts {
    /// Maximum number of tokens to hold in the bucket (burst rate).
    pub bucketSize: f64,
    /// Number of tokens to drip into the bucket over the course of one interval.
    pub tokensPerInterval: f64,
    /// The interval length in milliseconds or as a named unit.
    pub interval: Interval,
    /// Optional parent bucket forming a hierarchical rate limit.
    pub parentBucket: (*TokenBucket)? = null,
    /// Optional monotonic clock override (defaults to `getMilliseconds`).
    pub clockFn: ClockFn? = null,
}

/// A hierarchical token bucket for rate limiting.
/// 1:1 port of `TokenBucket` in `src/TokenBucket.ts`.
pub struct TokenBucket {
    pub requests: RequestQueue = RequestQueue.init(),
    pub bucketSize: f64,
    pub tokensPerInterval: f64,
    pub interval: f64,
    pub parentBucket: (*TokenBucket)? = null,
    pub content: f64 = 0.0,
    pub lastDrip: f64 = 0.0,
    pub clockFn: ClockFn = getMilliseconds,

    /// Construct a new `TokenBucket` from `TokenBucketOpts`.
    pub static fn init(opts: TokenBucketOpts): LimiterError!TokenBucket {
        try validateTokens(opts.bucketSize, "bucketSize");
        try validateTokens(opts.tokensPerInterval, "tokensPerInterval");
        const interval_ms = try opts.interval.toMilliseconds();
        const clk = opts.clockFn orelse getMilliseconds;

        return TokenBucket {
            requests: RequestQueue.init(),
            bucketSize: opts.bucketSize,
            tokensPerInterval: opts.tokensPerInterval,
            interval: interval_ms,
            parentBucket: opts.parentBucket,
            content: 0.0,
            lastDrip: clk(),
            clockFn: clk,
        };
    }

    fn collectHierarchy(*_, buf: *[MAX_HIERARCHY_DEPTH]*TokenBucket): LimiterError!usize {
        let count: usize = 0;
        let cur: (*TokenBucket)? = _;
        while (cur != null) {
            const b = cur.?;
            if (b.bucketSize == 0.0) {
                break;
            }
            let i: usize = 0;
            while (i < count) {
                if (buf[i] == b) {
                    return LimiterError.CircularParentBucket;
                }
                i += 1;
            }
            if (count >= MAX_HIERARCHY_DEPTH) {
                return LimiterError.HierarchyTooDeep;
            }
            buf[count] = b;
            count += 1;
            cur = b.parentBucket;
        }
        return count;
    }

    /// Remove the requested number of tokens. If the bucket (and any parent
    /// buckets) contains enough tokens this will happen immediately. Otherwise,
    /// waits until enough tokens become available and returns the remaining token count.
    pub fn removeTokens(*_, count: f64): LimiterError!f64 {
        try validateTokens(count, "count");
        * = try _.getWaitTime(count);

        _.requests.begin();
        defer _.requests.end();

        while (true) {
            if (try _.tryRemoveTokens(count)) {
                return _.remainingTokens();
            }
            const delay = try _.getWaitTime(count);
            wait(if (delay < 1.0) 1.0 else delay);
        }
    }

    /// Return the wait in milliseconds required by this bucket and all of its ancestors.
    pub fn getWaitTime(*_, count: f64): LimiterError!f64 {
        try validateTokens(count, "count");
        let buckets: [MAX_HIERARCHY_DEPTH]*TokenBucket = undefined;
        const n = try _.collectHierarchy(&buckets);

        let delay: f64 = 0.0;
        let i: usize = 0;
        while (i < n) {
            let bucket = buckets[i];
            if (count > bucket.bucketSize) {
                return LimiterError.ExceedsBucketSize;
            }
            * = bucket.drip();
            if (count > bucket.content) {
                const rate = bucket.tokensPerInterval / bucket.interval;
                const needed = @ceil((count - bucket.content) / rate);
                if (needed > delay) {
                    delay = needed;
                }
            }
            i += 1;
        }
        return delay;
    }

    /// Return the minimum remaining tokens across this bucket and its ancestors.
    pub fn remainingTokens(*_): LimiterError!f64 {
        if (_.parentBucket == null) {
            return if (_.bucketSize == 0.0) std.math.inf(f64) else _.content;
        }
        let buckets: [MAX_HIERARCHY_DEPTH]*TokenBucket = undefined;
        const n = try _.collectHierarchy(&buckets);
        let remaining: f64 = std.math.inf(f64);
        let i: usize = 0;
        while (i < n) {
            if (buckets[i].content < remaining) {
                remaining = buckets[i].content;
            }
            i += 1;
        }
        return remaining;
    }

    /// Attempt to remove the requested number of tokens and return immediately.
    /// If the bucket (and any parent buckets) contains enough tokens this returns
    /// true, otherwise false is returned without debiting any bucket.
    pub fn tryRemoveTokens(*_, count: f64): LimiterError!bool {
        try validateTokens(count, "count");
        if (_.bucketSize == 0.0) {
            return true;
        }
        if (_.parentBucket == null) {
            if (count > _.bucketSize) return false;
            * = _.drip();
            if (count > _.content) return false;
            _.content -= count;
            return true;
        }

        let buckets: [MAX_HIERARCHY_DEPTH]*TokenBucket = undefined;
        const n = try _.collectHierarchy(&buckets);

        let i: usize = 0;
        while (i < n) {
            let bucket = buckets[i];
            if (count > bucket.bucketSize) return false;
            * = bucket.drip();
            if (count > bucket.content) return false;
            i += 1;
        }
        let j: usize = 0;
        while (j < n) {
            buckets[j].content -= count;
            j += 1;
        }
        return true;
    }

    /// Add any new tokens to the bucket since the last drip.
    /// Returns true if at least one whole token was added, otherwise false.
    pub fn drip(*_): bool {
        if (_.tokensPerInterval == 0.0) {
            const prev_content = _.content;
            _.content = _.bucketSize;
            return _.content > prev_content;
        }

        const now = _.clockFn();
        const delta_raw = now - _.lastDrip;
        const delta_ms = if (delta_raw > 0.0) delta_raw else 0.0;
        _.lastDrip = now;

        // An extremely short interval can overflow the rate even though both
        // inputs are finite. In particular, 0 * Infinity would poison the bucket.
        const rate = _.tokensPerInterval / _.interval;
        const drip_amount = if (std.math.isFinite(rate))
            delta_ms * rate
        else
            (delta_ms * _.tokensPerInterval) / _.interval;

        const prev_content = _.content;
        const next_content = _.content + drip_amount;
        _.content = if (next_content < _.bucketSize) next_content else _.bucketSize;
        return @floor(_.content) > @floor(prev_content);
    }
}

/// Options for constructing a `RateLimiter`.
pub struct RateLimiterOpts {
    /// Maximum number of tokens that can be removed at any given moment and over one interval.
    pub tokensPerInterval: f64,
    /// The interval length in milliseconds or as a named unit.
    pub interval: Interval,
    /// Whether `removeTokens` returns `-1` immediately when rate limiting is in effect (default `false`).
    pub fireImmediately: bool = false,
    /// Optional monotonic clock override (defaults to `getMilliseconds`).
    pub clockFn: ClockFn? = null,
}

/// A generic rate limiter using a `TokenBucket` plus an interval allowance check.
/// 1:1 port of `RateLimiter` in `src/RateLimiter.ts`.
pub struct RateLimiter {
    pub requests: RequestQueue = RequestQueue.init(),
    pub tokenBucket: TokenBucket,
    pub curIntervalStart: f64,
    pub tokensThisInterval: f64 = 0.0,
    pub fireImmediately: bool = false,
    pub clockFn: ClockFn = getMilliseconds,

    /// Construct a new `RateLimiter` from `RateLimiterOpts`.
    pub static fn init(opts: RateLimiterOpts): LimiterError!RateLimiter {
        const clk = opts.clockFn orelse getMilliseconds;
        let bucket = try TokenBucket.init(TokenBucketOpts {
            bucketSize: opts.tokensPerInterval,
            tokensPerInterval: opts.tokensPerInterval,
            interval: opts.interval,
            parentBucket: null,
            clockFn: clk,
        });
        // Fill the token bucket to start
        bucket.content = opts.tokensPerInterval;

        return RateLimiter {
            requests: RequestQueue.init(),
            tokenBucket: bucket,
            curIntervalStart: clk(),
            tokensThisInterval: 0.0,
            fireImmediately: opts.fireImmediately,
            clockFn: clk,
        };
    }

    /// Remove the requested number of tokens.
    /// If `fireImmediately` is true and rate limiting is in effect, returns `-1.0` immediately.
    /// Otherwise waits until enough tokens become available and returns remaining tokens.
    pub fn removeTokens(*_, count: f64): LimiterError!f64 {
        try validateTokens(count, "count");
        if (count > _.tokenBucket.bucketSize) {
            return LimiterError.ExceedsBucketSize;
        }
        if (_.fireImmediately) {
            return if (try _.tryRemoveTokens(count)) _.tokenBucket.content else -1.0;
        }

        _.requests.begin();
        defer _.requests.end();

        while (true) {
            if (try _.tryRemoveTokens(count)) {
                return _.tokenBucket.content;
            }
            const delay = try _.getWaitTime(count);
            wait(delay);
        }
    }

    /// Attempt to remove the requested number of tokens and return immediately.
    /// Returns true if tokens were removed, false if rate-limited.
    pub fn tryRemoveTokens(*_, count: f64): LimiterError!bool {
        try validateTokens(count, "count");
        if (count > _.tokenBucket.bucketSize) {
            return false;
        }

        const now = _.clockFn();

        // Advance the current interval and reset the current interval token count if needed
        if (now < _.curIntervalStart || now - _.curIntervalStart >= _.tokenBucket.interval) {
            _.curIntervalStart = now;
            _.tokensThisInterval = 0.0;
        }

        // If we don't have enough tokens left in this interval, return false
        if (count > _.tokenBucket.tokensPerInterval - _.tokensThisInterval) {
            return false;
        }

        // Try to remove the requested number of tokens from the token bucket
        const removed = try _.tokenBucket.tryRemoveTokens(count);
        if (removed) {
            _.tokensThisInterval += count;
        }
        return removed;
    }

    /// Estimate milliseconds until `count` tokens can be removed, accounting for
    /// both bucket refill and the interval allowance.
    pub fn getWaitTime(*_, count: f64): LimiterError!f64 {
        try validateTokens(count, "count");
        if (count > _.tokenBucket.bucketSize) {
            return LimiterError.ExceedsBucketSize;
        }
        const bucket_delay = try _.tokenBucket.getWaitTime(count);
        const now = _.clockFn();
        const interval_active =
            now >= _.curIntervalStart && now - _.curIntervalStart < _.tokenBucket.interval;
        const interval_delay = if (interval_active && count > _.tokenBucket.tokensPerInterval - _.tokensThisInterval)
            _.curIntervalStart + _.tokenBucket.interval - now
        else
            0.0;
        const ceiled_interval = @ceil(interval_delay);
        let result: f64 = 0.0;
        if (ceiled_interval > result) result = ceiled_interval;
        if (bucket_delay > result) result = bucket_delay;
        return result;
    }

    /// Returns the number of tokens remaining in the underlying `TokenBucket`.
    pub fn getTokensRemaining(*_): f64 {
        * = _.tokenBucket.drip();
        return _.tokenBucket.content;
    }
}
