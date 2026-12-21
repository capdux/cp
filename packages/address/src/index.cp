// Source: npm/address@2.0.3 (https://github.com/node-modules/address, MIT) | Upstream LOC: 333 -> CP LOC: 389 (116.8%)
const std = @import("std");
const builtin = @import("builtin");
import { exists, readFileSync } from "cap:fs";
import {
    DEFAULT_SYSFS_NET_DIR,
    MacFormat,
    collectInterfacesFromDir,
    readInterfaceMacFromDir,
} from "mac-address";

pub const DEFAULT_RESOLV_FILE: []const u8 = "/etc/resolv.conf";
pub const PROC_IF_INET6: []const u8 = "/proc/net/if_inet6";
pub const PROC_FIB_TRIE: []const u8 = "/proc/net/fib_trie";

pub enum AddressFamily { IPv4, IPv6 }

pub struct NetworkInterfaceInfo {
    pub name: []u8,
    pub address: []u8,
    pub family: AddressFamily,
    pub mac: []u8,
    pub scopeid: u32 = 0,
    pub internal: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); } unsafe { allocator.free(_.address); } unsafe { allocator.free(_.mac); }
    }
}

pub struct AddressInfo {
    pub ip: ([]u8)? = null,
    pub ipv6: ([]u8)? = null,
    pub mac: ([]u8)? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (v := _.ip) unsafe { allocator.free(v); }
        if (v := _.ipv6) unsafe { allocator.free(v); }
        if (v := _.mac) unsafe { allocator.free(v); }
    }
}

pub fn getDefaultInterfaceName(): ([]const u8)? {
    if (builtin.os.tag == .macos) return "en";
    if (builtin.os.tag == .windows) return null;
    return "eth";
}

pub fn getIfconfigCmd(): []const u8 {
    if (builtin.os.tag == .windows) return "ipconfig/all";
    return "/sbin/ifconfig";
}

pub fn isValidIpv4(s: []const u8): bool {
    let parts: usize = 0;
    let it = std.mem.splitScalar(u8, s, '.');
    while (seg := it.next()) {
        if (seg.len == 0 or seg.len > 3) return false;
        let val: u32 = 0;
        for (c of seg) {
            if (c < '0' or c > '9') return false;
            val = val * 10 + (c - '0');
        }
        if (val > 255) return false;
        parts += 1;
    }
    return parts == 4;
}

fn isValidMacToken(s: []const u8): bool {
    if (s.len != 17) return false;
    for (i of 0..17) {
        const c = s[i];
        if (i % 3 == 2) {
            if (c != ':') return false;
        } else {
            const is_hex = (c >= '0' and c <= '9') or (c >= 'a' and c <= 'f') or (c >= 'A' and c <= 'F');
            if (!is_hex) return false;
        }
    }
    return true;
}

fn isIgnoredMac(mac_str: []const u8): bool {
    return mac_str.len == 0 or
        std.mem.eql(u8, mac_str, "00:00:00:00:00:00") or
        std.mem.eql(u8, mac_str, "ff:00:00:00:00:00");
}

fn parseIfconfigStartName(line: []const u8): ([]const u8)? {
    if (line.len == 0 or line[0] == ' ' or line[0] == '\t') return null;
    // macOS: 'en0: flags=...'
    if (colon := std.mem.indexOfScalar(u8, line, ':')) {
        if (colon > 0) {
            const rest = std.mem.trimStart(u8, line[colon + 1 ..], " \t");
            if (std.mem.startsWith(u8, rest, "flags=")) return line[0..colon];
        }
    }
    // Linux: 'eth0      Link encap:Ethernet ...'
    if (sp := std.mem.indexOfScalar(u8, line, ' ')) {
        if (sp > 0 and std.mem.indexOf(u8, line[sp..], "Link encap:") != null) return line[0..sp];
    }
    return null;
}

fn extractTokenAfter(line: []const u8, marker: []const u8): ([]const u8)? {
    const pos = std.mem.indexOf(u8, line, marker) orelse return null;
    const rest = std.mem.trimStart(u8, line[pos + marker.len ..], " \t");
    let end: usize = 0;
    while (end < rest.len and rest[end] != ' ' and rest[end] != '\t' and rest[end] != '\r') end += 1;
    if (end == 0) return null;
    return rest[0..end];
}

