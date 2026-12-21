// /proc/net/{tcp,tcp6,udp,udp6,unix,arp,dev,route,snmp,snmp6} parsers.
// Mirrors crates.io/procfs-core/src/net.rs.

const std = @import("std");
import { startsWith } from "cap:ascii";
import {
    LineIter,
    SplitWhitespace,
    trimAscii,
    splitOnce,
    parseU64,
    parseI64,
    parseU32,
    parseU16,
    parseU8,
    parseHexU64,
    parseHexU32,
    parseHexU16,
    parseHexU8,
    parseHexByte,
} from "./error.cp";

// ============================================================================
// Socket States & Address Helpers
// ============================================================================

/// TCP socket state from `/proc/net/tcp` and `/proc/net/tcp6`.
pub enum TcpState: u8 {
    established = 1,
    syn_sent = 2,
    syn_recv = 3,
    fin_wait1 = 4,
    fin_wait2 = 5,
    time_wait = 6,
    close = 7,
    close_wait = 8,
    last_ack = 9,
    listen = 10,
    closing = 11,
    new_syn_recv = 12,
    unknown = 0,

    pub static fn fromU8(v: u8): TcpState {
        return switch (v) {
            1 => TcpState.established,
            2 => TcpState.syn_sent,
            3 => TcpState.syn_recv,
            4 => TcpState.fin_wait1,
            5 => TcpState.fin_wait2,
            6 => TcpState.time_wait,
            7 => TcpState.close,
            8 => TcpState.close_wait,
            9 => TcpState.last_ack,
            10 => TcpState.listen,
            11 => TcpState.closing,
            12 => TcpState.new_syn_recv,
            else => TcpState.unknown,
        };
    }
}

/// UDP socket state from `/proc/net/udp` and `/proc/net/udp6`.
pub enum UdpState: u8 {
    established = 1,
    close = 7,
    unknown = 0,

    pub static fn fromU8(v: u8): UdpState {
        return switch (v) {
            1 => UdpState.established,
            7 => UdpState.close,
            else => UdpState.unknown,
        };
    }
}

/// UNIX domain socket state from `/proc/net/unix`.
pub enum UnixState: u8 {
    free = 0,
    unconnected = 1,
    connecting = 2,
    connected = 3,
    disconnecting = 4,
    unknown = 255,

    pub static fn fromU8(v: u8): UnixState {
        return switch (v) {
            0 => UnixState.free,
            1 => UnixState.unconnected,
            2 => UnixState.connecting,
            3 => UnixState.connected,
            4 => UnixState.disconnecting,
            else => UnixState.unknown,
        };
    }
}

/// IPv4 or IPv6 socket address decoded from `/proc/net/*` hex `ADDR:PORT`.
pub struct SocketAddr {
    is_v6: bool,
    v4: [4]u8,
    v6: [16]u8,
    port: u16,

    /// Parse `/proc/net/tcp` hex `AABBCCDD:PORT` (little-endian 32-bit IPv4 or 4x32-bit LE IPv6).
    pub static fn parseProcHex(s: []const u8): !SocketAddr {
        const pair = splitOnce(s, ':') orelse return error.InvalidAddress;
        const port = try parseHexU16(pair.right);
        const ip_hex = pair.left;

        if (ip_hex.len == 8) {
            const raw = try parseHexU32(ip_hex);
            const v4_bytes: [4]u8 = [
                @intCast(raw & 0xff),
                @intCast((raw >> 8) & 0xff),
                @intCast((raw >> 16) & 0xff),
                @intCast((raw >> 24) & 0xff),
            ];
            return SocketAddr {
                is_v6: false,
                v4: v4_bytes,
                v6: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
                port: port,
            };
        }
        if (ip_hex.len == 32) {
            let v6_bytes: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
            let word_idx: usize = 0;
            while (word_idx < 4) {
                const w = try parseHexU32(ip_hex[word_idx * 8..(word_idx + 1) * 8]);
                v6_bytes[word_idx * 4 + 0] = @intCast(w & 0xff);
                v6_bytes[word_idx * 4 + 1] = @intCast((w >> 8) & 0xff);
                v6_bytes[word_idx * 4 + 2] = @intCast((w >> 16) & 0xff);
                v6_bytes[word_idx * 4 + 3] = @intCast((w >> 24) & 0xff);
                word_idx += 1;
            }
            return SocketAddr {
                is_v6: true,
                v4: [0, 0, 0, 0],
                v6: v6_bytes,
                port: port,
            };
        }
        return error.InvalidAddress;
    }

