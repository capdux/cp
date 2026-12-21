const std = @import("std");
import { ManagedVec } from "cap:col";

import { INFINITE_PREFIX, SUBSCRIPTION_PREFIX, SWRError } from "./constants";
import { SWRCache } from "./cache";
import { FetcherFn, FetchOutcome, MutatorOptions, internalMutate } from "./mutate";

// ============================================================================
// 1. useSWRInfinite — Paginated / Infinite Loading
// ============================================================================

pub const GetKeyFn = *const fn (usize, []const u8, []u8) []const u8;

pub const SWRInfiniteOptions = struct {
    pub initialSize: usize = 1,
    pub revalidateAll: bool = false,
    pub revalidateFirstPage: bool = true,
    pub persistSize: bool = false,
    pub parallel: bool = false,
};

pub const SWRInfinite = struct {
    pub alloc: std.mem.Allocator,
    pub cache: *SWRCache,
    pub getKey: GetKeyFn,
    pub fetcher: FetcherFn,
    pub opts: SWRInfiniteOptions,
    pub size: usize,
    pub pages: std.ArrayListUnmanaged([]u8),
    pub pageKeys: std.ArrayListUnmanaged([]u8),
    pub isValidating: bool,
    pub isLoading: bool,
    pub errorMsg: ([]u8)?,
    pub fetchCount: usize,

    pub static fn init(
        alloc: std.mem.Allocator,
        cache: *SWRCache,
        getKey: GetKeyFn,
        fetcher: FetcherFn,
        opts: SWRInfiniteOptions,
    ): SWRInfinite {
        return SWRInfinite{
            alloc: alloc,
            cache: cache,
            getKey: getKey,
            fetcher: fetcher,
            opts: opts,
            size: opts.initialSize,
            pages: std.ArrayListUnmanaged([]u8).empty,
            pageKeys: std.ArrayListUnmanaged([]u8).empty,
            isValidating: false,
            isLoading: false,
            errorMsg: null,
            fetchCount: 0,
        };
    }

    pub fn deinit(*_) {
        for (p of _.pages.items) unsafe { _.alloc.free(p); }
        _.pages.deinit(_.alloc);
        for (k of _.pageKeys.items) unsafe { _.alloc.free(k); }
        _.pageKeys.deinit(_.alloc);
        if (e := _.errorMsg) unsafe { _.alloc.free(e); }
    }

    pub fn firstPageCacheKey(alloc: std.mem.Allocator): !([]u8)? {
        let buf: [256]u8 = undefined;
        const k = _.getKey(0, "", &buf);
        if (k.len == 0) return null;
        let out = try unsafe { alloc.alloc(u8, INFINITE_PREFIX.len + k.len) };
        @memcpy(out[0..INFINITE_PREFIX.len], INFINITE_PREFIX);
        @memcpy(out[INFINITE_PREFIX.len..], k);
        return out;
    }

    pub fn setSize(*_, nextSize: usize, nowMs: u64): !usize {
        _.size = nextSize;
        try _.loadPages(nowMs);
        return _.size;
    }

    pub fn loadPages(*_, nowMs: u64): !void {
        _.isValidating = true;
        _.isLoading = _.pages.items.len == 0;

        let newPages = ManagedVec<[]u8>.init(_.alloc);
        let newKeys = ManagedVec<[]u8>.init(_.alloc);
        errdefer {
            for (p of newPages.items) unsafe { _.alloc.free(p); }
            newPages.deinit();
            for (k of newKeys.items) unsafe { _.alloc.free(k); }
            newKeys.deinit();
        }

        let prevPageData: []const u8 = "";
        let pageIdx: usize = 0;
        while (pageIdx < _.size) : (pageIdx += 1) {
            let keyBuf: [256]u8 = undefined;
            const prevForKey: []const u8 = if (_.opts.parallel) "" else prevPageData;
            const pageKey = _.getKey(pageIdx, prevForKey, &keyBuf);
            if (pageKey.len == 0) break;

            const shouldFetch = _.opts.revalidateAll ||
                (pageIdx == 0 && _.opts.revalidateFirstPage) ||
                _.cache.getData(pageKey) == null;

            let pageDataSlice: []const u8 = "";
            if (shouldFetch) {
                const outcome = _.fetcher(_.alloc, pageKey);
                _.fetchCount += 1;
                if (!outcome.ok) {
                    if (old := _.errorMsg) unsafe { _.alloc.free(old); }
                    _.errorMsg = try unsafe { _.alloc.dupe(u8, outcome.errorMsg) };
                    _.isValidating = false;
                    _.isLoading = false;
                    for (p of newPages.items) unsafe { _.alloc.free(p); }
                    newPages.deinit();
                    for (k of newKeys.items) unsafe { _.alloc.free(k); }
                    newKeys.deinit();
                    return;
                }
                try _.cache.set(pageKey, outcome.data, null, false, false, nowMs);
                pageDataSlice = outcome.data;
            } else {
                pageDataSlice = _.cache.getData(pageKey).?;
            }

            const dupData = try unsafe { _.alloc.dupe(u8, pageDataSlice) };
            const dupKey = try unsafe { _.alloc.dupe(u8, pageKey) };
            try newPages.push(dupData);
            try newKeys.push(dupKey);
            prevPageData = dupData;
        }

        for (p of _.pages.items) unsafe { _.alloc.free(p); }
        _.pages.deinit(_.alloc);
        for (k of _.pageKeys.items) unsafe { _.alloc.free(k); }
        _.pageKeys.deinit(_.alloc);

        _.pages = newPages;
        _.pageKeys = newKeys;
        if (old := _.errorMsg) {
            unsafe { _.alloc.free(old); }
            _.errorMsg = null;
        }
        _.isValidating = false;
        _.isLoading = false;
    }

    pub fn pageCount(): usize {
        return _.pages.items.len;
    }

    pub fn getPage(idx: usize): ([]const u8)? {
        if (idx >= _.pages.items.len) return null;
        return _.pages.items[idx];
    }
};

