// Type definitions for CP

import { sha1 } from "cap:crypto";
import { eqIgnoreCase } from "cap:ascii";
export enum ProxyDirectiveKind {
    Direct,
    Proxy,
    Http,
    Https,
    Socks,
    Socks4,
    Socks5
}

export class ProxyDirective {
    kind: ProxyDirectiveKind,
    target: []u8,
}

export class PacOptions {
    fallback_to_direct: bool,
    filename: (&[]u8)?,
}

export fn stripPacPrefix(uri: &[]u8): &[]u8;
export fn isIpHost(host: &[]u8): bool;
export fn resolveServername(explicit_servername: (&[]u8)?, host: &[]u8): (&[]u8)?;
export fn sanitizeProxyResultCredentials(allocator: std.mem.Allocator, result: &[]u8): ![]u8;
export fn parsePacResult(allocator: std.mem.Allocator, result: &[]u8, fallback_to_direct: bool): !std.ArrayList(ProxyDirective);
export class PacProxyAgent {
    uri: []u8,
    opts: PacOptions,
    resolver_hash: []u8,
    reload_count: usize,
    fn init(allocator: std.mem.Allocator, raw_uri: &[]u8, opts: PacOptions): !PacProxyAgent;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn updateScript(_: auto, allocator: std.mem.Allocator, script_source: &[]u8): !bool;
    fn resolveDirectives(allocator: std.mem.Allocator, pac_output: &[]u8): !std.ArrayList(ProxyDirective);
    fn filename(): &[]u8;
    fn hasResolver(): bool;
}

