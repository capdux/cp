// Type definitions for CP

import { toLowerByte, toUpperByte, eqIgnoreCase } from "cap:ascii";
export class Header {
    name: []u8,
    value: []u8,
}

export class RequestOptions {
    url: &[]u8,
    method: &[]u8,
    body: (&[]u8)?,
    form: (&[]u8)?,
    json: bool,
    follow_redirects: bool,
    max_redirects: usize,
}

export class NormalizedRequest {
    method: []u8,
    protocol: []u8,
    hostname: []u8,
    path: []u8,
    body: ([]u8)?,
    headers: std.ArrayList(Header),
    follow_redirects: bool,
    max_redirects: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getHeader(name: &[]u8): (&[]u8)?;
    fn setHeader(_: auto, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn removeHeader(_: auto, allocator: std.mem.Allocator, name: &[]u8);
}

export fn parseUrlParts(raw: &[]u8): struct { protocol: []const u8, host: []const u8, path: []const u8 };
export fn normalizeRequest(allocator: std.mem.Allocator, opts: RequestOptions): !NormalizedRequest;
export fn applyRedirect(allocator: std.mem.Allocator, req: &mut NormalizedRequest, status_code: u16, location: &[]u8): !void;
