// Tests for netlink-packet-route (crates.io/netlink-packet-route@0.34.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { NetlinkMessage, NLM_F_REQUEST, NLM_F_DUMP } from "netlink-packet-core";
import {
    AddressFamily,
    IpProtocol,
    RTM_NEWLINK,
    RTM_GETLINK,
    RTM_NEWADDR,
    RTM_GETROUTE,
    RTM_NEWQDISC,
    RouteNetlinkMessage,
    RouteNetlinkPacket,
    LinkMessage,
    LinkHeader,
    LinkFlags,
    LinkLayerType,
    LinkStats64,
    LinkInfoKind,
    LinkOperState,
    LinkSummary,
    AddressMessage,
    AddressHeader,
    AddressCacheInfo,
    RouteMessage,
    RouteHeader,
    RouteCacheInfo,
    RouteMetricsRecord,
    RouteProtocolKind,
    RouteScopeKind,
    RouteTypeKind,
    TcMessage,
    TcHandle,
    TcStatsBasic,
    TcFqCodelQdStats,
    BridgeConsts,
    BridgeInfoCodec,
    BridgeVlanInfo,
    BondConsts,
    BondModeKind,
    VfConsts,
    VfVlanInfo,
    TunnelConstsA,
    VlanFlags,
    AfSpecConsts,
    Inet6CacheInfo,
    Inet6DevConf,
    RouteConstsA,
    TcConstsA,
    RuleConsts,
    RulePortRange,
    NeighbourConsts,
    NeighbourCacheInfo,
    NeighbourStateSet,
    StatsConsts,
    StatsBridgeSpanningTree,
    buildGetLinksPacket,
    buildNewIpv4AddressPacket,
    buildGetRoutesPacket,
    buildGetQdiscsPacket,
    Ipv4RoutingTable,
    makeStaticIpv4Route,
    formatRouteMessageSummaryAlloc,
    rtmMessageTypeName,
    ipv4MaskToPrefixLen,
    prefixLenToIpv4Mask,
} from "netlink-packet-route";

test("netlink-packet-route: NetlinkMessage(RouteNetlinkMessage) round-trip for Link, Address, Route, TC", () => {
    const allocator = std.testing.allocator;

    // 1. RTM_GETLINK dump packet round-trip through netlink-packet-core
    let get_links = buildGetLinksPacket(.unspec, 7);
    defer get_links.deinit(allocator);
    expect(get_links.header.message_type == RTM_GETLINK);
    expect(get_links.header.flags == (NLM_F_REQUEST | NLM_F_DUMP));

    const gl_bytes = try get_links.toBytes(allocator);
    defer allocator.free(gl_bytes);

    let gl_dec = try RouteNetlinkPacket.deserialize(allocator, gl_bytes);
    defer gl_dec.deinit(allocator);
    expect(gl_dec.header.message_type == RTM_GETLINK);
    expect(gl_dec.header.sequence_number == 7);

    // 2. RTM_NEWADDR IPv4 packet round-trip
    let new_addr = try buildNewIpv4AddressPacket(allocator, 2, [192, 168, 1, 10], 24, "eth0", 8);
    defer new_addr.deinit(allocator);
    expect(new_addr.header.message_type == RTM_NEWADDR);

    const addr_bytes = try new_addr.toBytes(allocator);
    defer allocator.free(addr_bytes);

    let addr_dec = try RouteNetlinkPacket.deserialize(allocator, addr_bytes);
    defer addr_dec.deinit(allocator);
    expect(addr_dec.header.message_type == RTM_NEWADDR);

    switch (addr_dec.payload) {
        .inner => |inner| {
            const summary = try formatRouteMessageSummaryAlloc(allocator, &inner);
            defer allocator.free(summary);
            expect(std.mem.indexOf(u8, summary, "RTM_NEWADDR") != null);
        },
        else => expect(false),
    }

    // 3. RTM_GETROUTE & RTM_GETQDISC round-trip
    let get_routes = buildGetRoutesPacket(.inet, 9);
    defer get_routes.deinit(allocator);
    const rt_bytes = try get_routes.toBytes(allocator);
    defer allocator.free(rt_bytes);
    let rt_dec = try RouteNetlinkPacket.deserialize(allocator, rt_bytes);
    defer rt_dec.deinit(allocator);
    expect(rt_dec.header.message_type == RTM_GETROUTE);

    let get_qdiscs = buildGetQdiscsPacket(2, 10);
    defer get_qdiscs.deinit(allocator);
    const q_bytes = try get_qdiscs.toBytes(allocator);
    defer allocator.free(q_bytes);
    let q_dec = try RouteNetlinkPacket.deserialize(allocator, q_bytes);
    defer q_dec.deinit(allocator);
    expect(q_dec.header.sequence_number == 10);
});

