import {
    isGMT,
    PacDateTime,
    dnsDomainIs,
    dnsDomainLevels,
    isPlainHostName,
    localHostOrDomainIs,
    shExpMatch,
    parseIpv4,
    isLoopback,
    loopback,
    myIpAddress,
    Netmask,
    DnsEntry,
    DnsTable,
    dnsResolve,
    isResolvable,
    isInNet,
    weekdayRange,
    timeRange,
    DateArg,
    dateRange,
    extractHostFromUrl,
    PacResolverOptions,
    createPacResolver,
} from "../../packages/pac-resolver/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Domain & hostname helpers
    try std.testing.expect(isGMT("GMT"));
    try std.testing.expect(!isGMT("UTC"));
    try std.testing.expect(dnsDomainIs("www.netscape.com", ".netscape.com"));
    try std.testing.expect(!dnsDomainIs("www", ".netscape.com"));
    try std.testing.expectEqual(@as(usize, 0), dnsDomainLevels("www"));
    try std.testing.expectEqual(@as(usize, 2), dnsDomainLevels("www.netscape.com"));
    try std.testing.expect(isPlainHostName("www"));
    try std.testing.expect(!isPlainHostName("www.netscape.com"));
    try std.testing.expect(localHostOrDomainIs("www.netscape.com", "www.netscape.com"));
    try std.testing.expect(localHostOrDomainIs("www", "www.netscape.com"));
    try std.testing.expect(!localHostOrDomainIs("www.mcom.com", "www.netscape.com"));
    try std.testing.expect(!localHostOrDomainIs("home.netscape.com", "www.netscape.com"));

    // 2. Shell expression matching
    try std.testing.expect(shExpMatch("http://home.netscape.com/people/ari/index.html", "*/ari/*"));
    try std.testing.expect(!shExpMatch("http://home.netscape.com/people/montulli/index.html", "*/ari/*"));
    try std.testing.expect(shExpMatch("foo1bar", "foo?bar"));
    try std.testing.expect(!shExpMatch("foo12bar", "foo?bar"));

    // 3. IPv4, loopback, Netmask, DNS table, isInNet
    try std.testing.expect(parseIpv4("198.95.249.79") != null);
    try std.testing.expect(parseIpv4("256.0.0.1") == null);
    try std.testing.expect(isLoopback("127.0.0.1"));
    try std.testing.expect(isLoopback("::ffff:127.0.0.1"));
    try std.testing.expect(isLoopback("::1"));
    try std.testing.expect(!isLoopback("192.168.1.1"));
    try std.testing.expectEqualStrings("127.0.0.1", try loopback("ipv4"));
    try std.testing.expectEqualStrings("fe80::1", try loopback("ipv6"));
    try std.testing.expectEqualStrings("127.0.0.1", myIpAddress());

    const entries: [1]DnsEntry = [DnsEntry{ host: "home.netscape.com", ip: "198.95.249.79" }];
    const table = DnsTable{ entries: &entries };
    try std.testing.expectEqualStrings("198.95.249.79", dnsResolve("home.netscape.com", table).?);
    try std.testing.expect(isResolvable("home.netscape.com", table));
    try std.testing.expect(!isResolvable("unknown.invalid", table));
    try std.testing.expect(isInNet("home.netscape.com", "198.95.0.0", "255.255.0.0", table));
    try std.testing.expect(!isInNet("home.netscape.com", "10.0.0.0", "255.0.0.0", table));
    const nm = Netmask.parse("192.168.1.0", "255.255.255.0").?;
    try std.testing.expect(nm.contains("192.168.1.42"));
    try std.testing.expect(!nm.contains("192.168.2.42"));

    // 4. weekdayRange, timeRange, dateRange
    // 2024-06-15 14:30:15 UTC = Saturday (weekday=6)
    const dt = PacDateTime{ year: 2024, month: 6, day: 15, weekday: 6, hour: 14, minute: 30, second: 15 };
    try std.testing.expect(weekdayRange("SAT", null, "GMT", dt));
    try std.testing.expect(weekdayRange("FRI", "MON", "GMT", dt));
    try std.testing.expect(!weekdayRange("MON", "FRI", "GMT", dt));

    const tr1: [1]i32 = [14];
    const tr2: [2]i32 = [9, 17];
    const tr4: [4]i32 = [8, 30, 17, 0];
    const tr6: [6]i32 = [14, 30, 0, 14, 30, 30];
    try std.testing.expect(timeRange(&tr1, dt));
    try std.testing.expect(timeRange(&tr2, dt));
    try std.testing.expect(timeRange(&tr4, dt));
    try std.testing.expect(timeRange(&tr6, dt));

    const dr1: [2]DateArg = [DateArg.month("JAN"), DateArg.month("JUN")];
    const dr2: [4]DateArg = [DateArg.day(1), DateArg.month("JUN"), DateArg.day(15), DateArg.month("AUG")];
    try std.testing.expect(dateRange(&dr1, dt));
    try std.testing.expect(dateRange(&dr2, dt));

    // 5. extractHostFromUrl & createPacResolver
    try std.testing.expectEqualStrings("example.com", try extractHostFromUrl("https://example.com:8443/foo?a=1"));
    const pac_src = "function FindProxyForURL(url, host) { if (isInNet(host, '10.0.0.0', '255.0.0.0')) return 'DIRECT'; return 'PROXY 1.2.3.4:8080'; }";
    let resolver = try createPacResolver(alloc, pac_src, PacResolverOptions{ dns_table: table });
    defer resolver.deinit(alloc);
    try std.testing.expect(std.mem.indexOf(u8, resolver.toString(), "async function FindProxyForURL") != null);
    try std.testing.expect(std.mem.indexOf(u8, resolver.toString(), "await isInNet") != null);
    try std.testing.expectEqualStrings("example.com", try resolver.resolveHost("http://example.com/a", null));
}
