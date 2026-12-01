// Deep production test for cap:http/urlMatcher (UrlMatcher 16-lane SIMD Glob & MultipartFormData)
const std = @import("std");
import { test, expect_eq } from "cap:test";
import { UrlMatcher } from "cap:http/match";
import { MultipartField, MultipartFormData, MultipartFormError } from "cap:http/multipart";
import {
    UrlMatcher as HttpUrlMatcher,
    MultipartFormData as HttpMultipartFormData,
} from "cap:http";

pub fn main() {
    test("UrlMatcher 16-lane SIMD wildcard detection across chunk boundaries", () => {
        // < 16 bytes
        expect_eq(UrlMatcher.hasWildcardsSimd(""), false);
        expect_eq(UrlMatcher.hasWildcardsSimd("https://a.io"), false);
        expect_eq(UrlMatcher.hasWildcardsSimd("https://*.io"), true);
        expect_eq(UrlMatcher.hasWildcardsSimd("a?b"), true);

        // Exactly 16 bytes (1 full SIMD chunk)
        expect_eq(UrlMatcher.hasWildcardsSimd("0123456789abcdef"), false);
        expect_eq(UrlMatcher.hasWildcardsSimd("*123456789abcdef"), true);
        expect_eq(UrlMatcher.hasWildcardsSimd("0123456789abcde*"), true);
        expect_eq(UrlMatcher.hasWildcardsSimd("01234567?9abcdef"), true);

        // > 16 bytes (multi-chunk + scalar tail)
        expect_eq(UrlMatcher.hasWildcardsSimd("https://api.example.com/v1/resources/items"), false);
        expect_eq(UrlMatcher.hasWildcardsSimd("https://api.example.com/v1/resources/*"), true);
        expect_eq(UrlMatcher.hasWildcardsSimd("https://api.example.com/v1/resources/item?"), true);
    });

    test("UrlMatcher glob matching: empty, *, **, **/*, ?, literal fast-path & backtracking", () => {
        // Match-all fast paths
        expect_eq(UrlMatcher.matches("", "https://example.com/any"), true);
        expect_eq(UrlMatcher.matches("*", "https://example.com/any"), true);
        expect_eq(UrlMatcher.matches("**", "https://example.com/a/b/c"), true);
        expect_eq(UrlMatcher.matches("**/*", "https://example.com/a/b/c?x=1"), true);

        // Literal fast-path (no wildcards)
        expect_eq(UrlMatcher.matches("https://api.example.com/v1/users", "https://api.example.com/v1/users"), true);
        expect_eq(UrlMatcher.matches("https://api.example.com/v1/users", "https://api.example.com/v2/users"), false);

        // Wildcard `*`, `**`, `?` and backtracking edge cases
        expect_eq(UrlMatcher.matches("https://*.example.com/api/*", "https://cdn.example.com/api/v1/data"), true);
        expect_eq(UrlMatcher.matches("https://*.example.com/api/*", "https://cdn.other.com/api/v1/data"), false);
        expect_eq(UrlMatcher.matches("/api/v?/users", "/api/v1/users"), true);
        expect_eq(UrlMatcher.matches("/api/v?/users", "/api/v12/users"), false);
        expect_eq(UrlMatcher.matches("a*b*c", "axxxbyyybzzzc"), true);
        expect_eq(UrlMatcher.matches("a*b*c", "axxxbyyybzzzd"), false);
        expect_eq(UrlMatcher.matches("prefix***", "prefix"), true);
        expect_eq(UrlMatcher.globMatch("*.json", "config.json"), true);
        expect_eq(UrlMatcher.globMatch("*.json", "config.toml"), false);

        // Re-export from cap:http root matches identically
        expect_eq(HttpUrlMatcher.matches("**/*", "https://cap.lang/docs"), true);
    });

    test("MultipartFormData text/file encoding, boundary & DebugAllocator zero-leak", () => {
        let gpa: std.heap.DebugAllocator(.{}) = .init;
        const alloc: std.mem.Allocator = gpa.allocator();

        // 1. Custom seeded boundary + text & file fields + default content-type fallback
        let form = MultipartFormData.initWithBoundary(alloc, 0x0123456789abcdef) catch unreachable;
        form.addField("username", "alice") catch unreachable;
        form.addField("empty_val", "") catch unreachable;
        form.addFile("doc", "notes.txt", "text/plain; charset=utf-8", "hello\r\nworld") catch unreachable;
        form.addFile("bin", "blob.bin", "", "\x00\x01\x02\xff") catch unreachable;
        expect_eq(form.fields.items.len, 4);

        const first_field: MultipartField = form.fields.items[0];
        expect_eq(std.mem.eql(u8, first_field.name, "username"), true);
        expect_eq(std.mem.eql(u8, first_field.value, "alice"), true);

        // Content-Type header + BufferTooSmall guard
        let tiny_buf: [8]u8 = undefined;
        let got_small_err = false;
        const tiny_res = form.contentTypeHeader(&tiny_buf) catch blk: {
            got_small_err = true;
            break :blk "";
        };
        expect_eq(got_small_err, true);
        expect_eq(tiny_res.len, 0);

        let ct_buf: [128]u8 = undefined;
        const ct_hdr = form.contentTypeHeader(&ct_buf) catch unreachable;
        expect_eq(
            std.mem.eql(u8, ct_hdr, "multipart/form-data; boundary=----PlaywrightCPBoundary0123456789abcdef"),
            true,
        );

        const encoded = form.encode(alloc) catch unreachable;
        expect_eq(std.mem.indexOf(u8, encoded, "--" ++ "----PlaywrightCPBoundary0123456789abcdef\r\n") != null, true);
        expect_eq(std.mem.indexOf(u8, encoded, "Content-Disposition: form-data; name=\"username\"\r\n\r\nalice\r\n") != null, true);
        expect_eq(std.mem.indexOf(u8, encoded, "Content-Disposition: form-data; name=\"doc\"; filename=\"notes.txt\"\r\nContent-Type: text/plain; charset=utf-8\r\n\r\nhello\r\nworld\r\n") != null, true);
        expect_eq(std.mem.indexOf(u8, encoded, "Content-Disposition: form-data; name=\"bin\"; filename=\"blob.bin\"\r\nContent-Type: application/octet-stream\r\n\r\n\x00\x01\x02\xff\r\n") != null, true);
        expect_eq(std.mem.endsWith(u8, encoded, "------PlaywrightCPBoundary0123456789abcdef--\r\n"), true);
        alloc.free(encoded);
        form.deinit();

        // 2. Default boundary & empty form via cap:http root re-export
        let empty_form = HttpMultipartFormData.init(alloc);
        const empty_body = empty_form.encode(alloc) catch unreachable;
        expect_eq(std.mem.eql(u8, empty_body, "------PlaywrightCPFormBoundary7MA4YWxkTrZu0gW--\r\n"), true);
        alloc.free(empty_body);
        empty_form.deinit();

        expect_eq(gpa.deinit() == .ok, true);
    });
}