// ============================================================================
// 2. useSWRMutation — Remote Mutations with Race Guard
// ============================================================================

pub const MutationFetcherFn = *const fn (std.mem.Allocator, []const u8, []const u8) FetchOutcome;

pub const SWRMutationOptions = struct {
    pub optimisticData: ([]const u8)? = null,
    pub rollbackOnError: bool = true,
    pub populateCache: bool = false,
    pub revalidate: bool = true,
    pub throwOnError: bool = true,
};

pub const SWRMutation = struct {
    pub alloc: std.mem.Allocator,
    pub cache: *SWRCache,
    pub key: []u8,
    pub fetcher: MutationFetcherFn,
    pub defaultOpts: SWRMutationOptions,
    pub data: ([]u8)?,
    pub errorMsg: ([]u8)?,
    pub isMutating: bool,
    pub latestTriggerId: u64,
    pub triggerCount: usize,

    pub static fn init(
        alloc: std.mem.Allocator,
        cache: *SWRCache,
        key: []const u8,
        fetcher: MutationFetcherFn,
        opts: SWRMutationOptions,
    ): !SWRMutation {
        return SWRMutation{
            alloc: alloc,
            cache: cache,
            key: try unsafe { alloc.dupe(u8, key) },
            fetcher: fetcher,
            defaultOpts: opts,
            data: null,
            errorMsg: null,
            isMutating: false,
            latestTriggerId: 0,
            triggerCount: 0,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.key); }
        if (d := _.data) unsafe { _.alloc.free(d); }
        if (e := _.errorMsg) unsafe { _.alloc.free(e); }
    }

    pub fn reset(*_) {
        if (d := _.data) unsafe { _.alloc.free(d); }
        if (e := _.errorMsg) unsafe { _.alloc.free(e); }
        _.data = null;
        _.errorMsg = null;
        _.isMutating = false;
        _.latestTriggerId += 1;
    }

    pub fn trigger(*_, arg: []const u8, overrideOpts: SWRMutationOptions?, nowMs: u64): !([]const u8)? {
        const opts = overrideOpts ?? _.defaultOpts;
        _.latestTriggerId += 1;
        const myId = _.latestTriggerId;
        _.triggerCount += 1;
        _.isMutating = true;

        // Capture previous cache value for rollback
        let prevCache: ([]u8)? = null;
        if (ex := _.cache.getData(_.key)) {
            prevCache = try unsafe { _.alloc.dupe(u8, ex) };
        }
        defer {
            if (pc := prevCache) unsafe { _.alloc.free(pc); }
        }

        if (optData := opts.optimisticData) {
            try _.cache.set(_.key, optData, null, false, false, nowMs);
        }

        const outcome = _.fetcher(_.alloc, _.key, arg);

        // Ditch stale trigger if reset() or newer trigger ran
        if (myId != _.latestTriggerId) {
            _.isMutating = false;
            return null;
        }

        _.isMutating = false;
        if (outcome.ok) {
            if (old := _.data) unsafe { _.alloc.free(old); }
            if (oldE := _.errorMsg) unsafe { _.alloc.free(oldE); }
            _.data = try unsafe { _.alloc.dupe(u8, outcome.data) };
            _.errorMsg = null;

            if (opts.populateCache) {
                try _.cache.set(_.key, outcome.data, null, false, false, nowMs);
            }
            if (opts.revalidate) {
                _.cache.clearFlight(_.key);
                _.cache.broadcastEvent(.mutate);
            }
            return _.data;
        } else {
            if (oldE := _.errorMsg) unsafe { _.alloc.free(oldE); }
            _.errorMsg = try unsafe { _.alloc.dupe(u8, outcome.errorMsg) };

            if (opts.optimisticData != null && opts.rollbackOnError) {
                const restoreSlice: ([]const u8)? = if (prevCache != null) prevCache.? else null;
                try _.cache.set(_.key, restoreSlice, null, false, false, nowMs);
            }
            if (opts.throwOnError) {
                return SWRError.MutationFailed;
            }
            return null;
        }
    }
};