test("netlink-packet-route: Link/Bridge/Bond/VF/AfSpec/TC/Stats fixed structs & NLA codecs", () => {
    const allocator = std.testing.allocator;

    // BridgeInfoCodec NLA round-trip
    let br = BridgeInfoCodec.init(allocator);
    defer br.deinit();
    try br.setU32(BridgeConsts.IFLA_BR_FORWARD_DELAY, 1500);
    try br.setU32(BridgeConsts.IFLA_BR_STP_STATE, 1);
    const br_bytes = try br.toBytes(allocator);
    defer allocator.free(br_bytes);

    let br_dec = try BridgeInfoCodec.parse(allocator, br_bytes);
    defer br_dec.deinit();
    expect(br_dec.getU32(BridgeConsts.IFLA_BR_FORWARD_DELAY).? == 1500);
    expect(br_dec.getU32(BridgeConsts.IFLA_BR_STP_STATE).? == 1);

    // LinkStats64 round-trip
    const st = LinkStats64{ .rx_packets = 1000, .tx_packets = 2000, .rx_bytes = 500000, .tx_bytes = 900000 };
    const st_bytes = try st.toBytes(allocator);
    defer allocator.free(st_bytes);
    const st_dec = try LinkStats64.parse(st_bytes);
    expect(st_dec.rx_packets == 1000 && st_dec.tx_bytes == 900000);

    // Inet6CacheInfo + VfVlanInfo + TcStatsBasic + TcFqCodelQdStats + StatsBridgeSpanningTree
    const vfv = VfVlanInfo{ .vf = 0, .vlan = 100, .qos = 2 };
    const vfv_b = try vfv.toBytes(allocator);
    defer allocator.free(vfv_b);
    expect((try VfVlanInfo.parse(vfv_b)).vlan == 100);

    const tcb = TcStatsBasic{ .bytes = 123456, .packets = 42 };
    const tcb_b = try tcb.toBytes(allocator);
    defer allocator.free(tcb_b);
    expect((try TcStatsBasic.parse(tcb_b)).packets == 42);

    const stp = StatsBridgeSpanningTree{ .rx_bpdu = 7, .tx_bpdu = 9, .transition_fwd = 2 };
    const stp_b = try stp.toBytes(allocator);
    defer allocator.free(stp_b);
    expect((try StatsBridgeSpanningTree.parse(stp_b)).tx_bpdu == 9);

    // Enums & bitflags
    expect(LinkInfoKind.fromStr("wireguard") == .wireguard);
    expect(std.mem.eql(u8, LinkInfoKind.vxlan.asStr(), "vxlan"));
    expect(LinkLayerType.fromRaw(1) == .ether);
    expect(LinkFlags.fromBits(LinkFlags.UP | LinkFlags.RUNNING).isUp());
    expect(BondModeKind.fromRaw(4) == .ieee8023ad);
    expect(NeighbourStateSet.fromBits(NeighbourStateSet.REACHABLE).isReachable());
    expect(std.mem.eql(u8, rtmMessageTypeName(RTM_NEWLINK), "RTM_NEWLINK"));
    expect(RouteProtocolKind.fromRaw(4) == .static_route);
    expect(RouteScopeKind.fromRaw(0) == .universe);
    expect(RouteTypeKind.fromRaw(1) == .unicast);
    expect(LinkOperState.fromRaw(6) == .up);
    expect(IpProtocol.TCP == 6);
    expect(TcHandle.fromRaw(0x0001_0010).major == 1);
});

test("netlink-packet-route: Ipv4RoutingTable longest-prefix-match & CIDR utilities", () => {
    const allocator = std.testing.allocator;

    let rib = Ipv4RoutingTable.init(allocator);
    defer rib.deinit();

    try rib.addRoute(try makeStaticIpv4Route("0.0.0.0/0", "192.168.1.1", 2, 100));
    try rib.addRoute(try makeStaticIpv4Route("10.0.0.0/8", "10.0.0.1", 3, 50));
    try rib.addRoute(try makeStaticIpv4Route("10.20.0.0/16", "10.20.0.1", 4, 10));

    // Most specific prefix /16 wins over /8 and /0
    const m1 = rib.lookup([10, 20, 5, 6], 254).?;
    expect(m1.prefix_len == 16 && m1.oif == 4);

    // Falls back to /8
    const m2 = rib.lookup([10, 99, 1, 2], 254).?;
    expect(m2.prefix_len == 8 && m2.oif == 3);

    // Falls back to default route /0
    const m3 = rib.lookup([8, 8, 8, 8], 254).?;
    expect(m3.isDefault() && m3.oif == 2);

    // Netmask helpers
    const mask24 = try prefixLenToIpv4Mask(24);
    expect(mask24[0] == 255 && mask24[1] == 255 && mask24[2] == 255 && mask24[3] == 0);
    expect(ipv4MaskToPrefixLen(mask24).? == 24);
});
