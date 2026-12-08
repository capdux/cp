// packages/tiny-http/src/connection.cp — SocketAddr, ConfigListenAddr, TcpListener, and Connection

const std = @import("std");
const builtin = @import("builtin");
import { TinyHttpError } from "./common.cp";
import { RefinedTcpStream, CustomStream } from "./util_queue.cp";

/// IPv4 socket address (`a.b.c.d:port`).
pub struct SocketAddr {
    pub ip: [4]u8 = [127, 0, 0, 1];
    pub port: u16 = 0;

    pub static fn init(a: u8, b: u8, c: u8, d: u8, port: u16): SocketAddr {
        return SocketAddr { ip: [a, b, c, d], port: port };
    }

    pub static fn localhost(port: u16): SocketAddr {
        return SocketAddr { ip: [127, 0, 0, 1], port: port };
    }

    pub static fn any(port: u16): SocketAddr {
        return SocketAddr { ip: [0, 0, 0, 0], port: port };
    }

    /// Parse `"127.0.0.1:8080"` or `"localhost:8080"` into a `SocketAddr`.
    pub static fn parse(raw: []const u8): !SocketAddr {
        const colon = std.mem.lastIndexOfScalar(u8, raw, ':') orelse return TinyHttpError.InvalidAddress;
        const host = raw[0..colon];
        const port_str = raw[(colon + 1)..];
        const port = std.fmt.parseInt(u16, port_str, 10) catch return TinyHttpError.InvalidAddress;

        if (std.mem.eql(u8, host, "localhost")) {
            return SocketAddr.localhost(port);
        }

        let octets: [4]u8 = [0, 0, 0, 0];
        let part_idx: usize = 0;
        let start: usize = 0;
        for (i of 0..(host.len + 1)) {
            const idx: usize = @intCast(i);
            if (idx == host.len or host[idx] == '.') {
                if (part_idx >= 4 or idx == start) return TinyHttpError.InvalidAddress;
                octets[part_idx] = std.fmt.parseInt(u8, host[start..idx], 10) catch return TinyHttpError.InvalidAddress;
                part_idx += 1;
                start = idx + 1;
            }
        }
        if (part_idx != 4) return TinyHttpError.InvalidAddress;
        return SocketAddr { ip: octets, port: port };
    }

    pub fn format(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(
            alloc,
            "{d}.{d}.{d}.{d}:{d}",
            .{ _.ip[0], _.ip[1], _.ip[2], _.ip[3], _.port },
        ) catch return TinyHttpError.OutOfMemory;
    }

    pub fn eql(other: SocketAddr): bool {
        return _.ip[0] == other.ip[0] and
            _.ip[1] == other.ip[1] and
            _.ip[2] == other.ip[2] and
            _.ip[3] == other.ip[3] and
            _.port == other.port;
    }

    /// Convert to POSIX `sockaddr.in` (network byte order).
    pub fn toSockaddrIn(): std.c.sockaddr.in {
        const ip_be: u32 = (@as(u32, _.ip[0])) |
            (@as(u32, _.ip[1]) << 8) |
            (@as(u32, _.ip[2]) << 16) |
            (@as(u32, _.ip[3]) << 24);
        const sa: std.c.sockaddr.in = .{
            .family = std.c.AF.INET,
            .port = std.mem.nativeToBig(u16, _.port),
            .addr = ip_be,
        };
        return sa;
    }

    /// Reconstruct `SocketAddr` from a POSIX `sockaddr.in`.
    pub static fn fromSockaddrIn(sa: std.c.sockaddr.in): SocketAddr {
        const ip_raw = sa.addr;
        return SocketAddr {
            ip: [
                @intCast(ip_raw & 0xFF),
                @intCast((ip_raw >> 8) & 0xFF),
                @intCast((ip_raw >> 16) & 0xFF),
                @intCast((ip_raw >> 24) & 0xFF),
            ],
            port: std.mem.bigToNative(u16, sa.port),
        };
    }
}

/// Listen address configuration (TCP IPv4 or Unix domain socket path).
pub enum ListenAddrKind {
    Ip,
    Unix,
}

pub struct ConfigListenAddr {
    pub kind: ListenAddrKind = ListenAddrKind.Ip;
    pub ip_addr: SocketAddr = SocketAddr.localhost(0);
    pub unix_path: []const u8 = "";

    pub static fn fromIp(addr: SocketAddr): ConfigListenAddr {
        return ConfigListenAddr { kind: ListenAddrKind.Ip, ip_addr: addr, unix_path: "" };
    }

    pub static fn fromUnix(path: []const u8): ConfigListenAddr {
        return ConfigListenAddr { kind: ListenAddrKind.Unix, ip_addr: SocketAddr.localhost(0), unix_path: path };
    }
}

/// Real POSIX TCP listener supporting `bind`, `listen`, `accept`, `acceptTimeout`, and ephemeral port discovery.
pub struct TcpListener {
    pub fd: c_int = -1;
    pub local_addr: SocketAddr = SocketAddr.localhost(0);