    pub fn formatIpv4(buf: []u8): ![]const u8 {
        return std.fmt.bufPrint(buf, "{d}.{d}.{d}.{d}:{d}", .{
            _.v4[0], _.v4[1], _.v4[2], _.v4[3], _.port,
        });
    }
}

// ============================================================================
// TCP & UDP Net Entries (/proc/net/tcp, tcp6, udp, udp6)
// ============================================================================

/// A TCP socket table entry from `/proc/net/tcp` or `/proc/net/tcp6`.
pub struct TcpNetEntry {
    local_address: SocketAddr,
    remote_address: SocketAddr,
    state: TcpState,
    tx_queue: u32,
    rx_queue: u32,
    uid: u32,
    inode: u64,

    pub static fn parseLine(line: []const u8): !TcpNetEntry {
        let sp = SplitWhitespace.init(line);
        * = sp.next() orelse return error.Incomplete; // sl:
        const local_s = sp.next() orelse return error.Incomplete;
        const rem_s = sp.next() orelse return error.Incomplete;
        const st_s = sp.next() orelse return error.Incomplete;
        const q_s = sp.next() orelse return error.Incomplete;
        * = sp.next() orelse return error.Incomplete; // tr:tm->when
        * = sp.next() orelse return error.Incomplete; // retrnsmt
        const uid_s = sp.next() orelse return error.Incomplete;
        * = sp.next() orelse return error.Incomplete; // timeout
        const ino_s = sp.next() orelse return error.Incomplete;

        const q_pair = splitOnce(q_s, ':') orelse return error.Incomplete;
        return TcpNetEntry {
            local_address: try SocketAddr.parseProcHex(local_s),
            remote_address: try SocketAddr.parseProcHex(rem_s),
            state: TcpState.fromU8(try parseHexU8(st_s)),
            tx_queue: try parseHexU32(q_pair.left),
            rx_queue: try parseHexU32(q_pair.right),
            uid: try parseU32(uid_s),
            inode: try parseU64(ino_s),
        };
    }
}

pub struct TcpNetEntries {
    entries: std.ArrayListUnmanaged(TcpNetEntry),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !TcpNetEntries {
        let out = TcpNetEntries { entries: std.ArrayListUnmanaged(TcpNetEntry).empty };
        errdefer out.deinit(alloc);
        let lines = LineIter.init(data);
        * = lines.next(); // skip header
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) { continue; }
            try out.entries.append(alloc, try TcpNetEntry.parseLine(trimmed));
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.entries.deinit(alloc); }
    pub fn len(): usize { return _.entries.items.len; }
}

/// A UDP socket table entry from `/proc/net/udp` or `/proc/net/udp6`.
pub struct UdpNetEntry {
    local_address: SocketAddr,
    remote_address: SocketAddr,
    state: UdpState,
    tx_queue: u32,
    rx_queue: u32,
    uid: u32,
    inode: u64,

    pub static fn parseLine(line: []const u8): !UdpNetEntry {
        let sp = SplitWhitespace.init(line);
        * = sp.next() orelse return error.Incomplete;
        const local_s = sp.next() orelse return error.Incomplete;
        const rem_s = sp.next() orelse return error.Incomplete;
        const st_s = sp.next() orelse return error.Incomplete;
        const q_s = sp.next() orelse return error.Incomplete;
        * = sp.next() orelse return error.Incomplete;
        * = sp.next() orelse return error.Incomplete;
        const uid_s = sp.next() orelse return error.Incomplete;
        * = sp.next() orelse return error.Incomplete;
        const ino_s = sp.next() orelse return error.Incomplete;

        const q_pair = splitOnce(q_s, ':') orelse return error.Incomplete;
        return UdpNetEntry {
            local_address: try SocketAddr.parseProcHex(local_s),
            remote_address: try SocketAddr.parseProcHex(rem_s),
            state: UdpState.fromU8(try parseHexU8(st_s)),
            tx_queue: try parseHexU32(q_pair.left),
            rx_queue: try parseHexU32(q_pair.right),
            uid: try parseU32(uid_s),
            inode: try parseU64(ino_s),
        };
    }
}

pub struct UdpNetEntries {
    entries: std.ArrayListUnmanaged(UdpNetEntry),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !UdpNetEntries {
        let out = UdpNetEntries { entries: std.ArrayListUnmanaged(UdpNetEntry).empty };
        errdefer out.deinit(alloc);
        let lines = LineIter.init(data);
        * = lines.next(); // skip header
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) { continue; }
            try out.entries.append(alloc, try UdpNetEntry.parseLine(trimmed));
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.entries.deinit(alloc); }
    pub fn len(): usize { return _.entries.items.len; }
}

// ============================================================================
// UNIX Domain Sockets (/proc/net/unix)
// ============================================================================

