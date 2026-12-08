import { writeFileSync, remove } from "cap:fs";
import {
    GetUriError,
    Protocol,
    isValidProtocol,
    parseProtocol,
    errorCodeName,
    fileUrlToPath,
    HttpHeader,
    HttpResponse,
    FtpEndpoint,
    FtpResponse,
    GetUriOptions,
    isCacheFresh,
    parseFtpUrl,
    getUri,
} from "../../packages/get-uri/src/index.cp";
const std = @import("std");

fn mockHttpTransport(url: string, headers: []const HttpHeader): HttpResponse {
    if (std.mem.eql(u8, url, "http://example.com/old")) {
        return HttpResponse{ status_code: 302, url: url, date_ms: 1000, location: "/new" };
    }
    if (std.mem.eql(u8, url, "http://example.com/new")) {
        return HttpResponse{ status_code: 200, url: url, date_ms: 1000, body: "redirected-ok" };
    }
    if (std.mem.eql(u8, url, "http://example.com/missing")) {
        return HttpResponse{ status_code: 404, url: url, date_ms: 1000 };
    }
    if (std.mem.eql(u8, url, "http://example.com/cached")) {
        for (i of 0..headers.len) {
            if (std.mem.eql(u8, headers[i].name, "If-None-Match") && std.mem.eql(u8, headers[i].value, "\"v1\"")) {
                return HttpResponse{ status_code: 304, url: url, date_ms: 2000 };
            }
        }
        return HttpResponse{ status_code: 200, url: url, date_ms: 1000, etag: "\"v1\"", body: "fresh-body" };
    }
    return HttpResponse{ status_code: 500, url: url, date_ms: 1000 };
}

fn mockFtpTransport(ep: FtpEndpoint): FtpResponse {
    if (std.mem.eql(u8, ep.pathname, "/missing.txt")) {
        return FtpResponse{ status_code: 550, last_modified_ms: 0, body: "" };
    }
    return FtpResponse{ status_code: 200, last_modified_ms: 1700000000000, body: "ftp-payload" };
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Protocol checks
    try std.testing.expect(isValidProtocol("data"));
    try std.testing.expect(isValidProtocol("file"));
    try std.testing.expect(isValidProtocol("ftp"));
    try std.testing.expect(isValidProtocol("http"));
    try std.testing.expect(isValidProtocol("https"));
    try std.testing.expect(!isValidProtocol("gopher"));
    try std.testing.expectEqual(Protocol.Https, parseProtocol("https://example.com").?);
    try std.testing.expectEqualStrings("ENOTMODIFIED", errorCodeName(GetUriError.NotModified));

    // 2. data: URI + SHA-1 cache hit -> NotModified
    {
        const uri = "data:text/plain;base64,SGVsbG8sIFdvcmxkIQ==";
        let res = try getUri(alloc, uri, GetUriOptions{});
        defer res.deinit(alloc);
        try std.testing.expectEqualStrings("Hello, World!", res.data);
        try std.testing.expectEqual(@as(usize, 40), res.hash.len);
        try std.testing.expectError(GetUriError.NotModified, getUri(alloc, uri, GetUriOptions{ cache_hash: res.hash }));
    }

    // 3. file: URI + mtime cache hit -> NotModified + NotFound
    {
        const path = "/tmp/test_get_uri_cp_fixture.txt";
        writeFileSync(path, "file-uri-content");
        defer remove(path);

        const decoded_path = try fileUrlToPath(alloc, "file:///tmp/test_get_uri_cp_fixture.txt");
        defer alloc.free(decoded_path);
        try std.testing.expectEqualStrings(path, decoded_path);

        let res = try getUri(alloc, "file:///tmp/test_get_uri_cp_fixture.txt", GetUriOptions{});
        defer res.deinit(alloc);
        try std.testing.expectEqualStrings("file-uri-content", res.data);
        try std.testing.expectError(GetUriError.NotModified, getUri(alloc, "file:///tmp/test_get_uri_cp_fixture.txt", GetUriOptions{ cache_mtime_ns: res.mtime_ns }));
        try std.testing.expectError(GetUriError.NotFound, getUri(alloc, "file:///tmp/does_not_exist_get_uri_xyz.txt", GetUriOptions{}));
    }

    // 4. http: redirects, 404, ETag 304, Cache-Control freshness
    {
        let r1 = try getUri(alloc, "http://example.com/old", GetUriOptions{ http_transport: &mockHttpTransport });
        defer r1.deinit(alloc);
        try std.testing.expectEqualStrings("redirected-ok", r1.data);
        try std.testing.expectEqual(@as(usize, 1), r1.redirect_count);

        try std.testing.expectError(GetUriError.NotFound, getUri(alloc, "http://example.com/missing", GetUriOptions{ http_transport: &mockHttpTransport }));

        const fresh_cache = HttpResponse{ status_code: 200, url: "http://example.com/cached", date_ms: 1000, cache_control: "max-age=60" };
        try std.testing.expect(isCacheFresh(fresh_cache, 30000));
        try std.testing.expect(!isCacheFresh(fresh_cache, 70000));
        try std.testing.expectError(GetUriError.NotModified, getUri(alloc, "http://example.com/cached", GetUriOptions{
            cache_http: &fresh_cache,
            now_ms: 30000,
            http_transport: &mockHttpTransport,
        }));

        const stale_etag = HttpResponse{ status_code: 200, url: "http://example.com/cached", date_ms: 1000, etag: "\"v1\"" };
        try std.testing.expectError(GetUriError.NotModified, getUri(alloc, "http://example.com/cached", GetUriOptions{
            cache_http: &stale_etag,
            now_ms: 50000,
            http_transport: &mockHttpTransport,
        }));
    }

    // 5. ftp: URL parsing, payload fetch, 550 NotFound, lastModified cache hit
    {
        let ep = try parseFtpUrl(alloc, "ftp://alice:s%40cret@ftp.example.com:2121/dir/file.txt");
        defer ep.deinit(alloc);
        try std.testing.expectEqualStrings("ftp.example.com", ep.host);
        try std.testing.expectEqual(@as(u16, 2121), ep.port);
        try std.testing.expectEqualStrings("alice", ep.user);
        try std.testing.expectEqualStrings("s@cret", ep.password);
        try std.testing.expectEqualStrings("/dir/file.txt", ep.pathname);

        let res = try getUri(alloc, "ftp://ftp.example.com/hello.txt", GetUriOptions{ ftp_transport: &mockFtpTransport });
        defer res.deinit(alloc);
        try std.testing.expectEqualStrings("ftp-payload", res.data);
        try std.testing.expectError(GetUriError.NotModified, getUri(alloc, "ftp://ftp.example.com/hello.txt", GetUriOptions{
            cache_last_modified_ms: res.last_modified_ms,
            ftp_transport: &mockFtpTransport,
        }));
        try std.testing.expectError(GetUriError.NotFound, getUri(alloc, "ftp://ftp.example.com/missing.txt", GetUriOptions{
            ftp_transport: &mockFtpTransport,
        }));
    }
}
