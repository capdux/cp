// Type definitions for CP

import { sha1Raw } from "cap:crypto";
import { encodeStandardAlloc } from "cap:base64";
export class Header {
    name: &[]u8,
    value: &[]u8,
}

export class SignOptions {
    key: &[]u8,
    secret: &[]u8,
    verb: &[]u8,
    md5: &[]u8,
    content_type: &[]u8,
    date: &[]u8,
    amazon_headers: &[]u8,
    resource: &[]u8,
}

export class QuerySignOptions {
    key: &[]u8,
    secret: &[]u8,
    date: &[]u8,
    resource: &[]u8,
}

export fn hmacSha1(allocator: std.mem.Allocator, secret: &[]u8, payload: &[]u8): ![]u8;
export fn stringToSign(allocator: std.mem.Allocator, opts: SignOptions): ![]u8;
export fn queryStringToSign(allocator: std.mem.Allocator, opts: QuerySignOptions): ![]u8;
export fn sign(allocator: std.mem.Allocator, opts: SignOptions): ![]u8;
export fn signQuery(allocator: std.mem.Allocator, opts: QuerySignOptions): ![]u8;
export fn authorization(allocator: std.mem.Allocator, opts: SignOptions): ![]u8;
export fn sliceLessThan(_ctx: void, a: []u8, b: []u8): bool;
export fn canonicalizeHeaders(allocator: std.mem.Allocator, headers: &[]Header): ![]u8;
export fn isSubresourceKey(key: &[]u8): bool;
export fn isUnreservedUriChar(c: u8): bool;
export fn encodeUriComponent(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn canonicalizeResource(allocator: std.mem.Allocator, resource: &[]u8): ![]u8;
