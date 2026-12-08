// net2/src/ext.cp — High-level socket configuration profiles, keepalive tuning, and address resolution
const std = @import("std");
import { Net2Error, Duration, SocketAddr, SocketAddrV4, SocketAddrV6 } from "./utils.cp";
import { TcpBuilder, TcpStream, TcpListener } from "./tcp.cp";
import { UdpBuilder, UdpSocket } from "./udp.cp";
import { UnixTcpStreamExt } from "./unix.cp";

/// Structured TCP keepalive configuration profile.
pub struct TcpKeepaliveConfig {
    idle_secs: u32,
    interval_secs: u32?,
    retries: u32?,

    pub static fn withIdle(idle_secs: u32): TcpKeepaliveConfig {
        return TcpKeepaliveConfig {
            idle_secs: idle_secs,
            interval_secs: null,
            retries: null,
        };
    }

    pub fn withInterval(interval_secs: u32): TcpKeepaliveConfig {
        return TcpKeepaliveConfig {
            idle_secs: _.idle_secs,
            interval_secs: interval_secs,
            retries: _.retries,
        };
    }

    pub fn withRetries(retries: u32): TcpKeepaliveConfig {
        return TcpKeepaliveConfig {
            idle_secs: _.idle_secs,
            interval_secs: _.interval_secs,
            retries: retries,
        };
    }

    pub fn applyTo(stream: TcpStream): !void {
        try stream.setKeepalive(Duration.fromSecs(@intCast(_.idle_secs)));
        if (iv := _.interval_secs) {
            try UnixTcpStreamExt.setKeepaliveInterval(stream, iv);
        }
        if (rt := _.retries) {
            try UnixTcpStreamExt.setKeepaliveRetries(stream, rt);
        }
    }
}

/// Reusable socket tuning profile applicable to `TcpStream` or `UdpSocket`.
pub struct SocketProfile {
    nodelay: bool?,
    reuse_addr: bool,
    reuse_port: bool,
    recv_buf_size: usize?,
    send_buf_size: usize?,
    read_timeout: Duration?,
    write_timeout: Duration?,
    ttl: u32?,
    linger: Duration?,
    nonblocking: bool,

    pub static fn defaultProfile(): SocketProfile {
        return SocketProfile {
            nodelay: null,
            reuse_addr: true,
            reuse_port: false,
            recv_buf_size: null,
            send_buf_size: null,
            read_timeout: null,
            write_timeout: null,
            ttl: null,
            linger: null,
            nonblocking: false,
        };
    }

    pub static fn lowLatency(): SocketProfile {
        return SocketProfile {
            nodelay: true,
            reuse_addr: true,
            reuse_port: true,
            recv_buf_size: 65536,
            send_buf_size: 65536,
            read_timeout: Duration.fromSecs(5),
            write_timeout: Duration.fromSecs(5),
            ttl: 64,
            linger: null,
            nonblocking: false,
        };
    }

    pub static fn highThroughput(): SocketProfile {
        return SocketProfile {
            nodelay: false,
            reuse_addr: true,
            reuse_port: true,
            recv_buf_size: 262144,
            send_buf_size: 262144,
            read_timeout: Duration.fromSecs(30),
            write_timeout: Duration.fromSecs(30),
            ttl: 64,
            linger: null,
            nonblocking: false,
        };
    }

    pub fn applyToTcpStream(stream: TcpStream): !void {
        if (nd := _.nodelay) try stream.setNodelay(nd);
        if (rb := _.recv_buf_size) try stream.setRecvBufferSize(rb);
        if (sb := _.send_buf_size) try stream.setSendBufferSize(sb);
        if (_.read_timeout != null) try stream.setReadTimeout(_.read_timeout);
        if (_.write_timeout != null) try stream.setWriteTimeout(_.write_timeout);
        if (t := _.ttl) try stream.setTtl(t);
        if (_.linger != null) try stream.setLinger(_.linger);
        if (_.nonblocking) try stream.setNonblocking(true);
    }

    pub fn applyToTcpBuilder(builder: *TcpBuilder): !void {
        * = try builder.reuseAddress(_.reuse_addr);
        if (_.reuse_port) * = try builder.reusePort(true);
        if (t := _.ttl) * = try builder.ttl(t);
    }

    pub fn applyToUdpSocket(sock: UdpSocket): !void {
        if (rb := _.recv_buf_size) try sock.setRecvBufferSize(rb);
        if (sb := _.send_buf_size) try sock.setSendBufferSize(sb);
        if (_.read_timeout != null) try sock.setReadTimeout(_.read_timeout);
        if (_.write_timeout != null) try sock.setWriteTimeout(_.write_timeout);
        if (t := _.ttl) try sock.setTtl(t);
        if (_.nonblocking) try sock.setNonblocking(true);
    }

    pub fn applyToUdpBuilder(builder: *UdpBuilder): !void {
        * = try builder.reuseAddress(_.reuse_addr);
        if (_.reuse_port) * = try builder.reusePort(true);
        if (t := _.ttl) * = try builder.ttl(t);
    }
}

/// Resolve a `"host:port"` string (supporting `"localhost:port"`, IPv4, IPv6, and comma-separated fallbacks)
/// into a list of candidate `SocketAddr`s.
pub fn resolveSocketAddrs(alloc: std.mem.Allocator, spec: []const u8): ![]SocketAddr {
    let out = std.ArrayListUnmanaged(SocketAddr).empty;
    errdefer out.deinit(alloc);

    let it = std.mem.splitScalar(u8, spec, ',');
    while (raw := it.next()) {
        const item = std.mem.trim(u8, raw, " \t\r\n");
        if (item.len == 0) continue;
        if (std.mem.startsWith(u8, item, "localhost:")) {
            const port = std.fmt.parseInt(u16, item[10..], 10) catch return Net2Error.InvalidAddress;
            try out.append(alloc, SocketAddr.fromV4(SocketAddrV4.localhost(port)));
            try out.append(alloc, SocketAddr.fromV6(SocketAddrV6.localhost(port)));
        } else {
            const addr = try SocketAddr.parse(item);
            try out.append(alloc, addr);
        }
    }
    if (out.items.len == 0) return Net2Error.InvalidAddress;
    return out.toOwnedSlice(alloc);
}

/// Connect to the first reachable `SocketAddr` in `addrs`, returning the connected `TcpStream`.
pub fn connectFirstAvailable(addrs: []const SocketAddr): !TcpStream {
    let last_err: Net2Error = Net2Error.InvalidAddress;
    for (addr of addrs) {
        const s = TcpStream.connect(addr) catch {
            last_err = Net2Error.ConnectFailed;
            continue;
        };
        return s;
    }
    return last_err;
}

/// Bind a `TcpListener` using `TcpBuilder` with `SO_REUSEADDR` and `backlog` to `addr`.
pub fn bindReusableTcpListener(addr: SocketAddr, backlog: i32): !TcpListener {
    let builder = if (addr.isIpv4()) try TcpBuilder.newV4() else try TcpBuilder.newV6();
    errdefer builder.close();
    * = try builder.reuseAddress(true);
    * = try builder.bind(addr);
    return builder.listen(backlog);
}

/// Bind a `UdpSocket` using `UdpBuilder` with `SO_REUSEADDR` to `addr`.
pub fn bindReusableUdpSocket(addr: SocketAddr): !UdpSocket {
    let builder = if (addr.isIpv4()) try UdpBuilder.newV4() else try UdpBuilder.newV6();
    errdefer builder.close();
    * = try builder.reuseAddress(true);
    return builder.bind(addr);
}
