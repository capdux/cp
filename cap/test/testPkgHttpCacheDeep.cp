// Source: Deep verification test suite for cap:http/cache (lib/http/cache)
// Covers:
//   1. Cache-Control full directives, quoted-string isolation, trailing-backslash defense, shared vs private mode
//   2. RFC 9110 HTTP-date (IMF-fixdate, RFC 850, asctime), Age/Date/Expires & 10% Last-Modified heuristic freshness
//   3. Path safety (safeBodyFileName, safeEntryKey, shardPrefix)
//   4. Multi-Vary variant storage/negotiation, whitespace normalization, and Vary: * rejection
//   5. 304 Not Modified conditional headers & hop-by-hop / Connection-nominated header merge
//   6. Range header parsing & 206 Partial Content / 416 / multipart/byteranges synthesis
//   7. Streaming HttpCacheBodyWriter, size cap enforcement, abort safety, and LRU eviction with active-writer protection
//   8. Unsafe HTTP method invalidation (POST/PUT/DELETE/PATCH + same-origin Location/Content-Location) & origin cleanup
//   9. Disk sharded persistence (cap:fs) + index.meta reload across store restarts

const std = @import("std");
import { test, expect_eq, expect_true } from "cap:test";
import { exists, remove, rmdir } from "cap:fs";
import {
    HTTP_CACHE_FORMAT_VERSION,
    CacheError,
    StorageMode,
    HeaderPair,
    HttpCacheVaryHeader,
    HttpCacheEntryMetadata,
    CacheLookupStatus,
    extractUrlOrigin,
    resolveRelativeUrl,
    stableCacheHash,
    keyForUrlAlloc,
    uniqueSuffixAlloc,
    parseHttpDateUnixMs,
    formatHttpDateUnixMs,
    safeBodyFileName,
    safeEntryKey,
    shardPrefix,
    responseVaryHeaderNames,
    captureVaryHeaders,
    varyHeadersMatch,
    freeVaryHeaders,
    parseCacheControl,
    cacheExpiresAtUnixMs,
    cacheExpiresAtUnixMsHeuristic,
    responseCachePolicyAt,
    cacheableResponsePartsPolicy,
    cachedResponseIsStaleAt,
    cachedResponseIsFreshImmutableAt,
    cachedResponseCanServeStaleWhileRevalidateAt,
    cachedResponseCanServeStaleIfErrorAt,
    requestCacheControlForbidsStorage,
    requestCacheControlRequiresValidation,
    requestPragmaRequiresValidation,
    requestHeaderRequiresValidation,
    isUnsafeHttpMethod,
    validationHeadersFromHeaders,
    mergeNotModifiedHeaders,
    freeHeaderPairs,
    RangeSynthesisStatus,
    parseByteRangeHeader,
    parseContentRange,
    synthesizeRangeResponse,
    freeRangeResponse,
    serializeMetadata,
    deserializeMetadata,
    freeMetadata,
    HttpCacheStore,
    freeCachedEntry,
    freeLookupResult,
    freeEntryInfos,
} from "cap:http/cache";

fn eqStr(a: string, b: string): bool {
    return std.mem.eql(u8, a, b);
}

fn findHeader(headers: []const HeaderPair, name: string): string? {
    let i: usize = 0;
    while (i < headers.len) {
        if (std.ascii.eqlIgnoreCase(headers[i].name, name)) {
            return headers[i].value;
        }
        i += 1;
    }
    return null;
}

