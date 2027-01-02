// packages/google-gax/src/gax_settings.cp
// Pure-CP port of `google-gax@6.18.0` `gax.js`, `call.js`, `createApiCall.js`,
// `normalCalls/retries.js`, `normalCalls/timeout.js`, and `normalCalls/normalApiCaller.js`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Status } from "./status.cp";

/// Exponential backoff settings (`BackoffSettings` in `src/gax.js`).
pub struct BackoffSettings {
    pub initialRetryDelayMillis: u64 = 100;
    pub retryDelayMultiplier: f64 = 1.3;
    pub maxRetryDelayMillis: u64 = 60000;
    pub initialRpcTimeoutMillis: u64 = 20000;
    pub rpcTimeoutMultiplier: f64 = 1.0;
    pub maxRpcTimeoutMillis: u64 = 20000;
    pub totalTimeoutMillis: u64 = 600000;
    pub maxRetries: u32 = 0; // 0 means use totalTimeoutMillis
}

/// Default backoff settings factory (`createDefaultBackoffSettings`).
pub fn createDefaultBackoffSettings(): BackoffSettings {
    return BackoffSettings{};
}

/// Retry policy pairing retryable gRPC status codes with `BackoffSettings` (`RetryOptions`).
pub struct RetryOptions {
    pub retryCodes: ManagedVec<Status>? = null;
    pub backoffSettings: BackoffSettings;

    pub static fn init(backoff: BackoffSettings): RetryOptions {
        return RetryOptions{
            retryCodes: null,
            backoffSettings: backoff,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.retryCodes != null) {
            const v = &_.retryCodes.?;
            v.deinit();
            _.retryCodes = null;
        }
    }

    pub fn addCode(*_, alloc: std.mem.Allocator, code: Status): void! {
        if (_.retryCodes == null) {
            _.retryCodes = ManagedVec<Status>.init(alloc);
        }
        const v = &_.retryCodes.?;
        try v.push(code);
    }

    pub fn isRetryable(code: Status): bool {
        if (_.retryCodes != null) {
            const slice = _.retryCodes.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (slice[i] == code) return true;
                i += 1;
            }
        }
        return false;
    }

    pub fn clone(alloc: std.mem.Allocator): RetryOptions! {
        let out = RetryOptions.init(_.backoffSettings);
        errdefer out.deinit(alloc);
        if (_.retryCodes != null) {
            let mv = ManagedVec<Status>.init(alloc);
            errdefer mv.deinit();
            try mv.appendSlice(_.retryCodes.?.asSlice());
            out.retryCodes = mv;
        }
        return out;
    }
}

/// Bundle threshold configuration (`BundleOptions` in `src/gax.js`).
pub struct BundleOptions {
    pub elementCountThreshold: usize = 100;
    pub elementCountLimit: usize = 1000;
    pub requestByteThreshold: usize = 1048576;
    pub requestByteLimit: usize = 10485760;
    pub delayThreshold: u64 = 100;
    pub isBundlingEnabled: bool = true;
}

/// Per-call runtime options (`CallOptions` / `CallSettings` in `src/gax.js`).
pub struct CallSettings {
    pub timeoutMs: u64 = 30000;
    pub maxRetries: u32 = 0;
    pub autoPaginate: bool = true;
    pub pageToken: string = "";
    pub pageSize: u32 = 0;
    pub maxResults: usize = 0;
    pub isBundling: bool = false;
    pub longrunning: bool = false;
    pub apiName: string = "";
    pub backoff: BackoffSettings = BackoffSettings{},
    pub retryOnUnavailable: bool = true;
    pub retryOnDeadlineExceeded: bool = false;
    pub retryOnResourceExhausted: bool = false;
    pub retryOnAborted: bool = false;
    pub retryOnInternal: bool = false;

    /// Merge override options onto base settings (`CallSettings.prototype.merge`).
    pub fn merge(overrideOpts: CallSettings): CallSettings {
        return CallSettings{
            timeoutMs: if (overrideOpts.timeoutMs > 0) overrideOpts.timeoutMs else _.timeoutMs,
            maxRetries: if (overrideOpts.maxRetries > 0) overrideOpts.maxRetries else _.maxRetries,
            autoPaginate: overrideOpts.autoPaginate,
            pageToken: if (overrideOpts.pageToken.len > 0) overrideOpts.pageToken else _.pageToken,
            pageSize: if (overrideOpts.pageSize > 0) overrideOpts.pageSize else _.pageSize,
            maxResults: if (overrideOpts.maxResults > 0) overrideOpts.maxResults else _.maxResults,
            isBundling: overrideOpts.isBundling,
            longrunning: overrideOpts.longrunning,
            apiName: if (overrideOpts.apiName.len > 0) overrideOpts.apiName else _.apiName,
            backoff: overrideOpts.backoff,
            retryOnUnavailable: overrideOpts.retryOnUnavailable,
            retryOnDeadlineExceeded: overrideOpts.retryOnDeadlineExceeded,
            retryOnResourceExhausted: overrideOpts.retryOnResourceExhausted,
            retryOnAborted: overrideOpts.retryOnAborted,
            retryOnInternal: overrideOpts.retryOnInternal,
        };
    }

