const std = @import("std");
import { RevalidateEvent } from "./constants";
import { SWRConfig, SWRConfigOverride, EnvironmentState, mergeConfigs, computeErrorRetryDelay, shouldRetryError } from "./config";
import { SWRCache } from "./cache";
import { FetcherFn, FetchOutcome, MutatorOptions, MutateResult, internalMutate } from "./mutate";

pub const SWRMiddlewareFn = *const fn (*SWRResponse, []const u8) void;

pub const SWRResponse = struct {
    pub data: ([]const u8)?,
    pub errorMsg: ([]const u8)?,
    pub isValidating: bool,
    pub isLoading: bool,
    pub fromFallback: bool,
    pub fromPreviousData: bool,
    pub retryCount: usize,
    pub nextRetryDelayMs: u64?,
    pub loadingSlow: bool,
};

pub const SWRHook = struct {
    pub alloc: std.mem.Allocator,
    pub cache: *SWRCache,
    pub key: []u8,
    pub fetcher: FetcherFn?,
    pub config: SWRConfig,
    pub env: *EnvironmentState,
    pub lagData: ([]u8)?,
    pub retryCount: usize,
    pub nextRetryAtMs: u64?,
    pub lastRefreshAtMs: u64,
    pub fetchCount: usize,
    pub dedupeHitCount: usize,
    pub loadingSlowCount: usize,
    pub middlewares: [8]SWRMiddlewareFn,
    pub middlewareCount: usize,

    pub static fn init(
        alloc: std.mem.Allocator,
        cache: *SWRCache,
        env: *EnvironmentState,
        key: []const u8,
        fetcher: FetcherFn?,
        config: SWRConfig,
    ): !SWRHook {
        return SWRHook{
            alloc: alloc,
            cache: cache,
            key: try unsafe { alloc.dupe(u8, key) },
            fetcher: fetcher,
            config: config,
            env: env,
            lagData: null,
            retryCount: 0,
            nextRetryAtMs: null,
            lastRefreshAtMs: 0,
            fetchCount: 0,
            dedupeHitCount: 0,
            loadingSlowCount: 0,
            middlewares: undefined,
            middlewareCount: 0,
        };
    }

    pub static fn initImmutable(
        alloc: std.mem.Allocator,
        cache: *SWRCache,
        env: *EnvironmentState,
        key: []const u8,
        fetcher: FetcherFn?,
        overrideOpt: SWRConfigOverride?,
    ): !SWRHook {
        let cfg = SWRConfig.immutableConfig();
        if (ov := overrideOpt) {
            cfg = mergeConfigs(cfg, ov);
        }
        return SWRHook.init(alloc, cache, env, key, fetcher, cfg);
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.key); }
        if (ld := _.lagData) unsafe { _.alloc.free(ld); }
    }

    pub fn useMiddleware(*_, mw: SWRMiddlewareFn): bool {
        if (_.middlewareCount >= 8) return false;
        _.middlewares[_.middlewareCount] = mw;
        _.middlewareCount += 1;
        return true;
    }

    pub fn setKey(*_, nextKey: []const u8): !void {
        if (std.mem.eql(u8, _.key, nextKey)) return;
        if (_.config.keepPreviousData) {
            if (cur := _.cache.getData(_.key)) {
                if (old := _.lagData) unsafe { _.alloc.free(old); }
                _.lagData = try unsafe { _.alloc.dupe(u8, cur) };
            }
        }
        const dup = try unsafe { _.alloc.dupe(u8, nextKey) };
        unsafe { _.alloc.free(_.key); }
        _.key = dup;
        _.retryCount = 0;
        _.nextRetryAtMs = null;
    }

    pub fn shouldRevalidateOnMount(): bool {
        if (_.key.len == 0 || _.config.isPaused) return false;
        if (rom := _.config.revalidateOnMount) {
            return rom;
        }
        if (_.cache.getData(_.key) != null) {
            return _.config.revalidateIfStale;
        }
        return true;
    }

    pub fn revalidate(*_, nowMs: u64, dedupe: bool): !bool {
        if (_.key.len == 0 || _.config.isPaused) return false;
        if (_.fetcher == null) return false;
        const fetcherFn = _.fetcher.?;

        // Check deduping window
        if (dedupe) {
            if (flight := _.cache.getFlight(_.key)) {
                if (nowMs < flight.dedupeUntilMs) {
                    _.dedupeHitCount += 1;
                    return false;
                }
            }
        }

        const startTs = _.cache.nextTimestamp();
        const hadData = _.cache.getData(_.key) != null;
        try _.cache.set(_.key, _.cache.getData(_.key), _.cache.getError(_.key), true, !hadData, nowMs);

        const outcome = fetcherFn(_.alloc, _.key);
        _.fetchCount += 1;
        _.lastRefreshAtMs = nowMs;

        // Check if a newer mutation overwrote this key during fetch
        if (stamp := _.cache.getMutationStamp(_.key)) {
            if (stamp.startTs > startTs) {
                return false;
            }
        }

        const dedupeUntil = nowMs + _.config.dedupingInterval;
        if (outcome.ok) {
            try _.cache.setFlight(_.key, nowMs, dedupeUntil, false, outcome.data, null);
            const existing = _.cache.getData(_.key);
            const unchanged = if (existing != null) _.config.isEqual(existing.?, outcome.data) else false;
            if (!unchanged || existing == null) {
                try _.cache.set(_.key, outcome.data, null, false, false, nowMs);
            } else {
                try _.cache.set(_.key, existing, null, false, false, nowMs);
            }
            _.retryCount = 0;
            _.nextRetryAtMs = null;
            if (onSucc := _.config.onSuccess) {
                onSucc(outcome.data, _.key);
            }
            return true;
        } else {
            try _.cache.setFlight(_.key, nowMs, dedupeUntil, false, null, outcome.errorMsg);
            const existing = _.cache.getData(_.key);
            try _.cache.set(_.key, existing, outcome.errorMsg, false, false, nowMs);
            if (onErr := _.config.onError) {
                onErr(outcome.errorMsg, _.key);
            }
            if (shouldRetryError(_.config, _.retryCount)) {
                const delay = computeErrorRetryDelay(_.retryCount, _.config.errorRetryInterval, 0.5);
                _.retryCount += 1;
                _.nextRetryAtMs = nowMs + delay;
            } else {
                _.nextRetryAtMs = null;
            }
            return false;
        }
    }

    pub fn mount(*_, nowMs: u64): !bool {
        if (!_.shouldRevalidateOnMount()) return false;
        return try _.revalidate(nowMs, true);
    }

    pub fn triggerFocus(*_, nowMs: u64): !bool {
        if (!_.config.revalidateOnFocus || _.config.isPaused) return false;
        if (!_.env.canFocusRevalidate(nowMs, _.config.focusThrottleInterval)) return false;
        _.cache.broadcastEvent(.focus);
        return try _.revalidate(nowMs, true);
    }

    pub fn triggerReconnect(*_, nowMs: u64): !bool {
        if (!_.config.revalidateOnReconnect || _.config.isPaused) return false;
        if (!_.env.isOnline()) return false;
        _.cache.broadcastEvent(.reconnect);
        return try _.revalidate(nowMs, true);
    }

    pub fn tick(*_, nowMs: u64): !bool {
        // Check loading slow timeout
        if (st := _.cache.get(_.key)) {
            if (st.isValidating && _.config.loadingTimeout > 0 && nowMs >= st.updatedAtMs + _.config.loadingTimeout) {
                _.loadingSlowCount += 1;
                if (cb := _.config.onLoadingSlow) {
                    cb(_.key);
                }
            }
        }
        // Check scheduled error retry
        if (retryAt := _.nextRetryAtMs) {
            if (nowMs >= retryAt) {
                _.nextRetryAtMs = null;
                _.cache.broadcastEvent(.error_revalidate);
                return try _.revalidate(nowMs, false);
            }
        }
        // Check refreshInterval
        if (_.env.canRefresh(_.config) && nowMs >= _.lastRefreshAtMs + _.config.refreshInterval) {
            return try _.revalidate(nowMs, true);
        }
        return false;
    }

    pub fn mutate(*_, nextData: ([]const u8)?, opts: MutatorOptions, nowMs: u64): !MutateResult {
        return internalMutate(_.cache, _.key, nextData, null, _.fetcher, opts, nowMs);
    }

    pub fn response(): SWRResponse {
        const entry = _.cache.get(_.key);
        let data: ([]const u8)? = if (entry != null) entry.?.data else null;
        let errMsg: ([]const u8)? = if (entry != null) entry.?.errorMsg else null;
        const isVal = if (entry != null) entry.?.isValidating else false;
        const isLoad = if (entry != null) entry.?.isLoading else false;

        let fromPrev = false;
        let fromFallback = false;
        if (data == null && _.config.keepPreviousData && _.lagData != null) {
            data = _.lagData;
            fromPrev = true;
        }
        if (data == null && _.config.fallbackData != null) {
            data = _.config.fallbackData;
            fromFallback = true;
        }

        let resp = SWRResponse{
            data: data,
            errorMsg: errMsg,
            isValidating: isVal,
            isLoading: isLoad,
            fromFallback: fromFallback,
            fromPreviousData: fromPrev,
            retryCount: _.retryCount,
            nextRetryDelayMs: _.nextRetryAtMs,
            loadingSlow: _.loadingSlowCount > 0,
        };

        let i: usize = 0;
        while (i < _.middlewareCount) : (i += 1) {
            _.middlewares[i](&resp, _.key);
        }
        return resp;
    }
};

pub fn preload(cache: *SWRCache, key: []const u8, fetcher: *const fn (std.mem.Allocator, []const u8) FetchOutcome, nowMs: u64): !bool {
    if (key.len == 0) return false;
    if (flight := cache.getFlight(key)) {
        if (nowMs < flight.dedupeUntilMs) return true;
    }
    const outcome = fetcher(cache.alloc, key);
    if (outcome.ok) {
        try cache.setFlight(key, nowMs, nowMs + 2000, false, outcome.data, null);
        try cache.set(key, outcome.data, null, false, false, nowMs);
        return true;
    }
    return false;
}
