// Source: npm/get-port-please@3.2.0 (https://github.com/unjs/get-port-please, MIT) | Upstream LOC: 430 -> CP LOC: 446 (103.7%)
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { isAlpha, isDigit } from "cap:ascii";
import { startsWithBytes } from "cap:bin";
import { Ipv4Addr } from "cap:net";

pub const UNSAFE_PORTS: [80]u16 = [
    1,     // tcpmux
    7,     // echo
    9,     // discard
    11,    // systat
    13,    // daytime
    15,    // netstat
    17,    // qotd
    19,    // chargen
    20,    // ftp data
    21,    // ftp access
    22,    // ssh
    23,    // telnet
    25,    // smtp
    37,    // time
    42,    // name
    43,    // nicname
    53,    // domain
    69,    // tftp
    77,    // priv-rjs
    79,    // finger
    87,    // ttylink
    95,    // supdup
    101,   // hostriame
    102,   // iso-tsap
    103,   // gppitnp
    104,   // acr-nema
    109,   // pop2
    110,   // pop3
    111,   // sunrpc
    113,   // auth
    115,   // sftp
    117,   // uucp-path
    119,   // nntp
    123,   // NTP
    135,   // loc-srv / epmap
    137,   // netbios
    139,   // netbios
    143,   // imap2
    161,   // snmp
    179,   // BGP
    389,   // ldap
    427,   // SLP (Also used by Apple Filing Protocol)
    465,   // smtp+ssl
    512,   // print / exec
    513,   // login
    514,   // shell
    515,   // printer
    526,   // tempo
    530,   // courier
    531,   // chat
    532,   // netnews
    540,   // uucp
    548,   // AFP (Apple Filing Protocol)
    554,   // rtsp
    556,   // remotefs
    563,   // nntp+ssl
    587,   // smtp (rfc6409)
    601,   // syslog-conn (rfc3195)
    636,   // ldap+ssl
    989,   // ftps-data
    990,   // ftps
    993,   // ldap+ssl
    995,   // pop3+ssl
    1719,  // h323gatestat
    1720,  // h323hostcall
    1723,  // pptp
    2049,  // nfs
    3659,  // apple-sasl / PasswordServer
    4045,  // lockd
    5060,  // sip
    5061,  // sips
    6000,  // X11
    6566,  // sane-port
    6665,  // Alternate IRC [Apple addition]
    6666,  // Alternate IRC [Apple addition]
    6667,  // Standard IRC [Apple addition]
    6668,  // Alternate IRC [Apple addition]
    6669,  // Alternate IRC [Apple addition]
    6697,  // IRC + TLS
    10080, // Amanda
];

pub fn isUnsafePort(port: u16): bool {
    let lo: usize = 0;
    let hi: usize = UNSAFE_PORTS.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const v = UNSAFE_PORTS[mid];
        if (v == port) return true;
        if (v < port) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return false;
}

pub fn isSafePort(port: u16): bool {
    return !isUnsafePort(port);
}

pub error GetPortError {
    UnableToFindPort,
    UnableToFindRandomPort,
    TimeoutWaitingForPort,
    InvalidPort,
    OutOfMemory,
}

pub struct GetPortOptions {
    pub port: u16? = null,
    pub ports: []const u16 = &.{},
    pub port_range: ([2]u16)? = null,
    pub alternative_port_range: ([2]u16)? = null,
    pub host: ([]const u8)? = null,
    pub is_public: bool = false,
    pub random: bool? = null,
    pub verbose: bool = false,
}

pub struct WaitForPortOptions {
    pub host: ([]const u8)? = null,
    pub delay_ms: u64 = 500,
    pub retries: usize = 4,
}

pub struct SocketAddressOptions {
    pub name: []const u8 = "get-port",
    pub pid: bool = false,
    pub random: bool = false,
}

fn logVerbose(verbose: bool, msg: []const u8) {
    if (verbose) {
        std.debug.print("[get-port] {s}\n", .{msg});
    }
}

