// Network adapter model, `OperStatus`, `IfType`, and adapter enumeration mirroring `ipconfig/src/adapter.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { IpConfigError } from "./error.cp";
import { IpAddr, parseIpv4 } from "./bindings.cp";

/// Operational status of a network adapter (`IF_OPER_STATUS`).
pub enum OperStatus {
    IfOperStatusUp = 1,
    IfOperStatusDown = 2,
    IfOperStatusTesting = 3,
    IfOperStatusUnknown = 4,
    IfOperStatusDormant = 5,
    IfOperStatusNotPresent = 6,
    IfOperStatusLowerLayerDown = 7,

    pub static fn fromCode(code: u32): !OperStatus {
        return switch (code) {
            1 => .IfOperStatusUp,
            2 => .IfOperStatusDown,
            3 => .IfOperStatusTesting,
            4 => .IfOperStatusUnknown,
            5 => .IfOperStatusDormant,
            6 => .IfOperStatusNotPresent,
            7 => .IfOperStatusLowerLayerDown,
            else => IpConfigError.UnexpectedOperStatus,
        };
    }

    pub fn isUp(): bool {
        return _ == .IfOperStatusUp;
    }
}

/// IANA interface type (`IFTYPE`).
pub enum IfType {
    Other = 1,
    EthernetCsmacd = 6,
    Iso88025Tokenring = 9,
    Ppp = 23,
    SoftwareLoopback = 24,
    Atm = 37,
    Ieee80211 = 71,
    Tunnel = 131,
    Ieee1394 = 144,
    Unsupported = 0,

    pub static fn fromCode(code: u32): IfType {
        return switch (code) {
            1 => .Other,
            6 => .EthernetCsmacd,
            9 => .Iso88025Tokenring,
            23 => .Ppp,
            24 => .SoftwareLoopback,
            37 => .Atm,
            71 => .Ieee80211,
            131 => .Tunnel,
            144 => .Ieee1394,
            else => .Unsupported,
        };
    }
}

/// Subnet prefix `(IpAddr, prefix_length)`.
pub struct IpPrefix {
    pub addr: IpAddr,
    pub prefix_len: u32,
}

/// Network adapter information mirroring `ipconfig::Adapter`.
pub struct Adapter {
    pub adapter_name_val: []u8,
    pub ip_addresses_val: std.ArrayListUnmanaged(IpAddr),
    pub prefixes_val: std.ArrayListUnmanaged(IpPrefix),
    pub gateways_val: std.ArrayListUnmanaged(IpAddr),
    pub dns_servers_val: std.ArrayListUnmanaged(IpAddr),
    pub description_val: []u8,
    pub friendly_name_val: []u8,
    pub physical_address_val: ([]u8)?,
    pub receive_link_speed_val: u64,
    pub transmit_link_speed_val: u64,
    pub oper_status_val: OperStatus,
    pub if_type_val: IfType,
    pub ipv6_if_index_val: u32,
    pub ipv4_metric_val: u32,
    pub ipv6_metric_val: u32,

    pub static fn init(
        allocator: std.mem.Allocator,
        name: []const u8,
        desc_str: []const u8,
        friendly_name: []const u8,
        oper_status: OperStatus,
        if_type: IfType,
    ): !Adapter {
        const an = try unsafe { allocator.dupe(u8, name) };
        errdefer { unsafe { allocator.free(an); } }
        const desc = try unsafe { allocator.dupe(u8, desc_str) };
        errdefer { unsafe { allocator.free(desc); } }
        const fnm = try unsafe { allocator.dupe(u8, friendly_name) };
        return .{
            .adapter_name_val = an,
            .ip_addresses_val = .empty,
            .prefixes_val = .empty,
            .gateways_val = .empty,
            .dns_servers_val = .empty,
            .description_val = desc,
            .friendly_name_val = fnm,
            .physical_address_val = null,
            .receive_link_speed_val = 0,
            .transmit_link_speed_val = 0,
            .oper_status_val = oper_status,
            .if_type_val = if_type,
            .ipv6_if_index_val = 0,
            .ipv4_metric_val = 0,
            .ipv6_metric_val = 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.adapter_name_val); }
        _.ip_addresses_val.deinit(allocator);
        _.prefixes_val.deinit(allocator);
        _.gateways_val.deinit(allocator);
        _.dns_servers_val.deinit(allocator);
        unsafe { allocator.free(_.description_val); }
        unsafe { allocator.free(_.friendly_name_val); }
        if (mac := _.physical_address_val) unsafe { allocator.free(mac); }
    }

    pub fn adapterName(): []const u8 {
        return _.adapter_name_val;
    }

    pub fn ipAddresses(): []const IpAddr {
        return _.ip_addresses_val.items;
    }

    pub fn prefixes(): []const IpPrefix {
        return _.prefixes_val.items;
    }

    pub fn gateways(): []const IpAddr {
        return _.gateways_val.items;
    }

    pub fn dnsServers(): []const IpAddr {
        return _.dns_servers_val.items;
    }

    pub fn description(): []const u8 {
        return _.description_val;
    }

    pub fn friendlyName(): []const u8 {
        return _.friendly_name_val;
    }

    pub fn physicalAddress(): ([]const u8)? {
        return _.physical_address_val;
    }

    pub fn receiveLinkSpeed(): u64 {
        return _.receive_link_speed_val;
    }

    pub fn transmitLinkSpeed(): u64 {
        return _.transmit_link_speed_val;
    }

    pub fn operStatus(): OperStatus {
        return _.oper_status_val;
    }

    pub fn ifType(): IfType {
        return _.if_type_val;
    }

    pub fn ipv6IfIndex(): u32 {
        return _.ipv6_if_index_val;
    }

    pub fn ipv4Metric(): u32 {
        return _.ipv4_metric_val;
    }

    pub fn ipv6Metric(): u32 {
        return _.ipv6_metric_val;
    }

    pub fn addIpAddress(*_, allocator: std.mem.Allocator, addr: IpAddr): !void {
        try _.ip_addresses_val.append(allocator, addr);
    }

    pub fn addPrefix(*_, allocator: std.mem.Allocator, addr: IpAddr, prefix_len: u32): !void {
        try _.prefixes_val.append(allocator, .{ .addr = addr, .prefix_len = prefix_len });
    }

    pub fn addGateway(*_, allocator: std.mem.Allocator, addr: IpAddr): !void {
        try _.gateways_val.append(allocator, addr);
    }

    pub fn addDnsServer(*_, allocator: std.mem.Allocator, addr: IpAddr): !void {
        try _.dns_servers_val.append(allocator, addr);
    }

    pub fn setPhysicalAddress(*_, allocator: std.mem.Allocator, mac: []const u8): !void {
        if (old := _.physical_address_val) unsafe { allocator.free(old); }
        _.physical_address_val = try unsafe { allocator.dupe(u8, mac) };
    }
}

