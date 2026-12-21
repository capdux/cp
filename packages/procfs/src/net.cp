// /proc/net/* parsers and live readers (tcp, tcp6, udp, udp6, unix, dev, arp, route, snmp, snmp6, wireless).
// Port of crates.io/procfs@0.18.0 src/net.rs & procfs_core::net.

const std = @import("std");
import { bytesEq, findByteInBytes } from "cap:bin";
import {
    ProcError, readProcFile, trimAscii, parseDecU64, parseDecI64, parseDecU32,
    parseHexU32, parseHexU16, parseHexU8, parseFloat32, nextToken, nextLine, isLittleEndian,
} from "./error.cp";

pub struct IpAddrV4 {
    octets: [4]u8,

    pub static fn fromProcHex(hex: []const u8, little_endian: bool): !IpAddrV4 {
        if (hex.len != 8) return ProcError.ParseError;
        const v = try parseHexU32(hex);
        if (little_endian) {
            return IpAddrV4 { octets: [ @as(u8, @intCast(v & 0xFF)), @as(u8, @intCast((v >> 8) & 0xFF)), @as(u8, @intCast((v >> 16) & 0xFF)), @as(u8, @intCast((v >> 24) & 0xFF)) ] };
        }
        return IpAddrV4 { octets: [ @as(u8, @intCast((v >> 24) & 0xFF)), @as(u8, @intCast((v >> 16) & 0xFF)), @as(u8, @intCast((v >> 8) & 0xFF)), @as(u8, @intCast(v & 0xFF)) ] };
    }

    pub fn formatTo(alloc: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(alloc, "{d}.{d}.{d}.{d}", .{ _.octets[0], _.octets[1], _.octets[2], _.octets[3] });
    }

    pub fn eql(other: IpAddrV4): bool {
        return _.octets[0] == other.octets[0] && _.octets[1] == other.octets[1] && _.octets[2] == other.octets[2] && _.octets[3] == other.octets[3];
    }
}

pub struct IpAddrV6 {
    octets: [16]u8,

    pub static fn fromProcHex(hex: []const u8, little_endian: bool): !IpAddrV6 {
        if (hex.len != 32) return ProcError.ParseError;
        let out: [16]u8 = undefined;
        let w: usize = 0;
        while (w < 4) : (w += 1) {
            const word = try parseHexU32(hex[w * 8 .. (w + 1) * 8]);
            const base = w * 4;
            if (little_endian) {
                out[base] = @as(u8, @intCast(word & 0xFF));
                out[base + 1] = @as(u8, @intCast((word >> 8) & 0xFF));
                out[base + 2] = @as(u8, @intCast((word >> 16) & 0xFF));
                out[base + 3] = @as(u8, @intCast((word >> 24) & 0xFF));
            } else {
                out[base] = @as(u8, @intCast((word >> 24) & 0xFF));
                out[base + 1] = @as(u8, @intCast((word >> 16) & 0xFF));
                out[base + 2] = @as(u8, @intCast((word >> 8) & 0xFF));
                out[base + 3] = @as(u8, @intCast(word & 0xFF));
            }
        }
        return IpAddrV6 { octets: out };
    }

    pub fn isLoopback(): bool {
        let i: usize = 0;
        while (i < 15) : (i += 1) { if (_.octets[i] != 0) return false; }
        return _.octets[15] == 1;
    }

    pub fn isUnspecified(): bool {
        let i: usize = 0;
        while (i < 16) : (i += 1) { if (_.octets[i] != 0) return false; }
        return true;
    }
}

pub union(enum) IpAddr { V4: IpAddrV4, V6: IpAddrV6 }

pub struct SocketAddr {
    ip: IpAddr,
    port: u16,

    pub static fn parseProcHex(token: []const u8, little_endian: bool): !SocketAddr {
        const colon = findByteInBytes(token, ':', 0) ?? return ProcError.ParseError;
        const ip_hex = token[0..colon];
        const port = try parseHexU16(token[colon + 1 .. token.len]);
        if (ip_hex.len == 8) return SocketAddr { ip: IpAddr { .V4 = try IpAddrV4.fromProcHex(ip_hex, little_endian) }, port: port };
        if (ip_hex.len == 32) return SocketAddr { ip: IpAddr { .V6 = try IpAddrV6.fromProcHex(ip_hex, little_endian) }, port: port };
        return ProcError.ParseError;
    }
}

