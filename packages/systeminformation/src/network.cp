// Network interfaces, default interface/gateway, traffic stats, and active connections.
// Ported from systeminformation/lib/network.js.
const std = @import("std");
const builtin = @import("builtin");
import {
    SmallStr,
    MedStr,
    readFileIntoBuf,
    readFileTrimmedBuf,
    readFileAlloc,
    listDirNamesAlloc,
    freeStringSlice,
    joinPath3Buf,
    splitWhitespace,
    trimSpaces,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
    toU16,
    toU32,
    toU64,
    parseHexU16,
    parseHexU32,
    currentTimeMillis,
} from "./util.cp";

// ============================================================================
// Public Data Structures
// ============================================================================

pub struct NetworkInterfacesData {
    pub iface: SmallStr = SmallStr.empty(),
    pub iface_name: SmallStr = SmallStr.empty(),
    pub is_default: bool = false,
    pub ip4: SmallStr = SmallStr.empty(),
    pub ip4subnet: SmallStr = SmallStr.empty(),
    pub ip6: SmallStr = SmallStr.empty(),
    pub ip6subnet: SmallStr = SmallStr.empty(),
    pub mac: SmallStr = SmallStr.empty(),
    pub internal: bool = false,
    pub virtual: bool = false,
    pub operstate: SmallStr = SmallStr.empty(),
    pub iface_type: SmallStr = SmallStr.empty(),
    pub duplex: SmallStr = SmallStr.empty(),
    pub mtu: u32 = 0,
    pub speed: i32 = -1,
    pub dhcp: bool = false,
    pub dns_suffix: SmallStr = SmallStr.empty(),
    pub ieee8021x_auth: SmallStr = SmallStr.empty(),
    pub ieee8021x_state: SmallStr = SmallStr.empty(),
    pub carrier_changes: u32 = 0,
}

pub struct NetworkStatsData {
    pub iface: SmallStr = SmallStr.empty(),
    pub operstate: SmallStr = SmallStr.empty(),
    pub rx_bytes: u64 = 0,
    pub rx_dropped: u64 = 0,
    pub rx_errors: u64 = 0,
    pub tx_bytes: u64 = 0,
    pub tx_dropped: u64 = 0,
    pub tx_errors: u64 = 0,
    pub rx_sec: f64 = 0.0,
    pub tx_sec: f64 = 0.0,
    pub ms: i64 = 0,
}

pub struct NetworkConnectionsData {
    pub protocol: SmallStr = SmallStr.empty(),
    pub local_address: SmallStr = SmallStr.empty(),
    pub local_port: u16 = 0,
    pub peer_address: SmallStr = SmallStr.empty(),
    pub peer_port: u16 = 0,
    pub state: SmallStr = SmallStr.empty(),
    pub pid: u32 = 0,
    pub process: SmallStr = SmallStr.empty(),
    pub inode: u64 = 0,
}

// ============================================================================
// IPv4 / IPv6 / TCP State Decoding Helpers
// ============================================================================

/// Decodes a Linux `/proc/net/*` little-endian 8-hex-digit IPv4 address (e.g. `0100007F` -> `127.0.0.1`).
pub fn decodeProcHexIpv4(hex: []const u8, out: []u8): []const u8 {
    if (hex.len < 8) return "";
    const v = parseHexU32(hex[0..8], 0);
    const b0: u8 = @intCast(v & 0xff);
    const b1: u8 = @intCast((v >> 8) & 0xff);
    const b2: u8 = @intCast((v >> 16) & 0xff);
    const b3: u8 = @intCast((v >> 24) & 0xff);
    return std.fmt.bufPrint(out, "{d}.{d}.{d}.{d}", .{ b0, b1, b2, b3 }) catch "";
}

