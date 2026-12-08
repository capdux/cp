// Comprehensive test suite for `cached` (crates.io/cached@4.2.0)

import {
    Duration,
    bytesEq,
    CacheClock,
    CacheVec,
    Return,
    LruList,
    ClaimTable,
    ClaimTableU64,
    ClaimState,
    UnboundCache,
    UnboundCacheU64,
    SizedCache,
    TimedCache,
    TimedSizedCache,
    ExpiringCache,
    ExpiringSizedCache,
    TimedSortedCache,
    ShardedUnboundCache,
    ShardedLruCache,
    ShardedTtlCache,
    ShardedLruTtlCache,
    ShardedExpiringCache,
    ShardedExpiringLruCache,
    ShardedTtlSortedCache,
    Compression,
    CompressionError,
    IoValueCompression,
    DiskCache,
    DiskCacheBuilder,
    DiskCacheSnapshot,
    validateCacheName,
    RedisCacheBuilder,
    RedisCacheBuildError,
    ConnectionString,
    ParsedRedisUrl,
    RespCommandBuilder,
    RespParser,
    RespValueKind,
    ClientSideCacheTracker,
    TrackingMode,
    generateRedisKey,
    clearMatchPattern,
    sanitizeConnectionString,
    ttlMillis,
    OnceCache,
    Memoizer,
    SizedMemoizer,
    TimedMemoizer,
    CachedFn,
    SingleFlightMemoizer,
    StaleWhileRevalidateCache,
    SwrDecision,
    TinyLfuCache,
    FifoCache,
    SieveCache,
    WeightedLruCache,
    ArcCache,
    SlruCache,
    TieredCache,
    TierHitSource,
    NegativeCache,
    NegativeLookupStatus,
    TaggedCache,
    VersionedCache,
    RefreshAheadCache,
    XFetchCache,
    TtlJitter,
} from "cached";

let g_compute_calls: u64 = 0;

fn computeLen(key: []const u8): u64 {
    g_compute_calls += 1;
    return (key.len as u64) * 10;
}

fn computeOnce(): u64 {
    g_compute_calls += 1;
    return 4242;
}

fn keepEvenValues(_key: []const u8, val: i64): bool {
    return (val % 2) == 0;
}