/// Parses `ifconfig` output (macOS or Linux) to find the MAC address for `(interface_name, match_ip)`.
pub fn getMacFromIfconfig(content: []const u8, interface_name: []const u8, match_ip: []const u8): ([]const u8)? {
    let lines_it = std.mem.splitScalar(u8, content, '\n');
    let cur_match = false;
    let cur_ip: ([]const u8)? = null;
    let cur_mac: ([]const u8)? = null;

    while (raw_line := lines_it.next()) {
        const line = std.mem.trimEnd(u8, raw_line, "\r ");
        if (start_name := parseIfconfigStartName(line)) {
            if (cur_match) {
                if (ip_val := cur_ip) {
                    if (std.mem.eql(u8, ip_val, match_ip)) return cur_mac;
                }
            }
            cur_match = std.mem.startsWith(u8, start_name, interface_name);
            cur_ip = null;
            cur_mac = null;
        }
        if (!cur_match) continue;
        if (cur_mac == null) {
            if (tok := extractTokenAfter(line, "ether ")) {
                if (isValidMacToken(tok)) cur_mac = tok;
            } else if (tok := extractTokenAfter(line, "HWaddr ")) {
                if (isValidMacToken(tok)) cur_mac = tok;
            }
        }
        if (cur_ip == null) {
            if (tok := extractTokenAfter(line, "inet addr:")) {
                if (isValidIpv4(tok)) cur_ip = tok;
            } else if (tok := extractTokenAfter(line, "inet ")) {
                if (isValidIpv4(tok)) cur_ip = tok;
            }
        }
    }
    if (cur_match) {
        if (ip_val := cur_ip) {
            if (std.mem.eql(u8, ip_val, match_ip)) return cur_mac;
        }
    }
    return null;
}

/// Selects a matching address entry from `items` for `family`, optionally ignoring `127.*` loopback.
pub fn findAddressFromList(
    items: []const NetworkInterfaceInfo,
    iface_filter: ([]const u8)?,
    family: AddressFamily,
    ignore_lo: bool,
): NetworkInterfaceInfo? {
    let first_match: NetworkInterfaceInfo? = null;
    for (item of items) {
        if (filter := iface_filter) {
            if (!std.mem.eql(u8, item.name, filter)) continue;
        }
        if (item.family != family) continue;
        if (ignore_lo and (std.mem.startsWith(u8, item.address, "127.") or std.mem.eql(u8, item.address, "::1") or std.mem.eql(u8, item.address, "0000:0000:0000:0000:0000:0000:0000:0001"))) {
            continue;
        }
        if (family == AddressFamily.IPv6) {
            if (item.scopeid == 0) return item;
            if (first_match == null) first_match = item;
        } else {
            return item;
        }
    }
    return first_match;
}

/// Resolves an interface address from `items`, mirroring upstream `getInterfaceAddress(family, name)`.
pub fn getInterfaceAddressFromList(
    items: []const NetworkInterfaceInfo,
    family: AddressFamily,
    name: ([]const u8)?,
): NetworkInterfaceInfo? {
    const no_name = (name == null) or (name.?.len == 0);
    const target_name: ([]const u8)? = if (no_name) getDefaultInterfaceName() else name;
    if (base := target_name) {
        if (found := findAddressFromList(items, base, family, false)) return found;
        let buf: [64]u8 = undefined;
        for (i of 0..8) {
            const candidate = std.fmt.bufPrint(&buf, "{s}{d}", .{ base, i }) catch continue;
            if (found := findAddressFromList(items, candidate, family, false)) return found;
        }
    }
    if (no_name) {
        if (found := findAddressFromList(items, null, family, true)) return found;
    }
    return null;
}

/// Formats a 32-hex-char `/proc/net/if_inet6` address into canonical 8-group colon-separated IPv6.
pub fn formatHexIpv6(hex32: []const u8, out: *[39]u8): ([]const u8)? {
    if (hex32.len != 32) return null;
    let dst: usize = 0;
    for (g of 0..8) {
        if (g > 0) {
            out[dst] = ':';
            dst += 1;
        }
        for (k of 0..4) {
            out[dst] = hex32[g * 4 + k];
            dst += 1;
        }
    }
    return out[0..39];
}