/// Decodes a Linux `/proc/net/tcp6` 32-hex-digit IPv6 address into standard colon-separated hex.
pub fn decodeProcHexIpv6(hex: []const u8, out: []u8): []const u8 {
    if (hex.len < 32) return "";
    // Each 8-hex-char group is a 32-bit little-endian word
    let bytes: [16]u8 = undefined;
    let w: usize = 0;
    while (w < 4) : (w += 1) {
        const word = parseHexU32(hex[w * 8 .. (w + 1) * 8], 0);
        bytes[w * 4 + 0] = @intCast(word & 0xff);
        bytes[w * 4 + 1] = @intCast((word >> 8) & 0xff);
        bytes[w * 4 + 2] = @intCast((word >> 16) & 0xff);
        bytes[w * 4 + 3] = @intCast((word >> 24) & 0xff);
    }
    return std.fmt.bufPrint(out, "{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}:{x:0>2}{x:0>2}", .{
        bytes[0], bytes[1], bytes[2], bytes[3], bytes[4], bytes[5], bytes[6], bytes[7],
        bytes[8], bytes[9], bytes[10], bytes[11], bytes[12], bytes[13], bytes[14], bytes[15],
    }) catch "";
}

/// Maps Linux `/proc/net/tcp` hex state code (01..0B) to standard TCP state name.
pub fn decodeLinuxTcpState(state_hex: []const u8): []const u8 {
    const code = parseHexU16(state_hex, 0);
    return switch (code) {
        0x01 => "ESTABLISHED",
        0x02 => "SYN_SENT",
        0x03 => "SYN_RECV",
        0x04 => "FIN_WAIT1",
        0x05 => "FIN_WAIT2",
        0x06 => "TIME_WAIT",
        0x07 => "CLOSE",
        0x08 => "CLOSE_WAIT",
        0x09 => "LAST_ACK",
        0x0a => "LISTEN",
        0x0b => "CLOSING",
        else => "UNKNOWN",
    };
}

/// Computes an IPv4 dotted subnet mask from a CIDR prefix length (0..32).
pub fn cidrToIpv4Mask(prefix: u8, out: []u8): []const u8 {
    const p: u8 = if (prefix > 32) 32 else prefix;
    const mask: u32 = if (p == 0) 0 else (~@as(u32, 0)) << @as(u5, @intCast(32 - p));
    return std.fmt.bufPrint(out, "{d}.{d}.{d}.{d}", .{
        (mask >> 24) & 0xff,
        (mask >> 16) & 0xff,
        (mask >> 8) & 0xff,
        mask & 0xff,
    }) catch "";
}

/// Detects whether a network interface name is virtual (docker, veth, br-, lo, tun, wg, etc.).
pub fn isVirtualInterfaceName(name: []const u8): bool {
    return eqlIgnoreCase(name, "lo") or
        startsWithIgnoreCase(name, "docker") or
        startsWithIgnoreCase(name, "veth") or
        startsWithIgnoreCase(name, "br-") or
        startsWithIgnoreCase(name, "virbr") or
        startsWithIgnoreCase(name, "tun") or
        startsWithIgnoreCase(name, "tap") or
        startsWithIgnoreCase(name, "wg") or
        startsWithIgnoreCase(name, "cni") or
        startsWithIgnoreCase(name, "flannel") or
        startsWithIgnoreCase(name, "cali") or
        startsWithIgnoreCase(name, "tailscale");
}

// ============================================================================
// `/proc/net/route` Parser (default interface & default gateway)
// ============================================================================

pub struct DefaultRouteInfo {
    pub iface: SmallStr = SmallStr.empty(),
    pub gateway: SmallStr = SmallStr.empty(),
}

/// Parses Linux `/proc/net/route` to find the default route (`Destination == 00000000`).
pub fn parseProcNetRoute(text: []const u8): DefaultRouteInfo {
    let out = DefaultRouteInfo{};
    let it = std.mem.splitScalar(u8, text, '\n');
    let first = true;
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        if (first) {
            first = false;
            continue;
        }
        let toks: [8][]const u8 = undefined;
        const n = splitWhitespace(line, &toks);
        if (n < 4) continue;
        if (eqlIgnoreCase(toks[1], "00000000")) {
            out.iface.set(toks[0]);
            let gw_buf: [32]u8 = undefined;
            out.gateway.set(decodeProcHexIpv4(toks[2], &gw_buf));
            break;
        }
    }
    return out;
}

/// Returns the default network interface name (e.g. `eth0`, `ens33`).
pub fn networkInterfaceDefault(): SmallStr {
    if (comptime builtin.os.tag == .linux) {
        let buf: [8192]u8 = undefined;
        if (text := readFileIntoBuf("/proc/net/route", &buf)) {
            return parseProcNetRoute(text).iface;
        }
    }
    return SmallStr.empty();
}

