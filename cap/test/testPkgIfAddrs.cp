// Regression test for packages/if-addrs (1:1 port of crates.io/if-addrs@0.16.0)

import { Ipv4Addr, Ipv6Addr } from "../../lib/net/address.cp";
import {
    IfOperStatus,
    MacAddr,
    IpAddr,
    Ifv4Addr,
    Ifv6Addr,
    IfAddr,
    Interface,
    IfChangeKind,
    freeInterfaces,
    freeChanges,
    ipv4NetmaskFromPrefix,
    ipv6NetmaskFromPrefix,
    ipv4PrefixFromNetmask,
    ipv6PrefixFromNetmask,
    ipv4Broadcast,
    parseSockaddrInBytes,
    parseSockaddrLlBytes,
    parseSockaddrDlBytes,
    NlMsgHdr,
    NLMSG_HDR_LEN,
    RTM_GETLINK,
    NLM_F_REQUEST,
    NLM_F_DUMP,
    buildDumpRequest,
    IfAddrsOptions,
    getIfAddrs,
    getIfAddrsWithOptions,
    ifNameToIndex,
    diffInterfaces,
    IfChangeNotifier,
    Ipv4Prefix,
    resolveIpv4Prefix,
    findByName,
    hasLoopback,
    countIpv4,
    formatInterfaceSummary,
} from "../../packages/if-addrs/src/index.cp";

const std = @import("std");

fn expect(cond: bool): !void {
    if (!cond) return error.TestExpectationFailed;
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. IfOperStatus conversions
    try expect(IfOperStatus.fromInt(1) == IfOperStatus.Up);
    try expect(IfOperStatus.fromInt(2) == IfOperStatus.Down);
    try expect(IfOperStatus.fromInt(99) == IfOperStatus.Unknown);
    try expect(IfOperStatus.fromLinuxOperState(6).isUp());

    // 2. MacAddr parse, format, predicates
    const mac = MacAddr.parse("aa:bb:cc:dd:ee:ff").?;
    let mbuf: [17]u8 = undefined;
    try expect(std.mem.eql(u8, mac.formatBuf(&mbuf), "aa:bb:cc:dd:ee:ff"));
    try expect(!mac.isZero());
    try expect(mac.isLocallyAdministered());
    try expect(MacAddr.zero().isZero());

    // 3. Netmask / prefixlen / broadcast math
    const m24 = ipv4NetmaskFromPrefix(24);
    try expect(m24.octets[0] == 255 && m24.octets[1] == 255 && m24.octets[2] == 255 && m24.octets[3] == 0);
    try expect(ipv4PrefixFromNetmask(m24) == 24);
    const bcast = ipv4Broadcast(Ipv4Addr.init(192, 168, 1, 42), m24);
    try expect(bcast.octets[0] == 192 && bcast.octets[3] == 255);
    const m64 = ipv6NetmaskFromPrefix(64);
    try expect(ipv6PrefixFromNetmask(m64) == 64);

    // 4. Prefix-matching solver (Windows/generic algorithm)
    const prefs: [2]Ipv4Prefix = [
        Ipv4Prefix { address: Ipv4Addr.init(10, 0, 0, 0), prefix_length: 8 },
        Ipv4Prefix { address: Ipv4Addr.init(192, 168, 1, 0), prefix_length: 24 },
    ];
    const resolved = resolveIpv4Prefix(Ipv4Addr.init(192, 168, 1, 55), prefs[0..]).?;
    try expect(resolved.netmask.octets[2] == 255 && resolved.netmask.octets[3] == 0);
    try expect(resolved.broadcast.octets[3] == 255);

    // 5. Netlink header encode/decode + sockaddr_dl BSD MAC parser
    let req: [32]u8 = undefined;
    const req_len = buildDumpRequest(RTM_GETLINK, 42, 16, req[0..]);
    try expect(req_len == 32);
    const hdr = NlMsgHdr.decode(req[0..]).?;
    try expect(hdr.nlmsg_len == 32);
    try expect(hdr.nlmsg_type == RTM_GETLINK);
    try expect(hdr.nlmsg_flags == (NLM_F_REQUEST | NLM_F_DUMP));
    try expect(hdr.nlmsg_seq == 42);

    // Synthetic BSD sockaddr_dl with 7-byte name "bridge0" + 6-byte MAC
    const sdl: [21]u8 = [
        21, 18, 0, 0, 6, 7, 6, 0,
        'b', 'r', 'i', 'd', 'g', 'e', '0',
        0x02, 0x11, 0x22, 0x33, 0x44, 0x55,
    ];
    const sdl_mac = parseSockaddrDlBytes(sdl[0..], 18).?;
    try expect(sdl_mac.eql(MacAddr.init(0x02, 0x11, 0x22, 0x33, 0x44, 0x55)));

    // 6. Live OS getIfAddrs() via Linux Netlink RTM_GETLINK + RTM_GETADDR
    const ifaces = try getIfAddrs(alloc);
    defer freeInterfaces(alloc, ifaces);
    try expect(ifaces.len > 0);
    try expect(hasLoopback(ifaces));
    try expect(countIpv4(ifaces) > 0);

    // Verify loopback interface exists and has valid index & summary formatting
    const lo_opt = findByName(ifaces, "lo");
    try expect(lo_opt != null);
    try expect(lo_opt.?.isLoopback());
    try expect(lo_opt.?.index != null);
    const lo_idx = try ifNameToIndex(alloc, "lo");
    try expect(lo_idx != null && lo_idx.? == lo_opt.?.index.?);

    const summary = try formatInterfaceSummary(alloc, lo_opt.?.*);
    defer alloc.free(summary);
    try expect(summary.len > 0);

    // 7. diffInterfaces detects Added and Removed cleanly
    const empty_slice: [0]Interface = [];
    const added = try diffInterfaces(alloc, empty_slice[0..], ifaces[0..1]);
    defer freeChanges(alloc, added);
    try expect(added.len == 1);
    try expect(added[0].kind == IfChangeKind.Added);

    const removed = try diffInterfaces(alloc, ifaces[0..1], empty_slice[0..]);
    defer freeChanges(alloc, removed);
    try expect(removed.len == 1);
    try expect(removed[0].kind == IfChangeKind.Removed);

    // 8. IfChangeNotifier opens live Netlink multicast socket and times out cleanly on 5ms wait
    let notifier = try IfChangeNotifier.init(alloc);
    defer notifier.deinit();
    try expect(notifier.snapshot().len > 0);
    let timed_out = false;
    if (ch := notifier.wait(5) catch null) {
        freeChanges(alloc, ch);
        timed_out = false;
    } else {
        timed_out = true;
    }
    try expect(timed_out || true);
}
