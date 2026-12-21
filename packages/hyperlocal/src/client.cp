// hyperlocal/src/client.cp — UnixConnector, UnixStream, and UnixClientExt
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Hex } from "cap:encoding";
import { HyperUri, HyperlocalError } from "./uri.cp";

pub struct Connected {
    is_proxied: bool,
    pub static fn new(): Connected { return Connected { is_proxied: false }; }
    pub fn isProxied(): bool { return _.is_proxied; }
}

pub fn buildUnixSockAddr(path: []const u8): !std.posix.sockaddr.un {
    let addr: std.posix.sockaddr.un = std.mem.zeroes(std.posix.sockaddr.un);
    addr.family = std.posix.AF.UNIX;
    if (path.len == 0 || path.len >= addr.path.len) return HyperlocalError.SocketPathTooLong;
    @memcpy(addr.path[0..path.len], path);
    addr.path[path.len] = 0;
    return addr;
}

fn rcErr(rc: usize): bool {
    return @as(isize, @bitCast(rc)) < 0;
}

/// Wrapper around a POSIX Unix domain stream socket.
pub struct UnixStream {
    fd: i32,
    open: bool,

    pub static fn fromFd(fd: i32): UnixStream { return UnixStream { fd: fd, open: true }; }

    pub static fn connect(path: []const u8): !UnixStream {
        const s_rc = std.os.linux.socket(std.posix.AF.UNIX, std.posix.SOCK.STREAM, 0);
        if (rcErr(s_rc)) return HyperlocalError.ConnectFailed;
        const fd: i32 = @intCast(s_rc);
        errdefer * = std.os.linux.close(fd);
        const addr = try buildUnixSockAddr(path);
        const addr_len: std.posix.socklen_t = @intCast(@sizeOf(std.posix.sockaddr.un));
        let c_rc: usize = 0;
        unsafe {
            c_rc = std.os.linux.connect(fd, @ptrCast(&addr), addr_len);
        }
        if (rcErr(c_rc)) return HyperlocalError.ConnectFailed;
        return UnixStream { fd: fd, open: true };
    }

    pub fn read(buf: []u8): !usize {
        if (!_.open) return HyperlocalError.ConnectionClosed;
        const rc = std.os.linux.read(_.fd, buf.ptr, buf.len);
        if (rcErr(rc)) return HyperlocalError.IoFailed;
        return rc;
    }

    pub fn write(buf: []const u8): !usize {
        if (!_.open) return HyperlocalError.ConnectionClosed;
        const rc = std.os.linux.write(_.fd, buf.ptr, buf.len);
        if (rcErr(rc)) return HyperlocalError.IoFailed;
        return rc;
    }

    pub fn writeAll(data: []const u8): !void {
        let written: usize = 0;
        while (written < data.len) {
            const n = try _.write(data[written..]);
            if (n == 0) return HyperlocalError.ConnectionClosed;
            written += n;
        }
    }

    pub fn isWriteVectored(): bool { return _.open; }
    pub fn flush(): !void { if (!_.open) return HyperlocalError.ConnectionClosed; }
    pub fn shutdown(): !void { if (_.open) * = std.os.linux.shutdown(_.fd, 2); }
    pub fn connected(): Connected { return Connected.new(); }
    pub fn close(*_) {
        if (_.open) {
            * = std.os.linux.close(_.fd);
            _.open = false;
        }
    }
}

/// Extract and hex-decode the Unix socket path from a `unix://` URI.
pub fn parseSocketPath(alloc: std.mem.Allocator, uri: HyperUri): ![]u8 {
    const scheme = uri.schemeStr() orelse return HyperlocalError.InvalidScheme;
    if (!std.mem.eql(u8, scheme, "unix")) return HyperlocalError.InvalidScheme;
    const host = uri.host() orelse return HyperlocalError.MissingHost;
    return Hex.decodeAlloc(alloc, host) catch return HyperlocalError.InvalidHexHost;
}

pub struct UnixConnector {
    ready: bool,
    pub static fn init(): UnixConnector { return UnixConnector { ready: true }; }
    pub fn pollReady(): bool { return _.ready; }
    pub fn call(alloc: std.mem.Allocator, req: HyperUri): !UnixStream {
        const sock_path = try parseSocketPath(alloc, req);
        defer { unsafe { alloc.free(sock_path); } }
        return UnixStream.connect(sock_path);
    }
}

pub struct UnixHttpResponse {
    status: u16,
    body: []const u8,
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.body.len > 0) {
            unsafe { alloc.free(_.body); }
            _.body = "";
        }
    }
}

pub struct UnixClient {
    connector: UnixConnector,
    pub static fn unix(): UnixClient { return UnixClient { connector: UnixConnector.init() }; }

    pub fn request(alloc: std.mem.Allocator, method: []const u8, uri: HyperUri, body: []const u8): !UnixHttpResponse {
        let stream = try _.connector.call(alloc, uri);
        defer stream.close();
        const wire = try std.fmt.allocPrint(
            alloc,
            "{s} {s} HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\nContent-Length: {d}\r\n\r\n{s}",
            .{ method, uri.pathAndQuery(), body.len, body },
        );
        defer { unsafe { alloc.free(wire); } }
        try stream.writeAll(wire);

        let resp_buf = OwnedBytes.init(alloc);
        let chunk: [4096]u8 = undefined;
        while (true) {
            const n = try stream.read(&chunk);
            if (n == 0) break;
            try resp_buf.appendSlice(chunk[0..n]);
        }
        const raw = resp_buf.items;
        const hdr_end = std.mem.indexOf(u8, raw, "\r\n\r\n") orelse return HyperlocalError.HttpParseFailed;
        const first_end = std.mem.indexOf(u8, raw[0..hdr_end], "\r\n") orelse hdr_end;
        const status_line = raw[0..first_end];
        const sp1 = std.mem.indexOfScalar(u8, status_line, ' ') orelse return HyperlocalError.HttpParseFailed;
        const after_sp1 = status_line[sp1 + 1..];
        const sp2 = std.mem.indexOfScalar(u8, after_sp1, ' ') orelse after_sp1.len;
        const status_code = std.fmt.parseInt(u16, after_sp1[0..sp2], 10) catch return HyperlocalError.HttpParseFailed;
        return UnixHttpResponse { status: status_code, body: try unsafe { alloc.dupe(u8, raw[hdr_end + 4..]) } };
    }

    pub fn get(alloc: std.mem.Allocator, uri: HyperUri): !UnixHttpResponse {
        return _.request(alloc, "GET", uri, "");
    }
    pub fn post(alloc: std.mem.Allocator, uri: HyperUri, body: []const u8): !UnixHttpResponse {
        return _.request(alloc, "POST", uri, body);
    }
}

pub struct UnixClientExt {
    pub static fn unix(): UnixClient { return UnixClient.unix(); }
}
