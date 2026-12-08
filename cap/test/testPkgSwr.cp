const std = @import("std");
import {
    INFINITE_PREFIX,
    HashValue,
    ObjectField,
    stableHash,
    serializeKey,
    SWRConfig,
    SWRConfigOverride,
    EnvironmentState,
    computeErrorRetryDelay,
    SWRCache,
    FetchOutcome,
    MutatorOptions,
    SWRHook,
    SWRInfinite,
    SWRInfiniteOptions,
    SWRMutation,
    SWRMutationOptions,
    SubscriptionManager,
    SWRConfigProvider,
} from "swr";

fn okFetcher(alloc: std.mem.Allocator, key: []const u8): FetchOutcome {
    * = alloc;
    if (std.mem.eql(u8, key, "/api/user")) return FetchOutcome.success("{\"name\":\"Alice\"}");
    if (std.mem.eql(u8, key, "/api/fail")) return FetchOutcome.failure("503 Unavailable");
    if (std.mem.eql(u8, key, "/api/page?p=0")) return FetchOutcome.success("page0");
    if (std.mem.eql(u8, key, "/api/page?p=1")) return FetchOutcome.success("page1");
    if (std.mem.eql(u8, key, "/api/page?p=2")) return FetchOutcome.success("page2");
    return FetchOutcome.success("ok");
}

fn pageKeyFn(pageIndex: usize, prevData: []const u8, buf: []u8): []const u8 {
    * = prevData;
    if (pageIndex >= 3) return "";
    return std.fmt.bufPrint(buf, "/api/page?p={d}", .{pageIndex}) catch "";
}

fn mutationFetcher(alloc: std.mem.Allocator, key: []const u8, arg: []const u8): FetchOutcome {
    * = alloc;
    * = key;
    if (std.mem.eql(u8, arg, "bad")) return FetchOutcome.failure("validation error");
    return FetchOutcome.success("updated-profile");
}

