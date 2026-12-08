// Type definitions for CP

import { eqIgnoreCase, startsWith, findByte, trim, strEq, hexVal, hexCharLower } from "cap:ascii";
import { exists, readFileSync, statSize } from "cap:fs";
import { parseDataUri, decodeDataUri } from "../../data-uri-to-buffer/src/index.cp";
export enum Protocol {
    Data,
    File,
    Ftp,
    Http,
    Https
}

export fn isValidProtocol(proto: string): bool;
export fn parseProtocol(uri: string): Protocol?;
export fn errorCodeName(err: GetUriError): string;
export fn percentDecode(alloc: std.mem.Allocator, input: string): ![]u8;
export fn fileUrlToPath(alloc: std.mem.Allocator, uri: string): ![]u8;
export class HttpHeader {
    name: string,
    value: string,
}

export class HttpResponse {
    status_code: u16,
    url: string,
    date_ms: i64,
    cache_control: string,
    expires_ms: i64,
    last_modified: string,
    etag: string,
    location: string,
    body: &[]u8,
}

export class UriResult {
    protocol: Protocol,
    data: []u8,
    hash: []u8,
    media_type: string,
    status_code: u16,
    mtime_ns: i128,
    last_modified_ms: i64,
    date_ms: i64,
    redirect_count: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class FtpEndpoint {
    host: []u8,
    port: u16,
    user: []u8,
    password: []u8,
    pathname: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class FtpResponse {
    status_code: u16,
    last_modified_ms: i64,
    body: &[]u8,
}

export class GetUriOptions {
    cache_hash: string?,
    cache_mtime_ns: i128?,
    cache_last_modified_ms: i64?,
    cache_http: (&HttpResponse)?,
    now_ms: i64,
    max_redirects: usize,
    http_transport: (&(string, &[]HttpHeader) => HttpResponse)?,
    ftp_transport: (&(FtpEndpoint) => FtpResponse)?,
}

export fn sha1Hex(alloc: std.mem.Allocator, input: string): ![]u8;
export fn getDataUri(alloc: std.mem.Allocator, uri: string, opts: GetUriOptions): !UriResult;
export fn getFileUri(alloc: std.mem.Allocator, uri: string, opts: GetUriOptions): !UriResult;
export fn parseIntI64(s: string): i64?;
export fn isCacheFresh(cache: HttpResponse, now_ms: i64): bool;
export fn resolveRedirectUrl(alloc: std.mem.Allocator, base_url: string, location: string): ![]u8;
export fn getHttpUri(alloc: std.mem.Allocator, uri: string, proto: Protocol, opts: GetUriOptions): !UriResult;
export fn parseFtpUrl(alloc: std.mem.Allocator, uri: string): !FtpEndpoint;
export fn getFtpUri(alloc: std.mem.Allocator, uri: string, opts: GetUriOptions): !UriResult;
export fn getUri(alloc: std.mem.Allocator, uri: string, opts: GetUriOptions): !UriResult;
