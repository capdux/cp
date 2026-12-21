// Socket address representations, POSIX sockaddr codecs, Shutdown, and address resolution.
// Ported 1:1 from crates.io/async-net@2.0.0 src/addr.rs.

import { Ipv4Addr, Ipv6Addr, AddressFamily } from "cap:net";
import { bytesEq } from "cap:bin";

const std = @import("std");
const c = std.c;

pub const AF_UNIX_VAL: u16 = 1;
pub const AF_INET_VAL: u16 = 2;
pub const AF_INET6_VAL: u16 = 10;
pub const SOCK_STREAM_VAL: c_uint = 1;
pub const SOCK_DGRAM_VAL: c_uint = 2;
pub const SOCK_NONBLOCK_VAL: c_uint = 0o4000;
pub const SOCK_CLOEXEC_VAL: c_uint = 0o2000000;
pub const SOL_SOCKET_VAL: c_int = 1;
pub const SO_REUSEADDR_VAL: u32 = 2;
pub const SO_BROADCAST_VAL: u32 = 6;
pub const SO_ERROR_VAL: u32 = 4;
pub const IPPROTO_IP_VAL: c_int = 0;
pub const IPPROTO_TCP_VAL: c_int = 6;
pub const IP_TTL_VAL: u32 = 2;
pub const IP_MULTICAST_TTL_VAL: u32 = 33;
pub const IP_MULTICAST_LOOP_VAL: u32 = 34;
pub const IP_ADD_MEMBERSHIP_VAL: u32 = 35;
pub const IP_DROP_MEMBERSHIP_VAL: u32 = 36;
pub const TCP_NODELAY_VAL: u32 = 1;
pub const MSG_PEEK_VAL: u32 = 2;
pub const MSG_NOSIGNAL_VAL: u32 = 0x4000;
pub const F_GETFL_VAL: c_int = 3;
pub const F_SETFL_VAL: c_int = 4;
pub const O_NONBLOCK_VAL: c_int = 0o4000;
pub const POLLIN_VAL: i16 = 0x0001;
pub const POLLOUT_VAL: i16 = 0x0004;
pub const EINTR_VAL: c_int = 4;
pub const EAGAIN_VAL: c_int = 11;
pub const EINPROGRESS_VAL: c_int = 115;

/// Shutdown direction matching `std::net::Shutdown` / `async_net::Shutdown`.
pub enum Shutdown {
    Read,
    Write,
    Both,

    pub fn toPosix(): c_int {
        switch (_) {
            Shutdown.Read => return 0,
            Shutdown.Write => return 1,
            Shutdown.Both => return 2,
        }
    }
}

/// IPv4 socket address (`127.0.0.1:8080`).
pub struct SocketAddrV4 {
    pub ip: Ipv4Addr,
    pub port: u16,

    pub static fn init(ip: Ipv4Addr, port: u16): SocketAddrV4 {
        return SocketAddrV4 { ip: ip, port: port };
    }

    pub static fn fromOctets(a: u8, b: u8, c_b: u8, d: u8, port: u16): SocketAddrV4 {
        return SocketAddrV4 { ip: Ipv4Addr.init(a, b, c_b, d), port: port };
    }

    pub fn toPosix(): c.sockaddr.in {
        let sa: c.sockaddr.in = unsafe { std.mem.zeroes(c.sockaddr.in) };
        sa.family = AF_INET_VAL;
        sa.port = std.mem.nativeToBig(u16, _.port);
        const oct = _.ip.octets;
        sa.addr = @as(u32, oct[0]) | (@as(u32, oct[1]) << 8) | (@as(u32, oct[2]) << 16) | (@as(u32, oct[3]) << 24);
        return sa;
    }

    pub static fn fromPosix(sa: c.sockaddr.in): SocketAddrV4 {
        const a: u8 = @truncate(sa.addr & 0xff);
        const b: u8 = @truncate((sa.addr >> 8) & 0xff);
        const c_b: u8 = @truncate((sa.addr >> 16) & 0xff);
        const d: u8 = @truncate((sa.addr >> 24) & 0xff);
        return SocketAddrV4 {
            ip: Ipv4Addr.init(a, b, c_b, d),
            port: std.mem.bigToNative(u16, sa.port),
        };
    }