test("http-cache: Cache-Control full directives, quoted isolation & malformed trailing backslash", () => {
    const alloc = std.testing.allocator;

    const dirs = try parseCacheControl(
        alloc,
        "public, max-age=120, s-maxage=300, must-revalidate, immutable, stale-while-revalidate=60, stale-if-error=600, min-fresh=10, max-stale=30",
    );
    expect_true(dirs.is_public);
    expect_true(!dirs.is_private);
    expect_eq(dirs.max_age.?, 120);
    expect_eq(dirs.s_maxage.?, 300);
    expect_true(dirs.must_revalidate);
    expect_true(dirs.immutable);
    expect_eq(dirs.stale_while_revalidate.?, 60);
    expect_eq(dirs.stale_if_error.?, 600);
    expect_eq(dirs.min_fresh.?, 10);
    expect_true(dirs.has_max_stale);
    expect_eq(dirs.max_stale.?, 30);

    // Quoted arguments must not leak directives
    expect_true(try requestCacheControlForbidsStorage(alloc, "no-store"));
    expect_true(try requestCacheControlForbidsStorage(alloc, "NO-STORE"));
    expect_true(try requestCacheControlForbidsStorage(alloc, "max-age=0, no-store"));
    expect_true(!(try requestCacheControlForbidsStorage(alloc, "other=\"x, no-store, y\"")));

    expect_true(!(try requestCacheControlRequiresValidation(alloc, "max-age=600, private=\"Set-Cookie, X-Auth\"")));
    expect_true(try requestCacheControlRequiresValidation(alloc, "max-age=600, no-cache=\"Set-Cookie, X-Auth\""));
    expect_true(!(try requestCacheControlRequiresValidation(alloc, "max-age=600, private=\"a, no-cache, b\"")));
    expect_true(!(try requestPragmaRequiresValidation(alloc, "token=\"a, no-cache, b\"")));
    expect_true(try requestPragmaRequiresValidation(alloc, "no-cache"));
    expect_true(try requestHeaderRequiresValidation(alloc, "Cache-Control", "max-age=0"));

    // Trailing backslash must not manufacture a freshness lifetime
    const bad_hdrs: [1]HeaderPair = [
        HeaderPair{ name: "Cache-Control", value: "max-age=\"31536000\\" },
    ];
    const bad_pol = try responseCachePolicyAt(alloc, bad_hdrs[0..], 1000000, true, false);
    expect_true(bad_pol.expires_at_unix_ms == null);

    // Quoted extension containing no-store must not disable storage
    const ext_hdrs: [1]HeaderPair = [
        HeaderPair{ name: "Cache-Control", value: "max-age=600, community=\"x, no-store, y\"" },
    ];
    const ext_pol = try responseCachePolicyAt(alloc, ext_hdrs[0..], 1000000, true, false);
    expect_true(ext_pol.store);
    expect_eq(ext_pol.expires_at_unix_ms.?, 1600000);

    // Shared vs Private cache semantics
    const priv_hdrs: [1]HeaderPair = [
        HeaderPair{ name: "Cache-Control", value: "private, max-age=60, s-maxage=300" },
    ];
    const shared_pol = try responseCachePolicyAt(alloc, priv_hdrs[0..], 1000000, true, false);
    expect_true(!shared_pol.store);
    const private_pol = try responseCachePolicyAt(alloc, priv_hdrs[0..], 1000000, false, false);
    expect_true(private_pol.store);
    expect_eq(private_pol.expires_at_unix_ms.?, 1060000);

    // Shared cache prefers s-maxage over max-age
    const smax_hdrs: [1]HeaderPair = [
        HeaderPair{ name: "Cache-Control", value: "public, max-age=60, s-maxage=300" },
    ];
    const smax_pol = try responseCachePolicyAt(alloc, smax_hdrs[0..], 1000000, true, false);
    expect_true(smax_pol.store);
    expect_eq(smax_pol.expires_at_unix_ms.?, 1300000);

    // Set-Cookie makes response non-cacheable in cacheableResponsePartsPolicy
    const cookie_hdrs: [2]HeaderPair = [
        HeaderPair{ name: "Cache-Control", value: "max-age=60" },
        HeaderPair{ name: "Set-Cookie", value: "sid=abc" },
    ];
    const cookie_pol = try cacheableResponsePartsPolicy(
        alloc,
        "https://example.com/a",
        "https://example.com/a",
        200,
        cookie_hdrs[0..],
        false,
    );
    expect_true(cookie_pol == null);
});