fn prefixApiFilter(key: []const u8): bool {
    return std.mem.startsWith(u8, key, "/api/");
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. stableHash & serializeKey (order-independent object keys)
    const fields1: [2]ObjectField = [
        ObjectField{ key: "b", value: HashValue.int(2) },
        ObjectField{ key: "a", value: HashValue.str("hi") },
    ];
    const fields2: [2]ObjectField = [
        ObjectField{ key: "a", value: HashValue.str("hi") },
        ObjectField{ key: "b", value: HashValue.int(2) },
    ];
    const h1 = try stableHash(alloc, HashValue.obj(&fields1));
    defer alloc.free(h1);
    const h2 = try stableHash(alloc, HashValue.obj(&fields2));
    defer alloc.free(h2);
    if (!std.mem.eql(u8, h1, h2)) return error.UnstableObjectHash;

    let skNull = try serializeKey(alloc, HashValue.nullVal());
    defer skNull.deinit(alloc);
    if (!skNull.isEmpty) return error.ExpectedEmptyNullKey;

    // 2. Exponential backoff delay
    const d0 = computeErrorRetryDelay(0, 5000, 0.5);
    const d2 = computeErrorRetryDelay(2, 5000, 0.5);
    if (d0 != 5000 || d2 != 20000) return error.BadBackoffDelay;

    // 3. SWRConfigProvider + SWRHook mount, deduping, focus throttle, keepPreviousData
    let cache = SWRCache.init(alloc);
    defer cache.deinit();
    let env = EnvironmentState{};
    let provider = SWRConfigProvider.init(alloc, &cache, &env, SWRConfig.defaultConfig());
    defer provider.deinit();
    try provider.setFallback("/api/fallback", "ssr-data");

    let hook = try provider.createHook("/api/user", okFetcher, SWRConfigOverride{
        dedupingInterval: 2000,
        focusThrottleInterval: 5000,
        keepPreviousData: true,
    });
    defer hook.deinit();

    // First mount fetches
    if (!(try hook.mount(1000))) return error.ExpectedInitialFetch;
    if (!std.mem.eql(u8, hook.response().data.?, "{\"name\":\"Alice\"}")) return error.BadUserData;
    if (hook.fetchCount != 1) return error.BadFetchCount1;

    // Within dedupingInterval (1500 < 3000) -> deduped!
    if (try hook.revalidate(1500, true)) return error.ExpectedDeduped;
    if (hook.dedupeHitCount != 1) return error.ExpectedDedupeHit;

    // After dedupingInterval -> revalidates
    if (!(try hook.revalidate(4000, true))) return error.ExpectedRevalidate;
    if (hook.fetchCount != 2) return error.BadFetchCount2;

    // keepPreviousData when switching to unfetched key
    try hook.setKey("/api/other");
    const lagResp = hook.response();
    if (!lagResp.fromPreviousData || !std.mem.eql(u8, lagResp.data.?, "{\"name\":\"Alice\"}")) return error.BadLagData;

    // 4. Error retry scheduling
    let failHook = try provider.createHook("/api/fail", okFetcher, SWRConfigOverride{
        errorRetryCount: 2,
        errorRetryInterval: 1000,
    });
    defer failHook.deinit();
    if (try failHook.mount(100)) return error.ExpectedFailMount;
    if (failHook.retryCount != 1 || failHook.nextRetryAtMs == null) return error.ExpectedRetryScheduled;
    * = try failHook.tick(failHook.nextRetryAtMs.?);
    if (failHook.retryCount != 2) return error.ExpectedRetryCount2;

    // 5. Optimistic mutation with rollbackOnError
    let swrMut = try SWRMutation.init(alloc, &cache, "/api/user", mutationFetcher, SWRMutationOptions{
        optimisticData: "{\"name\":\"Optimistic\"}",
        rollbackOnError: true,
        populateCache: true,
        revalidate: false,
        throwOnError: false,
    });
    defer swrMut.deinit();
    const failRes = try swrMut.trigger("bad", null, 5000);
    if (failRes != null) return error.ExpectedNullOnFail;
    // Rolled back to previous cached value
    if (!std.mem.eql(u8, cache.getData("/api/user").?, "{\"name\":\"Alice\"}")) return error.ExpectedRollback;

    const okRes = try swrMut.trigger("good", null, 6000);
    if (!std.mem.eql(u8, okRes.?, "updated-profile")) return error.BadMutationResult;
    if (!std.mem.eql(u8, cache.getData("/api/user").?, "updated-profile")) return error.ExpectedPopulatedCache;

    // 6. useSWRInfinite pagination
    let inf = SWRInfinite.init(alloc, &cache, pageKeyFn, okFetcher, SWRInfiniteOptions{
        initialSize: 1,
        revalidateFirstPage: false,
    });
    defer inf.deinit();
    const fk = (try inf.firstPageCacheKey(alloc)).?;
    defer alloc.free(fk);
    if (!std.mem.startsWith(u8, fk, INFINITE_PREFIX)) return error.BadInfinitePrefix;

    try inf.loadPages(7000);
    if (inf.pageCount() != 1 || !std.mem.eql(u8, inf.getPage(0).?, "page0")) return error.BadPage0;
    * = try inf.setSize(3, 8000);
    if (inf.pageCount() != 3 || !std.mem.eql(u8, inf.getPage(2).?, "page2")) return error.BadPage2;

    // 7. useSWRSubscription ref-counted shared subscriptions
    let subs = SubscriptionManager.init(alloc, &cache);
    defer subs.deinit();
    if ((try subs.subscribe("ws://prices", null)) != 1) return error.BadRef1;
    if ((try subs.subscribe("ws://prices", null)) != 2) return error.BadRef2;
    if (!(try subs.next("ws://prices", null, "BTC=95000", 9000))) return error.BadSubNext;
    if (!std.mem.eql(u8, subs.getData("ws://prices").?, "BTC=95000")) return error.BadSubData;
    if (subs.unsubscribe("ws://prices")) return error.ShouldNotTeardownYet;
    if (!subs.unsubscribe("ws://prices")) return error.ShouldTeardownNow;
    if (subs.teardownCount != 1) return error.BadTeardownCount;

    // 8. Batch filter mutation & stats
    const mutatedCount = try provider.mutateMatching(prefixApiFilter, null, null, MutatorOptions{
        revalidate: false,
        populateCache: false,
    }, 10000);
    if (mutatedCount == 0) return error.ExpectedFilterMatches;
    const stats = provider.inspectStats();
    if (stats.totalEntries == 0) return error.ExpectedCacheEntries;
}