    /// Bind and listen on `addr` (`port == 0` chooses an OS ephemeral port).
    pub static fn bind(addr: SocketAddr): !TcpListener {
        const fd = std.c.socket(std.c.AF.INET, std.c.SOCK.STREAM, 0);
        if (fd < 0) return TinyHttpError.BindFailed;

        const one: c_int = 1;
        * = std.c.setsockopt(fd, std.c.SOL.SOCKET, std.c.SO.REUSEADDR, unsafe { @ptrCast(&one) }, @sizeOf(c_int));

        let sa = addr.toSockaddrIn();
        if (std.c.bind(fd, unsafe { @ptrCast(&sa) }, @sizeOf(std.c.sockaddr.in)) != 0) {
            * = std.c.close(fd);
            return TinyHttpError.BindFailed;
        }
        if (std.c.listen(fd, 128) != 0) {
            * = std.c.close(fd);
            return TinyHttpError.ListenFailed;
        }

        // Resolve actual bound address (important when port == 0)
        let bound_sa: std.c.sockaddr.in = undefined;
        let sa_len: std.c.socklen_t = @sizeOf(std.c.sockaddr.in);
        let actual_addr = addr;
        if (std.c.getsockname(fd, unsafe { @ptrCast(&bound_sa) }, &sa_len) == 0) {
            actual_addr = SocketAddr.fromSockaddrIn(bound_sa);
        }

        return TcpListener { fd: fd, local_addr: actual_addr };
    }

    pub fn getLocalAddr(): SocketAddr {
        return _.local_addr;
    }

    /// Accept one incoming TCP connection (blocking).
    pub fn accept(*_): !Connection {
        if (_.fd < 0) return TinyHttpError.AcceptFailed;
        let peer_sa: std.c.sockaddr.in = undefined;
        let peer_len: std.c.socklen_t = @sizeOf(std.c.sockaddr.in);
        const cfd = std.c.accept(_.fd, unsafe { @ptrCast(&peer_sa) }, &peer_len);
        if (cfd < 0) return TinyHttpError.AcceptFailed;
        const peer = SocketAddr.fromSockaddrIn(peer_sa);
        return Connection.fromTcp(RefinedTcpStream.fromFd(cfd), peer);
    }

    /// Wait up to `timeout_ms` for an incoming connection using `poll(2)`; returns `null` on timeout.
    pub fn acceptTimeout(*_, timeout_ms: i32): !(Connection?) {
        if (_.fd < 0) return TinyHttpError.AcceptFailed;
        let pfd: std.c.pollfd = .{ .fd = _.fd, .events = std.c.POLL.IN, .revents = 0 };
        let pfds: [1]std.c.pollfd = [pfd];
        const rc = std.c.poll(&pfds, 1, timeout_ms);
        if (rc < 0) return TinyHttpError.AcceptFailed;
        if (rc == 0) return null;
        return try _.accept();
    }

    pub fn close(*_) {
        if (_.fd >= 0) {
            * = std.c.close(_.fd);
            _.fd = -1;
        }
    }
}

/// Dial a TCP client connection to `addr` (useful for loopback integration tests and health checks).
pub fn tcpConnect(addr: SocketAddr): !RefinedTcpStream {
    const fd = std.c.socket(std.c.AF.INET, std.c.SOCK.STREAM, 0);
    if (fd < 0) return TinyHttpError.ConnectFailed;
    let sa = addr.toSockaddrIn();
    if (std.c.connect(fd, unsafe { @ptrCast(&sa) }, @sizeOf(std.c.sockaddr.in)) != 0) {
        * = std.c.close(fd);
        return TinyHttpError.ConnectFailed;
    }
    return RefinedTcpStream.fromFd(fd);
}

/// Polymorphic transport connection wrapping either a real POSIX TCP socket or an in-memory `CustomStream`.
pub enum ConnectionKind {
    Tcp,
    Custom,
}

pub struct Connection {
    pub kind: ConnectionKind;
    pub tcp: RefinedTcpStream = RefinedTcpStream {};
    pub custom: CustomStream? = null;
    pub remote_addr: SocketAddr = SocketAddr.localhost(0);

    pub static fn fromTcp(stream: RefinedTcpStream, peer: SocketAddr): Connection {
        return Connection {
            kind: ConnectionKind.Tcp,
            tcp: stream,
            custom: null,
            remote_addr: peer,
        };
    }

    pub static fn fromCustom(stream: CustomStream, peer: SocketAddr): Connection {
        return Connection {
            kind: ConnectionKind.Custom,
            tcp: RefinedTcpStream {},
            custom: stream,
            remote_addr: peer,
        };
    }

    pub fn read(*_, out: []u8): !usize {
        if (_.kind == ConnectionKind.Tcp) {
            return _.tcp.read(out);
        }
        if (_.custom != null) {
            return _.custom.?.read(out);
        }
        return 0;
    }

    pub fn writeAll(*_, data: []const u8): !void {
        if (_.kind == ConnectionKind.Tcp) {
            return _.tcp.writeAll(data);
        }
        if (_.custom != null) {
            return _.custom.?.writeAll(data);
        }
    }

    pub fn close(*_) {
        if (_.kind == ConnectionKind.Tcp) {
            _.tcp.close();
        } else if (_.custom != null) {
            _.custom.?.close();
        }
    }

    pub fn deinit(*_) {
        if (_.kind == ConnectionKind.Tcp) {
            _.tcp.close();
        } else if (_.custom != null) {
            _.custom.?.deinit();
            _.custom = null;
        }
    }
}