pub struct UnixNetEntry {
    ref_count: u32,
    socket_type: u16,
    state: UnixState,
    inode: u64,
    path: ([]u8)?,

    pub static fn parseLine(alloc: std.mem.Allocator, line: []const u8): !UnixNetEntry {
        let sp = SplitWhitespace.init(line);
        * = sp.next() orelse return error.Incomplete; // Num
        const ref_s = sp.next() orelse return error.Incomplete;
        * = sp.next() orelse return error.Incomplete; // Protocol
        * = sp.next() orelse return error.Incomplete; // Flags
        const type_s = sp.next() orelse return error.Incomplete;
        const st_s = sp.next() orelse return error.Incomplete;
        const ino_s = sp.next() orelse return error.Incomplete;
        const rest = sp.restTrimmed();
        let path_opt: ([]u8)? = null;
        if (rest.len > 0) {
            path_opt = try unsafe { alloc.dupe(u8, rest) };
        }
        return UnixNetEntry {
            ref_count: try parseHexU32(ref_s),
            socket_type: try parseHexU16(type_s),
            state: UnixState.fromU8(try parseHexU8(st_s)),
            inode: try parseU64(ino_s),
            path: path_opt,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (p := _.path) {
            unsafe { alloc.free(p); }
            _.path = null;
        }
    }
}

pub struct UnixNetEntries {
    entries: std.ArrayListUnmanaged(UnixNetEntry),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !UnixNetEntries {
        let out = UnixNetEntries { entries: std.ArrayListUnmanaged(UnixNetEntry).empty };
        errdefer out.deinit(alloc);
        let lines = LineIter.init(data);
        * = lines.next(); // skip header
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) { continue; }
            try out.entries.append(alloc, try UnixNetEntry.parseLine(alloc, trimmed));
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) { e.deinit(alloc); }
        _.entries.deinit(alloc);
    }

    pub fn len(): usize { return _.entries.items.len; }
}

// ============================================================================
// ARP Table (/proc/net/arp)
// ============================================================================

/// ARP table entry from `/proc/net/arp`.
pub struct ARPEntry {
    ip_address: [4]u8,
    hw_type: u32,
    flags: u32,
    hw_address: ([6]u8)?,
    device: []u8,

    pub static fn parseLine(alloc: std.mem.Allocator, line: []const u8): !ARPEntry {
        let sp = SplitWhitespace.init(line);
        const ip_s = sp.next() orelse return error.Incomplete;
        const hw_t_s = sp.next() orelse return error.Incomplete;
        const flg_s = sp.next() orelse return error.Incomplete;
        const mac_s = sp.next() orelse return error.Incomplete;
        * = sp.next() orelse return error.Incomplete; // Mask
        const dev_s = sp.next() orelse return error.Incomplete;

        const ip = try parseIpv4Dotted(ip_s);
        let mac: ([6]u8)? = null;
        if (!std.mem.eql(u8, mac_s, "00:00:00:00:00:00")) {
            mac = parseMacAddr(mac_s) catch null;
        }
        return ARPEntry {
            ip_address: ip,
            hw_type: try parseHexU32(hw_t_s),
            flags: try parseHexU32(flg_s),
            hw_address: mac,
            device: try unsafe { alloc.dupe(u8, dev_s) },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.device.len > 0) { unsafe { alloc.free(_.device); } _.device = &.{}; }
    }
}

pub struct ArpEntries {
    entries: std.ArrayListUnmanaged(ARPEntry),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !ArpEntries {
        let out = ArpEntries { entries: std.ArrayListUnmanaged(ARPEntry).empty };
        errdefer out.deinit(alloc);
        let lines = LineIter.init(data);
        * = lines.next(); // skip header
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) { continue; }
            try out.entries.append(alloc, try ARPEntry.parseLine(alloc, trimmed));
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) { e.deinit(alloc); }
        _.entries.deinit(alloc);
    }

    pub fn len(): usize { return _.entries.items.len; }
}

// ============================================================================
// Network Interface Statistics (/proc/net/dev)
// ============================================================================

/// Per-interface RX/TX counters from `/proc/net/dev`.
pub struct DeviceStatus {
    name: []u8,
    recv_bytes: u64,
    recv_packets: u64,
    recv_errs: u64,
    recv_drop: u64,
    recv_fifo: u64,
    recv_frame: u64,
    recv_compressed: u64,
    recv_multicast: u64,
    sent_bytes: u64,
    sent_packets: u64,
    sent_errs: u64,
    sent_drop: u64,
    sent_fifo: u64,
    sent_colls: u64,
    sent_carrier: u64,
    sent_compressed: u64,

