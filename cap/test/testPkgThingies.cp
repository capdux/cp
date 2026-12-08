import {
    encode64,
    decode64,
    dataUri,
    hash,
    makeXorShift32,
    randomStr,
    normalizeEmail,
    hasKeys,
    OfResult,
    LruCache,
    LruTtlMap,
    TtlCache,
    TimedQueue,
    TimedState,
    Locks,
    ConcurrencyLimiter,
    Value,
    Defer,
    DeferState,
    OnceCell
} from "thingies";
const std = @import("std");

fn addReducer(acc: i64, item: i64): i64 {
    return acc + item;
}

let g_notified: usize = 0;
fn onValueChanged(ctx: *anyopaque) {
    * = ctx;
    g_notified += 1;
}

let g_once_calls: usize = 0;
fn computeOnce(): i32 {
    g_once_calls += 1;
    return 42;
}

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // base64 + dataUri + hash
    const b64 = try encode64(allocator, "hello thingies");
    defer allocator.free(b64);
    const decoded = try decode64(allocator, b64);
    defer allocator.free(decoded);
    if (!std.mem.eql(u8, decoded, "hello thingies")) return error.Base64Mismatch;

    const uri = try dataUri(allocator, "a b&c", "text/plain");
    defer allocator.free(uri);
    if (!std.mem.eql(u8, uri, "data:text/plain;utf8,a%20b%26c")) return error.BadDataUri;

    if (hash("abc") != hash("abc") || hash("abc") == hash("abd")) return error.BadHash;

    // XorShift32 + randomStr
    let rng = makeXorShift32(123456);
    const r1 = rng.next();
    const r2 = rng.next();
    if (r1 == r2) return error.BadPrng;

    const rs = try randomStr(allocator, 16, 777);
    defer allocator.free(rs);
    if (rs.len != 16) return error.BadRandomStrLen;

    // normalizeEmail
    const norm = try normalizeEmail(allocator, "Michal.Loler+twitter@Gmail.com");
    defer allocator.free(norm);
    if (!std.mem.eql(u8, norm, "michalloler@gmail.com")) return error.BadEmailNorm;

    const nums: [2]i32 = [ 1, 2 ];
    if (!hasKeys(i32, &nums)) return error.ExpectedKeys;

    const resOk = OfResult(i32).ok(99);
    if (!resOk.isOk() || resOk.value.? != 99) return error.BadOfResult;

    // LruCache
    let lru = LruCache(i32).init(allocator, 2);
    defer lru.deinit();
    try lru.set("a", 1);
    try lru.set("b", 2);
    if (lru.get("a").? != 1) return error.LruGetA;
    try lru.set("c", 3); // evicts "b"
    if (lru.has("b")) return error.LruShouldEvictB;
    if (!lru.has("a") || !lru.has("c") || lru.size() != 2) return error.LruBadState;

    // LruTtlMap
    let ttlMap = LruTtlMap(i32).init(allocator, 4);
    defer ttlMap.deinit();
    try ttlMap.set("k1", 10, 1000);
    if (ttlMap.get("k1", 500).? != 10) return error.TtlMapHit;
    if (ttlMap.get("k1", 1500) != null) return error.TtlMapShouldExpire;

    // TtlCache (stale-while-revalidate)
    let tc = TtlCache(i32).init(allocator);
    defer tc.deinit();
    tc.ttl = 100;
    tc.eviction_time = 200;
    try tc.put("x", 7, 1000);
    const fresh = tc.getSync("x", 1050);
    if (fresh.value.? != 7 || fresh.needs_refresh) return error.TtlCacheFresh;
    const stale = tc.getSync("x", 1150);
    if (stale.value.? != 7 || !stale.needs_refresh) return error.TtlCacheStale;
    const gone = tc.getSync("x", 1300);
    if (gone.value != null || !gone.needs_refresh) return error.TtlCacheEvicted;

    // TimedQueue & TimedState
    let tq = TimedQueue(i32).init(allocator, 2, 1000);
    defer tq.deinit();
    if (try tq.push(10, 100)) return error.QueueEarlyFlush;
    if (!(try tq.push(20, 200))) return error.QueueShouldFlush;
    const batch = try tq.flush();
    defer allocator.free(batch);
    if (batch.len != 2 || batch[0] != 10 || batch[1] != 20) return error.BadQueueBatch;

    let ts = TimedState(i64, i64).init(0, &addReducer, 3, 500);
    * = ts.push(5, 100);
    * = ts.push(7, 200);
    if (!ts.shouldFlush(700)) return error.StateTimeFlush;
    if (ts.flush() != 12 || ts.current() != 0) return error.BadStateFlush;

    // Locks + ConcurrencyLimiter
    let locks = Locks.init(allocator, "lock-");
    defer locks.deinit();
    const tok = (try locks.acquire("job1", 1000, 500)) orelse return error.LockAcquireFailed;
    if ((try locks.acquire("job1", 1000, 600)) != null) return error.LockDoubleAcquire;
    if (!(try locks.isLocked("job1", 1000))) return error.ExpectedLocked;
    if (!(try locks.release("job1", tok))) return error.LockReleaseFailed;
    if (try locks.isLocked("job1", 1000)) return error.ExpectedUnlocked;

    let lim = ConcurrencyLimiter.init(2);
    if (!lim.tryAcquire() || !lim.tryAcquire() || lim.tryAcquire()) return error.BadLimiter;
    lim.release();
    if (lim.available() != 1) return error.BadLimiterAvail;

    // Value + Defer + OnceCell
    g_notified = 0;
    let v = Value(i32).init(allocator, 1);
    defer v.deinit();
    let dummy: u8 = 0;
    const subId = try v.subscribe(&dummy, &onValueChanged);
    v.next(1, false);
    if (g_notified != 0) return error.ValueSpuriousEmit;
    v.next(2, false);
    if (g_notified != 1 || v.getSnapshot() != 2) return error.ValueEmitFailed;
    * = v.unsubscribe(subId);

    let d = Defer(i32).init();
    if (!d.resolve(77) || d.resolve(88)) return error.DeferBadResolve;
    if (d.state != DeferState.Resolved || d.getValue().? != 77) return error.DeferBadState;

    g_once_calls = 0;
    let cell = OnceCell(i32).init();
    if (cell.getOrInit(&computeOnce) != 42 || cell.getOrInit(&computeOnce) != 42 || g_once_calls != 1) {
        return error.OnceCellFailed;
    }
}
