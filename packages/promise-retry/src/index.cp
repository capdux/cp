// Source: npm/promise-retry@2.0.1 (https://github.com/IndigoUnited/node-promise-retry, MIT) | Upstream LOC: 52 -> CP LOC: 56 (107.7%)
import { RetryPolicy, BackoffState } from "p-retry";
import { strEq } from "cap:ascii";

pub const EPROMISERETRY: []const u8 = "EPROMISERETRY";

pub const RetryOptions = struct {
    pub retries: u32 = 10,
    pub factor_num: u64 = 200,
    pub factor_den: u64 = 100,
    pub min_timeout_ms: u64 = 1000,
    pub max_timeout_ms: u64 = 0,
    pub randomize: bool = false,
    pub rng_seed: u64 = 0x9e3779b97f4a7c15,
    pub max_retry_time_ms: u64 = 0,
    pub fn toPolicy(): RetryPolicy {
        return RetryPolicy {
            max_retries: _.retries, min_delay_ms: _.min_timeout_ms, max_delay_ms: _.max_timeout_ms,
            factor_num: _.factor_num, factor_den: _.factor_den,
            jitter_bps: if (_.randomize) { 5000 } else { 0 }, max_elapsed_ms: _.max_retry_time_ms,
        };
    }
};

pub fn AttemptOutcome(comptime T: type): type {
    return union(enum) { ok: T, retry: []const u8, fail: []const u8 };
}

pub fn RetryResult(comptime T: type): type {
    return struct {
        pub value: T? = null,
        pub err_msg: ([]const u8)? = null,
        pub attempts: u32 = 0,
        pub total_delay_ms: u64 = 0,
        pub fn isOk(): bool { return _.value != null; }
    };
}

pub fn isRetryError(code: []const u8): bool { return strEq(code, EPROMISERETRY); }

pub fn promiseRetry(comptime T: type, comptime Ctx: type, options: RetryOptions, ctx: Ctx, attempt_fn: *const fn (Ctx, u32) AttemptOutcome(T)): RetryResult(T) {
    let state = BackoffState.new(options.toPolicy(), options.rng_seed);
    let number: u32 = 1;
    while (true) {
        switch (attempt_fn(ctx, number)) {
            .ok => |v| return .{ value: v, err_msg: null, attempts: number, total_delay_ms: state.totalWaitedMs() },
            .fail => |msg| return .{ value: null, err_msg: msg, attempts: number, total_delay_ms: state.totalWaitedMs() },
            .retry => |msg| {
                if (state.nextDelayMs() == null) {
                    return .{ value: null, err_msg: msg, attempts: number, total_delay_ms: state.totalWaitedMs() };
                }
                number += 1;
            },
        }
    }
}