/// Returns the default IPv4 gateway address (e.g. `192.168.1.1`).
pub fn networkGatewayDefault(): SmallStr {
    if (comptime builtin.os.tag == .linux) {
        let buf: [8192]u8 = undefined;
        if (text := readFileIntoBuf("/proc/net/route", &buf)) {
            return parseProcNetRoute(text).gateway;
        }
    }
    return SmallStr.empty();
}

// ============================================================================
// `/sys/class/net/*` Network Interfaces Collector
// ============================================================================

/// Collects live network interface metadata from Linux `/sys/class/net/*`.
pub fn networkInterfaces(allocator: std.mem.Allocator): ![]NetworkInterfacesData {
    let list = std.ArrayListUnmanaged(NetworkInterfacesData).empty;
    errdefer list.deinit(allocator);

    if (comptime builtin.os.tag == .linux) {
        const def_iface = networkInterfaceDefault();
        const names = listDirNamesAlloc(allocator, "/sys/class/net") catch return list.toOwnedSlice(allocator);
        defer freeStringSlice(allocator, names);

        for (ifname of names) {
            let item = NetworkInterfacesData{};
            item.iface.set(ifname);
            item.iface_name.set(ifname);
            item.is_default = !def_iface.isEmpty() and eqlIgnoreCase(ifname, def_iface.slice());
            item.internal = eqlIgnoreCase(ifname, "lo");
            item.virtual = isVirtualInterfaceName(ifname);

            if (item.internal) {
                item.ip4.set("127.0.0.1");
                item.ip4subnet.set("255.0.0.0");
                item.ip6.set("::1");
                item.iface_type.set("virtual");
            } else if (startsWithIgnoreCase(ifname, "wl") or startsWithIgnoreCase(ifname, "wifi")) {
                item.iface_type.set("wireless");
            } else if (item.virtual) {
                item.iface_type.set("virtual");
            } else {
                item.iface_type.set("wired");
            }

            let pbuf: [256]u8 = undefined;
            let vbuf: [128]u8 = undefined;

            if (p := joinPath3Buf("/sys/class/net", ifname, "address", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) item.mac.set(v);
            }
            if (p := joinPath3Buf("/sys/class/net", ifname, "operstate", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) item.operstate.set(v);
            }
            if (p := joinPath3Buf("/sys/class/net", ifname, "mtu", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) item.mtu = toU32(v, 0);
            }
            if (p := joinPath3Buf("/sys/class/net", ifname, "duplex", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) item.duplex.set(v);
            }
            if (p := joinPath3Buf("/sys/class/net", ifname, "speed", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) {
                    const sp = std.fmt.parseInt(i32, v, 10) catch -1;
                    item.speed = sp;
                }
            }
            if (p := joinPath3Buf("/sys/class/net", ifname, "carrier_changes", &pbuf)) {
                if (v := readFileTrimmedBuf(p, &vbuf)) item.carrier_changes = toU32(v, 0);
            }
            list.append(allocator, item)?;
        }
    }
    return list.toOwnedSlice(allocator);
}

// ============================================================================
// `/proc/net/dev` Parser (networkStats)
// ============================================================================

/// Parses Linux `/proc/net/dev` traffic statistics into `NetworkStatsData`.
pub fn parseProcNetDev(allocator: std.mem.Allocator, text: []const u8, filter_iface: []const u8): ![]NetworkStatsData {
    let list = std.ArrayListUnmanaged(NetworkStatsData).empty;
    errdefer list.deinit(allocator);

    const now_ms = currentTimeMillis();
    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        const colon = std.mem.indexOfScalar(u8, line, ':') orelse continue;
        const ifname = trimSpaces(line[0..colon]);
        if (ifname.len == 0 or containsIgnoreCase(ifname, "|")) continue;
        if (filter_iface.len > 0 and !eqlIgnoreCase(ifname, filter_iface)) continue;

        let toks: [16][]const u8 = undefined;
        const n = splitWhitespace(line[colon + 1 ..], &toks);
        if (n < 16) continue;

        let st = NetworkStatsData{};
        st.iface.set(ifname);
        st.operstate.set("up");
        st.rx_bytes = toU64(toks[0], 0);
        st.rx_errors = toU64(toks[2], 0);
        st.rx_dropped = toU64(toks[3], 0);
        st.tx_bytes = toU64(toks[8], 0);
        st.tx_errors = toU64(toks[10], 0);
        st.tx_dropped = toU64(toks[11], 0);
        st.ms = now_ms;
        list.append(allocator, st)?;
    }
    return list.toOwnedSlice(allocator);
}

