// Type definitions for CP

import { sha256Raw, hmacSha256Raw } from "cap:crypto";
import { LruCache } from "./lru.cp";
export class Credentials {
    access_key_id: &[]u8,
    secret_access_key: &[]u8,
    session_token: (&[]u8)?,
    fn fromEnv(): Credentials;
}

export class Header {
    name: &[]u8,
    value: &[]u8,
}

export class QueryPair {
    key: &[]u8,
    value: &[]u8,
}

export class HostMatch {
    service: &[]u8,
    region: &[]u8,
}

export class SignOptions {
    method: (&[]u8)?,
    host: (&[]u8)?,
    port: u16?,
    path: &[]u8,
    body: &[]u8,
    service: (&[]u8)?,
    region: (&[]u8)?,
    datetime: (&[]u8)?,
    headers: &[]Header,
    sign_query: bool,
    do_not_modify_headers: bool,
    do_not_encode_path: bool,
    expires: u32,
    extra_headers_to_ignore: &[]&[]u8,
    extra_headers_to_include: &[]&[]u8,
}

export class SignedRequest {
    alloc: std.mem.Allocator,
    method: []u8,
    host: []u8,
    path: []u8,
    service: []u8,
    region: []u8,
    datetime: []u8,
    canonical_request: []u8,
    string_to_sign: []u8,
    signed_headers: []u8,
    signature: [64]u8,
    authorization: []u8,
    headers: std.ArrayList(Header),
    fn deinit(_: auto);
    fn getHeader(name: &[]u8): (&[]u8)?;
    fn signatureSlice(): &[]u8;
}

export fn getEnv(key: [*:0]&u8!): (&[]u8)?;
export fn toHexLower(digest: [32]u8): [64]u8;
export fn sha256Hex(data: &[]u8): [64]u8;
export fn hmacSha256Hex(key: &[]u8, data: &[]u8): [64]u8;
export fn isUnreserved(c: u8): bool;
export fn encodeRfc3986(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn hexVal(c: u8): u8?;
export fn percentDecode(alloc: std.mem.Allocator, input: &[]u8, plus_to_space: bool): ![]u8;
export fn matchHost(host_in: &[]u8): HostMatch;
export fn isSingleRegion(service: &[]u8, region: &[]u8): bool;
export fn createHost(alloc: std.mem.Allocator, service: &[]u8, region: &[]u8): ![]u8;
export fn isIgnoredHeader(name_lower: &[]u8, extra_ignore: &[]&[]u8, extra_include: &[]&[]u8): bool;
export fn deriveSigningKey(alloc: std.mem.Allocator, secret_access_key: &[]u8, date_stamp: &[]u8, region: &[]u8, service: &[]u8, cache: (&mut LruCache)?): ![32]u8;
export fn deriveSigningKeyUncached(alloc: std.mem.Allocator, secret: &[]u8, date_stamp: &[]u8, region: &[]u8, service: &[]u8): ![32]u8;
export fn collapseWhitespace(alloc: std.mem.Allocator, val: &[]u8): ![]u8;
export fn headerLessThan(_ctx: void, a: Header, b: Header): bool;
export fn queryPairLessThan(_ctx: void, a: QueryPair, b: QueryPair): bool;
export fn findHeader(list: &[]Header, name: &[]u8): (&[]u8)?;
export fn appendOwnedHeader(alloc: std.mem.Allocator, list: &mut std.ArrayList(Header), name: &[]u8, value: &[]u8): !void;
export fn canonicalizePath(alloc: std.mem.Allocator, raw_path: &[]u8, is_s3: bool, do_not_encode: bool): ![]u8;
export fn sign(alloc: std.mem.Allocator, opts: SignOptions, creds: Credentials): !SignedRequest;
export fn signWithCache(alloc: std.mem.Allocator, opts: SignOptions, creds: Credentials, cache: (&mut LruCache)?): !SignedRequest;
