// cap/test/testPkgNoStdNet.cp — Tests for no-std-net package
import {
    Ipv4Addr,
    IPV4_LOCALHOST,
    IPV4_BROADCAST,
    Ipv6Addr,
    Ipv6MulticastScope,
    IPV6_LOCALHOST,
    ipv4ToIpv6Mapped,
    ipv4ToIpv6Compatible,
    IpAddr,
    SocketAddrV4,
    SocketAddrV6,
    SocketAddr,
    SocketAddrIter,
    parseIpv4Addr,
    parseIpv6Addr,
    parseIpAddr,
    parseSocketAddrV4,
    parseSocketAddrV6,
    parseSocketAddr,
    serializeIpv4Binary,
    deserializeIpv4Binary,
    serializeIpv6Binary,
    deserializeIpv6Binary,
    serializeIpBinary,
    deserializeIpBinary,
    serializeSocketBinary,
    deserializeSocketBinary,
    Ipv4Net,
    Ipv6Net,
    IpNet,
    AddressScope,
    classifyIpv4,
    classifyIpv6,
    formatIpv4Ptr,
    formatIpv6Ptr,
    ipv4Next,
    ipv4Prev,
} from "no-std-net";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

pub fn main(): !void {
    // 1. Ipv4Addr classification & formatting
    {
        assertTrue(IPV4_LOCALHOST.isLoopback());
        assertTrue(!IPV4_LOCALHOST.isGlobal());
        assertTrue(IPV4_BROADCAST.isBroadcast());
        assertTrue(Ipv4Addr.unspecified().isUnspecified());
        assertTrue(Ipv4Addr.init(10, 0, 0, 1).isPrivate());
        assertTrue(Ipv4Addr.init(172, 16, 5, 1).isPrivate());
        assertTrue(Ipv4Addr.init(192, 168, 1, 1).isPrivate());
        assertTrue(Ipv4Addr.init(169, 254, 1, 1).isLinkLocal());
        assertTrue(Ipv4Addr.init(100, 64, 0, 1).isShared());
        assertTrue(Ipv4Addr.init(192, 0, 2, 1).isDocumentation());
        assertTrue(Ipv4Addr.init(224, 0, 0, 1).isMulticast());
        assertTrue(Ipv4Addr.init(8, 8, 8, 8).isGlobal());
        assertTrue(Ipv4Addr.init(192, 0, 0, 9).isGlobal());

        let buf: [32]u8 = undefined;
        assertTrue(std.mem.eql(u8, IPV4_LOCALHOST.format(&buf), "127.0.0.1"));
        assertTrue(Ipv4Addr.fromBits(0x08080808).eql(Ipv4Addr.init(8, 8, 8, 8)));
    }

    // 2. Ipv6Addr classification, RFC 5952 formatting, IPv4-mapped conversion
    {
        assertTrue(IPV6_LOCALHOST.isLoopback());
        assertTrue(Ipv6Addr.unspecified().isUnspecified());
        assertTrue(Ipv6Addr.init(0xfc00, 0, 0, 0, 0, 0, 0, 1).isUniqueLocal());
        assertTrue(Ipv6Addr.init(0xfe80, 0, 0, 0, 0, 0, 0, 1).isUnicastLinkLocal());
        assertTrue(Ipv6Addr.init(0x2001, 0x0db8, 0, 0, 0, 0, 0, 1).isDocumentation());
        assertTrue(Ipv6Addr.init(0x2606, 0x4700, 0x4700, 0, 0, 0, 0, 0x1111).isGlobal());

        const mc = Ipv6Addr.init(0xff02, 0, 0, 0, 0, 0, 0, 1);
        assertTrue(mc.isMulticast());
        assertTrue(mc.multicastScope().?.eql(Ipv6MulticastScope.LinkLocal));

        let buf: [64]u8 = undefined;
        assertTrue(std.mem.eql(u8, IPV6_LOCALHOST.format(&buf), "::1"));
        assertTrue(std.mem.eql(u8, Ipv6Addr.unspecified().format(&buf), "::"));
        const doc = Ipv6Addr.init(0x2001, 0x0db8, 0, 0, 0, 0, 0, 1);
        assertTrue(std.mem.eql(u8, doc.format(&buf), "2001:db8::1"));

        const mapped = ipv4ToIpv6Mapped(Ipv4Addr.init(192, 0, 2, 128));
        assertTrue(std.mem.eql(u8, mapped.format(&buf), "::ffff:192.0.2.128"));
        assertTrue(mapped.toIpv4Mapped().?.eql(Ipv4Addr.init(192, 0, 2, 128)));

        const compat = ipv4ToIpv6Compatible(Ipv4Addr.init(192, 0, 2, 128));
        assertTrue(std.mem.eql(u8, compat.format(&buf), "::192.0.2.128"));
        assertTrue(compat.toIpv4().?.eql(Ipv4Addr.init(192, 0, 2, 128)));
    }

    // 3. Strict parser (IPv4, IPv6, embedded IPv4, SocketAddrV4/V6, scope_id, leading zero rejection)
    {
        const v4 = try parseIpv4Addr("192.168.1.42");
        assertTrue(v4.eql(Ipv4Addr.init(192, 168, 1, 42)));
        assertTrue(std.meta.isError(parseIpv4Addr("192.168.01.1")));
        assertTrue(std.meta.isError(parseIpv4Addr("256.0.0.1")));

        const v6 = try parseIpv6Addr("2001:db8::1");
        assertTrue(v6.eql(Ipv6Addr.init(0x2001, 0x0db8, 0, 0, 0, 0, 0, 1)));

        const v6_emb = try parseIpv6Addr("::ffff:127.0.0.1");
        assertTrue(v6_emb.toIpv4Mapped().?.eql(IPV4_LOCALHOST));

        const ip = try parseIpAddr("::1");
        assertTrue(ip.isIpv6() && ip.isLoopback());

        const sa4 = try parseSocketAddrV4("127.0.0.1:8080");
        assertTrue(sa4.port() == 8080 && sa4.ip().eql(IPV4_LOCALHOST));

        const sa6 = try parseSocketAddrV6("[fe80::1%3]:443");
        assertTrue(sa6.port() == 443 && sa6.scopeId() == 3);
        let sbuf: [64]u8 = undefined;
        assertTrue(std.mem.eql(u8, sa6.format(&sbuf), "[fe80::1%3]:443"));

        const sa = try parseSocketAddr("[::1]:9000");
        assertTrue(sa.isIpv6() && sa.port() == 9000);
    }

    // 4. Compact binary serde round-trips
    {
        let bin: [32]u8 = undefined;
        const n4 = try serializeIpv4Binary(Ipv4Addr.init(1, 2, 3, 4), &bin);
        assertTrue(n4 == 4);
        assertTrue((try deserializeIpv4Binary(bin[0..n4])).eql(Ipv4Addr.init(1, 2, 3, 4)));

        const n6 = try serializeIpv6Binary(IPV6_LOCALHOST, &bin);
        assertTrue(n6 == 16);
        assertTrue((try deserializeIpv6Binary(bin[0..n6])).eql(IPV6_LOCALHOST));

        const nip = try serializeIpBinary(IpAddr { V4: IPV4_LOCALHOST }, &bin);
        assertTrue(nip == 5);
        assertTrue((try deserializeIpBinary(bin[0..nip])).eql(IpAddr { V4: IPV4_LOCALHOST }));

        const sa = SocketAddr.fromV4(10, 0, 0, 5, 5432);
        const nsa = try serializeSocketBinary(sa, &bin);
        assertTrue(nsa == 7);
        assertTrue((try deserializeSocketBinary(bin[0..nsa])).eql(sa));
    }

    // 5. CIDR prefix, subnetting, host iteration, aggregation
    {
        const net = try Ipv4Net.parse("192.168.1.42/24");
        assertTrue(net.network().eql(Ipv4Addr.init(192, 168, 1, 0)));
        assertTrue(net.broadcast().eql(Ipv4Addr.init(192, 168, 1, 255)));
        assertTrue(net.contains(Ipv4Addr.init(192, 168, 1, 99)));
        assertTrue(!net.contains(Ipv4Addr.init(192, 168, 2, 1)));
        const halves = net.splitHalves().?;
        assertTrue(halves[0].canAggregateWith(halves[1]));
        assertTrue(halves[0].aggregateWith(halves[1]).?.eql(net.trunc()));

        const tiny = try Ipv4Net.parse("10.0.0.0/30");
        let hosts = tiny.hosts();
        assertTrue(hosts.remaining() == 2);
        assertTrue(hosts.next().?.eql(Ipv4Addr.init(10, 0, 0, 1)));
        assertTrue(hosts.next().?.eql(Ipv4Addr.init(10, 0, 0, 2)));
        assertTrue(hosts.next() == null);

        const net6 = try Ipv6Net.parse("2001:db8::/32");
        assertTrue(net6.contains(Ipv6Addr.init(0x2001, 0x0db8, 0x1234, 0, 0, 0, 0, 1)));
        const ipnet = try IpNet.parse("10.0.0.0/8");
        assertTrue(ipnet.contains(IpAddr.fromV4(10, 20, 30, 40)));
    }

    // 6. Registry classification, PTR formatting, arithmetic
    {
        const info4 = classifyIpv4(Ipv4Addr.init(192, 168, 0, 1));
        assertTrue(info4.scope.eql(AddressScope.Private));
        const info6 = classifyIpv6(Ipv6Addr.init(0x2001, 0x0db8, 0, 0, 0, 0, 0, 1));
        assertTrue(info6.scope.eql(AddressScope.Documentation));

        let pbuf: [96]u8 = undefined;
        assertTrue(std.mem.eql(u8, formatIpv4Ptr(Ipv4Addr.init(1, 2, 3, 4), &pbuf), "4.3.2.1.in-addr.arpa"));
        const ptr6 = formatIpv6Ptr(IPV6_LOCALHOST, &pbuf);
        assertTrue(std.mem.startsWith(u8, ptr6, "1.0.0.0."));
        assertTrue(std.mem.endsWith(u8, ptr6, ".ip6.arpa"));

        assertTrue(ipv4Next(Ipv4Addr.init(10, 0, 0, 255)).?.eql(Ipv4Addr.init(10, 0, 1, 0)));
        assertTrue(ipv4Prev(Ipv4Addr.init(10, 0, 1, 0)).?.eql(Ipv4Addr.init(10, 0, 0, 255)));
    }

    // 7. SocketAddrIter
    {
        const arr: [2]SocketAddr = [
            SocketAddr.fromV4(127, 0, 0, 1, 80),
            SocketAddr.fromV4(127, 0, 0, 1, 443),
        ];
        let it = SocketAddrIter.fromSlice(&arr);
        assertTrue(it.remaining() == 2);
        assertTrue(it.next().?.port() == 80);
        assertTrue(it.next().?.port() == 443);
        assertTrue(it.next() == null);
    }

    std.debug.print("PASS testPkgNoStdNet\n", .{});
}
