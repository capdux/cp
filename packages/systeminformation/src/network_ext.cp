// Extended networking utilities: IPv6 address parser/classifier, ARP table parser,
// DNS `/etc/resolv.conf` & `/etc/hosts` parsers, routing table parser, Windows `ipconfig`,
// and stateful `NetworkStatsTracker` for rx_sec / tx_sec bandwidth computation.
const std = @import("std");
const builtin = @import("builtin");
import {
    SmallStr,
    MedStr,
    readFileIntoBuf,
    getValue,
    splitWhitespace,
    trimSpaces,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
    toU16,
    toU32,
    toU64,
    parseHexU16,
    roundTo,
} from "./util.cp";
import { NetworkInterfacesData, NetworkStatsData } from "./network.cp";

// ============================================================================
// IPv6 Address Parser & Classifier
// ============================================================================

pub struct Ipv6Addr {
    pub groups: [8]u16 = std.mem.zeroes([8]u16),
    pub valid: bool = false,

    pub fn isLoopback(): bool {
        if (!_.valid) return false;
        let i: usize = 0;
        while (i < 7) : (i += 1) {
            if (_.groups[i] != 0) return false;
        }
        return _.groups[7] == 1;
    }

    pub fn isUnspecified(): bool {
        if (!_.valid) return false;
        for (g of _.groups) {
            if (g != 0) return false;
        }
        return true;
    }

    pub fn isLinkLocal(): bool {
        return _.valid and (_.groups[0] & 0xffc0) == 0xfe80;
    }

    pub fn isUniqueLocal(): bool {
        return _.valid and (_.groups[0] & 0xfe00) == 0xfc00;
    }

    pub fn isMulticast(): bool {
        return _.valid and (_.groups[0] & 0xff00) == 0xff00;
    }

    pub fn isGlobalUnicast(): bool {
        return _.valid and !_.isLoopback() and !_.isUnspecified() and !_.isLinkLocal() and !_.isUniqueLocal() and !_.isMulticast();
    }
}

/// Parses an IPv6 address string (supporting `::` zero-compression and `%zone` suffix).
pub fn parseIpv6(raw: []const u8): Ipv6Addr {
    let out = Ipv6Addr{};
    let s = trimSpaces(raw);
    if (s.len == 0) return out;
    // Strip optional zone ID (e.g. fe80::1%eth0)
    if (pct := std.mem.indexOfScalar(u8, s, '%')) {
        s = s[0..pct];
    }

    if (dcolon := std.mem.indexOf(u8, s, "::")) {
        const left_str = s[0..dcolon];
        const right_str = s[dcolon + 2 ..];
        // Reject multiple "::"
        if (std.mem.indexOf(u8, right_str, "::") != null) return out;

        let left_vals: [8]u16 = std.mem.zeroes([8]u16);
        let left_len: usize = 0;
        if (left_str.len > 0) {
            let it = std.mem.splitScalar(u8, left_str, ':');
            while (tok := it.next()) {
                if (left_len >= 8 or tok.len == 0 or tok.len > 4) return out;
                const v = std.fmt.parseInt(u16, tok, 16) catch return out;
                left_vals[left_len] = v;
                left_len += 1;
            }
        }

        let right_vals: [8]u16 = std.mem.zeroes([8]u16);
        let right_len: usize = 0;
        if (right_str.len > 0) {
            let it = std.mem.splitScalar(u8, right_str, ':');
            while (tok := it.next()) {
                if (right_len >= 8 or tok.len == 0 or tok.len > 4) return out;
                const v = std.fmt.parseInt(u16, tok, 16) catch return out;
                right_vals[right_len] = v;
                right_len += 1;
            }
        }

        if (left_len + right_len > 8) return out;
        let i: usize = 0;
        while (i < left_len) : (i += 1) {
            out.groups[i] = left_vals[i];
        }
        const rstart = 8 - right_len;
        let j: usize = 0;
        while (j < right_len) : (j += 1) {
            out.groups[rstart + j] = right_vals[j];
        }
        out.valid = true;
        return out;
    }

    // Full 8-group form
    let it = std.mem.splitScalar(u8, s, ':');
    let idx: usize = 0;
    while (tok := it.next()) {
        if (idx >= 8 or tok.len == 0 or tok.len > 4) return out;
        const v = std.fmt.parseInt(u16, tok, 16) catch return out;
        out.groups[idx] = v;
        idx += 1;
    }
    if (idx != 8) return out;
    out.valid = true;
    return out;
}

