const std = @import("std");
import { RevalidateEvent } from "./constants";
import { SWRConfig, SWRConfigOverride, EnvironmentState, mergeConfigs } from "./config";
import { SWRCache } from "./cache";
import { FetcherFn, MutatorOptions, mutateByFilter, KeyFilterFn } from "./mutate";
import { SWRHook, SWRMiddlewareFn, preload } from "./swr";

pub const FallbackEntry = struct {
    pub key: []u8,
    pub data: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        unsafe { alloc.free(_.data); }
    }
};

pub const CacheStats = struct {
    pub totalEntries: usize,
    pub validatingCount: usize,
    pub loadingCount: usize,
    pub errorCount: usize,
    pub activeFlights: usize,
    pub subscriberCount: usize,
};

/// Hierarchical SWRConfig provider (equivalent to `<SWRConfig value={...}>`).
/// Supports nested config overrides, shared fallback data hydration, middleware
/// inheritance, and global cache revalidation across focus/reconnect events.
pub const SWRConfigProvider = struct {
    pub alloc: std.mem.Allocator,
    pub config: SWRConfig,
    pub cache: *SWRCache,
    pub env: *EnvironmentState,
    pub fallbacks: std.ArrayListUnmanaged(FallbackEntry),
    pub middlewares: [8]SWRMiddlewareFn,
    pub middlewareCount: usize,
    pub preloadKeys: std.ArrayListUnmanaged([]u8),

    pub static fn init(
        alloc: std.mem.Allocator,
        cache: *SWRCache,
        env: *EnvironmentState,
        config: SWRConfig,
    ): SWRConfigProvider {
        return SWRConfigProvider{
            alloc: alloc,
            config: config,
            cache: cache,
            env: env,
            fallbacks: std.ArrayListUnmanaged(FallbackEntry).empty,
            middlewares: undefined,
            middlewareCount: 0,
            preloadKeys: std.ArrayListUnmanaged([]u8).empty,
        };
    }

    pub static fn initChild(
        parent: *const SWRConfigProvider,
        overrideCfg: SWRConfigOverride,
    ): !SWRConfigProvider {
        let child = SWRConfigProvider{
            alloc: parent.alloc,
            config: mergeConfigs(parent.config, overrideCfg),
            cache: parent.cache,
            env: parent.env,
            fallbacks: std.ArrayListUnmanaged(FallbackEntry).empty,
            middlewares: parent.middlewares,
            middlewareCount: parent.middlewareCount,
            preloadKeys: std.ArrayListUnmanaged([]u8).empty,
        };
        for (fb of parent.fallbacks.items) {
            try child.setFallback(fb.key, fb.data);
        }
        return child;
    }

    pub fn deinit(*_) {
        for (*fb of _.fallbacks.items) {
            fb.deinit(_.alloc);
        }
        _.fallbacks.deinit(_.alloc);
        for (pk of _.preloadKeys.items) {
            unsafe { _.alloc.free(pk); }
        }
        _.preloadKeys.deinit(_.alloc);
    }

    pub fn setFallback(*_, key: []const u8, data: []const u8): !void {
        for (*fb of _.fallbacks.items) {
            if (std.mem.eql(u8, fb.key, key)) {
                const dup = try unsafe { _.alloc.dupe(u8, data) };
                unsafe { _.alloc.free(fb.data); }
                fb.data = dup;
                return;
            }
        }
        try _.fallbacks.append(_.alloc, FallbackEntry{
            key: try unsafe { _.alloc.dupe(u8, key) },
            data: try unsafe { _.alloc.dupe(u8, data) },
        });
    }

    pub fn getFallback(key: []const u8): ([]const u8)? {
        for (fb of _.fallbacks.items) {
            if (std.mem.eql(u8, fb.key, key)) return fb.data;
        }
        return null;
    }

    pub fn hydrateFallbacksToCache(*_, nowMs: u64): !usize {
        let hydrated: usize = 0;
        for (fb of _.fallbacks.items) {
            if (!_.cache.has(fb.key)) {
                try _.cache.set(fb.key, fb.data, null, false, false, nowMs);
                hydrated += 1;
            }
        }
        return hydrated;
    }

    pub fn addMiddleware(*_, mw: SWRMiddlewareFn): bool {
        if (_.middlewareCount >= 8) return false;
        _.middlewares[_.middlewareCount] = mw;
        _.middlewareCount += 1;
        return true;
    }

    pub fn createHook(*_, key: []const u8, fetcher: FetcherFn?, overrideOpt: SWRConfigOverride?): !SWRHook {
        let cfg = _.config;
        if (ov := overrideOpt) {
            cfg = mergeConfigs(cfg, ov);
        }
        if (cfg.fallbackData == null) {
            if (fb := _.getFallback(key)) {
                cfg.fallbackData = fb;
            }
        }
        let hook = try SWRHook.init(_.alloc, _.cache, _.env, key, fetcher, cfg);
        let i: usize = 0;
        while (i < _.middlewareCount) : (i += 1) {
            * = hook.useMiddleware(_.middlewares[i]);
        }
        return hook;
    }

    pub fn preloadResource(*_, key: []const u8, fetcher: FetcherFn, nowMs: u64): !bool {
        const ok = try preload(_.cache, key, fetcher, nowMs);
        if (ok) {
            let exists = false;
            for (pk of _.preloadKeys.items) {
                if (std.mem.eql(u8, pk, key)) {
                    exists = true;
                    break;
                }
            }
            if (!exists) {
                try _.preloadKeys.append(_.alloc, try unsafe { _.alloc.dupe(u8, key) });
            }
        }
        return ok;
    }

    pub fn mutateMatching(
        *_,
        filter: KeyFilterFn,
        nextData: ([]const u8)?,
        revalidator: FetcherFn?,
        opts: MutatorOptions,
        nowMs: u64,
    ): !usize {
        return mutateByFilter(_.cache, filter, nextData, revalidator, opts, nowMs);
    }

    pub fn pruneExpiredFlights(*_, nowMs: u64): usize {
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.cache.flights.items.len) {
            const f = _.cache.flights.items[i];
            if (!f.inFlight && nowMs >= f.dedupeUntilMs) {
                _.cache.flights.items[i].deinit(_.cache.alloc);
                * = _.cache.flights.orderedRemove(i);
                removed += 1;
            } else {
                i += 1;
            }
        }
        return removed;
    }

    pub fn notifyFocus(*_, hooks: []*SWRHook, nowMs: u64): !usize {
        _.cache.broadcastEvent(.focus);
        let count: usize = 0;
        for (h of hooks) {
            if (try h.triggerFocus(nowMs)) {
                count += 1;
            }
        }
        return count;
    }

    pub fn notifyReconnect(*_, hooks: []*SWRHook, nowMs: u64): !usize {
        _.env.online = true;
        _.cache.broadcastEvent(.reconnect);
        let count: usize = 0;
        for (h of hooks) {
            if (try h.triggerReconnect(nowMs)) {
                count += 1;
            }
        }
        return count;
    }

    pub fn inspectStats(): CacheStats {
        let validating: usize = 0;
        let loading: usize = 0;
        let errors: usize = 0;
        for (e of _.cache.entries.items) {
            if (e.state.isValidating) validating += 1;
            if (e.state.isLoading) loading += 1;
            if (e.state.errorMsg != null) errors += 1;
        }
        let activeSubs: usize = 0;
        for (s of _.cache.subscribers.items) {
            if (s.active) activeSubs += 1;
        }
        return CacheStats{
            totalEntries: _.cache.entries.items.len,
            validatingCount: validating,
            loadingCount: loading,
            errorCount: errors,
            activeFlights: _.cache.flights.items.len,
            subscriberCount: activeSubs,
        };
    }
};
