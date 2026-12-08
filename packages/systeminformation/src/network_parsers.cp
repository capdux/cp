// Extended network parsers (`ip`, `ifconfig`, `ethtool`, `ss`, `netstat`, `ipconfig`),
// IPv4/IPv6 classification utilities, and MAC OUI vendor database.
// Ported from systeminformation/lib/network.js.
const std = @import("std");
import {
    SmallStr,
    MedStr,
    getValue,
    splitWhitespace,
    trimSpaces,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
    toU16,
    toU32,
    toU64,
    parseHexU32,
} from "./util.cp";
import {
    NetworkInterfacesData,
    NetworkConnectionsData,
    cidrToIpv4Mask,
    isVirtualInterfaceName,
} from "./network.cp";

// ============================================================================
// IPv4 Address Parsing & Classification
// ============================================================================

pub struct Ipv4Addr {
    pub octets: [4]u8 = std.mem.zeroes([4]u8),
    pub valid: bool = false,

    pub fn toU32(): u32 {
        return (@as(u32, _.octets[0]) << 24) |
            (@as(u32, _.octets[1]) << 16) |
            (@as(u32, _.octets[2]) << 8) |
            @as(u32, _.octets[3]);
    }

    pub fn isLoopback(): bool {
        return _.valid and _.octets[0] == 127;
    }

    pub fn isPrivate(): bool {
        if (!_.valid) return false;
        if (_.octets[0] == 10) return true;
        if (_.octets[0] == 172 and _.octets[1] >= 16 and _.octets[1] <= 31) return true;
        if (_.octets[0] == 192 and _.octets[1] == 168) return true;
        return false;
    }

    pub fn isLinkLocal(): bool {
        return _.valid and _.octets[0] == 169 and _.octets[1] == 254;
    }

    pub fn isMulticast(): bool {
        return _.valid and _.octets[0] >= 224 and _.octets[0] <= 239;
    }

    pub fn isCgnat(): bool {
        return _.valid and _.octets[0] == 100 and _.octets[1] >= 64 and _.octets[1] <= 127;
    }
}

/// Parses a dotted-quad IPv4 string (e.g. `192.168.1.10`) into `Ipv4Addr`.
pub fn parseIpv4(s: []const u8): Ipv4Addr {
    let out = Ipv4Addr{};
    const t = trimSpaces(s);
    let it = std.mem.splitScalar(u8, t, '.');
    let idx: usize = 0;
    while (part := it.next()) {
        if (idx >= 4 or part.len == 0) return Ipv4Addr{};
        const v = std.fmt.parseInt(u32, part, 10) catch return Ipv4Addr{};
        if (v > 255) return Ipv4Addr{};
        out.octets[idx] = @intCast(v);
        idx += 1;
    }
    if (idx != 4) return Ipv4Addr{};
    out.valid = true;
    return out;
}

/// Computes network address (`ip & mask`) for IPv4.
pub fn ipv4NetworkAddress(ip: Ipv4Addr, mask: Ipv4Addr): Ipv4Addr {
    if (!ip.valid or !mask.valid) return Ipv4Addr{};
    let out = Ipv4Addr{};
    out.valid = true;
    let i: usize = 0;
    while (i < 4) : (i += 1) {
        out.octets[i] = ip.octets[i] & mask.octets[i];
    }
    return out;
}

// ============================================================================
// MAC Address OUI Vendor Lookup Table
// ============================================================================

pub struct OuiEntry {
    pub prefix: []const u8,
    pub vendor: []const u8,
}