pub fn generateRange(alloc: std.mem.Allocator, start_port: u16, end_port: u16): ([]u16)!GetPortError {
    if (end_port < start_port) {
        return unsafe { alloc.alloc(u16, 0) } catch return GetPortError.OutOfMemory;
    }
    const count: usize = (end_port - start_port) as usize + 1;
    let out = unsafe { alloc.alloc(u16, count) } catch return GetPortError.OutOfMemory;
    for (i of 0..count) {
        out[i] = start_port + (i as u16);
    }
    return out;
}

pub fn isValidHostname(hostname: []const u8): bool {
    if (hostname.len == 0 || hostname.len > 63) {
        return false;
    }
    if (hostname[0] == '-' || hostname[hostname.len - 1] == '-') {
        return false;
    }
    for (i of 0..hostname.len) {
        const c = hostname[i];
        const ok = isAlpha(c) || isDigit(c) || c == '.' || c == ':' || c == '-';
        if (!ok) return false;
    }
    return true;
}

pub fn validateHostname(hostname: ([]const u8)?, is_public: bool, verbose: bool): ([]const u8)? {
    if (h := hostname) {
        if (h.len > 0 && !isValidHostname(h)) {
            const fallback: []const u8 = if (is_public) "0.0.0.0" else "127.0.0.1";
            logVerbose(verbose, "Invalid hostname; using fallback host");
            return fallback;
        }
        if (h.len == 0) return null;
        return h;
    }
    return null;
}

pub fn fmtOnHost(alloc: std.mem.Allocator, hostname: ([]const u8)?): ([]u8)!GetPortError {
    if (h := hostname) {
        if (h.len > 0) {
            return std.fmt.allocPrint(alloc, "on host \"{s}\"", .{h}) catch return GetPortError.OutOfMemory;
        }
    }
    return unsafe { alloc.dupe(u8, "on any host") } catch return GetPortError.OutOfMemory;
}

fn getEnvSlice(key: [*:0]const u8): ([]const u8)? {
    if (ptr := std.c.getenv(key)) {
        const s = std.mem.span(ptr);
        if (s.len > 0) return s;
    }
    return null;
}

fn parseHostToIpv4(host: ([]const u8)?): Ipv4Addr? {
    const h = host orelse return Ipv4Addr{ octets: [ 0, 0, 0, 0 ] };
    if (h.len == 0 || std.mem.eql(u8, h, "0.0.0.0")) {
        return Ipv4Addr{ octets: [ 0, 0, 0, 0 ] };
    }
    if (std.mem.eql(u8, h, "localhost") || std.mem.eql(u8, h, "127.0.0.1")) {
        return Ipv4Addr{ octets: [ 127, 0, 0, 1 ] };
    }
    return Ipv4Addr.parse(h);
}

pub fn tryPort(port: u16, host: ([]const u8)?): u16? {
    const ip = parseHostToIpv4(host) orelse Ipv4Addr{ octets: [ 127, 0, 0, 1 ] };
    const octets = ip.octets;
    const fd = std.c.socket(std.c.AF.INET, std.c.SOCK.STREAM | std.c.SOCK.CLOEXEC, std.c.IPPROTO.TCP);
    if (fd < 0) return null;
    defer { * = std.c.close(fd); }

    const addr_u32: u32 = ((octets[0] as u32)) |
        ((octets[1] as u32) << 8) |
        ((octets[2] as u32) << 16) |
        ((octets[3] as u32) << 24);

    let sa = std.mem.zeroes(std.posix.sockaddr.in);
    sa.family = std.c.AF.INET;
    sa.port = std.mem.nativeToBig(u16, port);
    sa.addr = addr_u32;
    const sa_len: std.posix.socklen_t = @sizeOf(std.posix.sockaddr.in);

    if (std.c.bind(fd, unsafe { @ptrCast(&sa) }, sa_len) != 0) return null;
    if (std.c.listen(fd, 1) != 0) return null;

    let bound_sa = sa;
    let bound_len: std.posix.socklen_t = sa_len;
    if (std.c.getsockname(fd, unsafe { @ptrCast(&bound_sa) }, &bound_len) != 0) return null;
    const bound_port = std.mem.bigToNative(u16, bound_sa.port);
    if (!isSafePort(bound_port)) {
        return null;
    }
    return bound_port;
}