/// Reads live network interface traffic stats from `/proc/net/dev`.
pub fn networkStats(allocator: std.mem.Allocator, iface: []const u8): ![]NetworkStatsData {
    if (comptime builtin.os.tag == .linux) {
        const text = readFileAlloc(allocator, "/proc/net/dev", 128 * 1024) catch return unsafe { allocator.alloc(NetworkStatsData, 0) };
        defer { unsafe { allocator.free(text); } }
        return parseProcNetDev(allocator, text, iface);
    }
    return unsafe { allocator.alloc(NetworkStatsData, 0) };
}

// ============================================================================
// `/proc/net/tcp`, `/proc/net/tcp6`, `/proc/net/udp`, `/proc/net/udp6` Parser
// ============================================================================

/// Parses Linux `/proc/net/{tcp,tcp6,udp,udp6}` text into `NetworkConnectionsData`.
pub fn parseProcNetSockets(
    allocator: std.mem.Allocator,
    text: []const u8,
    protocol: []const u8,
    is_ipv6: bool,
): ![]NetworkConnectionsData {
    let list = std.ArrayListUnmanaged(NetworkConnectionsData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    let first = true;
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        if (first) {
            first = false;
            if (containsIgnoreCase(line, "local_address")) continue;
        }
        let toks: [12][]const u8 = undefined;
        const n = splitWhitespace(line, &toks);
        if (n < 10) continue;

        const local_sep = std.mem.indexOfScalar(u8, toks[1], ':') orelse continue;
        const peer_sep = std.mem.indexOfScalar(u8, toks[2], ':') orelse continue;

        let conn = NetworkConnectionsData{};
        conn.protocol.set(protocol);

        let abuf: [64]u8 = undefined;
        if (is_ipv6) {
            conn.local_address.set(decodeProcHexIpv6(toks[1][0..local_sep], &abuf));
            conn.peer_address.set(decodeProcHexIpv6(toks[2][0..peer_sep], &abuf));
        } else {
            conn.local_address.set(decodeProcHexIpv4(toks[1][0..local_sep], &abuf));
            conn.peer_address.set(decodeProcHexIpv4(toks[2][0..peer_sep], &abuf));
        }
        conn.local_port = parseHexU16(toks[1][local_sep + 1 ..], 0);
        conn.peer_port = parseHexU16(toks[2][peer_sep + 1 ..], 0);
        conn.state.set(decodeLinuxTcpState(toks[3]));
        conn.inode = toU64(toks[9], 0);
        list.append(allocator, conn)?;
    }
    return list.toOwnedSlice(allocator);
}

struct ProcNetSource {
    path: []const u8,
    proto: []const u8,
    v6: bool,
}

const PROC_NET_SOURCES: []const ProcNetSource = &.{
    .{ .path = "/proc/net/tcp", .proto = "tcp", .v6 = false },
    .{ .path = "/proc/net/tcp6", .proto = "tcp6", .v6 = true },
    .{ .path = "/proc/net/udp", .proto = "udp", .v6 = false },
    .{ .path = "/proc/net/udp6", .proto = "udp6", .v6 = true },
};

/// Reads live TCP & UDP connections from `/proc/net/{tcp,tcp6,udp,udp6}` on Linux.
pub fn networkConnections(allocator: std.mem.Allocator): ![]NetworkConnectionsData {
    let all = std.ArrayListUnmanaged(NetworkConnectionsData).empty;
    errdefer all.deinit(allocator);

    if (comptime builtin.os.tag == .linux) {
        for (src of PROC_NET_SOURCES) {
            const text = readFileAlloc(allocator, src.path, 512 * 1024) catch continue;
            defer { unsafe { allocator.free(text); } }
            const sub = parseProcNetSockets(allocator, text, src.proto, src.v6)?;
            defer { unsafe { allocator.free(sub); } }
            all.appendSlice(allocator, sub)?;
        }
    }
    return all.toOwnedSlice(allocator);
}