pub const MAC_OUI_VENDORS: []const OuiEntry = &.{
    .{ .prefix = "00:00:5e", .vendor = "IANA" },
    .{ .prefix = "00:05:69", .vendor = "VMware" },
    .{ .prefix = "00:0c:29", .vendor = "VMware" },
    .{ .prefix = "00:1c:14", .vendor = "VMware" },
    .{ .prefix = "00:50:56", .vendor = "VMware" },
    .{ .prefix = "00:15:5d", .vendor = "Microsoft Hyper-V" },
    .{ .prefix = "00:16:3e", .vendor = "Xen" },
    .{ .prefix = "00:1c:42", .vendor = "Parallels" },
    .{ .prefix = "08:00:27", .vendor = "Oracle VirtualBox" },
    .{ .prefix = "0a:00:27", .vendor = "Oracle VirtualBox" },
    .{ .prefix = "52:54:00", .vendor = "QEMU/KVM" },
    .{ .prefix = "02:42:ac", .vendor = "Docker" },
    .{ .prefix = "b8:27:eb", .vendor = "Raspberry Pi Foundation" },
    .{ .prefix = "dc:a6:32", .vendor = "Raspberry Pi Trading" },
    .{ .prefix = "e4:5f:01", .vendor = "Raspberry Pi Trading" },
    .{ .prefix = "28:cd:c1", .vendor = "Raspberry Pi Trading" },
    .{ .prefix = "d8:3a:dd", .vendor = "Raspberry Pi Trading" },
    .{ .prefix = "00:1b:21", .vendor = "Intel Corporate" },
    .{ .prefix = "00:1e:67", .vendor = "Intel Corporate" },
    .{ .prefix = "3c:fd:fe", .vendor = "Intel Corporate" },
    .{ .prefix = "a0:36:9f", .vendor = "Intel Corporate" },
    .{ .prefix = "f8:f2:1e", .vendor = "Intel Corporate" },
    .{ .prefix = "00:e0:4c", .vendor = "Realtek Semiconductor" },
    .{ .prefix = "52:54:4c", .vendor = "Realtek Semiconductor" },
    .{ .prefix = "00:10:18", .vendor = "Broadcom" },
    .{ .prefix = "b4:96:91", .vendor = "Intel Corporate" },
    .{ .prefix = "00:02:c9", .vendor = "Mellanox Technologies" },
    .{ .prefix = "24:8a:07", .vendor = "Mellanox Technologies" },
    .{ .prefix = "0c:42:a1", .vendor = "Mellanox Technologies" },
    .{ .prefix = "3c:22:fb", .vendor = "Apple, Inc." },
    .{ .prefix = "f0:18:98", .vendor = "Apple, Inc." },
    .{ .prefix = "a4:83:e7", .vendor = "Apple, Inc." },
    .{ .prefix = "00:14:22", .vendor = "Dell Inc." },
    .{ .prefix = "18:03:73", .vendor = "Dell Inc." },
    .{ .prefix = "00:1e:0b", .vendor = "Hewlett Packard" },
    .{ .prefix = "00:0d:b9", .vendor = "PC Engines" },
    .{ .prefix = "00:1b:63", .vendor = "Apple, Inc." },
    .{ .prefix = "74:ac:b9", .vendor = "Ubiquiti Inc." },
    .{ .prefix = "f4:92:bf", .vendor = "Ubiquiti Inc." },
    .{ .prefix = "c0:25:e9", .vendor = "TP-Link" },
};

/// Looks up a hardware vendor by the first 3 octets (OUI) of a MAC address (`xx:xx:xx:...`).
pub fn lookupMacVendor(mac: []const u8): []const u8 {
    if (mac.len < 8) return "";
    const pref = mac[0..8];
    for (entry of MAC_OUI_VENDORS) {
        if (eqlIgnoreCase(entry.prefix, pref)) return entry.vendor;
    }
    return "";
}

// ============================================================================
// `ip -o addr show` Parser (Linux)
// ============================================================================