test("http-cache: RFC 9110 HTTP-date, Age/Date/Expires, heuristic freshness & stale windows", () => {
    const alloc = std.testing.allocator;

    // 1. Three RFC 9110 HTTP-date formats
    const imf_ms = parseHttpDateUnixMs("Sun, 06 Nov 1994 08:49:37 GMT").?;
    const rfc850_ms = parseHttpDateUnixMs("Sunday, 06-Nov-94 08:49:37 GMT").?;
    const asctime_ms = parseHttpDateUnixMs("Sun Nov  6 08:49:37 1994").?;
    expect_eq(imf_ms, 784111777000);
    expect_eq(rfc850_ms, imf_ms);
    expect_eq(asctime_ms, imf_ms);

    let fmt_buf: [29]u8 = undefined;
    const formatted = formatHttpDateUnixMs(imf_ms, &fmt_buf);
    expect_true(eqStr(formatted, "Sun, 06 Nov 1994 08:49:37 GMT"));
    expect_true(parseHttpDateUnixMs("invalid date") == null);

    // 2. Age & Date apparent age deduction
    // now = 100_000, Date = 90_000 (apparent age 10s), Age = 25s -> response_age = 25s
    // max-age = 60s -> remaining = 35s -> expires = 135_000
    const exp1 = cacheExpiresAtUnixMs(100000, 60, null, 90000, 25).?;
    expect_eq(exp1, 135000);

    // 3. Heuristic freshness (10% of Date - Last-Modified)
    // Date = 1_000_000, Last-Modified = 0 -> diff = 1_000_000 -> 10% = 100_000ms
    const heur_exp = cacheExpiresAtUnixMsHeuristic(1000000, 1000000, 0, 0).?;
    expect_eq(heur_exp, 1100000);

    // 4. Strict expiration boundary & immutable / SWR / SIE
    const imm_hdrs: [1]HeaderPair = [
        HeaderPair{ name: "Cache-Control", value: "max-age=60, immutable" },
    ];
    expect_true(!cachedResponseIsStaleAt(99, 100, false));
    expect_true(try cachedResponseIsFreshImmutableAt(alloc, 99, imm_hdrs[0..], 100));
    expect_true(cachedResponseIsStaleAt(100, 100, false));
    expect_true(!(try cachedResponseIsFreshImmutableAt(alloc, 100, imm_hdrs[0..], 100)));

    const swr_hdrs: [1]HeaderPair = [
        HeaderPair{ name: "Cache-Control", value: "max-age=10, stale-while-revalidate=30, stale-if-error=120" },
    ];
    expect_true(try cachedResponseCanServeStaleWhileRevalidateAt(alloc, 15000, swr_hdrs[0..], 10000));
    expect_true(!(try cachedResponseCanServeStaleWhileRevalidateAt(alloc, 45000, swr_hdrs[0..], 10000)));
    expect_true(try cachedResponseCanServeStaleIfErrorAt(alloc, 100000, swr_hdrs[0..], 10000));
    expect_true(!(try cachedResponseCanServeStaleIfErrorAt(alloc, 135000, swr_hdrs[0..], 10000)));
});

test("http-cache: path safety, shard prefix & metadata v4 roundtrip", () => {
    const alloc = std.testing.allocator;

    expect_true(safeBodyFileName("body.123-1.bin"));
    expect_true(!safeBodyFileName("../body.1.bin"));
    expect_true(!safeBodyFileName("sub/body.1.bin"));
    expect_true(!safeBodyFileName("body\\1.bin"));
    expect_true(!safeBodyFileName("body..bin"));
    expect_true(!safeBodyFileName("other.bin"));

    expect_true(safeEntryKey("0123456789abcdef"));
    expect_true(!safeEntryKey("0123456789ABCDEF"));
    expect_true(!safeEntryKey("../abc"));
    expect_true(!safeEntryKey(""));
    expect_true(eqStr(shardPrefix("a3f9000000000001").?, "a3"));

    const hdrs: [2]HeaderPair = [
        HeaderPair{ name: "Content-Type", value: "text/plain; charset=utf-8" },
        HeaderPair{ name: "ETag", value: "\"v1\"" },
    ];
    const varys: [2]HttpCacheVaryHeader = [
        HttpCacheVaryHeader{ name: "accept-encoding", value: "gzip" },
        HttpCacheVaryHeader{ name: "accept-language", value: null },
    ];
    let meta = HttpCacheEntryMetadata.init(
        "https://example.com/doc",
        "https://example.com/doc",
        200,
        hdrs[0..],
        1000,
        61000,
        varys[0..],
    ).withBodyFile("body.1000-1.bin");

    const raw = try serializeMetadata(alloc, meta);
    defer alloc.free(raw);
    const decoded = try deserializeMetadata(alloc, raw);
    defer freeMetadata(alloc, decoded);

    expect_eq(decoded.version, HTTP_CACHE_FORMAT_VERSION);
    expect_true(eqStr(decoded.request_url, "https://example.com/doc"));
    expect_eq(decoded.status, 200);
    expect_eq(decoded.expires_at_unix_ms.?, 61000);
    expect_eq(decoded.headers.len, 2);
    expect_eq(decoded.vary_headers.len, 2);
    expect_true(eqStr(decoded.vary_headers[0].value.?, "gzip"));
    expect_true(decoded.vary_headers[1].value == null);
    expect_true(eqStr(decoded.body_file, "body.1000-1.bin"));
});