    pub fn eql(other: SocketAddrV4): bool {
        return _.port == other.port and bytesEq(_.ip.octets[0..], other.ip.octets[0..]);
    }
}

/// IPv6 socket address (`[::1]:8080`).
pub struct SocketAddrV6 {
    pub octets: [16]u8,
    pub port: u16,
    pub flowinfo: u32,
    pub scope_id: u32,

    pub static fn init(octets: [16]u8, port: u16, flowinfo: u32, scope_id: u32): SocketAddrV6 {
        return SocketAddrV6 { octets: octets, port: port, flowinfo: flowinfo, scope_id: scope_id };
    }

    pub static fn loopback(port: u16): SocketAddrV6 {
        let oct: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1];
        return SocketAddrV6.init(oct, port, 0, 0);
    }

    pub static fn unspecified(port: u16): SocketAddrV6 {
        let oct: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        return SocketAddrV6.init(oct, port, 0, 0);
    }

    pub fn toPosix(): c.sockaddr.in6 {
        let sa: c.sockaddr.in6 = unsafe { std.mem.zeroes(c.sockaddr.in6) };
        sa.family = AF_INET6_VAL;
        sa.port = std.mem.nativeToBig(u16, _.port);
        sa.flowinfo = std.mem.nativeToBig(u32, _.flowinfo);
        sa.addr = _.octets;
        sa.scope_id = _.scope_id;
        return sa;
    }

    pub static fn fromPosix(sa: c.sockaddr.in6): SocketAddrV6 {
        return SocketAddrV6 {
            octets: sa.addr,
            port: std.mem.bigToNative(u16, sa.port),
            flowinfo: std.mem.bigToNative(u32, sa.flowinfo),
            scope_id: sa.scope_id,
        };
    }

    pub fn eql(other: SocketAddrV6): bool {
        return _.port == other.port and _.scope_id == other.scope_id and bytesEq(_.octets[0..], other.octets[0..]);
    }
}

/// Discriminant for `SocketAddr`.
pub enum SocketAddrKind {
    V4,
    V6,
}

/// Unified IPv4 / IPv6 socket address (`async_net::SocketAddr`).
pub struct SocketAddr {
    pub kind: SocketAddrKind,
    pub v4: SocketAddrV4,
    pub v6: SocketAddrV6,

    pub static fn fromV4(v4: SocketAddrV4): SocketAddr {
        return SocketAddr {
            kind: SocketAddrKind.V4,
            v4: v4,
            v6: SocketAddrV6.unspecified(0),
        };
    }

    pub static fn fromV6(v6: SocketAddrV6): SocketAddr {
        return SocketAddr {
            kind: SocketAddrKind.V6,
            v4: SocketAddrV4.fromOctets(0, 0, 0, 0, 0),
            v6: v6,
        };
    }

    pub static fn ipv4(a: u8, b: u8, c_b: u8, d: u8, p: u16): SocketAddr {
        return SocketAddr.fromV4(SocketAddrV4.fromOctets(a, b, c_b, d, p));
    }

    pub static fn loopbackV4(p: u16): SocketAddr {
        return SocketAddr.fromV4(SocketAddrV4.init(Ipv4Addr.loopback(), p));
    }

    pub static fn loopbackV6(p: u16): SocketAddr {
        return SocketAddr.fromV6(SocketAddrV6.loopback(p));
    }

    pub fn isIpv4(): bool { return _.kind == SocketAddrKind.V4; }
    pub fn isIpv6(): bool { return _.kind == SocketAddrKind.V6; }

    pub fn port(): u16 {
        if (_.kind == SocketAddrKind.V4) return _.v4.port;
        return _.v6.port;
    }

    pub fn setPort(*_, p: u16) {
        if (_.kind == SocketAddrKind.V4) {
            _.v4.port = p;
        } else {
            _.v6.port = p;
        }
    }