/// Parses Linux `ip -o addr show` lines and returns populated `NetworkInterfacesData` entries.
pub fn parseIpAddrOneline(allocator: std.mem.Allocator, text: []const u8): ![]NetworkInterfacesData {
    let list = std.ArrayListUnmanaged(NetworkInterfacesData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        let toks: [12][]const u8 = undefined;
        const n = splitWhitespace(line, &toks);
        if (n < 4) continue;

        const ifname = toks[1];
        const family = toks[2];
        const addr_cidr = toks[3];

        // Find existing entry or create new
        let idx: usize? = null;
        let i: usize = 0;
        while (i < list.items.len) : (i += 1) {
            if (list.items[i].iface.eql(ifname)) {
                idx = i;
                break;
            }
        }
        let target_idx: usize = 0;
        if (found := idx) {
            target_idx = found;
        } else {
            let item = NetworkInterfacesData{};
            item.iface.set(ifname);
            item.iface_name.set(ifname);
            item.internal = eqlIgnoreCase(ifname, "lo");
            item.virtual = isVirtualInterfaceName(ifname);
            list.append(allocator, item)?;
            target_idx = list.items.len - 1;
        }

        if (eqlIgnoreCase(family, "inet")) {
            if (slash := std.mem.indexOfScalar(u8, addr_cidr, '/')) {
                list.items[target_idx].ip4.set(addr_cidr[0..slash]);
                const pfx = toU32(addr_cidr[slash + 1 ..], 24);
                let mbuf: [32]u8 = undefined;
                list.items[target_idx].ip4subnet.set(cidrToIpv4Mask(@intCast(@min(pfx, 32)), &mbuf));
            } else {
                list.items[target_idx].ip4.set(addr_cidr);
            }
        } else if (eqlIgnoreCase(family, "inet6")) {
            if (slash := std.mem.indexOfScalar(u8, addr_cidr, '/')) {
                if (list.items[target_idx].ip6.isEmpty()) {
                    list.items[target_idx].ip6.set(addr_cidr[0..slash]);
                    list.items[target_idx].ip6subnet.set(addr_cidr[slash + 1 ..]);
                }
            }
        }
    }
    return list.toOwnedSlice(allocator);
}

// ============================================================================
// `ethtool <iface>` Parser (Linux)
// ============================================================================

pub struct EthtoolInfo {
    pub speed_mbps: i32 = -1,
    pub duplex: SmallStr = SmallStr.empty(),
    pub link_detected: bool = false,
    pub auto_negotiation: bool = false,
    pub port: SmallStr = SmallStr.empty(),
}

/// Parses Linux `ethtool <iface>` output into `EthtoolInfo`.
pub fn parseEthtoolOutput(text: []const u8): EthtoolInfo {
    let info = EthtoolInfo{};
    const speed_s = getValue(text, "Speed", ':', true, false);
    if (speed_s.len > 0 and !containsIgnoreCase(speed_s, "Unknown")) {
        const sp = toU32(speed_s, 0);
        if (sp > 0) info.speed_mbps = @intCast(sp);
    }
    const duplex = getValue(text, "Duplex", ':', true, false);
    if (duplex.len > 0) info.duplex.set(duplex);
    const link = getValue(text, "Link detected", ':', true, false);
    info.link_detected = eqlIgnoreCase(link, "yes");
    const autoneg = getValue(text, "Auto-negotiation", ':', true, false);
    info.auto_negotiation = eqlIgnoreCase(autoneg, "on");
    const port = getValue(text, "Port", ':', true, false);
    if (port.len > 0) info.port.set(port);
    return info;
}

// ============================================================================
// BSD / macOS `ifconfig -a` Parser
// ============================================================================

