import {
    CacheableRequest, RequestOptions, UpstreamResponse,
    parseWithWhatwg, formatNormalizedUrl, ON_RESPONSE_HOOK,
} from "../../packages/cacheable-request/src/index.cp";
import { HeaderInput } from "../../packages/responselike/src/index.cp";
const std = @import("std");

const OK_HEADERS: [3]HeaderInput = [
    HeaderInput { name: "Cache-Control", value: "public, max-age=60" },
    HeaderInput { name: "ETag", value: "\"v1\"" },
    HeaderInput { name: "Content-Type", value: "text/plain" },
];

const REVAL_HEADERS: [1]HeaderInput = [
    HeaderInput { name: "Cache-Control", value: "public, max-age=120" },
];

const NO_STORE_HEADERS: [1]HeaderInput = [
    HeaderInput { name: "Cache-Control", value: "no-store" },
];

fn mockUpstream(req: RequestOptions, if_none_match: ([]const u8)?, if_modified_since: ([]const u8)?): UpstreamResponse {
    * = if_modified_since;
    if (etag := if_none_match) {
        if (std.mem.eql(u8, etag, "\"v1\"")) {
            return UpstreamResponse { status_code: 304, headers: &REVAL_HEADERS, body: "", url: req.url ?? "" };
        }
    }
    return UpstreamResponse { status_code: 200, headers: &OK_HEADERS, body: "hello-cached", url: req.url ?? "" };
}

fn noStoreUpstream(req: RequestOptions, if_none_match: ([]const u8)?, if_modified_since: ([]const u8)?): UpstreamResponse {
    * = if_none_match;
    * = if_modified_since;
    return UpstreamResponse { status_code: 200, headers: &NO_STORE_HEADERS, body: "secret", url: req.url ?? "" };
}

fn allowHook(body: []const u8): bool {
    return body.len > 0;
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    const u = try parseWithWhatwg("HTTPS://Example.COM:443/api/data?a=1#frag");
    const norm = try formatNormalizedUrl(alloc, u);
    defer alloc.free(norm);
    try std.testing.expectEqualStrings("https://example.com/api/data?a=1", norm);

    let cr = CacheableRequest.init(alloc);
    defer cr.deinit();
    try cr.addHook(ON_RESPONSE_HOOK, allowHook);
    try std.testing.expect(cr.getHook(ON_RESPONSE_HOOK) != null);

    // 1. Cold miss -> upstream 200 & stored in cache
    let r1 = try cr.execute(RequestOptions { url: "https://example.com/item" }, 1000, mockUpstream);
    defer r1.deinit(alloc);
    try std.testing.expect(!r1.from_cache);
    try std.testing.expectEqual(200 as u16, r1.response.status_code);
    try std.testing.expectEqualStrings("hello-cached", r1.response.body);

    // 2. Warm hit within max-age=60s
    let r2 = try cr.execute(RequestOptions { url: "https://example.com/item" }, 30000, mockUpstream);
    defer r2.deinit(alloc);
    try std.testing.expect(r2.from_cache);
    try std.testing.expect(!r2.revalidated);
    try std.testing.expectEqualStrings("hello-cached", r2.response.body);

    // 3. Stale after 60s -> conditional 304 revalidation preserving Content-Type and body
    let r3 = try cr.execute(RequestOptions { url: "https://example.com/item" }, 70000, mockUpstream);
    defer r3.deinit(alloc);
    try std.testing.expect(r3.from_cache);
    try std.testing.expect(r3.revalidated);
    try std.testing.expectEqualStrings("hello-cached", r3.response.body);
    try std.testing.expectEqualStrings("text/plain", r3.response.getHeader("content-type").?);

    // 4. no-store response is not cached
    let r4 = try cr.execute(RequestOptions { url: "https://example.com/private" }, 1000, noStoreUpstream);
    defer r4.deinit(alloc);
    try std.testing.expect(!r4.from_cache);
    try std.testing.expectEqual(1 as usize, cr.entries.items.len);

    // 5. POST body hashes into cache key
    const k1 = try cr.buildCacheKey(RequestOptions { url: "https://example.com/p", method: "POST", body: "a" });
    defer alloc.free(k1);
    const k2 = try cr.buildCacheKey(RequestOptions { url: "https://example.com/p", method: "POST", body: "b" });
    defer alloc.free(k2);
    try std.testing.expect(!std.mem.eql(u8, k1, k2));

    // 6. Cache error failover
    cr.simulate_cache_error = true;
    try std.testing.expectError(error.CacheError, cr.execute(RequestOptions { url: "https://example.com/fail" }, 1000, mockUpstream));
    let r5 = try cr.execute(RequestOptions { url: "https://example.com/fail", automatic_failover: true }, 1000, mockUpstream);
    defer r5.deinit(alloc);
    try std.testing.expect(!r5.from_cache);
    try std.testing.expect(cr.removeHook(ON_RESPONSE_HOOK));
}
