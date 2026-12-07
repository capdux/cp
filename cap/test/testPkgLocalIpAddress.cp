// cap/test/testPkgLocalIpAddress.cp — Tests for local-ip-address package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Ipv4Addr,
    Ipv6Addr,
    IpAddr,
    NetIfa,
    local_ip,
    local_ipv6,
    list_afinet_netifas,
    parseProcNetIfInet6,
    parseProcNetRoute,
    selectLocalIpv4,
    selectLocalIpv6,
    procfsReadIpv6Interfaces,
    procfsDefaultRouteIface,
} from "local-ip-address";

test("local-ip-address: Ipv4Addr, Ipv6Addr, IpAddr parsing, formatting, and classification", () => {
    const alloc = std.testing.allocator;

    const v4 = Ipv4Addr.parse("192.168.1.42") orelse unreachable;
    expect(v4.isPrivate()).toBe(true);
    expect(v4.isLoopback()).toBe(false);
    const v4_str = v4.format(alloc) catch unreachable;
    defer alloc.free(v4_str);
    expect(v4_str).toBe("192.168.1.42");

    const lo4 = Ipv4Addr.new(127, 0, 0, 1);
    expect(lo4.isLoopback()).toBe(true);
    expect(Ipv4Addr.parse("999.0.0.1") == null).toBe(true);

    const lo6 = Ipv6Addr.parseHex32("00000000000000000000000000000001") orelse unreachable;
    expect(lo6.isLoopback()).toBe(true);
    const lo6_str = lo6.format(alloc) catch unreachable;
    defer alloc.free(lo6_str);
    expect(lo6_str).toBe("::1");

    const ll6 = Ipv6Addr.parseHex32("fe800000000000002a8023fffeb85d52") orelse unreachable;
    expect(ll6.isUnicastLinkLocal()).toBe(true);
    const ll6_str = ll6.format(alloc) catch unreachable;
    defer alloc.free(ll6_str);
    expect(ll6_str).toBe("fe80::2a80:23ff:feb8:5d52");

    const ip_a = IpAddr { .V4 = v4 };
    const ip_b = IpAddr { .V6 = lo6 };
    expect(ip_a.isIpv4()).toBe(true);
    expect(ip_b.isIpv6()).toBe(true);
    expect(ip_a.eql(ip_b)).toBe(false);
});

test("local-ip-address: procfs parsers (/proc/net/if_inet6 and /proc/net/route)", () => {
    const alloc = std.testing.allocator;
    const sample_inet6 =
        "fe800000000000002a8023fffeb85d52 02 40 20 80   ens4f0\n"
        ++ "00000000000000000000000000000001 01 80 10 80       lo\n"
        ++ "fd000000000000002a8023fffeb85d52 02 40 00 00   ens4f0\n";

    let list6 = parseProcNetIfInet6(alloc, sample_inet6) catch unreachable;
    defer list6.deinit(alloc);
    expect(list6.len() == 3).toBe(true);
    expect(list6.items[0].name).toBe("ens4f0");
    expect(list6.items[1].is_loopback).toBe(true);
    expect(list6.items[2].scope == 0).toBe(true);

    const chosen6 = selectLocalIpv6(list6.items, "ens4f0") orelse unreachable;
    expect(chosen6.isIpv6()).toBe(true);
    expect(!chosen6.isLoopback()).toBe(true);

    const sample_route =
        "Iface\tDestination\tGateway\tFlags\tRefCnt\tUse\tMetric\tMask\tMTU\tWindow\tIRTT\n"
        ++ "ens4f0\t00000000\t0101A8C0\t0003\t0\t0\t100\t00000000\t0\t0\t0\n"
        ++ "ens4f0\t0001A8C0\t00000000\t0001\t0\t0\t100\t00FFFFFF\t0\t0\t0\n";

    let rt = parseProcNetRoute(alloc, sample_route) catch unreachable;
    defer rt.deinit(alloc);
    expect(rt.items.len == 2).toBe(true);
    expect(rt.items[0].isDefaultRoute()).toBe(true);
    expect(rt.items[0].gateway.eql(Ipv4Addr.new(192, 168, 1, 1))).toBe(true);
    expect(rt.items[1].isDefaultRoute()).toBe(false);
});

test("local-ip-address: live Linux RTNETLINK + procfs system queries", () => {
    const alloc = std.testing.allocator;

    // Enumerate real host network interfaces via Netlink
    let ifas = list_afinet_netifas(alloc) catch unreachable;
    defer ifas.deinit(alloc);
    expect(ifas.len() > 0).toBe(true);

    let saw_loopback = false;
    for (ifa of ifas.items) {
        if (ifa.is_loopback || ifa.addr.isLoopback()) {
            saw_loopback = true;
        }
    }
    expect(saw_loopback).toBe(true);

    // Query live local IPv4 address
    const my_ip = local_ip() catch unreachable;
    expect(my_ip.isIpv4()).toBe(true);
    expect(!my_ip.isUnspecified()).toBe(true);

    // Query live local IPv6 address (or verify procfs IPv6 reader works)
    if (my_v6 := local_ipv6() catch null) {
        expect(my_v6.isIpv6()).toBe(true);
    }

    let proc6 = procfsReadIpv6Interfaces(alloc) catch unreachable;
    defer proc6.deinit(alloc);
    expect(proc6.len() > 0).toBe(true);

    if (def_if := procfsDefaultRouteIface(alloc) catch null) {
        defer alloc.free(def_if);
        expect(def_if.len > 0).toBe(true);
    }
});