pub enum TcpState {
    Established = 1, SynSent = 2, SynRecv = 3, FinWait1 = 4, FinWait2 = 5, TimeWait = 6,
    Close = 7, CloseWait = 8, LastAck = 9, Listen = 10, Closing = 11, NewSynRecv = 12,

    pub static fn fromU8(v: u8): TcpState? {
        return switch (v) {
            1 => .Established, 2 => .SynSent, 3 => .SynRecv, 4 => .FinWait1, 5 => .FinWait2, 6 => .TimeWait,
            7 => .Close, 8 => .CloseWait, 9 => .LastAck, 10 => .Listen, 11 => .Closing, 12 => .NewSynRecv,
            else => null,
        };
    }
    pub fn toU8(): u8 { return @intFromEnum(_); }
}

pub enum UdpState {
    Established = 1, Close = 7,
    pub static fn fromU8(v: u8): UdpState? { return switch (v) { 1 => .Established, 7 => .Close, else => null }; }
    pub fn toU8(): u8 { return @intFromEnum(_); }
}

pub struct TcpNetEntry {
    local_address: SocketAddr, remote_address: SocketAddr, state: TcpState,
    tx_queue: u32, rx_queue: u32, uid: u32, inode: u64,
}

pub struct UdpNetEntry {
    local_address: SocketAddr, remote_address: SocketAddr, state: UdpState,
    tx_queue: u32, rx_queue: u32, uid: u32, inode: u64,
}

struct InetRow { local: SocketAddr, remote: SocketAddr, state_u8: u8, tx_q: u32, rx_q: u32, uid: u32, inode: u64 }

fn parseInetRow(trimmed: []const u8, little_endian: bool): !InetRow? {
    let tc: usize = 0;
    * = nextToken(trimmed, &tc) ?? return null;
    const local_t = nextToken(trimmed, &tc) ?? return null;
    const remote_t = nextToken(trimmed, &tc) ?? return null;
    const st_t = nextToken(trimmed, &tc) ?? return null;
    const q_t = nextToken(trimmed, &tc) ?? return null;
    * = nextToken(trimmed, &tc) ?? return null;
    * = nextToken(trimmed, &tc) ?? return null;
    const uid_t = nextToken(trimmed, &tc) ?? return null;
    * = nextToken(trimmed, &tc) ?? return null;
    const ino_t = nextToken(trimmed, &tc) ?? return null;
    const qc = findByteInBytes(q_t, ':', 0) ?? return ProcError.ParseError;
    return InetRow {
        local: try SocketAddr.parseProcHex(local_t, little_endian),
        remote: try SocketAddr.parseProcHex(remote_t, little_endian),
        state_u8: try parseHexU8(st_t),
        tx_q: try parseHexU32(q_t[0..qc]),
        rx_q: try parseHexU32(q_t[qc + 1 .. q_t.len]),
        uid: try parseDecU32(uid_t),
        inode: try parseDecU64(ino_t),
    };
}

pub fn parseTcpTable(alloc: std.mem.Allocator, content: []const u8, little_endian: bool): ![]TcpNetEntry {
    let list: std.ArrayList(TcpNetEntry) = .empty;
    errdefer list.deinit(alloc);
    let lc: usize = 0;
    * = nextLine(content, &lc);
    while (line := nextLine(content, &lc)) {
        const trimmed = trimAscii(line);
        if (trimmed.len == 0) continue;
        const row = (try parseInetRow(trimmed, little_endian)) ?? continue;
        const state = TcpState.fromU8(row.state_u8) ?? return ProcError.ParseError;
        try list.append(alloc, TcpNetEntry {
            local_address: row.local, remote_address: row.remote, state: state,
            tx_queue: row.tx_q, rx_queue: row.rx_q, uid: row.uid, inode: row.inode,
        });
    }
    return try list.toOwnedSlice(alloc);
}