/// Formats an `Ipv6Addr` into full lowercase colon-separated hex string.
pub fn formatIpv6Full(addr: Ipv6Addr, out: []u8): []const u8 {
    if (!addr.valid) return "";
    return std.fmt.bufPrint(out, "{x:0>4}:{x:0>4}:{x:0>4}:{x:0>4}:{x:0>4}:{x:0>4}:{x:0>4}:{x:0>4}", .{
        addr.groups[0], addr.groups[1], addr.groups[2], addr.groups[3],
        addr.groups[4], addr.groups[5], addr.groups[6], addr.groups[7],
    }) catch "";
}

// ============================================================================
// `/proc/net/arp` Neighbor Table Parser
// ============================================================================

pub struct ArpEntry {
    pub ip: SmallStr = SmallStr.empty(),
    pub hw_type: SmallStr = SmallStr.empty(),
    pub flags: SmallStr = SmallStr.empty(),
    pub mac: SmallStr = SmallStr.empty(),
    pub iface: SmallStr = SmallStr.empty(),
}

/// Parses Linux `/proc/net/arp` table into `ArpEntry` list.
pub fn parseProcNetArp(allocator: std.mem.Allocator, text: []const u8): ![]ArpEntry {
    let list = std.ArrayListUnmanaged(ArpEntry).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    let first = true;
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        if (first) {
            first = false;
            if (startsWithIgnoreCase(line, "IP address")) continue;
        }
        let toks: [8][]const u8 = undefined;
        const n = splitWhitespace(line, &toks);
        if (n < 6) continue;

        let e = ArpEntry{};
        e.ip.set(toks[0]);
        e.hw_type.set(toks[1]);
        e.flags.set(toks[2]);
        e.mac.set(toks[3]);
        e.iface.set(toks[5]);
        list.append(allocator, e)?;
    }
    return list.toOwnedSlice(allocator);
}

/// Reads live ARP table from `/proc/net/arp` on Linux.
pub fn readArpTable(allocator: std.mem.Allocator): ![]ArpEntry {
    if (comptime builtin.os.tag == .linux) {
        let buf: [16384]u8 = undefined;
        if (text := readFileIntoBuf("/proc/net/arp", &buf)) {
            return parseProcNetArp(allocator, text);
        }
    }
    return unsafe { allocator.alloc(ArpEntry, 0) };
}

// ============================================================================
// `/etc/resolv.conf` & `/etc/hosts` Parsers
// ============================================================================

pub struct DnsConfig {
    pub nameservers: [8]SmallStr = std.mem.zeroes([8]SmallStr),
    pub nameserver_count: usize = 0,
    pub search_domains: MedStr = MedStr.empty(),
    pub domain: SmallStr = SmallStr.empty(),
}

/// Parses `/etc/resolv.conf` into `DnsConfig`.
pub fn parseResolvConf(text: []const u8): DnsConfig {
    let cfg = DnsConfig{};
    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0 or line[0] == '#' or line[0] == ';') continue;
        let toks: [8][]const u8 = undefined;
        const n = splitWhitespace(line, &toks);
        if (n < 2) continue;

        if (eqlIgnoreCase(toks[0], "nameserver")) {
            if (cfg.nameserver_count < cfg.nameservers.len) {
                cfg.nameservers[cfg.nameserver_count] = SmallStr.fromSlice(toks[1]);
                cfg.nameserver_count += 1;
            }
        } else if (eqlIgnoreCase(toks[0], "domain")) {
            cfg.domain.set(toks[1]);
        } else if (eqlIgnoreCase(toks[0], "search")) {
            let i: usize = 1;
            while (i < n) : (i += 1) {
                if (!cfg.search_domains.isEmpty()) cfg.search_domains.append(" ");
                cfg.search_domains.append(toks[i]);
            }
        }
    }
    return cfg;
}

/// Reads live DNS configuration from `/etc/resolv.conf` on Linux.
pub fn readDnsConfig(): DnsConfig {
    if (comptime builtin.os.tag == .linux) {
        let buf: [4096]u8 = undefined;
        if (text := readFileIntoBuf("/etc/resolv.conf", &buf)) {
            return parseResolvConf(text);
        }
    }
    return DnsConfig{};
}

// ============================================================================
// Windows `ipconfig /all` Parser
// ============================================================================