    pub fn eql(other: SocketAddr): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == SocketAddrKind.V4) return _.v4.eql(other.v4);
        return _.v6.eql(other.v6);
    }

    /// Parse `"127.0.0.1:8080"` or `"[::1]:8080"` into a `SocketAddr`.
    pub static fn parse(text: []const u8): SocketAddr? {
        if (text.len == 0) return null;
        if (text[0] == '[') {
            const close_idx = std.mem.indexOfScalar(u8, text, ']') orelse return null;
            if (close_idx + 2 >= text.len or text[close_idx + 1] != ':') return null;
            const ip_str = text[1..close_idx];
            const port_str = text[close_idx + 2 ..];
            const p: u16 = std.fmt.parseInt(u16, port_str, 10) catch return null;
            const oct = parseIpv6Octets(ip_str) orelse return null;
            return SocketAddr.fromV6(SocketAddrV6.init(oct, p, 0, 0));
        }
        const colon = std.mem.lastIndexOfScalar(u8, text, ':') orelse return null;
        const ip_str = text[0..colon];
        const port_str = text[colon + 1 ..];
        const p: u16 = std.fmt.parseInt(u16, port_str, 10) catch return null;
        const v4 = Ipv4Addr.parse(ip_str) orelse return null;
        return SocketAddr.fromV4(SocketAddrV4.init(v4, p));
    }

    /// Format as `"a.b.c.d:port"` or `"[xxxx:...]:port"`.
    pub fn formatAlloc(allocator: std.mem.Allocator): ![]u8 {
        if (_.kind == SocketAddrKind.V4) {
            const o = _.v4.ip.octets;
            return try std.fmt.allocPrint(allocator, "{d}.{d}.{d}.{d}:{d}", .{ o[0], o[1], o[2], o[3], _.v4.port });
        }
        const b = _.v6.octets;
        const g0 = (@as(u16, b[0]) << 8) | b[1];
        const g1 = (@as(u16, b[2]) << 8) | b[3];
        const g2 = (@as(u16, b[4]) << 8) | b[5];
        const g3 = (@as(u16, b[6]) << 8) | b[7];
        const g4 = (@as(u16, b[8]) << 8) | b[9];
        const g5 = (@as(u16, b[10]) << 8) | b[11];
        const g6 = (@as(u16, b[12]) << 8) | b[13];
        const g7 = (@as(u16, b[14]) << 8) | b[15];
        return try std.fmt.allocPrint(
            allocator,
            "[{x}:{x}:{x}:{x}:{x}:{x}:{x}:{x}]:{d}",
            .{ g0, g1, g2, g3, g4, g5, g6, g7, _.v6.port },
        );
    }
}

/// Parse an IPv6 address literal (including `::` zero-compression) into 16 network-order bytes.
pub fn parseIpv6Octets(text: []const u8): ([16]u8)? {
    if (text.len == 0) return null;
    let out: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    if (bytesEq(text, "::")) return out;
    if (bytesEq(text, "::1")) {
        out[15] = 1;
        return out;
    }

    let head: [8]u16 = [0, 0, 0, 0, 0, 0, 0, 0];
    let head_len: usize = 0;
    let tail: [8]u16 = [0, 0, 0, 0, 0, 0, 0, 0];
    let tail_len: usize = 0;
    let saw_double: bool = false;

    let i: usize = 0;
    while (i < text.len) {
        if (i + 1 < text.len and text[i] == ':' and text[i + 1] == ':') {
            if (saw_double) return null;
            saw_double = true;
            i += 2;
            continue;
        }
        if (text[i] == ':') {
            i += 1;
            continue;
        }
        let j = i;
        while (j < text.len and text[j] != ':') {
            j += 1;
        }
        const seg = text[i..j];
        if (seg.len == 0 or seg.len > 4) return null;
        const val: u16 = std.fmt.parseInt(u16, seg, 16) catch return null;
        if (!saw_double) {
            if (head_len >= 8) return null;
            head[head_len] = val;
            head_len += 1;
        } else {
            if (tail_len >= 8) return null;
            tail[tail_len] = val;
            tail_len += 1;
        }
        i = j;
    }

    if (!saw_double and head_len != 8) return null;
    if (head_len + tail_len > 8) return null;

    let k: usize = 0;
    while (k < head_len) {
        out[k * 2] = @truncate(head[k] >> 8);
        out[k * 2 + 1] = @truncate(head[k] & 0xff);
        k += 1;
    }
    const tail_start = 8 - tail_len;
    let t: usize = 0;
    while (t < tail_len) {
        out[(tail_start + t) * 2] = @truncate(tail[t] >> 8);
        out[(tail_start + t) * 2 + 1] = @truncate(tail[t] & 0xff);
        t += 1;
    }
    return out;
}

