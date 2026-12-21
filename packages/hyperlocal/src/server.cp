// hyperlocal/src/server.cp — UnixListener and UnixListenerExt HTTP/1.1 server over UDS
const std = @import("std");
import { unlink } from "cap:sys";
import { HyperlocalError } from "./uri.cp";
import { UnixStream, buildUnixSockAddr } from "./client.cp";

pub struct UnixHttpRequest {
    method: []const u8,
    path: []const u8,
    body: []const u8,
}

pub struct ServerResponse {
    status: u16,
    reason: []const u8,
    body: []const u8,

    pub static fn ok(body: []const u8): ServerResponse {
        return ServerResponse { status: 200, reason: "OK", body: body };
    }
    pub static fn statusText(status: u16, reason: []const u8, body: []const u8): ServerResponse {
        return ServerResponse { status: status, reason: reason, body: body };
    }
}

pub type RequestHandlerFn = *const fn (req: UnixHttpRequest) ServerResponse;

fn rcErr(rc: usize): bool {
    return @as(isize, @bitCast(rc)) < 0;
}

pub struct UnixListener {
    fd: i32,
    open: bool,

    pub static fn bind(path: []const u8): !UnixListener {
        unlink(path) catch {};
        const s_rc = std.os.linux.socket(std.posix.AF.UNIX, std.posix.SOCK.STREAM, 0);
        if (rcErr(s_rc)) return HyperlocalError.BindFailed;
        const fd: i32 = @intCast(s_rc);
        errdefer * = std.os.linux.close(fd);
        const addr = try buildUnixSockAddr(path);
        const addr_len: std.posix.socklen_t = @intCast(@sizeOf(std.posix.sockaddr.un));
        let b_rc: usize = 0;
        unsafe {
            b_rc = std.os.linux.bind(fd, @ptrCast(&addr), addr_len);
        }
        if (rcErr(b_rc)) return HyperlocalError.BindFailed;
        if (rcErr(std.os.linux.listen(fd, 128))) return HyperlocalError.BindFailed;
        return UnixListener { fd: fd, open: true };
    }

    pub fn accept(): !UnixStream {
        if (!_.open) return HyperlocalError.ConnectionClosed;
        const a_rc = std.os.linux.accept(_.fd, null, null);
        if (rcErr(a_rc)) return HyperlocalError.AcceptFailed;
        return UnixStream.fromFd(@intCast(a_rc));
    }

    pub fn serveOnce(alloc: std.mem.Allocator, handler: RequestHandlerFn): !void {
        let stream = try _.accept();
        defer stream.close();
        try serveConnection(alloc, &stream, handler);
    }

    pub fn serveN(alloc: std.mem.Allocator, max_requests: usize, handler: RequestHandlerFn): !void {
        let count: usize = 0;
        while (count < max_requests) {
            try _.serveOnce(alloc, handler);
            count += 1;
        }
    }

    pub fn close(*_) {
        if (_.open) {
            * = std.os.linux.close(_.fd);
            _.open = false;
        }
    }
}

fn serveConnection(alloc: std.mem.Allocator, stream: *UnixStream, handler: RequestHandlerFn): !void {
    let buf: [8192]u8 = undefined;
    const n = try stream.read(&buf);
    if (n == 0) return;
    const raw = buf[0..n];
    const hdr_end = std.mem.indexOf(u8, raw, "\r\n\r\n") orelse return HyperlocalError.HttpParseFailed;
    const first_end = std.mem.indexOf(u8, raw[0..hdr_end], "\r\n") orelse hdr_end;
    const req_line = raw[0..first_end];
    const sp1 = std.mem.indexOfScalar(u8, req_line, ' ') orelse return HyperlocalError.HttpParseFailed;
    const rest = req_line[sp1 + 1..];
    const sp2 = std.mem.indexOfScalar(u8, rest, ' ') orelse rest.len;
    const req = UnixHttpRequest { method: req_line[0..sp1], path: rest[0..sp2], body: raw[hdr_end + 4..] };
    const resp = handler(req);
    const wire = try std.fmt.allocPrint(
        alloc,
        "HTTP/1.1 {d} {s}\r\nConnection: close\r\nContent-Length: {d}\r\n\r\n{s}",
        .{ resp.status, resp.reason, resp.body.len, resp.body },
    );
    defer { unsafe { alloc.free(wire); } }
    try stream.writeAll(wire);
}

pub struct UnixListenerExt {
    pub static fn serveOnce(listener: UnixListener, alloc: std.mem.Allocator, handler: RequestHandlerFn): !void {
        try listener.serveOnce(alloc, handler);
    }
    pub static fn serveN(listener: UnixListener, alloc: std.mem.Allocator, max_requests: usize, handler: RequestHandlerFn): !void {
        try listener.serveN(alloc, max_requests, handler);
    }
}