// ============================================================================
// 3. useSWRSubscription — Ref-Counted Shared Real-Time Subscriptions
// ============================================================================

pub const UnsubscribeHookFn = *const fn ([]const u8) void;

pub const SubscriptionRecord = struct {
    pub subKey: []u8,
    pub rawKey: []u8,
    pub refCount: usize,
    pub data: ([]u8)?,
    pub errorMsg: ([]u8)?,
    pub onTeardown: UnsubscribeHookFn?,
    pub messageCount: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.subKey); }
        unsafe { alloc.free(_.rawKey); }
        if (d := _.data) unsafe { alloc.free(d); }
        if (e := _.errorMsg) unsafe { alloc.free(e); }
    }
};

pub const SubscriptionManager = struct {
    pub alloc: std.mem.Allocator,
    pub cache: *SWRCache,
    pub records: std.ArrayListUnmanaged(SubscriptionRecord),
    pub teardownCount: usize,

    pub static fn init(alloc: std.mem.Allocator, cache: *SWRCache): SubscriptionManager {
        return SubscriptionManager{
            alloc: alloc,
            cache: cache,
            records: std.ArrayListUnmanaged(SubscriptionRecord).empty,
            teardownCount: 0,
        };
    }

    pub fn deinit(*_) {
        for (*r of _.records.items) {
            r.deinit(_.alloc);
        }
        _.records.deinit(_.alloc);
    }

    static fn makeSubKey(alloc: std.mem.Allocator, rawKey: []const u8): ![]u8 {
        let out = try unsafe { alloc.alloc(u8, SUBSCRIPTION_PREFIX.len + rawKey.len) };
        @memcpy(out[0..SUBSCRIPTION_PREFIX.len], SUBSCRIPTION_PREFIX);
        @memcpy(out[SUBSCRIPTION_PREFIX.len..], rawKey);
        return out;
    }

    fn findIndex(rawKey: []const u8): usize? {
        let i: usize = 0;
        while (i < _.records.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.records.items[i].rawKey, rawKey)) return i;
        }
        return null;
    }

    pub fn subscribe(*_, rawKey: []const u8, onTeardown: UnsubscribeHookFn?): !usize {
        if (idx := _.findIndex(rawKey)) {
            _.records.items[idx].refCount += 1;
            return _.records.items[idx].refCount;
        }
        const subKey = try makeSubKey(_.alloc, rawKey);
        const rawDup = try unsafe { _.alloc.dupe(u8, rawKey) };
        try _.records.append(_.alloc, SubscriptionRecord{
            subKey: subKey,
            rawKey: rawDup,
            refCount: 1,
            data: null,
            errorMsg: null,
            onTeardown: onTeardown,
            messageCount: 0,
        });
        return 1;
    }

    pub fn next(*_, rawKey: []const u8, errMsg: ([]const u8)?, data: ([]const u8)?, nowMs: u64): !bool {
        if (idx := _.findIndex(rawKey)) {
            let rec = &_.records.items[idx];
            rec.messageCount += 1;
            if (errMsg != null) {
                if (oldE := rec.errorMsg) unsafe { _.alloc.free(oldE); }
                rec.errorMsg = try unsafe { _.alloc.dupe(u8, errMsg.?) };
                try _.cache.set(rec.subKey, rec.data, errMsg, false, false, nowMs);
            } else if (data != null) {
                if (oldD := rec.data) unsafe { _.alloc.free(oldD); }
                if (oldE := rec.errorMsg) unsafe { _.alloc.free(oldE); }
                rec.data = try unsafe { _.alloc.dupe(u8, data.?) };
                rec.errorMsg = null;
                try _.cache.set(rec.subKey, data, null, false, false, nowMs);
            }
            return true;
        }
        return false;
    }

    pub fn unsubscribe(*_, rawKey: []const u8): bool {
        if (idx := _.findIndex(rawKey)) {
            if (_.records.items[idx].refCount > 1) {
                _.records.items[idx].refCount -= 1;
                return false;
            }
            if (cb := _.records.items[idx].onTeardown) {
                cb(_.records.items[idx].rawKey);
            }
            _.teardownCount += 1;
            _.records.items[idx].deinit(_.alloc);
            * = _.records.orderedRemove(idx);
            return true;
        }
        return false;
    }

    pub fn getData(rawKey: []const u8): ([]const u8)? {
        if (idx := _.findIndex(rawKey)) {
            if (d := _.records.items[idx].data) return d;
        }
        return null;
    }

    pub fn getError(rawKey: []const u8): ([]const u8)? {
        if (idx := _.findIndex(rawKey)) {
            if (e := _.records.items[idx].errorMsg) return e;
        }
        return null;
    }

    pub fn refCount(rawKey: []const u8): usize {
        if (idx := _.findIndex(rawKey)) {
            return _.records.items[idx].refCount;
        }
        return 0;
    }
};