pub fn getLocalHosts(alloc: std.mem.Allocator, additional: []const ([]const u8)?): ([]([]const u8)?)!GetPortError {
    let list: std.ArrayListUnmanaged(([]const u8)?) = .empty;
    for (i of 0..additional.len) {
        const candidate = additional[i];
        let dup = false;
        for (j of 0..list.items.len) {
            const existing = list.items[j];
            if (candidate == null && existing == null) {
                dup = true;
                break;
            }
            if (candidate != null && existing != null && std.mem.eql(u8, candidate.?, existing.?)) {
                dup = true;
                break;
            }
        }
        if (!dup) {
            list.append(alloc, candidate) catch return GetPortError.OutOfMemory;
        }
    }
    return list.toOwnedSlice(alloc) catch return GetPortError.OutOfMemory;
}

pub fn findPort(ports: []const u16, host: ([]const u8)?): u16? {
    for (i of 0..ports.len) {
        if (found := tryPort(ports[i], host)) {
            return found;
        }
    }
    return null;
}

pub fn checkPortHosts(port: u16, hosts: []const ([]const u8)?, verbose: bool): u16? {
    let target_port = port;
    for (i of 0..hosts.len) {
        const h = hosts[i];
        const res = tryPort(target_port, h) orelse {
            if (target_port < 1024 && verbose) {
                logVerbose(verbose, "Unable to listen to privileged port");
            }
            return null;
        };
        if (target_port == 0 && res != 0) {
            target_port = res;
        }
    }
    return target_port;
}

pub fn checkPort(port: u16, host: ([]const u8)?, verbose: bool): u16? {
    if (host == null) {
        const default_hosts: [2]([]const u8)? = [ null, "0.0.0.0" ];
        return checkPortHosts(port, &default_hosts, verbose);
    }
    return tryPort(port, host);
}

pub fn getRandomPort(host: ([]const u8)?): u16!GetPortError {
    const port = checkPort(0, host, false) orelse return GetPortError.UnableToFindRandomPort;
    return port;
}

fn parseEnvPort(): u16? {
    const raw = getEnvSlice("PORT") orelse return null;
    return std.fmt.parseInt(u16, raw, 10) catch return null;
}

pub fn getPort(alloc: std.mem.Allocator, user_opts: GetPortOptions): u16!GetPortError {
    const env_port = parseEnvPort();
    const resolved_port: u16 = user_opts.port orelse env_port orelse 0;
    const user_specified_any = (user_opts.port != null && user_opts.port.? != 0) ||
        user_opts.ports.len > 0 ||
        user_opts.port_range != null;

    const want_random = user_opts.random orelse (resolved_port == 0);
    const raw_host = user_opts.host orelse getEnvSlice("HOST");
    const host = validateHostname(raw_host, user_opts.is_public, user_opts.verbose);

    if (want_random && !user_specified_any) {
        return getRandomPort(host);
    }

    let ports_to_check = ManagedVec<u16>.init(alloc);

    if (resolved_port != 0) {
        if (isSafePort(resolved_port)) {
            ports_to_check.push(resolved_port) catch return GetPortError.OutOfMemory;
        } else {
            logVerbose(user_opts.verbose, "Ignoring unsafe port");
        }
    }
    for (i of 0..user_opts.ports.len) {
        const p = user_opts.ports[i];
        if (p == 0) continue;
        if (isSafePort(p)) {
            ports_to_check.push(p) catch return GetPortError.OutOfMemory;
        } else {
            logVerbose(user_opts.verbose, "Ignoring unsafe port");
        }
    }
    if (pr := user_opts.port_range) {
        const range = try generateRange(alloc, pr[0], pr[1]);
        defer { unsafe { alloc.free(range); } }
        for (i of 0..range.len) {
            const p = range[i];
            if (p != 0 && isSafePort(p)) {
                ports_to_check.push(p) catch return GetPortError.OutOfMemory;
            }
        }
    }
    if (ports_to_check.items.len == 0) {
        ports_to_check.push(3000) catch return GetPortError.OutOfMemory;
    }

    let available = findPort(ports_to_check.items, host);
    const default_alt: [2]u16 = [ 3000, 3100 ];
    const alt_range: ([2]u16)? = user_opts.alternative_port_range orelse (if (user_specified_any) null else default_alt);
    if (available == null) {
        if (ar := alt_range) {
            const alt = try generateRange(alloc, ar[0], ar[1]);
            defer { unsafe { alloc.free(alt); } }
            available = findPort(alt, host);
        }
    }
    if (available == null && (user_opts.random == null || user_opts.random.?)) {
        available = getRandomPort(host) catch null;
    }
    if (found := available) {
        return found;
    }
    return GetPortError.UnableToFindPort;
}

