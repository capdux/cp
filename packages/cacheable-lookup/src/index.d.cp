// Type definitions for CP

import { eqIgnoreCase } from "cap:ascii";
export enum LookupSource {
    cache,
    query,
    fallback
}

export class RawDnsRecord {
    address: &[]u8,
    ttl: u64,
    family: u8,
}

export class DnsEntry {
    address: []u8,
    family: u8,
    ttl: u64,
    expires: i64,
    source: LookupSource,
    fn clone(alloc: std.mem.Allocator, src: LookupSource): !DnsEntry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class IfaceInfo {
    has4: bool,
    has6: bool,
}

export class LookupOptions {
    family: u8,
    hints: u32,
    all: bool,
}

export class LookupStats {
    cache: usize,
    query: usize,
}

export class CacheableLookupOptions {
    max_ttl_sec: u64,
    fallback_duration_sec: u64,
    error_ttl_ms: u64,
    iface: IfaceInfo,
}

export class ResolverBackend {
    resolve4: ResolveFn?,
    resolve6: ResolveFn?,
    dns_lookup: ResolveFn?,
    servers: std.ArrayListUnmanaged([]u8),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setServers(_: auto, alloc: std.mem.Allocator, list: &[]&[]u8): !void;
    fn getServers(_: auto): &[][]u8;
}

export class CachedHost {
    hostname: []u8,
    entries: std.ArrayListUnmanaged(DnsEntry),
    expires_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class HttpAgentStub {
    has_create_connection: bool,
    installed_instance_id: u64,
    lookup_hooked: bool,
}

export fn map4to6(alloc: std.mem.Allocator, entries: &mut std.ArrayListUnmanaged(DnsEntry)): !void;
export fn freeEntries(alloc: std.mem.Allocator, list: &mut std.ArrayListUnmanaged(DnsEntry));
export class CacheableLookup {
    alloc: std.mem.Allocator,
    instance_id: u64,
    max_ttl_sec: u64,
    fallback_duration_sec: u64,
    error_ttl_ms: u64,
    iface: IfaceInfo,
    stats: LookupStats,
    resolver: ResolverBackend,
    cache: std.ArrayListUnmanaged(CachedHost),
    hostnames_to_fallback: std.ArrayListUnmanaged([]u8),
    next_removal_time_ms: i64,
    fn init(alloc: std.mem.Allocator, opts: CacheableLookupOptions, resolver: ResolverBackend): CacheableLookup;
    fn deinit(_: auto);
    fn setServers(_: auto, list: &[]&[]u8): !void;
    fn getServers(_: auto): &[][]u8;
    fn isFallbackHost(_: auto, hostname: &[]u8): bool;
    fn addFallbackHost(_: auto, hostname: &[]u8): !void;
    fn resetFallbacks(_: auto);
    fn findCachedIndex(_: auto, hostname: &[]u8, now_ms: i64): usize?;
    fn purgeExpired(_: auto, now_ms: i64): usize;
    fn storeCache(_: auto, hostname: &[]u8, entries: &[]DnsEntry, ttl_ms: u64, now_ms: i64): !void;
    fn resolveFromBackend(_: auto, hostname: &[]u8, now_ms: i64, out_ttl_sec: &mut u64): !std.ArrayListUnmanaged(DnsEntry);
    fn lookupFallback(_: auto, hostname: &[]u8): !std.ArrayListUnmanaged(DnsEntry);
    fn queryAndCache(_: auto, hostname: &[]u8, now_ms: i64): !std.ArrayListUnmanaged(DnsEntry);
    fn query(_: auto, hostname: &[]u8, now_ms: i64): !std.ArrayListUnmanaged(DnsEntry);
    fn lookupAll(_: auto, hostname: &[]u8, opts: LookupOptions, now_ms: i64): !std.ArrayListUnmanaged(DnsEntry);
    fn lookupOne(_: auto, hostname: &[]u8, opts: LookupOptions, now_ms: i64): !DnsEntry;
    fn install(_: auto, agent: &mut HttpAgentStub): !void;
    fn uninstall(_: auto, agent: &mut HttpAgentStub): !void;
    fn updateInterfaceInfo(_: auto, new_iface: IfaceInfo);
    fn clearHost(_: auto, hostname: &[]u8);
    fn clearAll(_: auto);
}