pub fn parseUdpTable(alloc: std.mem.Allocator, content: []const u8, little_endian: bool): ![]UdpNetEntry {
    let list: std.ArrayList(UdpNetEntry) = .empty;
    errdefer list.deinit(alloc);
    let lc: usize = 0;
    * = nextLine(content, &lc);
    while (line := nextLine(content, &lc)) {
        const trimmed = trimAscii(line);
        if (trimmed.len == 0) continue;
        const row = (try parseInetRow(trimmed, little_endian)) ?? continue;
        const state = UdpState.fromU8(row.state_u8) ?? .Close;
        try list.append(alloc, UdpNetEntry {
            local_address: row.local, remote_address: row.remote, state: state,
            tx_queue: row.tx_q, rx_queue: row.rx_q, uid: row.uid, inode: row.inode,
        });
    }
    return try list.toOwnedSlice(alloc);
}

pub fn netTcp(alloc: std.mem.Allocator): ![]TcpNetEntry {
    const raw = try readProcFile(alloc, "/proc/net/tcp", 4 * 1024 * 1024);
    defer { unsafe { alloc.free(raw); } }
    return try parseTcpTable(alloc, raw, isLittleEndian());
}
pub fn netTcp6(alloc: std.mem.Allocator): ![]TcpNetEntry {
    const raw = try readProcFile(alloc, "/proc/net/tcp6", 4 * 1024 * 1024);
    defer { unsafe { alloc.free(raw); } }
    return try parseTcpTable(alloc, raw, isLittleEndian());
}
pub fn netUdp(alloc: std.mem.Allocator): ![]UdpNetEntry {
    const raw = try readProcFile(alloc, "/proc/net/udp", 4 * 1024 * 1024);
    defer { unsafe { alloc.free(raw); } }
    return try parseUdpTable(alloc, raw, isLittleEndian());
}
pub fn netUdp6(alloc: std.mem.Allocator): ![]UdpNetEntry {
    const raw = try readProcFile(alloc, "/proc/net/udp6", 4 * 1024 * 1024);
    defer { unsafe { alloc.free(raw); } }
    return try parseUdpTable(alloc, raw, isLittleEndian());
}

pub struct UnixNetEntry {
    ref_count: u32, protocol: u32, flags: u32, socket_type: u16, state: u8, inode: u64, path: ([]u8)?,
    pub fn deinit(alloc: std.mem.Allocator) { if (p := _.path) unsafe { alloc.free(p); } }
}

pub fn parseUnixTable(alloc: std.mem.Allocator, content: []const u8): ![]UnixNetEntry {
    let list: std.ArrayList(UnixNetEntry) = .empty;
    errdefer { for (e of list.items) e.deinit(alloc); list.deinit(alloc); }
    let lc: usize = 0;
    * = nextLine(content, &lc);
    while (line := nextLine(content, &lc)) {
        const trimmed = trimAscii(line);
        if (trimmed.len == 0) continue;
        let tc: usize = 0;
        * = nextToken(trimmed, &tc) ?? continue;
        const ref_t = nextToken(trimmed, &tc) ?? continue;
        const proto_t = nextToken(trimmed, &tc) ?? continue;
        const flags_t = nextToken(trimmed, &tc) ?? continue;
        const type_t = nextToken(trimmed, &tc) ?? continue;
        const state_t = nextToken(trimmed, &tc) ?? continue;
        const ino_t = nextToken(trimmed, &tc) ?? continue;
        const rest = trimAscii(trimmed[tc..trimmed.len]);
        let path_owned: ([]u8)? = if (rest.len > 0) try unsafe { alloc.dupe(u8, rest) } else null;
        errdefer if (p := path_owned) unsafe { alloc.free(p); }
        try list.append(alloc, UnixNetEntry {
            ref_count: try parseHexU32(ref_t), protocol: try parseHexU32(proto_t), flags: try parseHexU32(flags_t),
            socket_type: try parseHexU16(type_t), state: try parseHexU8(state_t), inode: try parseDecU64(ino_t), path: path_owned,
        });
    }
    return try list.toOwnedSlice(alloc);
}

pub fn netUnix(alloc: std.mem.Allocator): ![]UnixNetEntry {
    const raw = try readProcFile(alloc, "/proc/net/unix", 4 * 1024 * 1024);
    defer { unsafe { alloc.free(raw); } }
    return try parseUnixTable(alloc, raw);
}