test("http-cache: multi-Vary variant matching, whitespace folding & Vary: * rejection", () => {
    const alloc = std.testing.allocator;

    // Vary: * returns null
    const star_hdrs: [1]HeaderPair = [
        HeaderPair{ name: "Vary", value: "Accept-Encoding, *" },
    ];
    const star_names = try responseVaryHeaderNames(alloc, star_hdrs[0..]);
    expect_true(star_names == null);

    let store = HttpCacheStore.initMemory(alloc, null);
    defer store.deinit();

    const url = "https://cdn.example.com/app.js";
    const resp_hdrs: [2]HeaderPair = [
        HeaderPair{ name: "Cache-Control", value: "public, max-age=300" },
        HeaderPair{ name: "Vary", value: "Accept-Encoding, Accept-Language" },
    ];

    // Store gzip + en-US variant
    const req_gzip: [2]HeaderPair = [
        HeaderPair{ name: "Accept-Encoding", value: "gzip" },
        HeaderPair{ name: "Accept-Language", value: "  en-US,   en;q=0.9 " },
    ];
    expect_true(try store.storeResponse(url, url, 200, req_gzip[0..], resp_hdrs[0..], "GZIP_PAYLOAD", 1000));

    // Store br + zh-CN variant under the exact same URL
    const req_br: [2]HeaderPair = [
        HeaderPair{ name: "Accept-Encoding", value: "br" },
        HeaderPair{ name: "Accept-Language", value: "zh-CN" },
    ];
    expect_true(try store.storeResponse(url, url, 200, req_br[0..], resp_hdrs[0..], "BR_PAYLOAD", 1000));

    // Store absent Accept-Encoding variant
    const req_plain: [1]HeaderPair = [
        HeaderPair{ name: "Accept-Language", value: "en-US" },
    ];
    expect_true(try store.storeResponse(url, url, 200, req_plain[0..], resp_hdrs[0..], "PLAIN_PAYLOAD", 1000));

    expect_eq(store.stats().entry_count, 3);

    // Lookup with folded whitespace matches gzip variant
    const req_gzip_folded: [2]HeaderPair = [
        HeaderPair{ name: "accept-encoding", value: "  gzip  " },
        HeaderPair{ name: "accept-language", value: "en-US, en;q=0.9" },
    ];
    const hit1 = try store.lookup("GET", url, req_gzip_folded[0..], 2000);
    defer freeLookupResult(alloc, hit1);
    expect_true(hit1.status == CacheLookupStatus.FreshHit);
    expect_true(eqStr(hit1.entry.?.body, "GZIP_PAYLOAD"));

    // Lookup br variant
    const hit2 = try store.lookup("GET", url, req_br[0..], 2000);
    defer freeLookupResult(alloc, hit2);
    expect_true(hit2.status == CacheLookupStatus.FreshHit);
    expect_true(eqStr(hit2.entry.?.body, "BR_PAYLOAD"));

    // Lookup unmatched variant -> Miss
    const req_miss: [2]HeaderPair = [
        HeaderPair{ name: "Accept-Encoding", value: "zstd" },
        HeaderPair{ name: "Accept-Language", value: "en-US" },
    ];
    const miss = try store.lookup("GET", url, req_miss[0..], 2000);
    defer freeLookupResult(alloc, miss);
    expect_true(miss.status == CacheLookupStatus.Miss);

    // Vary: * response must not be stored
    const vary_star_resp: [2]HeaderPair = [
        HeaderPair{ name: "Cache-Control", value: "public, max-age=300" },
        HeaderPair{ name: "Vary", value: "*" },
    ];
    expect_true(!(try store.storeResponse("https://cdn.example.com/star", "https://cdn.example.com/star", 200, req_gzip[0..], vary_star_resp[0..], "NO", 1000)));
});

