// Regression test for packages/dns-lookup (1:1 port of crates.io/dns-lookup@4.0.2)

import {
    SockType,
    Protocol,
    AddrFamily,
    IpAddr,
    NI_NUMERICHOST,
    NI_NUMERICSERV,
    LookupErrorKind,
    LookupError,
    gaiStrError,
    getHostname,
    AddrInfoHints,
    getaddrinfo,
    freeAddrInfoSlice,
    getnameinfo,
    lookupHost,
    lookupAddr,
} from "../../packages/dns-lookup/src/index.cp";

const std = @import("std");

fn expect(cond: bool): !void {
    if (!cond) return error.TestExpectationFailed;
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. SockType / Protocol / AddrFamily roundtrip
    try expect(SockType.fromCInt(SockType.Stream.toCInt()).? == SockType.Stream);
    try expect(SockType.DGram.eqlCInt(SockType.DGram.toCInt()));
    try expect(Protocol.fromCInt(Protocol.Tcp.toCInt()).? == Protocol.Tcp);
    try expect(Protocol.Udp.eqlCInt(Protocol.Udp.toCInt()));
    try expect(AddrFamily.fromCInt(AddrFamily.Inet.toCInt()).? == AddrFamily.Inet);
    try expect(AddrFamily.Inet6.eqlCInt(AddrFamily.Inet6.toCInt()));

    // 2. AddrInfoHints construction & equality
    const h1 = AddrInfoHints.init(1, AddrFamily.Inet, SockType.Stream, null);
    let h2 = AddrInfoHints.default();
    h2.flags = 1;
    h2.address = AddrFamily.Inet.toCInt();
    h2.socktype = SockType.Stream.toCInt();
    try expect(h1.eql(h2));

    // 3. getHostname returns non-empty UTF-8 hostname
    const host = try getHostname(alloc);
    defer alloc.free(host);
    try expect(host.len > 0);

    let err_slot: LookupError? = null;

    // 4. lookupHost("localhost") contains 127.0.0.1 and not 10.0.0.1
    const ips = try lookupHost(alloc, "localhost", &err_slot);
    defer alloc.free(ips);
    let found_lo = false;
    let found_ten = false;
    const lo = IpAddr.v4(127, 0, 0, 1);
    const ten = IpAddr.v4(10, 0, 0, 1);
    let i: usize = 0;
    while (i < ips.len) {
        if (ips[i].eql(lo)) found_lo = true;
        if (ips[i].eql(ten)) found_ten = true;
        i += 1;
    }
    try expect(found_lo);
    try expect(!found_ten);

    // 5. getaddrinfo with hints (localhost, "22" or "80")
    const hints = AddrInfoHints.init(null, AddrFamily.Inet, SockType.Stream, null);
    let iter = try getaddrinfo(alloc, "127.0.0.1", "80", hints, &err_slot);
    defer iter.deinit();
    const entries = try iter.collect();
    defer freeAddrInfoSlice(alloc, entries);
    try expect(entries.len >= 1);
    try expect(entries[0].ip().eql(lo));
    try expect(entries[0].port() == 80);

    // 6. getnameinfo on 127.0.0.1:22 with numeric flags and with service lookup
    const sock = lo.toSocketAddress(22);
    let ni_num = try getnameinfo(alloc, sock, NI_NUMERICHOST | NI_NUMERICSERV, &err_slot);
    defer ni_num.deinit(alloc);
    try expect(std.mem.eql(u8, ni_num.host, "127.0.0.1"));
    try expect(std.mem.eql(u8, ni_num.service, "22"));

    // 7. lookupAddr(127.0.0.1) returns a non-empty hostname (e.g. localhost)
    const rev = try lookupAddr(alloc, lo, &err_slot);
    defer alloc.free(rev);
    try expect(rev.len > 0);

    // 8. Error handling when both host and service are null
    err_slot = null;
    let got_err = false;
    if (it := getaddrinfo(alloc, null, null, null, &err_slot) catch null) {
        let mut_it = it;
        mut_it.deinit();
        got_err = false;
    } else {
        got_err = true;
    }
    try expect(got_err);
    try expect(err_slot != null);
    try expect(err_slot.?.errorKind() == LookupErrorKind.Io);
    try expect(gaiStrError(0).len > 0);
}
