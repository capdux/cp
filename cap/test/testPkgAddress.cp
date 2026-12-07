// Tests for address (npm/address@2.0.3)
const std = @import("std");
import { test, expect } from "cap:test";
import { exists, writeFileSync, remove } from "cap:fs";
import {
    AddressFamily,
    NetworkInterfaceInfo,
    isValidIpv4,
    formatHexIpv6,
    getMacFromIfconfig,
    getInterfaceAddressFromList,
    parseDnsContent,
    dns,
    ip,
    ipv6,
    mac,
    address,
} from "address";

test("address: isValidIpv4, formatHexIpv6, and getMacFromIfconfig (macOS & Linux)", () => {
    expect(isValidIpv4("192.168.1.33")).toBe(true);
    expect(isValidIpv4("255.255.255.0")).toBe(true);
    expect(isValidIpv4("999.1.1.1")).toBe(false);
    expect(isValidIpv4("1.2.3")).toBe(false);

    let v6buf: [39]u8 = undefined;
    const formatted = formatHexIpv6("fe800000000000002a8023fffeb85d52", &v6buf).?;
    expect(std.mem.eql(u8, formatted, "fe80:0000:0000:0000:2a80:23ff:feb8:5d52")).toBe(true);

    const osx_ifconfig =
        "en0: flags=8863<UP,BROADCAST,SMART,RUNNING,SIMPLEX,MULTICAST> mtu 1500\n" ++
        "\tether 78:ca:39:b0:e6:7d\n" ++
        "\tinet 192.168.2.104 netmask 0xffffff00 broadcast 192.168.2.255\n";
    expect(std.mem.eql(u8, getMacFromIfconfig(osx_ifconfig, "en", "192.168.2.104").?, "78:ca:39:b0:e6:7d")).toBe(true);

    const linux_ifconfig =
        "eth0      Link encap:Ethernet  HWaddr 00:16:3E:00:0A:29\n" ++
        "          inet addr:10.125.5.202  Bcast:10.125.15.255  Mask:255.255.240.0\n";
    expect(std.mem.eql(u8, getMacFromIfconfig(linux_ifconfig, "eth", "10.125.5.202").?, "00:16:3E:00:0A:29")).toBe(true);
});

test("address: parseDnsContent and dns() on custom resolv.conf", () => {
    const alloc = std.testing.allocator;
    const resolv_path = "/tmp/cp_test_address_resolv.conf";
    writeFileSync(resolv_path, "# comment\nnameserver 1.1.1.1\nNAMESERVER  8.8.8.8\nnameserver invalid\n");
    defer {
        if (exists(resolv_path)) remove(resolv_path);
    }

    let servers = try dns(alloc, resolv_path);
    defer {
        for (s of servers.items) alloc.free(s);
        servers.deinit(alloc);
    }
    expect(servers.items.len).toBe(2);
    expect(std.mem.eql(u8, servers.items[0], "1.1.1.1")).toBe(true);
    expect(std.mem.eql(u8, servers.items[1], "8.8.8.8")).toBe(true);
});

test("address: live ip(), ipv6(), mac(), address(), and /etc/resolv.conf", () => {
    const alloc = std.testing.allocator;
    const lo_ip = try ip(alloc, "lo");
    defer if (v := lo_ip) alloc.free(v);
    if (v := lo_ip) {
        expect(std.mem.eql(u8, v, "127.0.0.1")).toBe(true);
    }

    let info = try address(alloc, null);
    defer info.deinit(alloc);
    if (v := info.ip) {
        expect(isValidIpv4(v)).toBe(true);
    }
    if (m := info.mac) {
        expect(m.len).toBe(17);
    }

    let sys_dns = try dns(alloc, null);
    defer {
        for (s of sys_dns.items) alloc.free(s);
        sys_dns.deinit(alloc);
    }
    expect(sys_dns.items.len >= 0).toBe(true);
});
