// Tests for http-signature (npm/http-signature@1.4.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    HttpRequest,
    SignOptions,
    ParseOptions,
    SignerOptions,
    validateAlgorithm,
    formatRfc1123,
    parseRfc1123,
    signRequest,
    parseRequest,
    createSigner,
    verifyHMAC,
    sshKeyFingerprint,
} from "http-signature";

test("http-signature: validateAlgorithm and RFC 1123 date roundtrip", () => {
    const alloc = std.testing.allocator;
    const spec = try validateAlgorithm("hmac-sha256");
    expect(spec.key_algo == .hmac).toBe(true);
    expect(spec.hash_algo == .sha256).toBe(true);

    const bad = validateAlgorithm("bogus-algo");
    expect(bad == error.InvalidAlgorithm).toBe(true);

    const ts: i64 = 1700000000;
    const formatted = try formatRfc1123(alloc, ts);
    defer alloc.free(formatted);
    expect(std.mem.eql(u8, formatted, "Tue, 14 Nov 2023 22:13:20 GMT")).toBe(true);
    const parsed_ts = parseRfc1123(formatted).?;
    expect(parsed_ts == ts).toBe(true);
});

test("http-signature: signRequest + parseRequest + verifyHMAC (HMAC-SHA256 & HMAC-SHA512)", () => {
    const alloc = std.testing.allocator;
    const now: i64 = 1700000000;

    let req = HttpRequest.init("POST", "/foo?param=value");
    defer req.deinit(alloc);
    try req.setHeader(alloc, "host", "example.com");
    try req.setHeader(alloc, "digest", "SHA-256=X48E9qOokqqrvdts8nOJRJN3OWDUoyWxBf7kbu9DBPE=");

    const hdrs: [4][]const u8 = ["(request-target)", "host", "date", "digest"];
    const authz = try signRequest(alloc, &req, SignOptions {
        key_id: "TestKey",
        key: "super-secret-hmac-key",
        algorithm: "hmac-sha256",
        headers: &hdrs,
        now_sec: now,
    });
    defer alloc.free(authz);
    expect(std.mem.startsWith(u8, authz, "Signature keyId=\"TestKey\",algorithm=\"hmac-sha256\"")).toBe(true);

    let parsed = try parseRequest(alloc, &req, ParseOptions { now_sec: now + 10 });
    defer parsed.deinit(alloc);
    expect(std.mem.eql(u8, parsed.key_id, "TestKey")).toBe(true);
    expect(std.mem.eql(u8, parsed.algorithm, "HMAC-SHA256")).toBe(true);
    expect(try verifyHMAC(alloc, &parsed, "super-secret-hmac-key")).toBe(true);
    expect(try verifyHMAC(alloc, &parsed, "wrong-secret")).toBe(false);

    // Also test HMAC-SHA512 with Signature header (no "Signature " prefix)
    let req2 = HttpRequest.init("GET", "/v1/items");
    defer req2.deinit(alloc);
    const hdrs2: [3][]const u8 = ["(request-target)", "(created)", "(expires)"];
    const sig_hdr = try signRequest(alloc, &req2, SignOptions {
        key_id: "k512",
        key: "secret-512",
        algorithm: "hmac-sha512",
        headers: &hdrs2,
        authorization_header_name: "Signature",
        now_sec: now,
        expires_in: 120,
    });
    defer alloc.free(sig_hdr);
    expect(std.mem.startsWith(u8, sig_hdr, "keyId=\"k512\",algorithm=\"hmac-sha512\"")).toBe(true);

    const req_hdrs: [1][]const u8 = ["(request-target)"];
    let parsed2 = try parseRequest(alloc, &req2, ParseOptions {
        now_sec: now + 30,
        headers: &req_hdrs,
    });
    defer parsed2.deinit(alloc);
    expect(parsed2.params.created.? == now).toBe(true);
    expect(parsed2.params.expires.? == now + 120).toBe(true);
    expect(try verifyHMAC(alloc, &parsed2, "secret-512")).toBe(true);
});

test("http-signature: RequestSigner and clock skew / strict mode enforcement", () => {
    const alloc = std.testing.allocator;
    const now: i64 = 1700000000;

    let signer = try createSigner(alloc, SignerOptions {
        key_id: "signer-1",
        key: "my-secret",
        algorithm: "hmac-sha256",
    });
    defer signer.deinit(alloc);
    try signer.writeTarget(alloc, "GET", "/hello");
    const date_str = try signer.writeDateHeader(alloc, now);
    defer alloc.free(date_str);
    const authz = try signer.sign(alloc);
    defer alloc.free(authz);

    let req = HttpRequest.init("GET", "/hello");
    defer req.deinit(alloc);
    try req.setHeader(alloc, "date", date_str);
    try req.setHeader(alloc, "authorization", authz);

    let parsed = try parseRequest(alloc, &req, ParseOptions { now_sec: now });
    defer parsed.deinit(alloc);
    expect(try verifyHMAC(alloc, &parsed, "my-secret")).toBe(true);

    const expired = parseRequest(alloc, &req, ParseOptions { now_sec: now + 600, clock_skew: 300 });
    expect(expired == error.ExpiredRequest).toBe(true);

    const fp = try sshKeyFingerprint(alloc, "ssh-rsa-dummy-blob", true);
    defer alloc.free(fp);
    expect(std.mem.startsWith(u8, fp, "SHA256:")).toBe(true);
});
