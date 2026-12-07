// Source: npm/limiter@4.1.0 (https://github.com/jhurliman/node-rate-limiter, MIT) | Upstream LOC: 366 -> CP LOC: 315 (86.1%)
const std = @import("std");
const builtin = @import("builtin");

pub const MAX_SAFE_INTEGER: f64 = 9007199254740991.0;
pub const MAX_WAIT_MS: f64 = 2147483647.0;
pub const MAX_HIERARCHY_DEPTH: usize = 64;

pub const LimiterError = error {
    InvalidInterval,
    InvalidTokens,
    ExceedsBucketSize,
    CircularParentBucket,
    HierarchyTooDeep,
};

pub const ClockFn = *const fn () f64;

pub fn getMilliseconds(): f64 {
    if (comptime builtin.os.tag == .linux) {
        let ts: std.os.linux.timespec = undefined;
        * = std.os.linux.clock_gettime(.MONOTONIC, &ts);
        return @as(f64, @floatFromInt(ts.sec)) * 1000.0 + @as(f64, @floatFromInt(ts.nsec)) / 1_000_000.0;
    }
    let ts: std.c.timespec = undefined;
    * = std.c.clock_gettime(.MONOTONIC, &ts);
    return @as(f64, @floatFromInt(ts.sec)) * 1000.0 + @as(f64, @floatFromInt(ts.nsec)) / 1_000_000.0;
}

pub fn clampWaitMs(ms: f64): u64 {
    const ceiled = @ceil(ms);
    const floored = if (ceiled < 1.0) 1.0 else ceiled;
    const clamped = if (floored > MAX_WAIT_MS) MAX_WAIT_MS else floored;
    return @as(u64, @intFromFloat(clamped));
}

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

pub struct RequestQueue {
    pub pending: usize = 0,
    pub total_processed: u64 = 0,

    pub static fn init(): RequestQueue { return RequestQueue { pending: 0, total_processed: 0 }; }
    pub fn isIdle(): bool { return _.pending == 0; }
    pub fn begin(*_) { _.pending += 1; }
    pub fn end(*_) {
        if (_.pending > 0) _.pending -= 1;
        _.total_processed += 1;
    }
}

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

    pub fn toMilliseconds(): LimiterError!f64 {
        const result: f64 = switch (_) {
            .ms => |v| v,
            .sec, .second => 1000.0,
            .min, .minute => 1000.0 * 60.0,
            .hr, .hour => 1000.0 * 60.0 * 60.0,
            .day => 1000.0 * 60.0 * 60.0 * 24.0,
            .named => |s| blk: {
                if (std.mem.eql(u8, s, "sec") || std.mem.eql(u8, s, "second")) break :blk 1000.0;
                if (std.mem.eql(u8, s, "min") || std.mem.eql(u8, s, "minute")) break :blk 1000.0 * 60.0;
                if (std.mem.eql(u8, s, "hr") || std.mem.eql(u8, s, "hour")) break :blk 1000.0 * 60.0 * 60.0;
                if (std.mem.eql(u8, s, "day")) break :blk 1000.0 * 60.0 * 60.0 * 24.0;
                return LimiterError.InvalidInterval;
            },
        };
        if (!std.math.isFinite(result) || result <= 0.0) return LimiterError.InvalidInterval;
        return result;
    }
}

pub fn validateTokens(value: f64, name: []const u8): LimiterError!void {
    * = name;
    if (!std.math.isFinite(value) || value < 0.0 || value > MAX_SAFE_INTEGER) return LimiterError.InvalidTokens;
}

pub struct TokenBucketOpts {
    pub bucketSize: f64,
    pub tokensPerInterval: f64,
    pub interval: Interval,
    pub parentBucket: (*TokenBucket)? = null,
    pub clockFn: ClockFn? = null,
}

