// Source: npm/aws-sign2@0.7.0 (https://github.com/mikeal/aws-sign, Apache-2.0) | Upstream LOC: 212 -> CP LOC: 224 (105.7%)
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { sha1Raw } from "cap:crypto";
import { encodeStandardAlloc } from "cap:base64";

pub const SUBRESOURCE_KEYS: [14][]const u8 = [
    "acl",
    "location",
    "logging",
    "notification",
    "partNumber",
    "policy",
    "requestPayment",
    "torrent",
    "uploadId",
    "uploads",
    "versionId",
    "versioning",
    "versions",
    "website",
];

pub struct Header {
    pub name: []const u8,
    pub value: []const u8,
}

pub struct SignOptions {
    pub key: []const u8 = "",
    pub secret: []const u8 = "",
    pub verb: []const u8 = "GET",
    pub md5: []const u8 = "",
    pub content_type: []const u8 = "",
    pub date: []const u8 = "",
    pub amazon_headers: []const u8 = "",
    pub resource: []const u8 = "/",
}

pub struct QuerySignOptions {
    pub key: []const u8 = "",
    pub secret: []const u8 = "",
    pub date: []const u8 = "",
    pub resource: []const u8 = "/",
}

/// RFC 2104 HMAC-SHA1 returning Base64-encoded digest (reusing cap:crypto sha1Raw + cap:base64).
pub fn hmacSha1(allocator: std.mem.Allocator, secret: []const u8, payload: []const u8): ![]u8 {
    let key_block: [64]u8 = undefined;
    @memset(&key_block, 0);
    if (secret.len > 64) {
        let hashed_key: [20]u8 = undefined;
        sha1Raw(&hashed_key, secret);
        @memcpy(key_block[0..20], hashed_key[0..20]);
    } else {
        @memcpy(key_block[0..secret.len], secret);
    }

    let inner_buf = try unsafe { allocator.alloc(u8, 64 + payload.len) };
    defer { unsafe { allocator.free(inner_buf); } }
    for (i of 0..64) {
        inner_buf[i] = key_block[i] ^ 0x36;
    }
    @memcpy(inner_buf[64..], payload);

    let inner_hash: [20]u8 = undefined;
    sha1Raw(&inner_hash, inner_buf);

    let outer_buf: [84]u8 = undefined;
    for (i of 0..64) {
        outer_buf[i] = key_block[i] ^ 0x5c;
    }
    @memcpy(outer_buf[64..84], inner_hash[0..20]);

    let final_hash: [20]u8 = undefined;
    sha1Raw(&final_hash, outer_buf[0..84]);

    return try encodeStandardAlloc(allocator, final_hash[0..20]);
}

/// Build the canonical AWS S3 v2 string to sign.
pub fn stringToSign(allocator: std.mem.Allocator, opts: SignOptions): ![]u8 {
    if (opts.amazon_headers.len > 0) {
        return std.fmt.allocPrint(allocator, "{s}\n{s}\n{s}\n{s}\n{s}\n{s}", .{
            opts.verb,
            opts.md5,
            opts.content_type,
            opts.date,
            opts.amazon_headers,
            opts.resource,
        });
    }
    return std.fmt.allocPrint(allocator, "{s}\n{s}\n{s}\n{s}\n{s}", .{
        opts.verb,
        opts.md5,
        opts.content_type,
        opts.date,
        opts.resource,
    });
}

/// Build the canonical AWS S3 v2 presigned URL query string to sign.
pub fn queryStringToSign(allocator: std.mem.Allocator, opts: QuerySignOptions): ![]u8 {
    return std.fmt.allocPrint(allocator, "GET\n\n\n{s}\n{s}", .{ opts.date, opts.resource });
}

/// Compute Base64 HMAC-SHA1 signature for a standard S3 request.
pub fn sign(allocator: std.mem.Allocator, opts: SignOptions): ![]u8 {
    const sts = try stringToSign(allocator, opts);
    defer { unsafe { allocator.free(sts); } }
    return hmacSha1(allocator, opts.secret, sts);
}

/// Compute Base64 HMAC-SHA1 signature for an S3 presigned URL query.
pub fn signQuery(allocator: std.mem.Allocator, opts: QuerySignOptions): ![]u8 {
    const sts = try queryStringToSign(allocator, opts);
    defer { unsafe { allocator.free(sts); } }
    return hmacSha1(allocator, opts.secret, sts);
}