test("http-cache: 304 Not Modified conditional headers, hop-by-hop filtering & store refresh", () => {
    const alloc = std.testing.allocator;

    const cached_hdrs: [5]HeaderPair = [
        HeaderPair{ name: "Content-Type", value: "application/json" },
        HeaderPair{ name: "Content-Length", value: "17" },
        HeaderPair{ name: "ETag", value: "\"abc123\"" },
        HeaderPair{ name: "Last-Modified", value: "Sun, 06 Nov 1994 08:49:37 GMT" },
        HeaderPair{ name: "Cache-Control", value: "public, max-age=10" },
    ];

    const cond = try validationHeadersFromHeaders(alloc, cached_hdrs[0..]);
    defer freeHeaderPairs(alloc, cond);
    expect_eq(cond.len, 2);
    expect_true(eqStr(findHeader(cond, "If-None-Match").?, "\"abc123\""));
    expect_true(eqStr(findHeader(cond, "If-Modified-Since").?, "Sun, 06 Nov 1994 08:49:37 GMT"));

    // 304 response includes updated Cache-Control, ETag, plus hop-by-hop & Connection-nominated transient header
    const nm_hdrs: [6]HeaderPair = [
        HeaderPair{ name: "Cache-Control", value: "public, max-age=120" },
        HeaderPair{ name: "ETag", value: "\"abc124\"" },
        HeaderPair{ name: "Content-Length", value: "0" },
        HeaderPair{ name: "Connection", value: "keep-alive, X-Transient-Hop" },
        HeaderPair{ name: "X-Transient-Hop", value: "secret" },
        HeaderPair{ name: "X-Refreshed", value: "yes" },
    ];

    const merged = try mergeNotModifiedHeaders(alloc, cached_hdrs[0..], nm_hdrs[0..]);
    defer freeHeaderPairs(alloc, merged);

    expect_true(eqStr(findHeader(merged, "Cache-Control").?, "public, max-age=120"));
    expect_true(eqStr(findHeader(merged, "ETag").?, "\"abc124\""));
    expect_true(eqStr(findHeader(merged, "Content-Length").?, "17"));
    expect_true(eqStr(findHeader(merged, "X-Refreshed").?, "yes"));
    expect_true(findHeader(merged, "Connection") == null);
    expect_true(findHeader(merged, "X-Transient-Hop") == null);

    // End-to-end 304 refresh inside HttpCacheStore
    let store = HttpCacheStore.initMemory(alloc, null);
    defer store.deinit();

    const url = "https://api.example.com/item";
    const empty_req: [0]HeaderPair = [];
    expect_true(try store.storeResponse(url, url, 200, empty_req[0..], cached_hdrs[0..], "{\"hello\":\"world\"}", 1000));

    // At t=15000 (past 10s max-age), lookup requires revalidation
    const stale_res = try store.lookup("GET", url, empty_req[0..], 15000);
    defer freeLookupResult(alloc, stale_res);
    expect_true(stale_res.status == CacheLookupStatus.NeedsRevalidation);

    // Apply 304 response at t=15000 -> refreshes max-age=120 (expires at 135000)
    expect_true(try store.applyNotModified(stale_res.key, stale_res.variant_id, nm_hdrs[0..], 15000));

    // At t=50000 -> FreshHit with preserved body and updated ETag
    const fresh_res = try store.lookup("GET", url, empty_req[0..], 50000);
    defer freeLookupResult(alloc, fresh_res);
    expect_true(fresh_res.status == CacheLookupStatus.FreshHit);
    expect_true(eqStr(fresh_res.entry.?.body, "{\"hello\":\"world\"}"));
    expect_true(eqStr(findHeader(fresh_res.entry.?.metadata.headers, "ETag").?, "\"abc124\""));
});

