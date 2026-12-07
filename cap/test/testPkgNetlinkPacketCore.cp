// Tests for netlink-packet-core (crates.io/netlink-packet-core@0.9.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    NLM_F_REQUEST,
    NLM_F_ROOT,
    NLM_F_MATCH,
    NLM_F_DUMP,
    NLM_F_ACK,
    NLM_F_MULTIPART,
    NLMSG_NOOP,
    NLMSG_ERROR,
    NLMSG_DONE,
    NLMSG_OVERRUN,
    NETLINK_HEADER_LEN,
    NLA_F_NESTED,
    NLA_F_NET_BYTEORDER,
    nlmsgAlign,
    nlaAlign,
    NetlinkFlags,
    NetlinkBuffer,
    NetlinkBufferMut,
    NetlinkHeader,
    NetlinkPacketIterator,
    ErrorBuffer,
    ErrorMessage,
    DoneBuffer,
    DoneMessage,
    NlaBuffer,
    DefaultNla,
    NlasIterator,
    nlaSliceBufferLen,
    emitNlaSlice,
    NetlinkPayload,
    NetlinkMessage,
    RawInnerMessage,
    EthernetProtocol,
    ETH_P_IP,
    ETH_P_IPV6,
    ETH_P_8021Q,
    parseMac,
    parseIp,
    parseString,
    parseU16Be,
    parseU32Le,
    emitU32Le,
    parseI32Le,
    emitI32Le,
} from "netlink-packet-core";

test("netlink-packet-core: NetlinkBuffer & NetlinkHeader parse and emit (ip link show packet)", () => {
    // Real tcpdump-captured `ip link show` Netlink packet from upstream tests
    const ip_link_show: [40]u8 = [
        0x28, 0x00, 0x00, 0x00, // length = 40
        0x12, 0x00,             // message type = 18 (RTM_GETLINK)
        0x01, 0x03,             // flags = NLM_F_REQUEST | NLM_F_ROOT | NLM_F_MATCH
        0x34, 0x0e, 0xf9, 0x5a, // sequence number = 1526271540
        0x00, 0x00, 0x00, 0x00, // port id = 0
        // payload (24 bytes)
        0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x08, 0x00, 0x1d, 0x00, 0x01, 0x00, 0x00, 0x00,
    ];

    const pkt = try NetlinkBuffer.initChecked(&ip_link_show);
    expect(pkt.length() == 40);
    expect(pkt.messageType() == 18);
    expect(pkt.flags() == (NLM_F_REQUEST | NLM_F_ROOT | NLM_F_MATCH));
    expect(pkt.flagsSet().isRequest());
    expect(pkt.flagsSet().isDump());
    expect(pkt.sequenceNumber() == 1526271540);
    expect(pkt.portNumber() == 0);
    expect(pkt.payloadLength() == 24);
    expect(std.mem.eql(u8, pkt.payload(), ip_link_show[16..]));

    // Round-trip via NetlinkHeader + NetlinkBufferMut
    const hdr = NetlinkHeader.parse(pkt);
    let out: [40]u8 = undefined;
    try hdr.emit(out[0..16]);
    let mut_pkt = NetlinkBufferMut.init(&out);
    @memcpy(mut_pkt.payloadMut(), ip_link_show[16..]);
    expect(std.mem.eql(u8, &out, &ip_link_show));

    // Truncated buffer rejected
    expect(std.meta.isError(NetlinkBuffer.initChecked(ip_link_show[0..4])));
    expect(std.meta.isError(NetlinkBuffer.initChecked(ip_link_show[0..24])));
});