    pub fn shouldRetryStatus(code: Status): bool {
        return switch (code) {
            Status.UNAVAILABLE => _.retryOnUnavailable,
            Status.DEADLINE_EXCEEDED => _.retryOnDeadlineExceeded,
            Status.RESOURCE_EXHAUSTED => _.retryOnResourceExhausted,
            Status.ABORTED => _.retryOnAborted,
            Status.INTERNAL => _.retryOnInternal,
            else => false,
        };
    }
}

/// Decision returned by `RetryExecutor` after a failed RPC attempt (`normalCalls/retries.js`).
pub struct RetryDecision {
    pub shouldRetry: bool = false;
    pub delayMs: u64 = 0;
    pub nextRpcTimeoutMs: u64 = 0;
    pub attemptNumber: u32 = 0;
    pub stopReason: string = "";
}

/// Stateful exponential backoff & deadline retry controller (`normalCalls/retries.js`).
pub struct RetryExecutor {
    pub backoff: BackoffSettings;
    pub startTimeMs: u64;
    pub currentDelayMs: u64;
    pub currentRpcTimeoutMs: u64;
    pub attempts: u32;
    pub prngState: u64;

    pub static fn init(backoff: BackoffSettings, nowMs: u64, seed: u64): RetryExecutor {
        return RetryExecutor{
            backoff: backoff,
            startTimeMs: nowMs,
            currentDelayMs: backoff.initialRetryDelayMillis,
            currentRpcTimeoutMs: backoff.initialRpcTimeoutMillis,
            attempts: 0,
            prngState: if (seed != 0) seed else 0x9e3779b97f4a7c15,
        };
    }

    fn nextRandomUnit(*_): f64 {
        // xorshift64*
        let x = _.prngState;
        x ^= x >> 12;
        x ^= x << 25;
        x ^= x >> 27;
        _.prngState = x;
        const v = (x *% 2685821657736338717) >> 11;
        return f64(v) / 9007199254740992.0;
    }

    /// Evaluate whether another retry attempt is allowed and compute jittered sleep delay.
    pub fn evaluateFailure(*_, status: Status, isRetryable: bool, nowMs: u64, serverRetryDelayMs: u64?): RetryDecision {
        _.attempts += 1;
        if (!isRetryable) {
            return RetryDecision{
                shouldRetry: false,
                attemptNumber: _.attempts,
                stopReason: "non-retryable status",
            };
        }
        if (_.backoff.maxRetries > 0 && _.attempts > _.backoff.maxRetries) {
            return RetryDecision{
                shouldRetry: false,
                attemptNumber: _.attempts,
                stopReason: "max retries exceeded",
            };
        }
        const elapsed = if (nowMs >= _.startTimeMs) nowMs - _.startTimeMs else 0;
        if (_.backoff.maxRetries == 0 && _.backoff.totalTimeoutMillis > 0 && elapsed >= _.backoff.totalTimeoutMillis) {
            return RetryDecision{
                shouldRetry: false,
                attemptNumber: _.attempts,
                stopReason: "total timeout exceeded",
            };
        }

        // Compute jittered delay (full jitter [0, currentDelayMs] or server RetryInfo override)
        let delay: u64 = 0;
        if (srvDelay := serverRetryDelayMs) {
            delay = srvDelay;
        } else {
            const jitter = _.nextRandomUnit();
            delay = u64(f64(_.currentDelayMs) * (0.5 + 0.5 * jitter));
        }

        if (_.backoff.maxRetries == 0 && _.backoff.totalTimeoutMillis > 0) {
            const remaining = _.backoff.totalTimeoutMillis - elapsed;
            if (delay >= remaining) {
                return RetryDecision{
                    shouldRetry: false,
                    attemptNumber: _.attempts,
                    stopReason: "delay exceeds remaining total timeout",
                };
            }
        }

        // Advance exponential backoff & RPC timeout for subsequent attempts
        const nextDelayF = f64(_.currentDelayMs) * _.backoff.retryDelayMultiplier;
        const nextDelayU: u64 = u64(nextDelayF);
        _.currentDelayMs = if (nextDelayU > _.backoff.maxRetryDelayMillis) _.backoff.maxRetryDelayMillis else nextDelayU;

        const nextTimeoutF = f64(_.currentRpcTimeoutMs) * _.backoff.rpcTimeoutMultiplier;
        const nextTimeoutU: u64 = u64(nextTimeoutF);
        _.currentRpcTimeoutMs = if (nextTimeoutU > _.backoff.maxRpcTimeoutMillis) _.backoff.maxRpcTimeoutMillis else nextTimeoutU;

        * = status;
        return RetryDecision{
            shouldRetry: true,
            delayMs: delay,
            nextRpcTimeoutMs: _.currentRpcTimeoutMs,
            attemptNumber: _.attempts,
        };
    }
}