test("http-cache: Range parsing & 206 Partial Content / 416 / multipart synthesis", () => {
    const alloc = std.testing.allocator;

    const specs = (try parseByteRangeHeader(alloc, "bytes=0-4, 10-, -3")).?;
    defer alloc.free(specs);
    expect_eq(specs.len, 3);
    expect_true(specs[0].has_start && specs[0].has_end && specs[0].start == 0 && specs[0].end == 4);
    expect_true(specs[1].has_start && !specs[1].has_end && specs[1].start == 10);
    expect_true(!specs[2].has_start && specs[2].has_end && specs[2].end == 3);

    const parsed_cr = parseContentRange("bytes 0-4/26").?;
    expect_eq(parsed_cr.first, 0);
    expect_eq(parsed_cr.last, 4);
    expect_eq(parsed_cr.total_len, 26);

    let store = HttpCacheStore.initMemory(alloc, null);
    defer store.deinit();

    const url = "https://files.example.com/alphabet.txt";
    const body = "abcdefghijklmnopqrstuvwxyz";
    const resp_hdrs: [2]HeaderPair = [
        HeaderPair{ name: "Content-Type", value: "text/plain" },
        HeaderPair{ name: "Cache-Control", value: "public, max-age=600" },
    ];
    const empty_req: [0]HeaderPair = [];
    expect_true(try store.storeResponse(url, url, 200, empty_req[0..], resp_hdrs[0..], body, 1000));

    // Single bounded range: bytes=0-4 -> "abcde"
    const r1 = (try store.lookupRange(url, empty_req[0..], "bytes=0-4", 2000)).?;
    defer freeRangeResponse(alloc, r1);
    expect_eq(r1.status, 206);
    expect_true(r1.kind == RangeSynthesisStatus.Partial206);
    expect_true(eqStr(r1.body, "abcde"));
    expect_true(eqStr(r1.content_range.?, "bytes 0-4/26"));
    expect_true(eqStr(findHeader(r1.headers, "Content-Length").?, "5"));

    // Suffix range: bytes=-4 -> "wxyz"
    const r2 = (try store.lookupRange(url, empty_req[0..], "bytes=-4", 2000)).?;
    defer freeRangeResponse(alloc, r2);
    expect_eq(r2.status, 206);
    expect_true(eqStr(r2.body, "wxyz"));
    expect_true(eqStr(r2.content_range.?, "bytes 22-25/26"));

    // Unsatisfiable range: bytes=100-200 -> 416
    const r3 = (try store.lookupRange(url, empty_req[0..], "bytes=100-200", 2000)).?;
    defer freeRangeResponse(alloc, r3);
    expect_eq(r3.status, 416);
    expect_true(r3.kind == RangeSynthesisStatus.NotSatisfiable416);
    expect_true(eqStr(r3.content_range.?, "bytes */26"));
    expect_eq(r3.body.len, 0);

    // Multi-range: bytes=0-2, 23-25 -> 206 multipart/byteranges
    const r4 = (try store.lookupRange(url, empty_req[0..], "bytes=0-2, 23-25", 2000)).?;
    defer freeRangeResponse(alloc, r4);
    expect_eq(r4.status, 206);
    expect_true(std.mem.indexOf(u8, findHeader(r4.headers, "Content-Type").?, "multipart/byteranges") != null);
    expect_true(std.mem.indexOf(u8, r4.body, "abc") != null);
    expect_true(std.mem.indexOf(u8, r4.body, "xyz") != null);

    // Malformed range falls back to 200 Full
    const r5 = (try store.lookupRange(url, empty_req[0..], "items=0-5", 2000)).?;
    defer freeRangeResponse(alloc, r5);
    expect_eq(r5.status, 200);
    expect_true(r5.kind == RangeSynthesisStatus.Full200);
    expect_true(eqStr(r5.body, body));
});

test("http-cache: streaming writer, abort safety, LRU eviction & active-writer protection", () => {
    const alloc = std.testing.allocator;

    // Max bytes cap around 760 bytes (enough for 2 small entries within 12.5% trim_target headroom, triggers eviction on 3rd)
    let store = HttpCacheStore.initMemory(alloc, 760);
    defer store.deinit();

    const k1 = try HttpCacheStore.keyForUrl(alloc, "https://lru.test/1");
    defer alloc.free(k1);
    const k2 = try HttpCacheStore.keyForUrl(alloc, "https://lru.test/2");
    defer alloc.free(k2);
    const k3 = try HttpCacheStore.keyForUrl(alloc, "https://lru.test/3");
    defer alloc.free(k3);

    const hdrs: [1]HeaderPair = [HeaderPair{ name: "Cache-Control", value: "max-age=60" }];
    const empty_vary: [0]HttpCacheVaryHeader = [];

    // Streaming write k1 (last_used = 100)
    let w1 = try store.createBodyWriter(k1);
    defer w1.deinit();
    try w1.writeAll("AAAA_PART1_");
    try w1.writeAll("AAAA_PART2_0123456789012345678901234567890123456789");
    let m1 = HttpCacheEntryMetadata.init("https://lru.test/1", "https://lru.test/1", 200, hdrs[0..], 100, 60100, empty_vary[0..]);
    try store.finishBodyWriter(&w1, m1);

    // Streaming write k2 (last_used = 200)
    let m2 = HttpCacheEntryMetadata.init("https://lru.test/2", "https://lru.test/2", 200, hdrs[0..], 200, 60200, empty_vary[0..]);
    try store.storeBody(k2, m2, "BBBB_BODY_01234567890123456789012345678901234567890123456789");

    // Aborted writer must not publish anything
    let w_abort = try store.createBodyWriter(k3);
    try w_abort.writeAll("PARTIAL_UNPUBLISHED");
    store.abortBodyWriter(&w_abort);
    w_abort.deinit();
    expect_true(!store.containsEntryPath(k3));

    // Touch k1 so k1 becomes newer (last_used = 300) than k2 (200)
    const e1_before = (try store.loadEntry(k1)).?;
    const bfile1 = try alloc.dupe(u8, e1_before.metadata.body_file);
    defer alloc.free(bfile1);
    freeCachedEntry(alloc, e1_before);
    expect_true(try store.touchLoadedEntry(k1, "0000000000000000", bfile1, 300));

    // Write k3 (large enough to exceed 700 bytes total) -> k2 (oldest at 200) should be evicted, k1 (300) & k3 (400) kept
    let m3 = HttpCacheEntryMetadata.init("https://lru.test/3", "https://lru.test/3", 200, hdrs[0..], 400, 60400, empty_vary[0..]);
    try store.storeBody(k3, m3, "CCCC_BODY_0123456789012345678901234567890123456789012345678901234567890123456789");

    expect_true(!store.containsEntryPath(k2));
    expect_true(store.containsEntryPath(k1));
    expect_true(store.containsEntryPath(k3));

    // Single write exceeding max_bytes returns CacheError.ExceedsMaxBytes
    let w_big = try store.createBodyWriter(k2);
    defer w_big.deinit();
    let big_buf: [800]u8 = [65; 800];
    let exceeded = false;
    w_big.writeAll(big_buf[0..]) catch |e| {
        if (e == CacheError.ExceedsMaxBytes) exceeded = true;
    };
    store.abortBodyWriter(&w_big);
    expect_true(exceeded);
});

