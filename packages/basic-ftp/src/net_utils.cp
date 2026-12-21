// Network utilities, safe path validation, and PASV/EPSV response parsers for basic-ftp.
import { isDigit, trim } from "cap:ascii";
const std = @import("std");
import { FtpErrorKind } from "./control.cp";

pub struct PasvEndpoint {
    host: [64]u8 = undefined,
    host_len: usize = 0,
    port: u16 = 0,

    pub fn hostSlice(): []const u8 {
        return _.host[0.._.host_len];
    }
}

pub struct SocketAddressInfo {
    remote_address: []const u8 = "",
    remote_port: u16 = 0,
    is_ipv6: bool = false,
}

/// Describe a remote socket address in host:port or [ipv6]:port form.
pub fn describeAddress(allocator: std.mem.Allocator, addr: SocketAddressInfo): ![]u8 {
    if (addr.is_ipv6) {
        return std.fmt.allocPrint(allocator, "[{s}]:{d}", .{ addr.remote_address, addr.remote_port });
    }
    return std.fmt.allocPrint(allocator, "{s}:{d}", .{ addr.remote_address, addr.remote_port });
}

/// Describe TLS status string.
pub fn describeTLS(is_tls: bool, protocol: ([]const u8)?): []const u8 {
    if (!is_tls) return "No encryption";
    if (p := protocol) {
        if (p.len > 0) return p;
    }
    return "Server socket or disconnected client socket";
}

/// Returns true if an IP address is a loopback address (::1 or 127.x.x.x).
pub fn isLoopback(ip: []const u8): bool {
    if (std.mem.eql(u8, ip, "::1")) return true;
    return std.mem.startsWith(u8, ip, "127.");
}

/// Parse an unsigned 8-bit integer from a decimal slice.
fn parseU8(s: []const u8): u8? {
    if (s.len == 0 or s.len > 3) return null;
    let val: u16 = 0;
    for (ch of s) {
        if (!isDigit(ch)) return null;
        val = val * 10 + (ch - '0');
        if (val > 255) return null;
    }
    return @intCast(val);
}

/// Returns true if an IP is a private IPv4 address per RFC 1918 or 127.0.0.1.
/// Handles IPv4-mapped IPv6 addresses like "::ffff:192.168.0.1".
pub fn ipIsPrivateV4Address(raw_ip: []const u8): bool {
    let ip = raw_ip;
    if (std.mem.startsWith(u8, ip, "::ffff:")) {
        ip = ip[7..];
    }
    if (std.mem.eql(u8, ip, "127.0.0.1")) return true;

    let octets: [4]u8 = [0, 0, 0, 0];
    let count: usize = 0;
    let it = std.mem.splitScalar(u8, ip, '.');
    while (part := it.next()) {
        if (count >= 4) return false;
        const v = parseU8(part) orelse return false;
        octets[count] = v;
        count += 1;
    }
    if (count != 4) return false;

    if (octets[0] == 10) return true;
    if (octets[0] == 172 and octets[1] >= 16 and octets[1] <= 31) return true;
    if (octets[0] == 192 and octets[1] == 168) return true;
    return false;
}

/// Returns true if a name from a directory listing can only refer to an entry
/// directly inside a local directory when joined with its path.
pub fn isSafePathName(name: []const u8, windows_mode: bool): bool {
    if (name.len == 0) return false;
    if (std.mem.eql(u8, name, ".") or std.mem.eql(u8, name, "..")) return false;
    if (std.mem.indexOfScalar(u8, name, '/') != null) return false;
    if (std.mem.indexOfScalar(u8, name, 0) != null) return false;

    if (windows_mode) {
        if (std.mem.indexOfScalar(u8, name, '\\') != null) return false;
        if (std.mem.indexOfScalar(u8, name, ':') != null) return false;
        let all_dots_or_spaces = true;
        for (ch of name) {
            if (ch != '.' and ch != ' ') {
                all_dots_or_spaces = false;
                break;
            }
        }
        if (all_dots_or_spaces) return false;
    }
    return true;
}