/// Parse `nameserver <ip>` lines from `/etc/resolv.conf` text into IPv4 `IpAddr` entries.
pub fn parseResolvConfNameservers(allocator: std.mem.Allocator, resolv_text: []const u8): ![]IpAddr {
    let out: std.ArrayListUnmanaged(IpAddr) = .empty;
    errdefer out.deinit(allocator);

    let line_start: usize = 0;
    let i: usize = 0;
    while (i <= resolv_text.len) {
        if (i == resolv_text.len or resolv_text[i] == '\n') {
            const line = std.mem.trim(u8, resolv_text[line_start..i], " \t\r");
            if (std.mem.startsWith(u8, line, "nameserver ") or std.mem.startsWith(u8, line, "nameserver\t")) {
                const rest = std.mem.trim(u8, line[10..], " \t");
                if (ip := parseIpv4(rest)) {
                    try out.append(allocator, ip);
                }
            }
            line_start = i + 1;
        }
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Format a MAC address slice (`6` bytes) as `"aa:bb:cc:dd:ee:ff"`.
pub fn formatMacAddress(allocator: std.mem.Allocator, mac: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < mac.len) {
        if (i > 0) try out.appendByte(':');
        const hex = try std.fmt.allocPrint(allocator, "{x:0>2}", .{mac[i]});
        defer { unsafe { allocator.free(hex); } }
        try out.appendSlice(hex);
        i += 1;
    }
    return out.toOwnedSlice();
}

/// Return a default loopback adapter populated with `127.0.0.1/8` and `::1/128`.
pub fn getDefaultLoopbackAdapter(allocator: std.mem.Allocator): !Adapter {
    let lo = try Adapter.init(allocator, "lo", "Software Loopback Interface", "Loopback", .IfOperStatusUp, .SoftwareLoopback);
    errdefer lo.deinit(allocator);
    try lo.addIpAddress(allocator, IpAddr.loopbackV4());
    try lo.addIpAddress(allocator, IpAddr.loopbackV6());
    try lo.addPrefix(allocator, IpAddr.ipv4(127, 0, 0, 0), 8);
    try lo.addPrefix(allocator, IpAddr.loopbackV6(), 128);
    lo.ipv4_metric_val = 1;
    lo.ipv6_metric_val = 1;
    return lo;
}

/// Compute the 32-bit IPv4 subnet mask for a CIDR prefix length (`0..=32`).
pub fn ipv4PrefixMask(prefix_len: u32): [4]u8 {
    if (prefix_len == 0) return .{ 0, 0, 0, 0 };
    const clamped: u5 = if (prefix_len >= 32) 0 else @intCast(32 - prefix_len);
    const mask: u32 = if (prefix_len >= 32) 0xFFFF_FFFF else (@as(u32, 0xFFFF_FFFF) << clamped);
    return .{
        @intCast((mask >> 24) & 0xFF),
        @intCast((mask >> 16) & 0xFF),
        @intCast((mask >> 8) & 0xFF),
        @intCast(mask & 0xFF),
    };
}

/// Return true if `adapter` is operational (`IfOperStatusUp`) and has at least one non-loopback IP.
pub fn isActiveNonLoopback(adapter: Adapter): bool {
    if (!adapter.operStatus().isUp()) return false;
    let i: usize = 0;
    while (i < adapter.ipAddresses().len) {
        if (!adapter.ipAddresses()[i].isLoopback()) return true;
        i += 1;
    }
    return false;
}