test("http-cache: unsafe method invalidation (POST/PUT/DELETE/PATCH + Location) & origin cleanup", () => {
    const alloc = std.testing.allocator;

    expect_true(!isUnsafeHttpMethod("GET"));
    expect_true(!isUnsafeHttpMethod("HEAD"));
    expect_true(!isUnsafeHttpMethod("OPTIONS"));
    expect_true(isUnsafeHttpMethod("POST"));
    expect_true(isUnsafeHttpMethod("PUT"));
    expect_true(isUnsafeHttpMethod("DELETE"));
    expect_true(isUnsafeHttpMethod("PATCH"));

    let store = HttpCacheStore.initMemory(alloc, null);
    defer store.deinit();

    const resp_hdrs: [1]HeaderPair = [HeaderPair{ name: "Cache-Control", value: "public, max-age=600" }];
    const empty_req: [0]HeaderPair = [];

    expect_true(try store.storeResponse("https://shop.example.com/items", "https://shop.example.com/items", 200, empty_req[0..], resp_hdrs[0..], "list", 1000));
    expect_true(try store.storeResponse("https://shop.example.com/items/42", "https://shop.example.com/items/42", 200, empty_req[0..], resp_hdrs[0..], "item42", 1000));
    expect_true(try store.storeResponse("https://shop.example.com/cart", "https://shop.example.com/cart", 200, empty_req[0..], resp_hdrs[0..], "cart", 1000));
    expect_true(try store.storeResponse("https://other.example.com/items/42", "https://other.example.com/items/42", 200, empty_req[0..], resp_hdrs[0..], "other", 1000));

    // Safe GET invalidates nothing
    const no_inv = try store.invalidateForUnsafeMethod("GET", "https://shop.example.com/items", empty_req[0..]);
    expect_eq(no_inv, 0);

    // POST /items with relative Location: /items/42 and cross-origin Content-Location
    const post_resp_hdrs: [2]HeaderPair = [
        HeaderPair{ name: "Location", value: "/items/42" },
        HeaderPair{ name: "Content-Location", value: "https://other.example.com/items/42" },
    ];
    const inv_count = try store.invalidateForUnsafeMethod("POST", "https://shop.example.com/items", post_resp_hdrs[0..]);
    expect_eq(inv_count, 2);

    // /items and /items/42 invalidated; /cart and cross-origin other.example.com still present
    const r_items = try store.lookup("GET", "https://shop.example.com/items", empty_req[0..], 2000);
    defer freeLookupResult(alloc, r_items);
    expect_true(r_items.status == CacheLookupStatus.Miss);

    const r_item42 = try store.lookup("GET", "https://shop.example.com/items/42", empty_req[0..], 2000);
    defer freeLookupResult(alloc, r_item42);
    expect_true(r_item42.status == CacheLookupStatus.Miss);

    const r_cart = try store.lookup("GET", "https://shop.example.com/cart", empty_req[0..], 2000);
    defer freeLookupResult(alloc, r_cart);
    expect_true(r_cart.status == CacheLookupStatus.FreshHit);

    const r_other = try store.lookup("GET", "https://other.example.com/items/42", empty_req[0..], 2000);
    defer freeLookupResult(alloc, r_other);
    expect_true(r_other.status == CacheLookupStatus.FreshHit);

    // Origin cleanup removes remaining shop.example.com entries only
    const removed_origin = try store.removeEntriesForOrigin("https://shop.example.com/anything");
    expect_eq(removed_origin, 1);
    expect_eq(store.stats().entry_count, 1);
});