/// Collects local network interfaces from Linux `/proc/net/fib_trie`, `/proc/net/if_inet6`, and `/sys/class/net`.
pub fn collectSystemInterfaces(allocator: std.mem.Allocator): std.ArrayList(NetworkInterfaceInfo)! {
    let list: std.ArrayList(NetworkInterfaceInfo) = .empty;
    errdefer {
        for (item of list.items) { let mut_item = item; mut_item.deinit(allocator); }
        list.deinit(allocator);
    }

    // Determine primary non-loopback interface name and MAC via `mac-address`
    let primary_name: []const u8 = "eth0";
    let primary_mac_buf: [17]u8 = undefined;
    let primary_mac: []const u8 = "";
    let sys_ifaces = collectInterfacesFromDir(allocator, DEFAULT_SYSFS_NET_DIR) catch null;
    defer {
        if (ifaces_val := sys_ifaces) {
            let mut_list = ifaces_val;
            for (it of mut_list.items) { let m = it; m.deinit(allocator); }
            mut_list.deinit(allocator);
        }
    }
    if (ifaces_val := sys_ifaces) {
        for (it of ifaces_val.items) {
            if (!it.is_loopback) {
                primary_name = it.name;
                primary_mac = it.address.formatWithBuf(MacFormat.colon_lower, &primary_mac_buf);
                break;
            }
        }
    }

    // 1. Parse local IPv4 addresses from /proc/net/fib_trie
    if (exists(PROC_FIB_TRIE)) {
        const fib = readFileSync(PROC_FIB_TRIE);
        let it = std.mem.splitScalar(u8, fib, '\n');
        let prev_ip: ([]const u8)? = null;
        while (line := it.next()) {
            const trimmed = std.mem.trim(u8, line, " \t\r");
            if (std.mem.startsWith(u8, trimmed, "|-- ")) {
                const cand = std.mem.trim(u8, trimmed[4..], " \t");
                prev_ip = if (isValidIpv4(cand)) cand else null;
            } else if (std.mem.indexOf(u8, trimmed, "/32 host LOCAL") != null) {
                if (addr_str := prev_ip) {
                    const is_lo = std.mem.startsWith(u8, addr_str, "127.");
                    const iface_nm = if (is_lo) "lo" else primary_name;
                    const mac_str = if (is_lo) "00:00:00:00:00:00" else primary_mac;
                    try list.append(allocator, NetworkInterfaceInfo{
                        name: try unsafe { allocator.dupe(u8, iface_nm) },
                        address: try unsafe { allocator.dupe(u8, addr_str) },
                        family: AddressFamily.IPv4,
                        mac: try unsafe { allocator.dupe(u8, mac_str) },
                        internal: is_lo,
                    });
                }
                prev_ip = null;
            }
        }
    }

    // 2. Parse IPv6 addresses from /proc/net/if_inet6
    if (exists(PROC_IF_INET6)) {
        const inet6 = readFileSync(PROC_IF_INET6);
        let it = std.mem.splitScalar(u8, inet6, '\n');
        while (line := it.next()) {
            const trimmed = std.mem.trim(u8, line, " \t\r");
            if (trimmed.len < 32) continue;
            let tok = std.mem.tokenizeAny(u8, trimmed, " \t");
            const hex_addr = tok.next() orelse continue;
            * = tok.next() orelse continue;
            * = tok.next() orelse continue;
            const scope_hex = tok.next() orelse continue;
            * = tok.next() orelse continue;
            const ifname = tok.next() orelse continue;
            let v6buf: [39]u8 = undefined;
            const formatted = formatHexIpv6(hex_addr, &v6buf) orelse continue;
            const scope_val = std.fmt.parseInt(u32, scope_hex, 16) catch 0;
            let mac_buf: [17]u8 = undefined;
            let mac_slice: []const u8 = "";
            if (m := readInterfaceMacFromDir(allocator, DEFAULT_SYSFS_NET_DIR, ifname)) {
                mac_slice = m.formatWithBuf(MacFormat.colon_lower, &mac_buf);
            }
            try list.append(allocator, NetworkInterfaceInfo{
                name: try unsafe { allocator.dupe(u8, ifname) },
                address: try unsafe { allocator.dupe(u8, formatted) },
                family: AddressFamily.IPv6,
                mac: try unsafe { allocator.dupe(u8, mac_slice) },
                scopeid: scope_val,
                internal: std.mem.eql(u8, ifname, "lo"),
            });
        }
    }
    return list;
}

