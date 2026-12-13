const std = @import("std");
import * as ipc from "../../packages/ipconfig/src/index.cp";

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Adapter enumeration & loopback inspection
    const adapters = try ipc.getAdapters(allocator);
    defer ipc.freeAdapters(allocator, adapters);
    if (adapters.len < 1) return error.ExpectedLoopback;
    if (!adapters[0].operStatus().isUp()) return error.ExpectedUp;
    if (adapters[0].ifType() != .SoftwareLoopback) return error.ExpectedLoopbackType;
    if (adapters[0].ipAddresses().len != 2) return error.ExpectedTwoLoopbackIps;
    if (!adapters[0].ipAddresses()[0].isLoopback()) return error.ExpectedLoopbackIp;

    // 2. SockAddr raw parsing (AF_INET)
    let raw_v4: [16]u8 = std.mem.zeroes([16]u8);
    raw_v4[0] = 2;
    raw_v4[4] = 192;
    raw_v4[5] = 168;
    raw_v4[6] = 1;
    raw_v4[7] = 10;
    const parsed_v4 = ipc.parseSockAddrBytes(&raw_v4).?;
    if (!parsed_v4.eql(ipc.IpAddr.ipv4(192, 168, 1, 10))) return error.WrongSockAddrV4;

    // 3. Computer DNS search list & resolv.conf parsing
    const sl = try ipc.parseWindowsSearchList(allocator, "corp.local, example.com");
    defer {
        let idx: usize = 0;
        while (idx < sl.len) {
            allocator.free(sl[idx]);
            idx += 1;
        }
        allocator.free(sl);
    }
    if (sl.len != 2 or !std.mem.eql(u8, sl[1], "example.com")) return error.WrongSearchList;

    const resolv = "domain lan\nsearch a.local b.local\nnameserver 1.1.1.1\nnameserver 8.8.8.8\n";
    let comp = try ipc.parseResolvConfComputer(allocator, resolv);
    defer comp.deinit(allocator);
    if (!std.mem.eql(u8, comp.domain.?, "lan")) return error.WrongDomain;
    if (comp.search_list.len != 2) return error.WrongResolvSearch;

    const dns = try ipc.parseResolvConfNameservers(allocator, resolv);
    defer allocator.free(dns);
    if (dns.len != 2 or !dns[0].eql(ipc.IpAddr.ipv4(1, 1, 1, 1))) return error.WrongDns;

    // 4. OperStatus / IfType / MAC formatting
    if ((try ipc.OperStatus.fromCode(1)) != .IfOperStatusUp) return error.WrongOperStatus;
    try std.testing.expectError(ipc.IpConfigError.UnexpectedOperStatus, ipc.OperStatus.fromCode(99));
    let mac_bytes: [6]u8 = std.mem.zeroes([6]u8);
    mac_bytes[0] = 0xaa;
    mac_bytes[1] = 0xbb;
    mac_bytes[2] = 0xcc;
    mac_bytes[3] = 0x01;
    mac_bytes[4] = 0x02;
    mac_bytes[5] = 0x03;
    const mac_str = try ipc.formatMacAddress(allocator, &mac_bytes);
    defer allocator.free(mac_str);
    if (!std.mem.eql(u8, mac_str, "aa:bb:cc:01:02:03")) return error.WrongMac;

    std.debug.print("testPkgIpconfig: PASS\n", .{});
}