/// Ongoing RPC call cancellation handle (`OngoingCall` in `src/call.js`).
pub enum OngoingCallState {
    Pending = 0,
    Running = 1,
    Completed = 2,
    Cancelled = 3,
    Failed = 4,
}

pub struct OngoingCall {
    pub id: u64;
    pub state: OngoingCallState;
    pub deadlineMs: u64;
    pub attempts: u32;
    pub lastStatus: Status;

    pub static fn init(id: u64, nowMs: u64, timeoutMs: u64): OngoingCall {
        return OngoingCall{
            id: id,
            state: OngoingCallState.Pending,
            deadlineMs: if (timeoutMs > 0) nowMs + timeoutMs else 0,
            attempts: 0,
            lastStatus: Status.OK,
        };
    }

    pub fn start(*_) {
        _.state = OngoingCallState.Running;
        _.attempts += 1;
    }

    pub fn cancel(*_) {
        if (_.state == OngoingCallState.Pending || _.state == OngoingCallState.Running) {
            _.state = OngoingCallState.Cancelled;
            _.lastStatus = Status.CANCELLED;
        }
    }

    pub fn complete(*_) {
        _.state = OngoingCallState.Completed;
        _.lastStatus = Status.OK;
    }

    pub fn fail(*_, status: Status) {
        _.state = OngoingCallState.Failed;
        _.lastStatus = status;
    }

    pub fn isExpired(nowMs: u64): bool {
        return _.deadlineMs > 0 && nowMs >= _.deadlineMs;
    }

    pub fn isCancelled(): bool {
        return _.state == OngoingCallState.Cancelled;
    }
}

/// Method descriptor table entry for `constructSettings` (`src/gax.js`).
pub struct MethodConfigEntry {
    pub methodName: string = "";
    pub retryPolicyName: string = "";
    pub timeoutMs: u64 = 30000;
    pub isBundling: bool = false;
}

/// Registry mapping RPC method names to resolved `CallSettings` (`constructSettings`).
pub struct ClientSettingsMap {
    pub names: ManagedVec<string>? = null;
    pub settings: ManagedVec<CallSettings>? = null;

    pub static fn init(): ClientSettingsMap {
        return ClientSettingsMap{
            names: null,
            settings: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.names != null) {
            const v = &_.names.?;
            v.deinit();
            _.names = null;
        }
        if (_.settings != null) {
            const v = &_.settings.?;
            v.deinit();
            _.settings = null;
        }
    }

    pub fn set(*_, alloc: std.mem.Allocator, method: string, cfg: CallSettings): void! {
        if (_.names == null) {
            _.names = ManagedVec<string>.init(alloc);
        }
        if (_.settings == null) {
            _.settings = ManagedVec<CallSettings>.init(alloc);
        }
        const nv = &_.names.?;
        const sv = &_.settings.?;
        const nSlice = nv.asSlice();
        let sSlice = sv.asMutSlice();
        let i: usize = 0;
        while (i < nSlice.len) {
            if (std.mem.eql(u8, nSlice[i], method)) {
                sSlice[i] = cfg;
                return;
            }
            i += 1;
        }
        try nv.push(method);
        try sv.push(cfg);
    }

    pub fn get(method: string): CallSettings? {
        if (_.names != null && _.settings != null) {
            const nSlice = _.names.?.asSlice();
            const sSlice = _.settings.?.asSlice();
            let i: usize = 0;
            while (i < nSlice.len) {
                if (std.mem.eql(u8, nSlice[i], method)) {
                    return sSlice[i];
                }
                i += 1;
            }
        }
        return null;
    }
}