pub struct DeviceStatus {
    name: []u8,
    recv_bytes: u64, recv_packets: u64, recv_errs: u64, recv_drop: u64,
    recv_fifo: u64, recv_frame: u64, recv_compressed: u64, recv_multicast: u64,
    sent_bytes: u64, sent_packets: u64, sent_errs: u64, sent_drop: u64,
    sent_fifo: u64, sent_colls: u64, sent_carrier: u64, sent_compressed: u64,
    pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.name); } }
}

pub fn parseDevStatus(alloc: std.mem.Allocator, content: []const u8): ![]DeviceStatus {
    let list: std.ArrayList(DeviceStatus) = .empty;
    errdefer { for (e of list.items) e.deinit(alloc); list.deinit(alloc); }
    let lc: usize = 0;
    * = nextLine(content, &lc);
    * = nextLine(content, &lc);
    while (line := nextLine(content, &lc)) {
        const colon = findByteInBytes(line, ':', 0) ?? continue;
        const iface_name = trimAscii(line[0..colon]);
        if (iface_name.len == 0) continue;
        const rest = line[colon + 1 .. line.len];
        let c: usize = 0;
        let vals: [16]u64 = undefined;
        let i: usize = 0;
        while (i < 16) : (i += 1) { vals[i] = try parseDecU64(nextToken(rest, &c) ?? return ProcError.ParseError); }
        try list.append(alloc, DeviceStatus {
            name: try unsafe { alloc.dupe(u8, iface_name) },
            recv_bytes: vals[0], recv_packets: vals[1], recv_errs: vals[2], recv_drop: vals[3],
            recv_fifo: vals[4], recv_frame: vals[5], recv_compressed: vals[6], recv_multicast: vals[7],
            sent_bytes: vals[8], sent_packets: vals[9], sent_errs: vals[10], sent_drop: vals[11],
            sent_fifo: vals[12], sent_colls: vals[13], sent_carrier: vals[14], sent_compressed: vals[15],
        });
    }
    return try list.toOwnedSlice(alloc);
}

pub fn netDevStatus(alloc: std.mem.Allocator): ![]DeviceStatus {
    const raw = try readProcFile(alloc, "/proc/net/dev", 1024 * 1024);
    defer { unsafe { alloc.free(raw); } }
    return try parseDevStatus(alloc, raw);
}

pub struct ARPEntry {
    ip_address: []u8, hw_type: u32, flags: u32, hw_address: []u8, mask: []u8, device: []u8,
    pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.ip_address); } unsafe { alloc.free(_.hw_address); } unsafe { alloc.free(_.mask); } unsafe { alloc.free(_.device); } }
}

pub fn parseArpTable(alloc: std.mem.Allocator, content: []const u8): ![]ARPEntry {
    let list: std.ArrayList(ARPEntry) = .empty;
    errdefer { for (e of list.items) e.deinit(alloc); list.deinit(alloc); }
    let lc: usize = 0;
    * = nextLine(content, &lc);
    while (line := nextLine(content, &lc)) {
        const trimmed = trimAscii(line);
        if (trimmed.len == 0) continue;
        let c: usize = 0;
        const ip = nextToken(trimmed, &c) ?? continue;
        const hw_t = nextToken(trimmed, &c) ?? continue;
        const flg = nextToken(trimmed, &c) ?? continue;
        const hw_a = nextToken(trimmed, &c) ?? continue;
        const msk = nextToken(trimmed, &c) ?? continue;
        const dev = nextToken(trimmed, &c) ?? continue;
        const ip_o = try unsafe { alloc.dupe(u8, ip) }; errdefer unsafe { alloc.free(ip_o); }
        const hw_o = try unsafe { alloc.dupe(u8, hw_a) }; errdefer unsafe { alloc.free(hw_o); }
        const msk_o = try unsafe { alloc.dupe(u8, msk) }; errdefer unsafe { alloc.free(msk_o); }
        const dev_o = try unsafe { alloc.dupe(u8, dev) }; errdefer unsafe { alloc.free(dev_o); }
        try list.append(alloc, ARPEntry { ip_address: ip_o, hw_type: try parseHexU32(hw_t), flags: try parseHexU32(flg), hw_address: hw_o, mask: msk_o, device: dev_o });
    }
    return try list.toOwnedSlice(alloc);
}

