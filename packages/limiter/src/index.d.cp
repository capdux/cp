// Type definitions for CP

export fn getMilliseconds(): f64;
export fn clampWaitMs(ms: f64): u64;
export fn wait(ms: f64);
export class RequestQueue {
    pending: usize,
    total_processed: u64,
    fn init(): RequestQueue;
    fn isIdle(): bool;
    fn begin(_: auto);
    fn end(_: auto);
}

export union Interval {
    ms: f64,
    second: void,
    sec: void,
    minute: void,
    min: void,
    hour: void,
    hr: void,
    day: void,
    named: &[]u8,
    fn toMilliseconds(): f64 ! LimiterError;
}

export fn validateTokens(value: f64, name: &[]u8): void ! LimiterError;
export class TokenBucketOpts {
    bucketSize: f64,
    tokensPerInterval: f64,
    interval: Interval,
    parentBucket: (&mut TokenBucket)?,
    clockFn: ClockFn?,
}

export class TokenBucket {
    requests: RequestQueue,
    bucketSize: f64,
    tokensPerInterval: f64,
    interval: f64,
    parentBucket: (&mut TokenBucket)?,
    content: f64,
    lastDrip: f64,
    clockFn: ClockFn,
    fn init(opts: TokenBucketOpts): TokenBucket ! LimiterError;
    fn collectHierarchy(_: auto, buf: &mut [MAX_HIERARCHY_DEPTH]&mut TokenBucket): usize ! LimiterError;
    fn removeTokens(_: auto, count: f64): f64 ! LimiterError;
    fn getWaitTime(_: auto, count: f64): f64 ! LimiterError;
    fn remainingTokens(_: auto): f64 ! LimiterError;
    fn tryRemoveTokens(_: auto, count: f64): bool ! LimiterError;
    fn drip(_: auto): bool;
}

export class RateLimiterOpts {
    tokensPerInterval: f64,
    interval: Interval,
    fireImmediately: bool,
    clockFn: ClockFn?,
}

export class RateLimiter {
    requests: RequestQueue,
    tokenBucket: TokenBucket,
    curIntervalStart: f64,
    tokensThisInterval: f64,
    fireImmediately: bool,
    clockFn: ClockFn,
    fn init(opts: RateLimiterOpts): RateLimiter ! LimiterError;
    fn removeTokens(_: auto, count: f64): f64 ! LimiterError;
    fn tryRemoveTokens(_: auto, count: f64): bool ! LimiterError;
    fn getWaitTime(_: auto, count: f64): f64 ! LimiterError;
    fn getTokensRemaining(_: auto): f64;
}