/// Parses `/etc/resolv.conf` content into a list of IPv4 DNS server addresses.
pub fn parseDnsContent(allocator: std.mem.Allocator, content: []const u8): std.ArrayList([]u8)! {
    let servers: std.ArrayList([]u8) = .empty;
    errdefer {
        for (s of servers.items) unsafe { allocator.free(s); }
        servers.deinit(allocator);
    }
    let it = std.mem.splitScalar(u8, content, '\n');
    while (raw := it.next()) {
        const line = std.mem.trim(u8, raw, " \t\r");
        if (line.len < 11) continue;
        if (!std.ascii.startsWithIgnoreCase(line, "nameserver")) continue;
        if (line[10] != ' ' and line[10] != '\t') continue;
        const addr = std.mem.trim(u8, line[10..], " \t");
        if (isValidIpv4(addr)) {
            try servers.append(allocator, try unsafe { allocator.dupe(u8, addr) });
        }
    }
    return servers;
}

/// Reads DNS servers from `filepath` (defaults to `/etc/resolv.conf`).
pub fn dns(allocator: std.mem.Allocator, filepath: ([]const u8)?): std.ArrayList([]u8)! {
    const target = filepath orelse DEFAULT_RESOLV_FILE;
    if (!exists(target)) return std.ArrayList([]u8).empty;
    return try parseDnsContent(allocator, readFileSync(target));
}

fn freeInterfaces(allocator: std.mem.Allocator, list: *std.ArrayList(NetworkInterfaceInfo)) {
    for (item of list.items) { let m = item; m.deinit(allocator); }
    list.deinit(allocator);
}

/// Gets current machine IPv4 address for `interface_name` (or default non-loopback).
pub fn ip(allocator: std.mem.Allocator, interface_name: ([]const u8)?): (([]u8)?)! {
    let ifaces = try collectSystemInterfaces(allocator);
    defer freeInterfaces(allocator, &ifaces);
    if (found := getInterfaceAddressFromList(ifaces.items, AddressFamily.IPv4, interface_name)) return try unsafe { allocator.dupe(u8, found.address) };
    return null;
}

/// Gets current machine IPv6 address for `interface_name` (or default non-loopback).
pub fn ipv6(allocator: std.mem.Allocator, interface_name: ([]const u8)?): (([]u8)?)! {
    let ifaces = try collectSystemInterfaces(allocator);
    defer freeInterfaces(allocator, &ifaces);
    if (found := getInterfaceAddressFromList(ifaces.items, AddressFamily.IPv6, interface_name)) return try unsafe { allocator.dupe(u8, found.address) };
    return null;
}

/// Gets current machine MAC address for `interface_name` (or default non-loopback).
pub fn mac(allocator: std.mem.Allocator, interface_name: ([]const u8)?): (([]u8)?)! {
    let ifaces = try collectSystemInterfaces(allocator);
    defer freeInterfaces(allocator, &ifaces);
    if (found := getInterfaceAddressFromList(ifaces.items, AddressFamily.IPv4, interface_name)) {
        if (!isIgnoredMac(found.mac)) return try unsafe { allocator.dupe(u8, found.mac) };
    }
    if (iface := interface_name) {
        if (m := readInterfaceMacFromDir(allocator, DEFAULT_SYSFS_NET_DIR, iface)) {
            let buf: [17]u8 = undefined;
            const s = m.formatWithBuf(MacFormat.colon_lower, &buf);
            if (!isIgnoredMac(s)) return try unsafe { allocator.dupe(u8, s) };
        }
    }
    return null;
}

/// Gets IPv4, IPv6, and MAC address bundle for `interface_name` (or default).
pub fn address(allocator: std.mem.Allocator, interface_name: ([]const u8)?): AddressInfo! {
    return AddressInfo{
        ip: try ip(allocator, interface_name),
        ipv6: try ipv6(allocator, interface_name),
        mac: try mac(allocator, interface_name),
    };
}