/// Convert a POSIX `sockaddr.storage` back into `SocketAddr`.
pub fn socketAddrFromStorage(storage: *const c.sockaddr.storage): !SocketAddr {
    if (storage.family == AF_INET_VAL) {
        const sa_in: *const c.sockaddr.in = unsafe { @ptrCast(@alignCast(storage)) };
        return SocketAddr.fromV4(SocketAddrV4.fromPosix(sa_in.*));
    }
    if (storage.family == AF_INET6_VAL) {
        const sa_in6: *const c.sockaddr.in6 = unsafe { @ptrCast(@alignCast(storage)) };
        return SocketAddr.fromV6(SocketAddrV6.fromPosix(sa_in6.*));
    }
    return error.UnsupportedAddressFamily;
}

/// Owned list of resolved `SocketAddr` entries (`async_net::resolve`).
pub struct ResolvedAddrs {
    pub allocator: std.mem.Allocator,
    pub items: []SocketAddr,

    pub fn deinit(*_) {
        if (_.items.len > 0) unsafe { _.allocator.free(_.items); }
        _.items = &.{};
    }

    pub fn len(): usize { return _.items.len; }
}

/// Resolve a `"host:port"` string or numeric socket address into one or more `SocketAddr`s (`async_net::resolve`).
pub fn resolve(allocator: std.mem.Allocator, addr_str: []const u8): !ResolvedAddrs {
    if (direct := SocketAddr.parse(addr_str)) {
        let arr = try unsafe { allocator.alloc(SocketAddr, 1) };
        arr[0] = direct;
        return ResolvedAddrs { allocator: allocator, items: arr };
    }
    const colon = std.mem.lastIndexOfScalar(u8, addr_str, ':') orelse return error.InvalidAddress;
    const host = addr_str[0..colon];
    const port_str = addr_str[colon + 1 ..];
    const port: u16 = std.fmt.parseInt(u16, port_str, 10) catch return error.InvalidPort;
    return try resolveHostPort(allocator, host, port);
}

/// Resolve `(host, port)` into `ResolvedAddrs` (fast-path for `localhost` and numeric IPs).
pub fn resolveHostPort(allocator: std.mem.Allocator, host: []const u8, port: u16): !ResolvedAddrs {
    if (v4 := Ipv4Addr.parse(host)) {
        let arr = try unsafe { allocator.alloc(SocketAddr, 1) };
        arr[0] = SocketAddr.fromV4(SocketAddrV4.init(v4, port));
        return ResolvedAddrs { allocator: allocator, items: arr };
    }
    if (oct := parseIpv6Octets(host)) {
        let arr = try unsafe { allocator.alloc(SocketAddr, 1) };
        arr[0] = SocketAddr.fromV6(SocketAddrV6.init(oct, port, 0, 0));
        return ResolvedAddrs { allocator: allocator, items: arr };
    }
    if (bytesEq(host, "localhost")) {
        let arr = try unsafe { allocator.alloc(SocketAddr, 1) };
        arr[0] = SocketAddr.loopbackV4(port);
        return ResolvedAddrs { allocator: allocator, items: arr };
    }
    // Fallback to POSIX getaddrinfo
    let zhost = try unsafe { allocator.allocSentinel(u8, host.len, 0) };
    defer { unsafe { allocator.free(zhost); } }
    std.mem.copyForwards(u8, zhost[0..host.len], host);
    let hints: c.addrinfo = unsafe { std.mem.zeroes(c.addrinfo) };
    hints.family = 0;
    hints.socktype = @intCast(SOCK_STREAM_VAL);
    let res: (*c.addrinfo)? = null;
    const rc = unsafe { c.getaddrinfo(zhost.ptr, null, &hints, &res) };
    if (@intFromEnum(rc) != 0 or res == null) return error.AddressResolutionFailed;
    defer unsafe { c.freeaddrinfo(res.?); }

    let list = std.ArrayListUnmanaged(SocketAddr).empty;
    errdefer list.deinit(allocator);
    let cur = res;
    while (cur != null) {
        const ai = cur.?;
        if (ai.addr != null) {
            if (ai.family == AF_INET_VAL) {
                const sin: *const c.sockaddr.in = unsafe { @ptrCast(@alignCast(ai.addr.?)) };
                let v4 = SocketAddrV4.fromPosix(sin.*);
                v4.port = port;
                try list.append(allocator, SocketAddr.fromV4(v4));
            } else if (ai.family == AF_INET6_VAL) {
                const sin6: *const c.sockaddr.in6 = unsafe { @ptrCast(@alignCast(ai.addr.?)) };
                let v6 = SocketAddrV6.fromPosix(sin6.*);
                v6.port = port;
                try list.append(allocator, SocketAddr.fromV6(v6));
            }
        }
        cur = ai.next;
    }
    if (list.items.len == 0) return error.AddressResolutionFailed;
    return ResolvedAddrs { allocator: allocator, items: try list.toOwnedSlice(allocator) };
}