/// Parse an EPSV response message like "229 Entering Extended Passive Mode (|||6446|)".
/// Returns the parsed TCP port number.
pub fn parseEpsvResponse(message: []const u8): !u16 {
    const open = std.mem.indexOfScalar(u8, message, '(') orelse return FtpErrorKind.FtpInvalidEpsvResponse;
    const close = std.mem.indexOfScalarPos(u8, message, open + 1, ')') orelse return FtpErrorKind.FtpInvalidEpsvResponse;
    const inner = message[open + 1 .. close];
    if (inner.len < 5) return FtpErrorKind.FtpInvalidEpsvResponse;

    const delim = inner[0];
    if (inner[1] != delim or inner[2] != delim or inner[inner.len - 1] != delim) {
        return FtpErrorKind.FtpInvalidEpsvResponse;
    }

    const port_str = inner[3 .. inner.len - 1];
    if (port_str.len == 0 or port_str.len > 5) return FtpErrorKind.FtpInvalidEpsvResponse;
    let port: u32 = 0;
    for (ch of port_str) {
        if (!isDigit(ch)) return FtpErrorKind.FtpInvalidEpsvResponse;
        port = port * 10 + (ch - '0');
        if (port > 65535) return FtpErrorKind.FtpInvalidEpsvResponse;
    }
    if (port == 0) return FtpErrorKind.FtpInvalidEpsvResponse;
    return @intCast(port);
}

/// Parse a PASV response message like "227 Entering Passive Mode (192,168,1,10,195,44)".
pub fn parsePasvResponse(message: []const u8): !PasvEndpoint {
    const open = std.mem.indexOfScalar(u8, message, '(') orelse return FtpErrorKind.FtpInvalidPasvResponse;
    const close = std.mem.indexOfScalarPos(u8, message, open + 1, ')') orelse return FtpErrorKind.FtpInvalidPasvResponse;
    const inner = trim(message[open + 1 .. close]);

    let nums: [6]u8 = [0, 0, 0, 0, 0, 0];
    let count: usize = 0;
    let it = std.mem.splitScalar(u8, inner, ',');
    while (part := it.next()) {
        if (count >= 6) return FtpErrorKind.FtpInvalidPasvResponse;
        const v = parseU8(trim(part)) orelse return FtpErrorKind.FtpInvalidPasvResponse;
        nums[count] = v;
        count += 1;
    }
    if (count != 6) return FtpErrorKind.FtpInvalidPasvResponse;

    let ep = PasvEndpoint{};
    const written = std.fmt.bufPrint(&ep.host, "{d}.{d}.{d}.{d}", .{
        nums[0], nums[1], nums[2], nums[3],
    }) catch return FtpErrorKind.FtpInvalidPasvResponse;
    ep.host_len = written.len;
    ep.port = (@as(u16, nums[4]) << 8) | @as(u16, nums[5]);
    return ep;
}

/// Normalize an IPv4-mapped IPv6 address (strip "::ffff:") for host comparison.
pub fn normalizeIpHost(host: []const u8): []const u8 {
    if (std.mem.startsWith(u8, host, "::ffff:")) {
        return host[7..];
    }
    return host;
}

/// Compare two host addresses with IPv4-mapped IPv6 normalization.
pub fn hostsMatch(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, normalizeIpHost(a), normalizeIpHost(b));
}

/// Join a remote FTP directory path and child name using POSIX '/' separators.
pub fn joinRemotePath(allocator: std.mem.Allocator, base: []const u8, child: []const u8): ![]u8 {
    if (base.len == 0) return unsafe { allocator.dupe(u8, child) };
    if (child.len == 0) return unsafe { allocator.dupe(u8, base) };
    if (child[0] == '/') return unsafe { allocator.dupe(u8, child) };
    if (base[base.len - 1] == '/') {
        return std.fmt.allocPrint(allocator, "{s}{s}", .{ base, child });
    }
    return std.fmt.allocPrint(allocator, "{s}/{s}", .{ base, child });
}
