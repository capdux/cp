// Tests for aws-sign2 (npm/aws-sign2@0.7.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Header,
    SignOptions,
    QuerySignOptions,
    hmacSha1,
    stringToSign,
    queryStringToSign,
    sign,
    signQuery,
    authorization,
    canonicalizeHeaders,
    canonicalizeResource,
} from "aws-sign2";

test("aws-sign2: hmacSha1 matches AWS S3 reference vector", () => {
    const alloc = std.testing.allocator;
    // Standard AWS S3 GET Object example from AWS REST authentication docs
    const sts = "GET\n\n\nTue, 27 Mar 2007 19:36:42 +0000\n/johnsmith/photos/puppy.jpg";
    const sig = try hmacSha1(alloc, "wJalrXUtnFEMI/K7MDENG/bPxRfiCYEXAMPLEKEY", sts);
    defer alloc.free(sig);
    expect(std.mem.eql(u8, sig, "bWq2s1WEIj+Ydj0vQWS97zpLOSA=")).toBe(true);
});

test("aws-sign2: stringToSign and authorization header", () => {
    const alloc = std.testing.allocator;
    const opts = SignOptions {
        key: "AKIAIOSFODNN7EXAMPLE",
        secret: "wJalrXUtnFEMI/K7MDENG/bPxRfiCYEXAMPLEKEY",
        verb: "GET",
        date: "Tue, 27 Mar 2007 19:36:42 +0000",
        resource: "/johnsmith/photos/puppy.jpg",
    };
    const sts = try stringToSign(alloc, opts);
    defer alloc.free(sts);
    expect(std.mem.eql(u8, sts, "GET\n\n\nTue, 27 Mar 2007 19:36:42 +0000\n/johnsmith/photos/puppy.jpg")).toBe(true);

    const auth = try authorization(alloc, opts);
    defer alloc.free(auth);
    expect(std.mem.eql(u8, auth, "AWS AKIAIOSFODNN7EXAMPLE:bWq2s1WEIj+Ydj0vQWS97zpLOSA=")).toBe(true);
});

test("aws-sign2: queryStringToSign and signQuery", () => {
    const alloc = std.testing.allocator;
    const opts = QuerySignOptions {
        key: "AKIAIOSFODNN7EXAMPLE",
        secret: "wJalrXUtnFEMI/K7MDENG/bPxRfiCYEXAMPLEKEY",
        date: "1141889120",
        resource: "/johnsmith/photos/puppy.jpg",
    };
    const qsts = try queryStringToSign(alloc, opts);
    defer alloc.free(qsts);
    expect(std.mem.eql(u8, qsts, "GET\n\n\n1141889120\n/johnsmith/photos/puppy.jpg")).toBe(true);

    const sig = try signQuery(alloc, opts);
    defer alloc.free(sig);
    expect(std.mem.eql(u8, sig, "vjbyPxybdZaNmGa+yT272YEAiv4=")).toBe(true);
});

test("aws-sign2: canonicalizeHeaders filters, lowercases, and sorts", () => {
    const alloc = std.testing.allocator;
    const headers: [5]Header = [
        Header { name: "Host", value: "s3.amazonaws.com" },
        Header { name: "X-Amz-Meta-ReviewedBy", value: "joe@johnsmith.net" },
        Header { name: "X-Amz-Date", value: "Tue, 27 Mar 2007 21:15:45 +0000" },
        Header { name: "X-Amz-Acl", value: "public-read" },
        Header { name: "Content-Type", value: "text/plain" },
    ];
    const canon = try canonicalizeHeaders(alloc, &headers);
    defer alloc.free(canon);
    const expected = "x-amz-acl:public-read\nx-amz-date:Tue, 27 Mar 2007 21:15:45 +0000\nx-amz-meta-reviewedby:joe@johnsmith.net";
    expect(std.mem.eql(u8, canon, expected)).toBe(true);
});

test("aws-sign2: canonicalizeResource filters non-subresources and sorts", () => {
    const alloc = std.testing.allocator;
    const r1 = try canonicalizeResource(alloc, "/bucket/key?foo=bar&acl&versionId=123&baz=qux");
    defer alloc.free(r1);
    expect(std.mem.eql(u8, r1, "/bucket/key?acl&versionId=123")).toBe(true);

    const r2 = try canonicalizeResource(alloc, "/bucket/key?foo=bar&baz=1");
    defer alloc.free(r2);
    expect(std.mem.eql(u8, r2, "/bucket/key")).toBe(true);

    const r3 = try canonicalizeResource(alloc, "/bucket/key?uploadId=a b&partNumber=2");
    defer alloc.free(r3);
    expect(std.mem.eql(u8, r3, "/bucket/key?partNumber=2&uploadId=a%20b")).toBe(true);
});