/// Set or clear `O_NONBLOCK` on a POSIX socket descriptor.
pub fn setFdNonblocking(fd: i32, nonblocking: bool): !void {
    const flags = unsafe { c.fcntl(fd, F_GETFL_VAL, @as(c_int, 0)) };
    if (flags < 0) return error.FcntlFailed;
    const next = if (nonblocking) (flags | O_NONBLOCK_VAL) else (flags & ~O_NONBLOCK_VAL);
    if (unsafe { c.fcntl(fd, F_SETFL_VAL, next) } < 0) return error.FcntlFailed;
}

/// Poll a single socket FD for `POLLIN` or `POLLOUT` with a timeout in milliseconds (`-1` = infinite).
pub fn pollFd(fd: i32, events: i16, timeout_ms: i32): !bool {
    let pfd: c.pollfd = undefined;
    pfd.fd = fd;
    pfd.events = events;
    pfd.revents = 0;
    while (true) {
        const rc = unsafe { c.poll(@ptrCast(&pfd), 1, timeout_ms) };
        if (rc < 0) {
            const err_no = unsafe { c._errno().* };
            if (err_no == EINTR_VAL) continue;
            return error.PollFailed;
        }
        return rc > 0 and (pfd.revents & events) != 0;
    }
}

/// Query a socket's local address via `getsockname`.
pub fn fdLocalAddr(fd: i32): !SocketAddr {
    let storage: c.sockaddr.storage = unsafe { std.mem.zeroes(c.sockaddr.storage) };
    let len: c.socklen_t = @sizeOf(c.sockaddr.storage);
    if (unsafe { c.getsockname(fd, @ptrCast(&storage), &len) } != 0) return error.GetSockNameFailed;
    return try socketAddrFromStorage(&storage);
}

/// Query a socket's peer address via `getpeername`.
pub fn fdPeerAddr(fd: i32): !SocketAddr {
    let storage: c.sockaddr.storage = unsafe { std.mem.zeroes(c.sockaddr.storage) };
    let len: c.socklen_t = @sizeOf(c.sockaddr.storage);
    if (unsafe { c.getpeername(fd, @ptrCast(&storage), &len) } != 0) return error.GetPeerNameFailed;
    return try socketAddrFromStorage(&storage);
}

/// Set an `i32` socket option via `setsockopt`.
pub fn setSockOptInt(fd: i32, level: c_int, optname: u32, val: c_int): !void {
    let v = val;
    if (unsafe { c.setsockopt(fd, level, optname, @ptrCast(&v), @sizeOf(c_int)) } != 0) {
        return error.SetSockOptFailed;
    }
}

/// Get an `i32` socket option via `getsockopt`.
pub fn getSockOptInt(fd: i32, level: c_int, optname: u32): !c_int {
    let v: c_int = 0;
    let len: c.socklen_t = @sizeOf(c_int);
    if (unsafe { c.getsockopt(fd, level, optname, @ptrCast(&v), &len) } != 0) {
        return error.GetSockOptFailed;
    }
    return v;
}
