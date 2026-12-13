// Unit tests for packages/aws4fetch (npm/aws4fetch@1.0.20)
const std = @import("std");
import { AwsClient, Header, guessServiceRegion, encodeRfc3986 } from "../../packages/aws4fetch/src/index.cp";

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. guessServiceRegion checks
    const g1 = guessServiceRegion("mybucket.s3.us-west-2.amazonaws.com", "/key", null);
    try std.testing.expectEqualStrings("s3", g1.service);
    try std.testing.expectEqualStrings("us-west-2", g1.region);

    const g2 = guessServiceRegion("abc123.lambda-url.eu-central-1.on.aws", "/", null);
    try std.testing.expectEqualStrings("lambda", g2.service);
    try std.testing.expectEqualStrings("eu-central-1", g2.region);

    const g3 = guessServiceRegion("acct.r2.cloudflarestorage.com", "/b/k", null);
    try std.testing.expectEqualStrings("s3", g3.service);
    try std.testing.expectEqualStrings("auto", g3.region);

    // 2. RFC 3986 encoding
    const enc = try encodeRfc3986(alloc, "a b!*'()", false);
    defer alloc.free(enc);
    try std.testing.expectEqualStrings("a%20b%21%2A%27%28%29", enc);

    // 3. Official AWS SigV4 header signing test vector (S3 GET)
    let client = AwsClient.init(alloc, "AKIAIOSFODNN7EXAMPLE", "wJalrXUtnFEMI/K7MDENG/bPxRfiCYEXAMPLEKEY", "s3", "us-east-1");
    defer client.deinit();

    let hdrs: [1]Header = undefined;
    hdrs[0] = .{ .key = "x-amz-content-sha256", .value = "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855" };
    let signed = try client.sign("https://examplebucket.s3.amazonaws.com/test.txt", "GET", &hdrs, "", "20130524T000000Z", false);
    defer signed.deinit();

    try std.testing.expectEqualStrings("GET", signed.method);
    try std.testing.expectEqual(@as(usize, 64), signed.signature.len);
    const auth = signed.authorization.?;
    try std.testing.expect(std.mem.startsWith(u8, auth, "AWS4-HMAC-SHA256 Credential=AKIAIOSFODNN7EXAMPLE/20130524/us-east-1/s3/aws4_request, SignedHeaders=host;x-amz-content-sha256;x-amz-date, Signature="));

    // 4. Query presigned URL test (also exercises signing key cache)
    let qsigned = try client.sign("https://examplebucket.s3.amazonaws.com/test.txt", "GET", &.{}, "", "20130524T000000Z", true);
    defer qsigned.deinit();
    try std.testing.expect(std.mem.indexOf(u8, qsigned.url, "X-Amz-Algorithm=AWS4-HMAC-SHA256") != null);
    try std.testing.expect(std.mem.indexOf(u8, qsigned.url, "X-Amz-Signature=") != null);
    try std.testing.expect(std.mem.indexOf(u8, qsigned.url, "X-Amz-Expires=86400") != null);

    std.debug.print("PASS testPkgAws4fetch\n", .{});
}