test("netlink-packet-core: NetlinkMessage Error, Done, Noop, Overrun, and InnerMessage", () => {
    const allocator = std.testing.allocator;

    // NLMSG_ERROR NACK (-13 = -EACCES)
    let err_msg = try ErrorMessage.initNack(allocator, -13, "hdr!");
    let nl_err = NetlinkMessage(RawInnerMessage).fromPayload(.{ .err = err_msg });
    defer nl_err.deinit(allocator);
    expect(nl_err.header.message_type == NLMSG_ERROR);
    expect(nl_err.header.length == 24);

    const err_bytes = try nl_err.toBytes(allocator);
    defer allocator.free(err_bytes);

    let decoded_err = try NetlinkMessage(RawInnerMessage).deserialize(allocator, err_bytes);
    defer decoded_err.deinit(allocator);
    expect(decoded_err.header.message_type == NLMSG_ERROR);
    switch (decoded_err.payload) {
        .err => |em| {
            expect(em.isNack());
            expect(em.rawCode() == -13);
            expect(em.absErrno() == 13);
            expect(std.mem.eql(u8, em.header, "hdr!"));
        },
        else => expect(false),
    }

    // NLMSG_DONE with extended ack
    const done_ack: [2]u8 = [ 0xAA, 0xBB ];
    let done_msg = try DoneMessage.init(allocator, 5, &done_ack);
    let nl_done = NetlinkMessage(RawInnerMessage).fromPayload(.{ .done = done_msg });
    defer nl_done.deinit(allocator);
    const done_bytes = try nl_done.toBytes(allocator);
    defer allocator.free(done_bytes);

    let decoded_done = try NetlinkMessage(RawInnerMessage).deserialize(allocator, done_bytes);
    defer decoded_done.deinit(allocator);
    switch (decoded_done.payload) {
        .done => |dm| {
            expect(dm.code == 5);
            expect(dm.extended_ack.len == 2);
            expect(dm.extended_ack[0] == 0xAA and dm.extended_ack[1] == 0xBB);
        },
        else => expect(false),
    }

    // Custom protocol InnerMessage (RTM_NEWLINK = 16)
    const inner_data: [4]u8 = [ 1, 2, 3, 4 ];
    let inner = try RawInnerMessage.init(allocator, 16, &inner_data);
    let nl_inner = NetlinkMessage(RawInnerMessage).fromPayload(.{ .inner = inner });
    defer nl_inner.deinit(allocator);
    const inner_bytes = try nl_inner.toBytes(allocator);
    defer allocator.free(inner_bytes);

    let decoded_inner = try NetlinkMessage(RawInnerMessage).deserialize(allocator, inner_bytes);
    defer decoded_inner.deinit(allocator);
    expect(decoded_inner.header.message_type == 16);
    switch (decoded_inner.payload) {
        .inner => |rm| {
            expect(rm.messageType() == 16);
            expect(std.mem.eql(u8, rm.data, &inner_data));
        },
        else => expect(false),
    }
});

test("netlink-packet-core: NLA encoding, alignment padding, and NlasIterator", () => {
    const allocator = std.testing.allocator;
    let a1 = try DefaultNla.init(allocator, 3 | NLA_F_NET_BYTEORDER, "eth0\x00");
    defer a1.deinit(allocator);
    const a2_val: [2]u8 = [ 0x10, 0x20 ];
    let a2 = try DefaultNla.init(allocator, 7 | NLA_F_NESTED, &a2_val);
    defer a2.deinit(allocator);

    const nlas: [2]DefaultNla = [ a1, a2 ];
    const total = nlaSliceBufferLen(&nlas);
    expect(total == 12 + 8);
    expect(nlaAlign(5) == 8);
    expect(nlmsgAlign(17) == 20);

    const buf = try allocator.alloc(u8, total);
    defer allocator.free(buf);
    try emitNlaSlice(&nlas, buf);

    let it = NlasIterator.init(buf);
    const first = (try it.next()).?;
    expect(first.kind() == 3);
    expect(first.networkByteOrderFlag());
    expect(!first.nestedFlag());
    const ifname = try parseString(allocator, first.value());
    defer allocator.free(ifname);
    expect(std.mem.eql(u8, ifname, "eth0"));

    const second = (try it.next()).?;
    expect(second.kind() == 7);
    expect(second.nestedFlag());
    expect(second.valueLength() == 2);
    expect((try it.next()) == null);
});

test("netlink-packet-core: EthernetProtocol & binary parsers", () => {
    const allocator = std.testing.allocator;
    const ip_proto = EthernetProtocol.fromU16(ETH_P_IP);
    expect(std.mem.eql(u8, ip_proto.name().?, "ip"));
    expect(std.mem.eql(u8, EthernetProtocol.fromU16(ETH_P_IPV6).name().?, "ipv6"));
    expect(std.mem.eql(u8, EthernetProtocol.fromU16(ETH_P_8021Q).name().?, "8021q"));
    const unknown_fmt = try EthernetProtocol.fromU16(0x1234).formatAlloc(allocator);
    defer allocator.free(unknown_fmt);
    expect(std.mem.eql(u8, unknown_fmt, "0x1234"));

    const mac_bytes: [6]u8 = [ 0x00, 0x11, 0x22, 0x33, 0x44, 0x55 ];
    const mac = try parseMac(&mac_bytes);
    expect(mac[0] == 0x00 and mac[5] == 0x55);
    const ip4_bytes: [4]u8 = [ 192, 168, 1, 1 ];
    const ip4 = try parseIp(&ip4_bytes);
    expect(ip4.isV4() and ip4.v4[0] == 192);
    const eth_bytes: [2]u8 = [ 0x08, 0x00 ];
    expect((try parseU16Be(&eth_bytes)) == ETH_P_IP);

    let scratch: [4]u8 = undefined;
    try emitI32Le(&scratch, -42);
    expect((try parseI32Le(&scratch)) == -42);
});
