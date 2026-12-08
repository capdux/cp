import {
    HttpError,
    NetworkError,
    CacheValueKind,
    CacheValue,
    CacheLogger,
    AggregateWriteError,
    bytesToHex,
    hexToBytes,
    canonicalizeJson,
    stableHash,
    stableHashHex,
    FileStoreOptions,
    FileStore,
    AutoCleanFileStoreOptions,
    AutoCleanFileStore,
    KeyValuePair,
    HttpEndpointOptions,
    HttpEndpointConfig,
    HttpResponseMock,
    encodeWirePayload,
    decodeWirePayload,
    computeBackoffDelayMs,
    HttpStoreOptions,
    HttpStore,
    HttpGetStore,
    StoreRef,
    Cache,
} from "../../packages/metro-cache/src/index.cp";
const std = @import("std");

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. stableHash & canonicalizeJson (key order invariance)
    const c1 = try canonicalizeJson(allocator, "{\"b\":1,\"a\":[3,2,{\"z\":true,\"y\":null}]}");
    defer allocator.free(c1);
    const c2 = try canonicalizeJson(allocator, "{\"a\":[3,2,{\"y\":null,\"z\":true}],\"b\":1}");
    defer allocator.free(c2);
    try std.testing.expectEqualStrings(c1, c2);

    const h1 = try stableHashHex(allocator, "{\"b\":1,\"a\":2}");
    defer allocator.free(h1);
    const h2 = try stableHashHex(allocator, "{\"a\":2,\"b\":1}");
    defer allocator.free(h2);
    try std.testing.expectEqualStrings(h1, h2);
    try std.testing.expectEqual(@as(usize, 32), h1.len);

    const raw_key = try stableHash(allocator, "{\"module\":\"app.js\",\"ver\":1}");
    const hex_rt = try bytesToHex(allocator, &raw_key);
    defer allocator.free(hex_rt);
    const back_bytes = try hexToBytes(allocator, hex_rt);
    defer allocator.free(back_bytes);
    try std.testing.expectEqualSlices(u8, &raw_key, back_bytes);

    // 2. FileStore binary & JSON round-trip + clear
    const tmp_root = "/tmp/cp_test_metro_cache_store";
    let fs = FileStore.init(FileStoreOptions{ root: tmp_root });
    fs.clear(allocator);
    defer fs.clear(allocator);
    let json_val = try CacheValue.json(allocator, "{\"code\":\"console.log(1)\"}");
    defer json_val.deinit(allocator);
    try fs.set(allocator, &raw_key, &json_val);

    let got_json = (try fs.get(allocator, &raw_key)).?;
    defer got_json.deinit(allocator);
    try std.testing.expectEqual(CacheValueKind.Json, got_json.kind);
    try std.testing.expectEqualStrings("{\"code\":\"console.log(1)\"}", got_json.asString());

    const bin_key = try stableHash(allocator, "{\"bin\":true}");
    const bin_payload: [4]u8 = [0xde, 0xad, 0xbe, 0xef];
    let bin_val = try CacheValue.binary(allocator, &bin_payload);
    defer bin_val.deinit(allocator);
    try fs.set(allocator, &bin_key, &bin_val);

    let got_bin = (try fs.get(allocator, &bin_key)).?;
    defer got_bin.deinit(allocator);
    try std.testing.expectEqual(CacheValueKind.Binary, got_bin.kind);
    try std.testing.expectEqualSlices(u8, &bin_payload, got_bin.data);

    // 3. AutoCleanFileStore cleanup
    let acfs = AutoCleanFileStore.init(AutoCleanFileStoreOptions{
        root: tmp_root,
        interval_ms: 1000,
        cleanup_threshold_ms: 1,
    });
    const far_future_ms: i64 = 4_000_000_000_000;
    const stats = try acfs.doCleanup(allocator, far_future_ms);
    try std.testing.expect(stats.scanned >= 2);
    try std.testing.expect(stats.removed >= 2);
    try std.testing.expect((try fs.get(allocator, &raw_key)) == null);

    // 4. HttpEndpointConfig, wire payload, backoff, HttpStore & HttpGetStore
    const cfg_params: [1]KeyValuePair = [KeyValuePair{ key: "token", value: "abc" }];
    const cfg_ok: [1]u16 = [206];
    const cfg_retry: [2]u16 = [502, 503];
    const cfg = try HttpEndpointConfig.parse(HttpEndpointOptions{
        endpoint: "https://cache.example.com/v1/metro",
        timeout: 3000,
        max_attempts: 3,
        params: &cfg_params,
        additional_success_statuses: &cfg_ok,
        retry_statuses: &cfg_retry,
    });
    try std.testing.expectEqualStrings("cache.example.com", cfg.host);
    try std.testing.expectEqual(@as(u16, 443), cfg.port);
    try std.testing.expect(cfg.isAdditionalSuccessStatus(206));
    try std.testing.expect(cfg.shouldRetryHttpStatus(503));
    try std.testing.expectEqual(@as(u32, 400), computeBackoffDelayMs(3, 100, 30000));

    const key_ab: [2]u8 = [0xab, 0xcd];
    const extra_p: [1]KeyValuePair = [KeyValuePair{ key: "env", value: "ci" }];
    const req_path = try cfg.buildRequestPath(allocator, &key_ab, &extra_p);
    defer allocator.free(req_path);
    try std.testing.expectEqualStrings("/v1/metro/abcd?token=abc&env=ci", req_path);

    const wire_bin = try encodeWirePayload(allocator, &bin_val);
    defer allocator.free(wire_bin);
    let dec_bin = try decodeWirePayload(allocator, wire_bin);
    defer dec_bin.deinit(allocator);
    try std.testing.expectEqual(CacheValueKind.Binary, dec_bin.kind);
    try std.testing.expectEqualSlices(u8, &bin_payload, dec_bin.data);

    let http_store = try HttpStore.init(HttpStoreOptions{
        endpoint: "https://cache.example.com/v1",
        additional_success_statuses: &cfg_ok,
    });
    defer http_store.deinit(allocator);
    try http_store.handleSetResponse(HttpResponseMock{ status_code: 204, body: "" });
    try std.testing.expect((try http_store.handleGetResponse(allocator, HttpResponseMock{ status_code: 404, body: "" })) == null);
    try std.testing.expectError(error.HttpFailure, http_store.handleGetResponse(allocator, HttpResponseMock{ status_code: 500, body: "err" }));
    try std.testing.expect(http_store.last_http_error.?.isServerError());

    let http_get_store = try HttpGetStore.init(HttpStoreOptions{
        endpoint: "https://cache.example.com/v1",
        max_in_flight_reads: 2,
    });
    defer http_get_store.deinit(allocator);
    try http_get_store.set(allocator, &raw_key, &json_val);
    try std.testing.expect((try http_get_store.get(allocator, &raw_key)) == null);

    // 5. Multi-tier Cache waterfall & selective backfill
    let logger = CacheLogger{};
    defer logger.deinit(allocator);

    try http_store.set(allocator, &raw_key, &json_val);
    const store_refs: [2]StoreRef = [
        StoreRef.fromFileStore(&fs),
        StoreRef.fromHttpStore(&http_store),
    ];
    let cache = try Cache.init(allocator, &store_refs);
    defer cache.deinit(allocator);
    cache.setLogger(&logger);
    try std.testing.expect(!cache.isDisabled());

    let hit = (try cache.get(allocator, &raw_key)).?;
    defer hit.deinit(allocator);
    try std.testing.expectEqualStrings("{\"code\":\"console.log(1)\"}", hit.asString());
    try std.testing.expect(logger.count() >= 4);

    // Backfill only tier 0 (FileStore), stopping at hit tier 1 (HttpStore)
    try cache.set(allocator, &raw_key, &json_val);
    let l1_hit = (try fs.get(allocator, &raw_key)).?;
    defer l1_hit.deinit(allocator);
    try std.testing.expectEqualStrings("{\"code\":\"console.log(1)\"}", l1_hit.asString());

    const he = HttpError.init("Bad Gateway", 502);
    try std.testing.expect(he.isServerError());
    const ne = NetworkError.init("timed out", "ETIMEDOUT");
    try std.testing.expect(ne.isTimeout());
    let agg = AggregateWriteError{};
    defer agg.deinit(allocator);
    try agg.add(allocator, "FileStore", "DiskFull");
    try agg.add(allocator, "HttpStore", "Timeout");
    const msg = try agg.formatMessage(allocator);
    defer allocator.free(msg);
    try std.testing.expectEqualStrings("Cache write failed for store(s): FileStore, HttpStore", msg);

    fs.clear(allocator);
    std.debug.print("PASS testPkgMetroCache\n", .{});
}