pub struct TokenBucket {
    pub requests: RequestQueue = RequestQueue.init(),
    pub bucketSize: f64,
    pub tokensPerInterval: f64,
    pub interval: f64,
    pub parentBucket: (*TokenBucket)? = null,
    pub content: f64 = 0.0,
    pub lastDrip: f64 = 0.0,
    pub clockFn: ClockFn = getMilliseconds,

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
            if (b.bucketSize == 0.0) break;
            for (i of 0..count) {
                if (buf[i] == b) return LimiterError.CircularParentBucket;
            }
            if (count >= MAX_HIERARCHY_DEPTH) return LimiterError.HierarchyTooDeep;
            buf[count] = b;
            count += 1;
            cur = b.parentBucket;
        }
        return count;
    }

    pub fn removeTokens(*_, count: f64): LimiterError!f64 {
        try validateTokens(count, "count");
        * = try _.getWaitTime(count);
        _.requests.begin();
        defer _.requests.end();
        while (true) {
            if (try _.tryRemoveTokens(count)) return _.remainingTokens();
            const delay = try _.getWaitTime(count);
            wait(if (delay < 1.0) 1.0 else delay);
        }
    }

    pub fn getWaitTime(*_, count: f64): LimiterError!f64 {
        try validateTokens(count, "count");
        let buckets: [MAX_HIERARCHY_DEPTH]*TokenBucket = undefined;
        const n = try _.collectHierarchy(&buckets);
        let delay: f64 = 0.0;
        for (i of 0..n) {
            let bucket = buckets[i];
            if (count > bucket.bucketSize) return LimiterError.ExceedsBucketSize;
            * = bucket.drip();
            if (count > bucket.content) {
                const rate = bucket.tokensPerInterval / bucket.interval;
                const needed = @ceil((count - bucket.content) / rate);
                if (needed > delay) delay = needed;
            }
        }
        return delay;
    }

    pub fn remainingTokens(*_): LimiterError!f64 {
        if (_.parentBucket == null) return if (_.bucketSize == 0.0) std.math.inf(f64) else _.content;
        let buckets: [MAX_HIERARCHY_DEPTH]*TokenBucket = undefined;
        const n = try _.collectHierarchy(&buckets);
        let remaining: f64 = std.math.inf(f64);
        for (i of 0..n) {
            if (buckets[i].content < remaining) remaining = buckets[i].content;
        }
        return remaining;
    }

    pub fn tryRemoveTokens(*_, count: f64): LimiterError!bool {
        try validateTokens(count, "count");
        if (_.bucketSize == 0.0) return true;
        if (_.parentBucket == null) {
            if (count > _.bucketSize) return false;
            * = _.drip();
            if (count > _.content) return false;
            _.content -= count;
            return true;
        }
        let buckets: [MAX_HIERARCHY_DEPTH]*TokenBucket = undefined;
        const n = try _.collectHierarchy(&buckets);
        for (i of 0..n) {
            let bucket = buckets[i];
            if (count > bucket.bucketSize) return false;
            * = bucket.drip();
            if (count > bucket.content) return false;
        }
        for (j of 0..n) buckets[j].content -= count;
        return true;
    }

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
        const rate = _.tokensPerInterval / _.interval;
        const drip_amount = if (std.math.isFinite(rate)) delta_ms * rate else (delta_ms * _.tokensPerInterval) / _.interval;
        const prev_content = _.content;
        const next_content = _.content + drip_amount;
        _.content = if (next_content < _.bucketSize) next_content else _.bucketSize;
        return @floor(_.content) > @floor(prev_content);
    }
}

pub struct RateLimiterOpts {
    pub tokensPerInterval: f64,
    pub interval: Interval,
    pub fireImmediately: bool = false,
    pub clockFn: ClockFn? = null,
}

pub struct RateLimiter {
    pub requests: RequestQueue = RequestQueue.init(),
    pub tokenBucket: TokenBucket,
    pub curIntervalStart: f64,
    pub tokensThisInterval: f64 = 0.0,
    pub fireImmediately: bool = false,
    pub clockFn: ClockFn = getMilliseconds,

    pub static fn init(opts: RateLimiterOpts): LimiterError!RateLimiter {
        const clk = opts.clockFn orelse getMilliseconds;
        let bucket = try TokenBucket.init(TokenBucketOpts {
            bucketSize: opts.tokensPerInterval,
            tokensPerInterval: opts.tokensPerInterval,
            interval: opts.interval,
            parentBucket: null,
            clockFn: clk,
        });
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

    pub fn removeTokens(*_, count: f64): LimiterError!f64 {
        try validateTokens(count, "count");
        if (count > _.tokenBucket.bucketSize) return LimiterError.ExceedsBucketSize;
        if (_.fireImmediately) return if (try _.tryRemoveTokens(count)) _.tokenBucket.content else -1.0;
        _.requests.begin();
        defer _.requests.end();
        while (true) {
            if (try _.tryRemoveTokens(count)) return _.tokenBucket.content;
            wait(try _.getWaitTime(count));
        }
    }

    pub fn tryRemoveTokens(*_, count: f64): LimiterError!bool {
        try validateTokens(count, "count");
        if (count > _.tokenBucket.bucketSize) return false;
        const now = _.clockFn();
        if (now < _.curIntervalStart || now - _.curIntervalStart >= _.tokenBucket.interval) {
            _.curIntervalStart = now;
            _.tokensThisInterval = 0.0;
        }
        if (count > _.tokenBucket.tokensPerInterval - _.tokensThisInterval) return false;
        const removed = try _.tokenBucket.tryRemoveTokens(count);
        if (removed) _.tokensThisInterval += count;
        return removed;
    }

    pub fn getWaitTime(*_, count: f64): LimiterError!f64 {
        try validateTokens(count, "count");
        if (count > _.tokenBucket.bucketSize) return LimiterError.ExceedsBucketSize;
        const bucket_delay = try _.tokenBucket.getWaitTime(count);
        const now = _.clockFn();
        const interval_active = now >= _.curIntervalStart && now - _.curIntervalStart < _.tokenBucket.interval;
        const interval_delay = if (interval_active && count > _.tokenBucket.tokensPerInterval - _.tokensThisInterval)
            _.curIntervalStart + _.tokenBucket.interval - now
        else
            0.0;
        return @max(@as(f64, 0.0), @max(@ceil(interval_delay), bucket_delay));
    }

    pub fn getTokensRemaining(*_): f64 {
        * = _.tokenBucket.drip();
        return _.tokenBucket.content;
    }
}
