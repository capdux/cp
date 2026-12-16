// End-to-end native C engine smoke test for @cap/curl (libcurl v8.23.0)
// Offline-only: no external network dependency so CI is 100% deterministic.

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    CurlError,
    CurlResponse,
    version,
    globalInit,
    globalCleanup,
    httpGet,
} from "@cap/curl";

test("1. @cap/curl — version() reports non-empty libcurl version string", () => {
    const ver = version();
    expect(ver.len > 0).toBe(true);
    expect(std.mem.indexOf(u8, ver, "libcurl") != null).toBe(true);
});

test("2. @cap/curl — globalInit / globalCleanup lifecycle and CurlResponse RAII defaults", () => {
    globalInit()?;
    defer globalCleanup();

    let empty_resp = CurlResponse{};
    expect_eq(empty_resp.statusCode(), 0 as i64);
    expect_eq(empty_resp.length(), 0 as usize);
    expect_eq(empty_resp.body().len, 0 as usize);
});

test("3. @cap/curl — offline error handling for malformed URL and UrlTooLong", () => {
    globalInit()?;
    defer globalCleanup();

    // Unsupported/malformed protocol fails immediately inside libcurl without network I/O
    let got_request_failed = false;
    let _r1 = httpGet("unsupported-scheme://invalid") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "RequestFailed")) {
            got_request_failed = true;
        }
        CurlResponse{}
    };
    expect(got_request_failed).toBe(true);

    // URL >= 4096 bytes triggers UrlTooLong before calling libcurl
    let long_buf: [4096]u8 = undefined;
    for (i of 0..4096) {
        long_buf[i] = 'a';
    }
    let got_url_too_long = false;
    let _r2 = httpGet(long_buf[0..4096]) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "UrlTooLong")) {
            got_url_too_long = true;
        }
        CurlResponse{}
    };
    expect(got_url_too_long).toBe(true);
});