/// Return an "Authorization" header value: "AWS <key>:<signature>".
pub fn authorization(allocator: std.mem.Allocator, opts: SignOptions): ![]u8 {
    const sig = try sign(allocator, opts);
    defer { unsafe { allocator.free(sig); } }
    return std.fmt.allocPrint(allocator, "AWS {s}:{s}", .{ opts.key, sig });
}

fn sliceLessThan(_ctx: void, a: []u8, b: []u8): bool {
    * = _ctx;
    return std.mem.order(u8, a, b) == .lt;
}

/// Canonicalize x-amz-* headers: lowercase keys, filter non-x-amz, sort lexicographically, join with '\n'.
pub fn canonicalizeHeaders(allocator: std.mem.Allocator, headers: []const Header): ![]u8 {
    let entries = ManagedVec<[]u8>.init(allocator);
    defer {
        for (item of entries.items) unsafe { allocator.free(item); }
        entries.deinit();
    }

    for (hdr of headers) {
        let lower_name = try unsafe { allocator.alloc(u8, hdr.name.len) };
        defer { unsafe { allocator.free(lower_name); } }
        for (i of 0..hdr.name.len) {
            lower_name[i] = std.ascii.toLower(hdr.name[i]);
        }
        if (!std.mem.startsWith(u8, lower_name, "x-amz")) continue;
        const trimmed_val = std.mem.trim(u8, hdr.value, " \t");
        const entry = try std.fmt.allocPrint(allocator, "{s}:{s}", .{ lower_name, trimmed_val });
        try entries.push(entry);
    }

    std.mem.sort([]u8, entries.items, {}, sliceLessThan);
    return std.mem.join(allocator, "\n", entries.items);
}

fn isSubresourceKey(key: []const u8): bool {
    for (k of SUBRESOURCE_KEYS) {
        if (std.mem.eql(u8, k, key)) return true;
    }
    return false;
}

fn isUnreservedUriChar(c: u8): bool {
    return (c >= 'A' and c <= 'Z') or (c >= 'a' and c <= 'z') or (c >= '0' and c <= '9') or
        c == '-' or c == '_' or c == '.' or c == '!' or c == '~' or c == '*' or c == '\'' or c == '(' or c == ')';
}

fn encodeUriComponent(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    const hex_chars = "0123456789ABCDEF";
    for (c of input) {
        if (isUnreservedUriChar(c)) {
            try out.appendByte(c);
        } else {
            try out.appendByte('%');
            try out.appendByte(hex_chars[c >> 4]);
            try out.appendByte(hex_chars[c & 0x0f]);
        }
    }
    return out.toOwnedSlice();
}

/// Canonicalize an S3 resource path by keeping only valid subresource query parameters sorted lexicographically.
pub fn canonicalizeResource(allocator: std.mem.Allocator, resource: []const u8): ![]u8 {
    const q_idx = std.mem.indexOfScalar(u8, resource, '?');
    if (q_idx == null) {
        return unsafe { allocator.dupe(u8, resource) };
    }
    const path = resource[0..q_idx.?];
    const query = resource[q_idx.? + 1 ..];

    let params = ManagedVec<[]u8>.init(allocator);
    defer {
        for (item of params.items) unsafe { allocator.free(item); }
        params.deinit();
    }

    let it = std.mem.splitScalar(u8, query, '&');
    while (part := it.next()) {
        if (part.len == 0) continue;
        const eq_idx = std.mem.indexOfScalar(u8, part, '=');
        const key = if (eq_idx != null) part[0..eq_idx.?] else part;
        if (!isSubresourceKey(key)) continue;
        if (eq_idx != null and eq_idx.? + 1 < part.len) {
            const val = part[eq_idx.? + 1 ..];
            const enc = try encodeUriComponent(allocator, val);
            defer { unsafe { allocator.free(enc); } }
            const item = try std.fmt.allocPrint(allocator, "{s}={s}", .{ key, enc });
            try params.push(item);
        } else {
            const item = try unsafe { allocator.dupe(u8, key) };
            try params.push(item);
        }
    }

    if (params.items.len == 0) {
        return unsafe { allocator.dupe(u8, path) };
    }
    std.mem.sort([]u8, params.items, {}, sliceLessThan);
    const joined = try std.mem.join(allocator, "&", params.items);
    defer { unsafe { allocator.free(joined); } }
    return std.fmt.allocPrint(allocator, "{s}?{s}", .{ path, joined });
}