    pub static fn parseLine(alloc: std.mem.Allocator, line: []const u8): !DeviceStatus {
        const pair = splitOnce(line, ':') orelse return error.Incomplete;
        const dev_name = trimAscii(pair.left);
        let sp = SplitWhitespace.init(pair.right);
        return DeviceStatus {
            name: try unsafe { alloc.dupe(u8, dev_name) },
            recv_bytes: try parseU64(sp.next() orelse return error.Incomplete),
            recv_packets: try parseU64(sp.next() orelse return error.Incomplete),
            recv_errs: try parseU64(sp.next() orelse return error.Incomplete),
            recv_drop: try parseU64(sp.next() orelse return error.Incomplete),
            recv_fifo: try parseU64(sp.next() orelse return error.Incomplete),
            recv_frame: try parseU64(sp.next() orelse return error.Incomplete),
            recv_compressed: try parseU64(sp.next() orelse return error.Incomplete),
            recv_multicast: try parseU64(sp.next() orelse return error.Incomplete),
            sent_bytes: try parseU64(sp.next() orelse return error.Incomplete),
            sent_packets: try parseU64(sp.next() orelse return error.Incomplete),
            sent_errs: try parseU64(sp.next() orelse return error.Incomplete),
            sent_drop: try parseU64(sp.next() orelse return error.Incomplete),
            sent_fifo: try parseU64(sp.next() orelse return error.Incomplete),
            sent_colls: try parseU64(sp.next() orelse return error.Incomplete),
            sent_carrier: try parseU64(sp.next() orelse return error.Incomplete),
            sent_compressed: try parseU64(sp.next() orelse return error.Incomplete),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { unsafe { alloc.free(_.name); } _.name = &.{}; }
    }
}

pub struct InterfaceDeviceStatus {
    interfaces: std.ArrayListUnmanaged(DeviceStatus),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !InterfaceDeviceStatus {
        let out = InterfaceDeviceStatus { interfaces: std.ArrayListUnmanaged(DeviceStatus).empty };
        errdefer out.deinit(alloc);
        let lines = LineIter.init(data);
        * = lines.next(); // header line 1
        * = lines.next(); // header line 2
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) { continue; }
            try out.interfaces.append(alloc, try DeviceStatus.parseLine(alloc, trimmed));
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*d of _.interfaces.items) { d.deinit(alloc); }
        _.interfaces.deinit(alloc);
    }

    pub fn len(): usize { return _.interfaces.items.len; }

    pub fn find(name: []const u8): DeviceStatus? {
        for (d of _.interfaces.items) {
            if (std.mem.eql(u8, d.name, name)) { return d; }
        }
        return null;
    }
}

// ============================================================================
// Routing Table (/proc/net/route)
// ============================================================================

pub struct RouteEntry {
    iface: []u8,
    destination: u32,
    gateway: u32,
    flags: u32,
    refcnt: u32,
    use_count: u32,
    metric: u32,
    mask: u32,
    mtu: u32,
    window: u32,
    irtt: u32,

    pub static fn parseLine(alloc: std.mem.Allocator, line: []const u8): !RouteEntry {
        let sp = SplitWhitespace.init(line);
        const iface_s = sp.next() orelse return error.Incomplete;
        return RouteEntry {
            iface: try unsafe { alloc.dupe(u8, iface_s) },
            destination: try parseHexU32(sp.next() orelse return error.Incomplete),
            gateway: try parseHexU32(sp.next() orelse return error.Incomplete),
            flags: try parseHexU32(sp.next() orelse return error.Incomplete),
            refcnt: try parseU32(sp.next() orelse return error.Incomplete),
            use_count: try parseU32(sp.next() orelse return error.Incomplete),
            metric: try parseU32(sp.next() orelse return error.Incomplete),
            mask: try parseHexU32(sp.next() orelse return error.Incomplete),
            mtu: try parseU32(sp.next() orelse return error.Incomplete),
            window: try parseU32(sp.next() orelse return error.Incomplete),
            irtt: try parseU32(sp.next() orelse return error.Incomplete),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.iface.len > 0) { unsafe { alloc.free(_.iface); } _.iface = &.{}; }
    }
}

pub struct RouteEntries {
    entries: std.ArrayListUnmanaged(RouteEntry),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !RouteEntries {
        let out = RouteEntries { entries: std.ArrayListUnmanaged(RouteEntry).empty };
        errdefer out.deinit(alloc);
        let lines = LineIter.init(data);
        * = lines.next(); // skip header
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) { continue; }
            try out.entries.append(alloc, try RouteEntry.parseLine(alloc, trimmed));
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) { e.deinit(alloc); }
        _.entries.deinit(alloc);
    }

    pub fn len(): usize { return _.entries.items.len; }
}