pub fn netArp(alloc: std.mem.Allocator): ![]ARPEntry {
    const raw = try readProcFile(alloc, "/proc/net/arp", 1024 * 1024);
    defer { unsafe { alloc.free(raw); } }
    return try parseArpTable(alloc, raw);
}

pub struct RouteEntry {
    iface: []u8, destination: IpAddrV4, gateway: IpAddrV4, flags: u32,
    refcnt: u32, use: u32, metric: u32, mask: IpAddrV4, mtu: u32, window: u32, irtt: u32,
    pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.iface); } }
}

pub fn parseRouteTable(alloc: std.mem.Allocator, content: []const u8, little_endian: bool): ![]RouteEntry {
    let list: std.ArrayList(RouteEntry) = .empty;
    errdefer { for (e of list.items) e.deinit(alloc); list.deinit(alloc); }
    let lc: usize = 0;
    * = nextLine(content, &lc);
    while (line := nextLine(content, &lc)) {
        const trimmed = trimAscii(line);
        if (trimmed.len == 0) continue;
        let c: usize = 0;
        const iface = nextToken(trimmed, &c) ?? continue;
        const dest = nextToken(trimmed, &c) ?? continue;
        const gw = nextToken(trimmed, &c) ?? continue;
        const flags = nextToken(trimmed, &c) ?? continue;
        const refcnt = nextToken(trimmed, &c) ?? continue;
        const use_t = nextToken(trimmed, &c) ?? continue;
        const metric = nextToken(trimmed, &c) ?? continue;
        const mask = nextToken(trimmed, &c) ?? continue;
        const mtu = nextToken(trimmed, &c) ?? continue;
        const win = nextToken(trimmed, &c) ?? continue;
        const irtt = nextToken(trimmed, &c) ?? continue;
        try list.append(alloc, RouteEntry {
            iface: try unsafe { alloc.dupe(u8, iface) }, destination: try IpAddrV4.fromProcHex(dest, little_endian),
            gateway: try IpAddrV4.fromProcHex(gw, little_endian), flags: try parseHexU32(flags),
            refcnt: try parseDecU32(refcnt), use: try parseDecU32(use_t), metric: try parseDecU32(metric),
            mask: try IpAddrV4.fromProcHex(mask, little_endian), mtu: try parseDecU32(mtu),
            window: try parseDecU32(win), irtt: try parseDecU32(irtt),
        });
    }
    return try list.toOwnedSlice(alloc);
}

pub fn netRoute(alloc: std.mem.Allocator): ![]RouteEntry {
    const raw = try readProcFile(alloc, "/proc/net/route", 1024 * 1024);
    defer { unsafe { alloc.free(raw); } }
    return try parseRouteTable(alloc, raw, isLittleEndian());
}

pub struct SnmpCounter {
    group: []u8, key: []u8, value: i64,
    pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.group); } unsafe { alloc.free(_.key); } }
}

pub struct SnmpTable {
    entries: []SnmpCounter,
    pub fn get(group: []const u8, key: []const u8): i64? {
        for (e of _.entries) { if (bytesEq(e.group, group) && bytesEq(e.key, key)) return e.value; }
        return null;
    }
    pub fn getByKey(key: []const u8): i64? {
        for (e of _.entries) { if (bytesEq(e.key, key)) return e.value; }
        return null;
    }
    pub fn deinit(alloc: std.mem.Allocator) { for (e of _.entries) e.deinit(alloc); unsafe { alloc.free(_.entries); } }
}

pub fn parseSnmpPaired(alloc: std.mem.Allocator, content: []const u8): !SnmpTable {
    let list: std.ArrayList(SnmpCounter) = .empty;
    errdefer { for (e of list.items) e.deinit(alloc); list.deinit(alloc); }
    let lc: usize = 0;
    while (hdr_line := nextLine(content, &lc)) {
        const val_line = nextLine(content, &lc) ?? break;
        const h_col = findByteInBytes(hdr_line, ':', 0) ?? continue;
        const v_col = findByteInBytes(val_line, ':', 0) ?? continue;
        const group = trimAscii(hdr_line[0..h_col]);
        const h_rest = hdr_line[h_col + 1 .. hdr_line.len];
        const v_rest = val_line[v_col + 1 .. val_line.len];
        let hc: usize = 0;
        let vc: usize = 0;
        while (k_tok := nextToken(h_rest, &hc)) {
            const v_tok = nextToken(v_rest, &vc) ?? break;
            const val = parseDecI64(v_tok) catch continue;
            const g_o = try unsafe { alloc.dupe(u8, group) }; errdefer unsafe { alloc.free(g_o); }
            const k_o = try unsafe { alloc.dupe(u8, k_tok) }; errdefer unsafe { alloc.free(k_o); }
            try list.append(alloc, SnmpCounter { group: g_o, key: k_o, value: val });
        }
    }
    return SnmpTable { entries: try list.toOwnedSlice(alloc) };
}

