import {
    CacheableLookup, CacheableLookupOptions, ResolverBackend, RawDnsRecord,
    LookupOptions, LookupSource, IfaceInfo, HttpAgentStub,
    V4MAPPED, ALL, ADDRCONFIG, freeEntries,
} from "../../packages/cacheable-lookup/src/index.cp";
const std = @import("std");

const A_RECS: [1]RawDnsRecord = [RawDnsRecord { address: "93.184.216.34", ttl: 30, family: 4 }];
const AAAA_RECS: [1]RawDnsRecord = [RawDnsRecord { address: "2606:2800:220:1::248", ttl: 60, family: 6 }];
const FB_RECS: [1]RawDnsRecord = [RawDnsRecord { address: "127.0.0.1", ttl: 0, family: 4 }];
const EMPTY_RECS: [0]RawDnsRecord = [];

fn mockResolve4(hostname: []const u8): []const RawDnsRecord {
    if (std.mem.eql(u8, hostname, "example.com") || std.mem.eql(u8, hostname, "v4only.test")) return &A_RECS;
    return &EMPTY_RECS;
}

fn mockResolve6(hostname: []const u8): []const RawDnsRecord {
    if (std.mem.eql(u8, hostname, "example.com")) return &AAAA_RECS;
    return &EMPTY_RECS;
}

fn mockFallback(hostname: []const u8): []const RawDnsRecord {
    if (std.mem.eql(u8, hostname, "localhost.local")) return &FB_RECS;
    return &EMPTY_RECS;
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    let cl = CacheableLookup.init(alloc, CacheableLookupOptions { max_ttl_sec: 120 }, ResolverBackend {
        resolve4: mockResolve4,
        resolve6: mockResolve6,
        dns_lookup: mockFallback,
    });
    defer cl.deinit();

    // 1. Cold query + cache hit
    let e1 = try cl.lookupOne("example.com", LookupOptions { family: 4 }, 1000);
    defer e1.deinit(alloc);
    try std.testing.expectEqualStrings("93.184.216.34", e1.address);
    try std.testing.expect(e1.source == LookupSource.query);
    try std.testing.expectEqual(1 as usize, cl.stats.query);

    let e2 = try cl.lookupOne("example.com", LookupOptions { family: 6 }, 5000);
    defer e2.deinit(alloc);
    try std.testing.expectEqualStrings("2606:2800:220:1::248", e2.address);
    try std.testing.expect(e2.source == LookupSource.cache);
    try std.testing.expectEqual(1 as usize, cl.stats.cache);

    // 2. V4MAPPED on IPv4-only host
    let mapped = try cl.lookupAll("v4only.test", LookupOptions { family: 6, hints: V4MAPPED | ALL }, 5000);
    defer freeEntries(alloc, &mapped);
    try std.testing.expectEqual(1 as usize, mapped.items.len);
    try std.testing.expectEqualStrings("::ffff:93.184.216.34", mapped.items[0].address);
    try std.testing.expectEqual(6 as u8, mapped.items[0].family);

    // 3. Fallback to dns_lookup for hosts-only hostname
    let fb = try cl.lookupOne("localhost.local", LookupOptions {}, 5000);
    defer fb.deinit(alloc);
    try std.testing.expectEqualStrings("127.0.0.1", fb.address);
    try std.testing.expect(fb.source == LookupSource.fallback);

    // 4. NotFound for unknown host
    try std.testing.expectError(error.NotFound, cl.lookupOne("missing.invalid", LookupOptions {}, 5000));

    // 5. Expiry sweep (min TTL was 30s -> expires at 31000ms)
    try std.testing.expectEqual(0 as usize, cl.purgeExpired(20000));
    try std.testing.expect(cl.purgeExpired(40000) >= 1);

    // 6. Agent install / uninstall & interface update + servers
    let agent = HttpAgentStub {};
    try cl.install(&agent);
    try std.testing.expect(agent.lookup_hooked);
    try std.testing.expectError(error.AlreadyInstalled, cl.install(&agent));
    try cl.uninstall(&agent);
    try std.testing.expect(!agent.lookup_hooked);

    const srvs: [1][]const u8 = ["8.8.8.8"];
    try cl.setServers(&srvs);
    try std.testing.expectEqualStrings("8.8.8.8", cl.getServers()[0]);

    cl.updateInterfaceInfo(IfaceInfo { has4: true, has6: false });
    let e3 = try cl.lookupOne("example.com", LookupOptions { hints: ADDRCONFIG }, 50000);
    defer e3.deinit(alloc);
    try std.testing.expectEqual(4 as u8, e3.family);
}