test("http-cache: Disk sharded persistence & index.meta reload across restarts", () => {
    const alloc = std.testing.allocator;

    const suffix = try uniqueSuffixAlloc(alloc);
    defer alloc.free(suffix);
    const root_dir = std.fmt.allocPrint(alloc, "/tmp/cp_http_cache_test_{s}", .{suffix}) catch unreachable;
    defer alloc.free(root_dir);

    const url1 = "https://disk.example.com/index.html";
    const url2 = "https://disk.example.com/style.css";
    const resp_hdrs1: [3]HeaderPair = [
        HeaderPair{ name: "Cache-Control", value: "public, max-age=300" },
        HeaderPair{ name: "ETag", value: "\"disk-v1\"" },
        HeaderPair{ name: "Vary", value: "Accept-Encoding" },
    ];
    const req_gz: [1]HeaderPair = [HeaderPair{ name: "Accept-Encoding", value: "gzip" }];
    const req_br: [1]HeaderPair = [HeaderPair{ name: "Accept-Encoding", value: "br" }];

    // Phase 1: create disk store, populate entries & close
    {
        let store1 = try HttpCacheStore.initDisk(alloc, root_dir, null);
        defer store1.deinit();

        expect_true(try store1.storeResponse(url1, url1, 200, req_gz[0..], resp_hdrs1[0..], "<h1>GZIP_HTML</h1>", 5000));
        expect_true(try store1.storeResponse(url1, url1, 200, req_br[0..], resp_hdrs1[0..], "<h1>BR_HTML</h1>", 5000));
        const resp_hdrs2: [1]HeaderPair = [HeaderPair{ name: "Cache-Control", value: "public, max-age=600" }];
        expect_true(try store1.storeResponse(url2, url2, 200, req_gz[0..], resp_hdrs2[0..], "body { color: blue; }", 5000));

        expect_eq(store1.stats().entry_count, 3);
        const idx_path = std.fmt.allocPrint(alloc, "{s}/index.meta", .{root_dir}) catch unreachable;
        defer alloc.free(idx_path);
        expect_true(exists(idx_path));
    }

    // Phase 2: reopen same directory -> index.meta automatically restores all 3 entries
    {
        let store2 = try HttpCacheStore.initDisk(alloc, root_dir, null);
        defer store2.deinit();

        expect_eq(store2.stats().entry_count, 3);

        const hit_gz = try store2.lookup("GET", url1, req_gz[0..], 6000);
        defer freeLookupResult(alloc, hit_gz);
        expect_true(hit_gz.status == CacheLookupStatus.FreshHit);
        expect_true(eqStr(hit_gz.entry.?.body, "<h1>GZIP_HTML</h1>"));

        const hit_br = try store2.lookup("GET", url1, req_br[0..], 6000);
        defer freeLookupResult(alloc, hit_br);
        expect_true(hit_br.status == CacheLookupStatus.FreshHit);
        expect_true(eqStr(hit_br.entry.?.body, "<h1>BR_HTML</h1>"));

        // Range synthesis directly from disk-backed entry
        const range_hit = (try store2.lookupRange(url2, req_gz[0..], "bytes=0-3", 6000)).?;
        defer freeRangeResponse(alloc, range_hit);
        expect_eq(range_hit.status, 206);
        expect_true(eqStr(range_hit.body, "body"));

        // Inspect entries snapshot
        const infos = try store2.entries(alloc);
        defer freeEntryInfos(alloc, infos);
        expect_eq(infos.len, 3);

        // Clear all disk entries cleanly
        try store2.clear();
        expect_eq(store2.stats().entry_count, 0);
    }

    // Clean up index.meta and root_dir
    const idx_clean = std.fmt.allocPrint(alloc, "{s}/index.meta", .{root_dir}) catch unreachable;
    defer alloc.free(idx_clean);
    if (exists(idx_clean)) remove(idx_clean);
});