// ============================================================================
// SNMP & SNMP6 (/proc/net/snmp, /proc/net/snmp6)
// ============================================================================

pub enum IpForwarding: u8 {
    forwarding = 1,
    not_forwarding = 2,
    unknown = 0,
}

pub struct SnmpCounter {
    group: []u8,
    key: []u8,
    value: i64,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.group.len > 0) { unsafe { alloc.free(_.group); } _.group = &.{}; }
        if (_.key.len > 0) { unsafe { alloc.free(_.key); } _.key = &.{}; }
    }
}

/// Parsed `/proc/net/snmp` MIB counters (Ip, Icmp, IcmpMsg, Tcp, Udp, UdpLite).
pub struct Snmp {
    counters: std.ArrayListUnmanaged(SnmpCounter),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !Snmp {
        let out = Snmp { counters: std.ArrayListUnmanaged(SnmpCounter).empty };
        errdefer out.deinit(alloc);

        let lines = LineIter.init(data);
        while (hdr_line := lines.next()) {
            const val_line = lines.next() orelse break;
            const h_pair = splitOnce(trimAscii(hdr_line), ':') orelse continue;
            const v_pair = splitOnce(trimAscii(val_line), ':') orelse continue;
            const grp = trimAscii(h_pair.left);

            let h_sp = SplitWhitespace.init(h_pair.right);
            let v_sp = SplitWhitespace.init(v_pair.right);
            while (k_tok := h_sp.next()) {
                const v_tok = v_sp.next() orelse break;
                const val = parseI64(v_tok) catch 0;
                const grp_c = try unsafe { alloc.dupe(u8, grp) };
                errdefer { unsafe { alloc.free(grp_c); } }
                const key_c = try unsafe { alloc.dupe(u8, k_tok) };
                try out.counters.append(alloc, SnmpCounter { group: grp_c, key: key_c, value: val });
            }
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*c of _.counters.items) { c.deinit(alloc); }
        _.counters.deinit(alloc);
    }

    pub fn len(): usize { return _.counters.items.len; }

    pub fn get(group: []const u8, key: []const u8): i64? {
        for (c of _.counters.items) {
            if (std.mem.eql(u8, c.group, group) and std.mem.eql(u8, c.key, key)) {
                return c.value;
            }
        }
        return null;
    }
}

/// Parsed `/proc/net/snmp6` IPv6 MIB counters.
pub struct Snmp6 {
    counters: std.ArrayListUnmanaged(SnmpCounter),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !Snmp6 {
        let out = Snmp6 { counters: std.ArrayListUnmanaged(SnmpCounter).empty };
        errdefer out.deinit(alloc);

        let lines = LineIter.init(data);
        while (line := lines.next()) {
            let sp = SplitWhitespace.init(line);
            const k = sp.next() orelse continue;
            const v_s = sp.next() orelse continue;
            const val = parseI64(v_s) catch 0;
            const grp_c = try unsafe { alloc.dupe(u8, "Snmp6") };
            errdefer { unsafe { alloc.free(grp_c); } }
            const key_c = try unsafe { alloc.dupe(u8, k) };
            try out.counters.append(alloc, SnmpCounter { group: grp_c, key: key_c, value: val });
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*c of _.counters.items) { c.deinit(alloc); }
        _.counters.deinit(alloc);
    }

    pub fn len(): usize { return _.counters.items.len; }

    pub fn get(key: []const u8): i64? {
        for (c of _.counters.items) {
            if (std.mem.eql(u8, c.key, key)) {
                return c.value;
            }
        }
        return null;
    }
}

// ============================================================================
// IPv4 / MAC Address Parsers
// ============================================================================

pub fn parseIpv4Dotted(s: []const u8): ![4]u8 {
    let out: [4]u8 = [0, 0, 0, 0];
    let rest = s;
    let i: usize = 0;
    while (i < 3) {
        const pair = splitOnce(rest, '.') orelse return error.InvalidAddress;
        out[i] = try parseU8(pair.left);
        rest = pair.right;
        i += 1;
    }
    out[3] = try parseU8(rest);
    return out;
}

pub fn parseMacAddr(s: []const u8): ![6]u8 {
    if (s.len != 17) {
        return error.InvalidAddress;
    }
    let out: [6]u8 = [0, 0, 0, 0, 0, 0];
    let i: usize = 0;
    while (i < 6) {
        out[i] = try parseHexByte(s[i * 3], s[i * 3 + 1]);
        i += 1;
    }
    return out;
}