fn main(): !void {
    // 1. LruList O(1) operations & invariants
    {
        let list = LruList<i64>.withCapacity(4);
        defer list.deinit();
        const s1 = list.pushFront(10);
        const s2 = list.pushFront(20);
        const s3 = list.pushFront(30);
        if (list.len() != 3) return error.LruListLenFailed;
        if (!list.validateInvariants()) return error.LruListInvariantsFailed;
        if ((list.peekFront() ?? 0) != 30) return error.LruListFrontFailed;
        if ((list.peekBack() ?? 0) != 10) return error.LruListBackFailed;
        list.moveToFront(s1);
        if ((list.peekFront() ?? 0) != 10) return error.LruListMoveToFrontFailed;
        if ((list.popBack() ?? 0) != 20) return error.LruListPopBackFailed;
        if ((list.remove(s3) ?? 0) != 30) return error.LruListRemoveFailed;
        if (!list.validateInvariants()) return error.LruListInvariantsAfterRemoveFailed;
        * = s2;
    }

    // 2. ClaimTable & ClaimGuard single-flight coalescing
    {
        let claims = ClaimTable.withClock(CacheClock.virtualClock(1_000_000));
        defer claims.deinit();
        let g1 = claims.claimWithLeaseNs("hot:key", 5_000_000) ?? return error.ClaimAcquireFailed;
        defer g1.deinit();
        if (!claims.isClaimed("hot:key")) return error.ClaimIsClaimedFailed;
        if (claims.claim("hot:key") != null) return error.ClaimCoalesceFailed;
        if (claims.stateOf("hot:key") != ClaimState.Claimed) return error.ClaimStateFailed;
        // Advance past lease -> new caller can reclaim
        claims.clock.advanceNs(6_000_000);
        let g2 = claims.claimWithLeaseNs("hot:key", 5_000_000) ?? return error.ClaimLeaseReclaimFailed;
        defer g2.deinit();
        // Old guard cannot release newer token
        if (claims.releaseGuard(&g1)) return error.ClaimStaleReleaseShouldFail;
        if (!claims.releaseGuard(&g2)) return error.ClaimReleaseGuardFailed;
        if (claims.isClaimed("hot:key")) return error.ClaimShouldBeReleased;

        let uclaims = ClaimTableU64.new();
        defer uclaims.deinit();
        if (uclaims.claim(99) == null) return error.ClaimU64AcquireFailed;
        if (uclaims.claim(99) != null) return error.ClaimU64CoalesceFailed;
        if (!uclaims.release(99)) return error.ClaimU64ReleaseFailed;
    }

    // 3. UnboundCache & UnboundCacheU64
    {
        let uc = UnboundCache<i64>.new();
        defer uc.deinit();
        * = uc.set("a", 1);
        * = uc.set("b", 2);
        * = uc.set("c", 3);
        * = uc.set("d", 4);
        if ((uc.get("b") ?? 0) != 2) return error.UnboundGetFailed;
        if (uc.get("missing") != null) return error.UnboundMissFailed;
        if (uc.hits() != 1 || uc.misses() != 1) return error.UnboundMetricsFailed;
        const removed = uc.retain(keepEvenValues);
        if (removed != 2 || uc.len() != 2) return error.UnboundRetainFailed;
        uc.flush();
        if (!uc.isEmpty()) return error.UnboundFlushFailed;

        let u64c = UnboundCacheU64<i64>.new();
        defer u64c.deinit();
        * = u64c.set(7, 700);
        if ((u64c.get(7) ?? 0) != 700) return error.UnboundU64Failed;
    }

    // 4. SizedCache / LruCache
    {
        let lru = SizedCache<i64>.withSize(2);
        defer lru.deinit();
        * = lru.set("k1", 1);
        * = lru.set("k2", 2);
        if ((lru.get("k1") ?? 0) != 1) return error.LruGetFailed; // promotes k1, k2 is LRU
        * = lru.set("k3", 3); // evicts k2
        if (lru.peek("k2") != null) return error.LruEvictionFailed;
        if ((lru.peek("k1") ?? 0) != 1 || (lru.peek("k3") ?? 0) != 3) return error.LruRetainedKeysFailed;
        const ev = try lru.setSize(1);
        if (ev != 1 || lru.len() != 1) return error.LruResizeFailed;
    }

    // 5. TimedCache / TtlCache
    {
        let ttl = TimedCache<i64>.withVirtualClock(1000, 10_000);
        defer ttl.deinit();
        * = ttl.setRefresh(true);
        * = ttl.set("x", 10);
        ttl.clock.advanceNs(600);
        if ((ttl.get("x") ?? 0) != 10) return error.TtlHitBeforeExpiryFailed; // refreshes to 11_600
        ttl.clock.advanceNs(600); // now 11_200, still alive due to refresh!
        if ((ttl.get("x") ?? 0) != 10) return error.TtlRefreshFailed;
        ttl.clock.advanceNs(2000); // expired
        if (ttl.get("x") != null) return error.TtlExpiredShouldMiss;
        if (ttl.expirations() != 1) return error.TtlExpirationCountFailed;
    }

    // 6. TimedSizedCache / LruTtlCache
    {
        let lt = TimedSizedCache<i64>.withVirtualClock(2, 1000, 50_000);
        defer lt.deinit();
        * = lt.set("a", 1);
        * = lt.set("b", 2);
        lt.clock.advanceNs(1500);
        const pruned = lt.pruneExpired();
        if (pruned != 2 || lt.len() != 0) return error.LruTtlPruneFailed;
        * = lt.set("c", 3);
        * = lt.set("d", 4);
        * = lt.set("e", 5);
        if (lt.len() != 2 || lt.peek("c") != null) return error.LruTtlEvictFailed;
    }

    // 7. ExpiringCache & ExpiringSizedCache
    {
        let ec = ExpiringCache<i64>.withVirtualClock(1000);
        defer ec.deinit();
        * = ec.setWithExpiry("short", 1, 1500);
        * = ec.setNeverExpires("perm", 99);
        ec.clock.advanceNs(600);
        if (ec.get("short") != null) return error.ExpiringShortShouldExpire;
        if ((ec.get("perm") ?? 0) != 99) return error.ExpiringPermFailed;

        let es = ExpiringSizedCache<i64>.withVirtualClock(2, 1000);
        defer es.deinit();
        * = es.setWithTtlNs("k1", 10, 500);
        * = es.setWithTtlNs("k2", 20, 5000);
        es.clock.advanceNs(600);
        * = es.setWithTtlNs("k3", 30, 5000); // prunes expired k1 instead of evicting live k2
        if ((es.get("k2") ?? 0) != 20 || (es.get("k3") ?? 0) != 30) return error.ExpiringSizedFailed;
    }

    // 8. TimedSortedCache / TtlSortedCache (min-heap O(log n) expiry)
    {
        let sc = TimedSortedCache<i64>.withVirtualClock(1000, 10_000);
        defer sc.deinit();
        * = sc.setWithLifespanNs("late", 1, 5000);
        * = sc.setWithLifespanNs("early", 2, 200);
        * = sc.setWithLifespanNs("mid", 3, 1000);
        if ((sc.nextExpirationNs() ?? 0) != 10_200) return error.TtlSortedNextExpFailed;
        sc.clock.advanceNs(500);
        const pruned = sc.pruneExpired();
        if (pruned != 1 || sc.len() != 2) return error.TtlSortedPruneFailed;
        if (sc.peek("early") != null) return error.TtlSortedEarlyShouldBeGone;
        if ((sc.get("mid") ?? 0) != 3) return error.TtlSortedMidFailed;
    }

    // 9. All Sharded* caches
    {
        let su = ShardedUnboundCache<i64>.withShards(4);
        defer su.deinit();
        * = su.set("k1", 1);
        * = su.set("k2", 2);
        if ((su.get("k1") ?? 0) != 1 || su.totalHits() != 1) return error.ShardedUnboundFailed;
        su.flushAll();
        if (!su.isEmpty()) return error.ShardedUnboundFlushFailed;

        let sl = ShardedLruCache<i64>.withShardsAndSize(4, 8);
        defer sl.deinit();
        * = sl.set("a", 10);
        * = sl.set("b", 20);
        if ((sl.get("a") ?? 0) != 10 || sl.shardCount() != 4) return error.ShardedLruFailed;

        let st = ShardedTtlCache<i64>.withVirtualClock(4, 1000, 5000);
        defer st.deinit();
        * = st.set("t1", 11);
        st.advanceVirtualClockNs(1500);
        if (st.pruneAll() != 1) return error.ShardedTtlPruneFailed;

        let slt = ShardedLruTtlCache<i64>.withVirtualClock(4, 8, 1000, 5000);
        defer slt.deinit();
        * = slt.set("lt1", 22);
        if ((slt.get("lt1") ?? 0) != 22) return error.ShardedLruTtlFailed;
        slt.advanceVirtualClockNs(2000);
        if (slt.pruneAll() != 1) return error.ShardedLruTtlPruneFailed;

        let se = ShardedExpiringCache<i64>.withVirtualClock(4, 5000);
        defer se.deinit();
        * = se.setWithTtlNs("e1", 33, 500);
        se.advanceVirtualClockNs(600);
        if (se.pruneAll() != 1) return error.ShardedExpiringPruneFailed;

        let sel = ShardedExpiringLruCache<i64>.withVirtualClock(4, 8, 5000);
        defer sel.deinit();
        * = sel.setWithTtlNs("el1", 44, 500);
        if ((sel.get("el1") ?? 0) != 44) return error.ShardedExpiringLruFailed;

        let sts = ShardedTtlSortedCache<i64>.withVirtualClock(4, 1000, 16, 5000);
        defer sts.deinit();
        * = sts.setWithLifespanNs("ts1", 55, 400);
        sts.advanceVirtualClockNs(500);
        if (sts.pruneAll() != 1) return error.ShardedTtlSortedFailed;
    }

    // 10. IoValueCompression (RLE + Zlib + CRC32 + decompression limit guard)
    {
        let raw = CacheVec<u8>.withCapacity(512);
        defer raw.deinit();
        let i: usize = 0;
        while (i < 400) {
            * = raw.push('A');
            i += 1;
        }
        let comp_rle = IoValueCompression.withAlgorithm(Compression.rle());
        comp_rle.setMinCompressSize(32);
        let enc_rle = try comp_rle.encode(raw.asSlice());
        defer enc_rle.deinit();
        if (enc_rle.len >= raw.len) return error.CompressionRleNotSmaller;
        let dec_rle = try comp_rle.decode(enc_rle.asSlice());
        defer dec_rle.deinit();
        if (!bytesEq(dec_rle.asSlice(), raw.asSlice())) return error.CompressionRleRoundTripFailed;

        // Decompression limit guard
        let strict_comp = IoValueCompression.withAlgorithm(Compression.rle());
        strict_comp.setMaxDecompressedSize(100);
        let limit_hit = false;
        * = strict_comp.decode(enc_rle.asSlice()) catch |e| {
            if (e == CompressionError.DecompressionLimitExceeded) {
                limit_hit = true;
            }
        };
        if (!limit_hit) return error.CompressionLimitGuardFailed;

        // Zlib round-trip
        let comp_z = IoValueCompression.withAlgorithm(Compression.zlib(6));
        comp_z.setMinCompressSize(32);
        let enc_z = try comp_z.encode(raw.asSlice());
        defer enc_z.deinit();
        let dec_z = try comp_z.decode(enc_z.asSlice());
        defer dec_z.deinit();
        if (!bytesEq(dec_z.asSlice(), raw.asSlice())) return error.CompressionZlibRoundTripFailed;
    }

    // 11. DiskCache / RedbCache persistence, validation & snapshot
    {
        if (validateCacheName("") || validateCacheName("..") || validateCacheName("a/b")) {
            return error.DiskCacheNameValidationFailed;
        }
        if (!validateCacheName("test_pkg_cached_v1")) return error.DiskCacheValidNameRejected;

        let b = DiskCacheBuilder.new();
        let dc = try b.setDiskDirectory("/tmp")
            .name("test_pkg_cached_unit")
            .setPrefix("ns1")
            .setCompression(Compression.rle())
            .build();
        defer {
            dc.deleteBackingFile();
            dc.deinit();
        }
        try dc.clear();
        try dc.set("alpha", "hello-disk-cache");
        if (v := dc.get("alpha")) {
            let owned = v;
            defer owned.deinit();
            if (!bytesEq(owned.asSlice(), "hello-disk-cache")) return error.DiskCacheGetMismatch;
        } else {
            return error.DiskCacheGetMissing;
        }
        // Snapshot round-trip
        let snap = try DiskCacheSnapshot.exportBytes(&dc);
        defer snap.deinit();
        try dc.clear();
        const imported = try DiskCacheSnapshot.importBytes(&dc, snap.asSlice());
        if (imported != 1 || dc.len() != 1) return error.DiskCacheSnapshotFailed;
    }

    // 12. RedisCache builder, key prefixing, credential sanitization & RESP codec
    {
        // Key framing & escaping
        let rk = generateRedisKey("cached-redis-store:", "pfx:1", "user:42");
        defer rk.deinit();
        if (!bytesEq(rk.asSlice(), "cached-redis-store:pfx%3A1:user%3A42")) return error.RedisKeyEscapeFailed;

        let pat = clearMatchPattern("cached-redis-store:", "app*");
        defer pat.deinit();
        if (!bytesEq(pat.asSlice(), "cached-redis-store:app\\*:*")) return error.RedisClearPatternFailed;

        // Credential sanitization
        let san = sanitizeConnectionString("redis://admin:supersecret@127.0.0.1:6379/2");
        defer san.deinit();
        if (!bytesEq(san.asSlice(), "redis://[REDACTED]@127.0.0.1:6379/2")) return error.RedisSanitizeFailed;

        let cs = try ConnectionString.new("redis://:pw@localhost:6379");
        defer cs.deinit();
        if (!bytesEq(cs.displayRedacted(), "[REDACTED connection string]")) return error.RedisRedactedDisplayFailed;

        // TTL millis clamping
        const ms = try ttlMillis(Duration.fromMicros(500));
        if (ms != 1) return error.RedisSubMsClampFailed;

        // RESP command encode + response parse
        let cmd = RespCommandBuilder.cmdGet("mykey");
        defer cmd.deinit();
        if (!bytesEq(cmd.asSlice(), "*2\r\n$3\r\nGET\r\n$5\r\nmykey\r\n")) return error.RedisRespEncodeFailed;

        const ok_resp = try RespParser.parse("+OK\r\n");
        if (!ok_resp.isOk()) return error.RedisRespParseSimpleFailed;
        const bulk_resp = try RespParser.parse("$5\r\nhello\r\n");
        if (bulk_resp.kind != RespValueKind.BulkString || !bytesEq(bulk_resp.str_val, "hello")) {
            return error.RedisRespParseBulkFailed;
        }
        const null_resp = try RespParser.parse("$-1\r\n");
        if (!null_resp.isNull()) return error.RedisRespParseNullFailed;

        // Builder + loopback get/set
        let rb = RedisCacheBuilder.new();
        let rc = try rb.setPrefix("test")
            .setConnectionString("redis://127.0.0.1:6379/0")
            .setLifespanSecs(30)
            .build();
        defer rc.deinit();
        try rc.set("k", "val123");
        if (got := try rc.get("k")) {
            let owned = got;
            defer owned.deinit();
            if (!bytesEq(owned.asSlice(), "val123")) return error.RedisLoopbackGetFailed;
        } else {
            return error.RedisLoopbackMissing;
        }

        // RESP2 downgrade rejection when client_side_caching is enabled
        let rb2 = RedisCacheBuilder.new();
        let rejected_resp2 = false;
        * = rb2.setPrefix("test")
            .setConnectionString("redis://127.0.0.1:6379/0?protocol=resp2")
            .setClientSideCaching(true)
            .build() catch |e| {
                if (e == RedisCacheBuildError.Resp2DowngradeWithClientSideCaching) {
                    rejected_resp2 = true;
                }
            };
        if (!rejected_resp2) return error.RedisResp2CscRejectFailed;

        // ClientSideCacheTracker invalidation
        let csc = ClientSideCacheTracker.new(16, TrackingMode.Default);
        defer csc.deinit();
        * = csc.putLocal("k1", "v1");
        if (csc.getLocal("k1") == null) return error.RedisCscHitFailed;
        * = csc.onInvalidateKey("k1");
        if (csc.getLocal("k1") != null) return error.RedisCscInvalidateFailed;
    }

    // 13. Memoization & SWR & Advanced Eviction Stores
    {
        g_compute_calls = 0;
        let once = OnceCache<u64>.new();
        const r1 = once.getOrInit(computeOnce);
        const r2 = once.getOrInit(computeOnce);
        if (r1.was_cached || !r2.was_cached || r2.value != 4242 || g_compute_calls != 1) {
            return error.OnceCacheFailed;
        }

        g_compute_calls = 0;
        let memo = Memoizer<u64>.new();
        defer memo.deinit();
        const m1 = memo.call("abc", computeLen);
        const m2 = memo.call("abc", computeLen);
        if (m1.was_cached || !m2.was_cached || m2.value != 30 || g_compute_calls != 1) {
            return error.MemoizerFailed;
        }

        let cf = CachedFn<u64>.new(computeLen, 8, 60_000_000_000);
        defer cf.deinit();
        const c1 = cf.invoke("hello");
        const c2 = cf.invoke("hello");
        if (c1.was_cached || !c2.was_cached || c2.value != 50) return error.CachedFnFailed;

        // Stale-While-Revalidate
        let swr = StaleWhileRevalidateCache<i64>.withVirtualClock(2, 16, 1000, 1000, 10_000);
        defer swr.deinit();
        swr.set("page", 100);
        const fhit = swr.read("page");
        if (fhit.decision != SwrDecision.FreshHit) return error.SwrFreshHitFailed;
        swr.advanceClockNs(1500);
        let w1 = swr.read("page");
        const w2 = swr.read("page");
        if (w1.decision != SwrDecision.StaleRefreshWinner) return error.SwrWinnerFailed;
        if (w2.decision != SwrDecision.StaleServedCoalesced) return error.SwrCoalesceFailed;
        if (claim := w1.claim) {
            let mut_claim = claim;
            defer mut_claim.deinit();
            if (!swr.finishRefresh(&mut_claim, 200)) return error.SwrFinishFailed;
        }

        // WeightedLruCache, SieveCache, ArcCache, SlruCache, TieredCache, NegativeCache, TaggedCache, VersionedCache
        let wc = WeightedLruCache<i64>.withMaxWeight(100);
        defer wc.deinit();
        if (!wc.setWeighted("a", 1, 60)) return error.WeightedSetFailed;
        if (!wc.setWeighted("b", 2, 60)) return error.WeightedEvictSetFailed;
        if (wc.currentWeight() != 60 || wc.len() != 1) return error.WeightedBudgetFailed;

        let sv = SieveCache<i64>.withSize(2);
        defer sv.deinit();
        * = sv.set("a", 1);
        * = sv.set("b", 2);
        * = sv.get("a"); // visited = true
        * = sv.set("c", 3); // evicts unvisited b
        if (sv.peek("a") == null || sv.peek("b") != null) return error.SieveEvictFailed;

        let arc = ArcCache<i64>.withSize(2);
        defer arc.deinit();
        * = arc.set("a", 1);
        * = arc.get("a"); // promote to T2
        * = arc.set("b", 2);
        if (arc.arcStats().t2_len != 1) return error.ArcPromoteFailed;

        let tc = TieredCache<i64>.withVirtualClock(2, 1000, 2, 8, 10_000);
        defer tc.deinit();
        tc.set("hot", 77);
        * = tc.invalidateL1("hot");
        const l2_res = tc.getDetailed("hot");
        if (l2_res.source != TierHitSource.L2 || (l2_res.value ?? 0) != 77) return error.TieredL2HitFailed;

        let nc = NegativeCache<i64>.withVirtualClock(8, 5000, 1000, 10_000);
        defer nc.deinit();
        nc.setNegative("missing_user");
        const nres = nc.get("missing_user");
        if (nres.status != NegativeLookupStatus.NegativeHit) return error.NegativeHitFailed;

        let tagc = TaggedCache<i64>.new();
        defer tagc.deinit();
        let t1: [2][]const u8 = ["user:1", "all"];
        * = tagc.setWithTags("p1", 1, t1[0..2], 0);
        * = tagc.setWithTags("p2", 2, t1[0..2], 0);
        if (tagc.invalidateTag("user:1") != 2 || tagc.len() != 0) return error.TaggedInvalidateFailed;

        let vc = VersionedCache<i64>.new();
        defer vc.deinit();
        const v1 = vc.set("cfg", 10);
        if (vc.compareAndSwap("cfg", v1, 20) == null) return error.VersionedCasFailed;
        if (vc.compareAndSwap("cfg", v1, 30) != null) return error.VersionedCasConflictFailed;
        * = vc.bumpEpoch();
        if (vc.get("cfg") != null) return error.VersionedEpochFailed;
    }
}