/// Parses BSD / macOS `ifconfig -a` output into `NetworkInterfacesData`.
pub fn parseIfconfigOutput(allocator: std.mem.Allocator, text: []const u8): ![]NetworkInterfacesData {
    let list = std.ArrayListUnmanaged(NetworkInterfacesData).empty;
    errdefer list.deinit(allocator);

    let current_idx: usize? = null;
    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        if (raw.len == 0) continue;
        // New interface header starts at column 0 (non-whitespace)
        if (raw[0] != ' ' and raw[0] != '\t') {
            const colon = std.mem.indexOfScalar(u8, raw, ':') orelse continue;
            const ifname = trimSpaces(raw[0..colon]);
            let item = NetworkInterfacesData{};
            item.iface.set(ifname);
            item.iface_name.set(ifname);
            item.internal = startsWithIgnoreCase(ifname, "lo");
            item.virtual = isVirtualInterfaceName(ifname);
            if (mtu_idx := std.mem.indexOf(u8, raw, "mtu ")) {
                item.mtu = toU32(raw[mtu_idx + 4 ..], 0);
            }
            list.append(allocator, item)?;
            current_idx = list.items.len - 1;
            continue;
        }
        const idx = current_idx orelse continue;
        const line = trimSpaces(raw);
        let toks: [8][]const u8 = undefined;
        const n = splitWhitespace(line, &toks);
        if (n < 2) continue;

        if (eqlIgnoreCase(toks[0], "ether") or eqlIgnoreCase(toks[0], "lladdr")) {
            list.items[idx].mac.set(toks[1]);
        } else if (eqlIgnoreCase(toks[0], "inet")) {
            list.items[idx].ip4.set(toks[1]);
            if (n >= 4 and eqlIgnoreCase(toks[2], "netmask")) {
                if (startsWithIgnoreCase(toks[3], "0x")) {
                    const m = parseHexU32(toks[3], 0);
                    let mbuf: [32]u8 = undefined;
                    const ms = std.fmt.bufPrint(&mbuf, "{d}.{d}.{d}.{d}", .{
                        (m >> 24) & 0xff, (m >> 16) & 0xff, (m >> 8) & 0xff, m & 0xff,
                    }) catch "";
                    list.items[idx].ip4subnet.set(ms);
                } else {
                    list.items[idx].ip4subnet.set(toks[3]);
                }
            }
        } else if (eqlIgnoreCase(toks[0], "inet6")) {
            if (list.items[idx].ip6.isEmpty()) {
                const pct = std.mem.indexOfScalar(u8, toks[1], '%') orelse toks[1].len;
                list.items[idx].ip6.set(toks[1][0..pct]);
            }
        } else if (eqlIgnoreCase(toks[0], "status:")) {
            if (eqlIgnoreCase(toks[1], "active")) {
                list.items[idx].operstate.set("up");
            } else {
                list.items[idx].operstate.set("down");
            }
        }
    }
    return list.toOwnedSlice(allocator);
}

// ============================================================================
// `ss -tunap` Connection Parser (Linux)
// ============================================================================

/// Parses Linux `ss -tunap` lines into `NetworkConnectionsData`.
pub fn parseSsOutput(allocator: std.mem.Allocator, text: []const u8): ![]NetworkConnectionsData {
    let list = std.ArrayListUnmanaged(NetworkConnectionsData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    let first = true;
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        if (first) {
            first = false;
            if (startsWithIgnoreCase(line, "Netid")) continue;
        }
        let toks: [8][]const u8 = undefined;
        const n = splitWhitespace(line, &toks);
        if (n < 6) continue;

        let conn = NetworkConnectionsData{};
        conn.protocol.set(toks[0]);
        conn.state.set(toks[1]);

        if (lc := std.mem.lastIndexOfScalar(u8, toks[4], ':')) {
            conn.local_address.set(std.mem.trim(u8, toks[4][0..lc], "[]"));
            conn.local_port = toU16(toks[4][lc + 1 ..], 0);
        }
        if (pc := std.mem.lastIndexOfScalar(u8, toks[5], ':')) {
            conn.peer_address.set(std.mem.trim(u8, toks[5][0..pc], "[]"));
            conn.peer_port = toU16(toks[5][pc + 1 ..], 0);
        }
        if (n >= 7) {
            if (pid_idx := std.mem.indexOf(u8, toks[6], "pid=")) {
                conn.pid = toU32(toks[6][pid_idx + 4 ..], 0);
            }
            if (q1 := std.mem.indexOfScalar(u8, toks[6], '"')) {
                if (q2 := std.mem.indexOfScalar(u8, toks[6][q1 + 1 ..], '"')) {
                    conn.process.set(toks[6][q1 + 1 .. q1 + 1 + q2]);
                }
            }
        }
        list.append(allocator, conn)?;
    }
    return list.toOwnedSlice(allocator);
}