pub fn parseSnmp6(alloc: std.mem.Allocator, content: []const u8): !SnmpTable {
    let list: std.ArrayList(SnmpCounter) = .empty;
    errdefer { for (e of list.items) e.deinit(alloc); list.deinit(alloc); }
    let lc: usize = 0;
    while (line := nextLine(content, &lc)) {
        let c: usize = 0;
        const k_tok = nextToken(line, &c) ?? continue;
        const v_tok = nextToken(line, &c) ?? continue;
        const val = parseDecI64(v_tok) catch continue;
        const g_o = try unsafe { alloc.dupe(u8, "Snmp6") }; errdefer unsafe { alloc.free(g_o); }
        const k_o = try unsafe { alloc.dupe(u8, k_tok) }; errdefer unsafe { alloc.free(k_o); }
        try list.append(alloc, SnmpCounter { group: g_o, key: k_o, value: val });
    }
    return SnmpTable { entries: try list.toOwnedSlice(alloc) };
}

pub fn netSnmp(alloc: std.mem.Allocator): !SnmpTable {
    const raw = try readProcFile(alloc, "/proc/net/snmp", 1024 * 1024);
    defer { unsafe { alloc.free(raw); } }
    return try parseSnmpPaired(alloc, raw);
}
pub fn netSnmp6(alloc: std.mem.Allocator): !SnmpTable {
    const raw = try readProcFile(alloc, "/proc/net/snmp6", 1024 * 1024);
    defer { unsafe { alloc.free(raw); } }
    return try parseSnmp6(alloc, raw);
}
pub fn netNetstat(alloc: std.mem.Allocator): !SnmpTable {
    const raw = try readProcFile(alloc, "/proc/net/netstat", 1024 * 1024);
    defer { unsafe { alloc.free(raw); } }
    return try parseSnmpPaired(alloc, raw);
}

pub struct WirelessEntry {
    iface: []u8, status: u32, link_quality: f32, signal_level: f32, noise_level: f32,
    pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.iface); } }
}

pub fn parseWireless(alloc: std.mem.Allocator, content: []const u8): ![]WirelessEntry {
    let list: std.ArrayList(WirelessEntry) = .empty;
    errdefer { for (e of list.items) e.deinit(alloc); list.deinit(alloc); }
    let lc: usize = 0;
    * = nextLine(content, &lc);
    * = nextLine(content, &lc);
    while (line := nextLine(content, &lc)) {
        const colon = findByteInBytes(line, ':', 0) ?? continue;
        const iface = trimAscii(line[0..colon]);
        if (iface.len == 0) continue;
        const rest = line[colon + 1 .. line.len];
        let c: usize = 0;
        const st_t = nextToken(rest, &c) ?? continue;
        const lq_t = nextToken(rest, &c) ?? continue;
        const sl_t = nextToken(rest, &c) ?? continue;
        const nl_t = nextToken(rest, &c) ?? continue;
        try list.append(alloc, WirelessEntry {
            iface: try unsafe { alloc.dupe(u8, iface) }, status: try parseHexU32(st_t),
            link_quality: try parseFloat32(lq_t), signal_level: try parseFloat32(sl_t), noise_level: try parseFloat32(nl_t),
        });
    }
    return try list.toOwnedSlice(alloc);
}

pub fn netWireless(alloc: std.mem.Allocator): ![]WirelessEntry {
    const raw = try readProcFile(alloc, "/proc/net/wireless", 256 * 1024);
    defer { unsafe { alloc.free(raw); } }
    return try parseWireless(alloc, raw);
}
