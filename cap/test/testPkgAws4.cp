// Tests for aws4 (npm/aws4@1.13.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Credentials,
    Header,
    SignOptions,
    LruCache,
    sign,
    signWithCache,
    matchHost,
    createHost,
    encodeRfc3986,
    sha256Hex,
    EMPTY_SHA256,
} from "aws4";

test("aws4: official AWS SigV4 IAM ListUsers test vector", () => {
    const alloc = std.testing.allocator;
    const creds = Credentials {
        access_key_id: "AKIDEXAMPLE",
        secret_access_key: "wJalrXUtnFEMI/K7MDENG+bPxRfiCYEXAMPLEKEY",
    };
    const hdrs: [1]Header = [
        Header { name: "Content-Type", value: "application/x-www-form-urlencoded; charset=utf-8" },
    ];
    let signed = try sign(alloc, SignOptions {
        method: "GET",
        host: "iam.amazonaws.com",
        path: "/?Action=ListUsers&Version=2010-05-08",
        service: "iam",
        region: "us-east-1",
        datetime: "20150830T123600Z",
        headers: &hdrs,
    }, creds);
    defer signed.deinit();

    // Official AWS SigV4 documentation reference signature
    expect(std.mem.eql(
        u8,
        signed.signatureSlice(),
        "5d672d79c15b13162d9279b0855cfba6789a8edb4c82c400e06b5924a6f2b5d7",
    )).toBe(true);
    expect(std.mem.eql(u8, signed.signed_headers, "content-type;host;x-amz-date")).toBe(true);
    expect(signed.getHeader("Authorization") != null).toBe(true);
});

test("aws4: S3 host matching, presigned query, and LRU signing key cache", () => {
    const alloc = std.testing.allocator;
    const m1 = matchHost("mybucket.s3.amazonaws.com");
    expect(std.mem.eql(u8, m1.service, "s3")).toBe(true);
    expect(std.mem.eql(u8, m1.region, "us-east-1")).toBe(true);

    const m2 = matchHost("dynamodb.eu-west-1.amazonaws.com");
    expect(std.mem.eql(u8, m2.service, "dynamodb")).toBe(true);
    expect(std.mem.eql(u8, m2.region, "eu-west-1")).toBe(true);

    const h = try createHost(alloc, "ses", "us-west-2");
    defer alloc.free(h);
    expect(std.mem.eql(u8, h, "email.us-west-2.amazonaws.com")).toBe(true);

    const enc = try encodeRfc3986(alloc, "a!b'c(d)e*f ");
    defer alloc.free(enc);
    expect(std.mem.eql(u8, enc, "a%21b%27c%28d%29e%2Af%20")).toBe(true);

    const empty_h = sha256Hex("");
    expect(std.mem.eql(u8, empty_h[0..64], EMPTY_SHA256)).toBe(true);

    let cache = LruCache.init(alloc, 4);
    defer cache.deinit();
    const creds = Credentials {
        access_key_id: "AKIAIOSFODNN7EXAMPLE",
        secret_access_key: "wJalrXUtnFEMI/K7MDENG/bPxRfiCYEXAMPLEKEY",
    };
    let presigned = try signWithCache(alloc, SignOptions {
        method: "GET",
        host: "examplebucket.s3.amazonaws.com",
        path: "/test.txt",
        service: "s3",
        region: "us-east-1",
        datetime: "20130524T000000Z",
        sign_query: true,
        expires: 86400,
    }, creds, &cache);
    defer presigned.deinit();

    expect(cache.count() == 1).toBe(true);
    expect(std.mem.indexOf(u8, presigned.path, "X-Amz-Algorithm=AWS4-HMAC-SHA256") != null).toBe(true);
    expect(std.mem.indexOf(u8, presigned.path, "X-Amz-Signature=") != null).toBe(true);
    expect(std.mem.indexOf(u8, presigned.canonical_request, "UNSIGNED-PAYLOAD") != null).toBe(true);
});