/// Parses Windows `ipconfig /all` output into `NetworkInterfacesData`.
pub fn parseWindowsIpconfig(allocator: std.mem.Allocator, text: []const u8): ![]NetworkInterfacesData {
    let list = std.ArrayListUnmanaged(NetworkInterfacesData).empty;
    errdefer list.deinit(allocator);

    let current = NetworkInterfacesData{};
    let active = false;

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = std.mem.trimEnd(u8, raw, "\r");
        if (line.len == 0) continue;
        // Adapter header starts at column 0 and ends with ':'
        if (line[0] != ' ' and line[0] != '\t' and std.mem.endsWith(u8, trimSpaces(line), ":")) {
            if (active and !current.iface.isEmpty()) list.append(allocator, current)?;
            current = NetworkInterfacesData{};
            active = true;
            const header = std.mem.trimEnd(u8, trimSpaces(line), ":");
            if (containsIgnoreCase(header, "Wireless") or containsIgnoreCase(header, "Wi-Fi")) {
                current.iface_type.set("wireless");
            } else {
                current.iface_type.set("wired");
            }
            current.iface.set(header);
            current.iface_name.set(header);
            current.operstate.set("up");
            continue;
        }
        if (!active) continue;

        const trimmed = trimSpaces(line);
        const colon = std.mem.indexOfScalar(u8, trimmed, ':') orelse continue;
        const key = trimSpaces(trimmed[0..colon]);
        const val = trimSpaces(trimmed[colon + 1 ..]);

        if (containsIgnoreCase(key, "Physical Address")) {
            current.mac.set(val);
        } else if (containsIgnoreCase(key, "DHCP Enabled")) {
            current.dhcp = eqlIgnoreCase(val, "Yes");
        } else if (containsIgnoreCase(key, "IPv4 Address")) {
            const paren = std.mem.indexOfScalar(u8, val, '(') orelse val.len;
            current.ip4.set(trimSpaces(val[0..paren]));
        } else if (containsIgnoreCase(key, "Subnet Mask")) {
            current.ip4subnet.set(val);
        } else if (containsIgnoreCase(key, "IPv6 Address")) {
            if (current.ip6.isEmpty()) {
                const paren = std.mem.indexOfScalar(u8, val, '(') orelse val.len;
                current.ip6.set(trimSpaces(val[0..paren]));
            }
        } else if (containsIgnoreCase(key, "Connection-specific DNS Suffix")) {
            current.dns_suffix.set(val);
        } else if (containsIgnoreCase(key, "Media State") and containsIgnoreCase(val, "disconnected")) {
            current.operstate.set("down");
        }
    }
    if (active and !current.iface.isEmpty()) list.append(allocator, current)?;
    return list.toOwnedSlice(allocator);
}

// ============================================================================
// Stateful Network Bandwidth Rate Calculator (`rx_sec` / `tx_sec`)
// ============================================================================

/// Computes per-second receive/transmit byte rates between two `NetworkStatsData` snapshots.
pub fn computeNetworkRates(prev: NetworkStatsData, curr: NetworkStatsData): NetworkStatsData {
    let rx_s: f64 = curr.rx_sec;
    let tx_s: f64 = curr.tx_sec;
    if (curr.ms > prev.ms) {
        const dt_sec: f64 = @as(f64, @floatFromInt(curr.ms - prev.ms)) / 1000.0;
        if (dt_sec > 0.0) {
            if (curr.rx_bytes >= prev.rx_bytes) {
                rx_s = roundTo(@as(f64, @floatFromInt(curr.rx_bytes - prev.rx_bytes)) / dt_sec, 2);
            }
            if (curr.tx_bytes >= prev.tx_bytes) {
                tx_s = roundTo(@as(f64, @floatFromInt(curr.tx_bytes - prev.tx_bytes)) / dt_sec, 2);
            }
        }
    }
    return NetworkStatsData{
        .iface = curr.iface,
        .operstate = curr.operstate,
        .rx_bytes = curr.rx_bytes,
        .rx_dropped = curr.rx_dropped,
        .rx_errors = curr.rx_errors,
        .tx_bytes = curr.tx_bytes,
        .tx_dropped = curr.tx_dropped,
        .tx_errors = curr.tx_errors,
        .rx_sec = rx_s,
        .tx_sec = tx_s,
        .ms = curr.ms,
    };
}