pub fn waitForPort(port: u16, opts: WaitForPortOptions): void!GetPortError {
    const delay_ms = if (opts.delay_ms > 0) opts.delay_ms else 500;
    const retries = if (opts.retries > 0) opts.retries else 4;
    let remaining = retries;
    while (remaining > 0) : (remaining -= 1) {
        if (tryPort(port, opts.host) == null) {
            return;
        }
        if (remaining > 1) {
            let ts = std.mem.zeroes(std.os.linux.timespec);
            ts.sec = @intCast(delay_ms / 1000);
            ts.nsec = @intCast((delay_ms % 1000) * 1_000_000);
            * = std.os.linux.nanosleep(&ts, null);
        }
    }
    return GetPortError.TimeoutWaitingForPort;
}

let socket_rand_counter: u64 = 1337;

pub fn getSocketAddress(alloc: std.mem.Allocator, opts: SocketAddressOptions): ([]u8)!GetPortError {
    let buf = OwnedBytes.init(alloc);

    const base_name = if (opts.name.len > 0) opts.name else "get-port";
    buf.appendSlice(base_name) catch return GetPortError.OutOfMemory;

    if (opts.pid) {
        const pid_val = std.os.linux.getpid();
        const pid_str = std.fmt.allocPrint(alloc, "-{d}", .{pid_val}) catch return GetPortError.OutOfMemory;
        defer { unsafe { alloc.free(pid_str); } }
        buf.appendSlice(pid_str) catch return GetPortError.OutOfMemory;
    }
    if (opts.random) {
        socket_rand_counter = (socket_rand_counter * 1103515245 + 12345) % 10000;
        const rnd_str = std.fmt.allocPrint(alloc, "-{d}", .{socket_rand_counter}) catch return GetPortError.OutOfMemory;
        defer { unsafe { alloc.free(rnd_str); } }
        buf.appendSlice(rnd_str) catch return GetPortError.OutOfMemory;
    }
    buf.appendSlice(".sock") catch return GetPortError.OutOfMemory;

    const tmp_dir = getEnvSlice("TMPDIR") orelse "/tmp";
    return std.fs.path.join(alloc, &.{ tmp_dir, buf.items }) catch return GetPortError.OutOfMemory;
}

pub fn cleanSocket(path: []const u8) {
    if (path.len == 0 || path[0] == 0 || startsWithBytes(path, "\\\\.\\pipe")) {
        return;
    }
    const io = std.Io.Threaded.global_single_threaded.io();
    std.Io.Dir.cwd().deleteFile(io, path) catch {};
}

pub fn isSocketSupported(alloc: std.mem.Allocator): bool {
    const addr = getSocketAddress(alloc, SocketAddressOptions{ name: "get-port", random: true }) catch return false;
    defer { unsafe { alloc.free(addr); } }
    const fd = std.c.socket(std.c.AF.UNIX, std.c.SOCK.STREAM | std.c.SOCK.CLOEXEC, 0);
    if (fd < 0) return false;
    defer { * = std.c.close(fd); }
    defer cleanSocket(addr);

    if (addr.len >= 104) return false;
    let sa = std.mem.zeroes(std.posix.sockaddr.un);
    sa.family = std.c.AF.UNIX;
    @memcpy(sa.path[0..addr.len], addr);
    return std.c.bind(fd, unsafe { @ptrCast(&sa) }, @sizeOf(std.posix.sockaddr.un)) == 0;
}
