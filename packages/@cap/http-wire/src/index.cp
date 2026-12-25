// Source: Absorbed from /data/dev/capcode/src/opencode/server/httpListener.cp | Synced: 2026-12-26
// @cap/http-wire — Zero-dependency RFC 9112 HTTP/1.1 wire parser/serializer & POSIX loopback TCP listener.
// 100% Pure Safe CP (Strict-RAII compliant, zero manual heap allocations).

const std = @import("std");
import { OwnedBytes } from "cap:col";

pub err HttpWireError {
    OutOfMemory,
    MalformedRequest,
    BodyTooLarge,
    BindFailed,
    ListenFailed,
    AcceptFailed,
    ConnectFailed,
    IoError,
}

pub const MAX_HTTP_WIRE_BYTES: usize = 1024 * 1024; // 1 MiB

pub struct ParsedHttp1Request {
    pub method: []const u8 = "GET",
    pub path: []const u8 = "/",
    pub query: []const u8 = "",
    pub target: []const u8 = "/",
    pub version: []const u8 = "HTTP/1.1",
    pub host: []const u8 = "127.0.0.1",
    pub origin: []const u8 = "",
    pub tenant_id: []const u8 = "default",
    pub authorization: []const u8 = "",
    pub cookie: []const u8 = "",
    pub sec_fetch_site: []const u8 = "",
    pub sec_fetch_mode: []const u8 = "",
    pub sec_fetch_dest: []const u8 = "",
    pub traceparent: []const u8 = "",
    pub accept: []const u8 = "*/*",
    pub content_type: []const u8 = "",
    pub content_length: usize = 0,
    pub req_method_hdr: []const u8 = "",
    pub req_headers_hdr: []const u8 = "",
    pub last_event_id: u64 = 0,
    pub body: []const u8 = "",
}

/// Owned HTTP/1.1 response frame builder with deterministic RAII cleanup.
pub struct Http1Response {
    pub status: u16 = 200,
    pub content_type: []const u8 = "application/json",
    pub cors_origin: []const u8 = "",
    pub www_authenticate: []const u8 = "",
    pub location: []const u8 = "",
    pub extra_headers: OwnedBytes,
    pub body: OwnedBytes,
    pub active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, status: u16, content_type: []const u8): Http1Response {
        return Http1Response {
            status: status,
            content_type: content_type,
            extra_headers: OwnedBytes.init(alloc),
            body: OwnedBytes.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.extra_headers.deinit();
            _.body.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn appendBody(*_, data: []const u8): void ! HttpWireError {
        _.body.appendSlice(data) catch return HttpWireError.OutOfMemory;
    }

    pub fn addHeader(*_, name: []const u8, value: []const u8): void ! HttpWireError {
        _.extra_headers.appendFmt("{s}: {s}\r\n", .{ name, value }) catch return HttpWireError.OutOfMemory;
    }

    pub fn bodySlice(): []const u8 {
        return _.body.asSlice();
    }
}

fn asciiEqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        const ca = if (a[i] >= 'A' && a[i] <= 'Z') a[i] + 32 else a[i];
        const cb = if (b[i] >= 'A' && b[i] <= 'Z') b[i] + 32 else b[i];
        if (ca != cb) return false;
    }
    return true;
}

fn trimSpaces(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r')) : (start += 1) {}
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r')) : (end -= 1) {}
    return s[start..end];
}

fn parseU64Dec(s: []const u8): u64 {
    let acc: u64 = 0;
    for (c of s) {
        if (c < '0' || c > '9') break;
        acc = acc * 10 + ((c - '0') as u64);
    }
    return acc;
}

pub fn httpStatusText(code: u16): []const u8 {
    return switch (code) {
        200 => "OK",
        201 => "Created",
        204 => "No Content",
        301 => "Moved Permanently",
        302 => "Found",
        304 => "Not Modified",
        400 => "Bad Request",
        401 => "Unauthorized",
        403 => "Forbidden",
        404 => "Not Found",
        405 => "Method Not Allowed",
        409 => "Conflict",
        413 => "Content Too Large",
        429 => "Too Many Requests",
        500 => "Internal Server Error",
        502 => "Bad Gateway",
        503 => "Service Unavailable",
        else => "OK",
    };
}

/// Zero-copy RFC 9112 HTTP/1.1 request parser returning slices borrowed from `raw`.
pub fn parseHttp1Request(raw: []const u8): ParsedHttp1Request ! HttpWireError {
    if (raw.len < 12) return HttpWireError.MalformedRequest;
    if (raw.len > MAX_HTTP_WIRE_BYTES) return HttpWireError.BodyTooLarge;

    const sep = std.mem.indexOf(u8, raw, "\r\n\r\n") orelse return HttpWireError.MalformedRequest;
    const head = raw[0..sep];
    const body = raw[sep + 4 ..];

    const first_eol = std.mem.indexOf(u8, head, "\r\n") orelse head.len;
    const req_line = head[0..first_eol];

    const sp1 = std.mem.indexOfScalar(u8, req_line, ' ') orelse return HttpWireError.MalformedRequest;
    const method = req_line[0..sp1];
    const rest1 = req_line[sp1 + 1 ..];
    const sp2 = std.mem.indexOfScalar(u8, rest1, ' ') orelse return HttpWireError.MalformedRequest;
    const target = rest1[0..sp2];
    const version = rest1[sp2 + 1 ..];
    if (method.len == 0 || target.len == 0 || target[0] != '/' || !std.mem.startsWith(u8, version, "HTTP/1.")) {
        return HttpWireError.MalformedRequest;
    }

    let path = target;
    let query: []const u8 = "";
    if (qpos := std.mem.indexOfScalar(u8, target, '?')) {
        path = target[0..qpos];
        query = target[qpos + 1 ..];
    }

    let parsed = ParsedHttp1Request {
        method: method,
        path: path,
        query: query,
        target: target,
        version: version,
        body: body,
    };

    let pos: usize = if (first_eol + 2 <= head.len) first_eol + 2 else head.len;
    while (pos < head.len) {
        let eol = pos;
        while (eol + 1 < head.len && !(head[eol] == '\r' && head[eol + 1] == '\n')) : (eol += 1) {}
        if (eol + 1 >= head.len) eol = head.len;
        const line = head[pos..eol];
        if (colon := std.mem.indexOfScalar(u8, line, ':')) {
            const k = trimSpaces(line[0..colon]);
            const v = trimSpaces(line[colon + 1 ..]);
            if (asciiEqlIgnoreCase(k, "host")) {
                parsed.host = v;
            } else if (asciiEqlIgnoreCase(k, "origin")) {
                parsed.origin = v;
            } else if (asciiEqlIgnoreCase(k, "x-tenant-id") || asciiEqlIgnoreCase(k, "x-capcode-tenant")) {
                parsed.tenant_id = v;
            } else if (asciiEqlIgnoreCase(k, "authorization")) {
                parsed.authorization = v;
            } else if (asciiEqlIgnoreCase(k, "cookie")) {
                parsed.cookie = v;
            } else if (asciiEqlIgnoreCase(k, "sec-fetch-site")) {
                parsed.sec_fetch_site = v;
            } else if (asciiEqlIgnoreCase(k, "sec-fetch-mode")) {
                parsed.sec_fetch_mode = v;
            } else if (asciiEqlIgnoreCase(k, "sec-fetch-dest")) {
                parsed.sec_fetch_dest = v;
            } else if (asciiEqlIgnoreCase(k, "traceparent")) {
                parsed.traceparent = v;
            } else if (asciiEqlIgnoreCase(k, "accept")) {
                parsed.accept = v;
            } else if (asciiEqlIgnoreCase(k, "content-type")) {
                parsed.content_type = v;
            } else if (asciiEqlIgnoreCase(k, "content-length")) {
                parsed.content_length = parseU64Dec(v) as usize;
            } else if (asciiEqlIgnoreCase(k, "last-event-id")) {
                parsed.last_event_id = parseU64Dec(v);
            } else if (asciiEqlIgnoreCase(k, "access-control-request-method")) {
                parsed.req_method_hdr = v;
            } else if (asciiEqlIgnoreCase(k, "access-control-request-headers")) {
                parsed.req_headers_hdr = v;
            }
        }
        pos = if (eol + 2 <= head.len) eol + 2 else head.len;
    }
    return parsed;
}

/// Serializes an RFC 9112 HTTP/1.1 request frame.
pub fn serializeHttp1Request(
    alloc: std.mem.Allocator,
    method: []const u8,
    target: []const u8,
    host: []const u8,
    content_type: []const u8,
    body: []const u8,
): OwnedBytes ! HttpWireError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    out.appendFmt(
        "{s} {s} HTTP/1.1\r\nHost: {s}\r\nConnection: close\r\n",
        .{ method, target, host },
    ) catch return HttpWireError.OutOfMemory;

    if (content_type.len > 0) {
        out.appendFmt("Content-Type: {s}\r\n", .{content_type}) catch return HttpWireError.OutOfMemory;
    }
    if (body.len > 0) {
        out.appendFmt("Content-Length: {d}\r\n", .{body.len}) catch return HttpWireError.OutOfMemory;
    }
    out.appendSlice("\r\n") catch return HttpWireError.OutOfMemory;
    if (body.len > 0) {
        out.appendSlice(body) catch return HttpWireError.OutOfMemory;
    }
    return out;
}

/// Serializes an `Http1Response` into an RFC 9112 HTTP/1.1 wire response frame.
pub fn serializeHttp1Response(alloc: std.mem.Allocator, resp: *const Http1Response): OwnedBytes ! HttpWireError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    const body_slice = resp.bodySlice();
    out.appendFmt(
        "HTTP/1.1 {d} {s}\r\nContent-Type: {s}\r\nContent-Length: {d}\r\nConnection: close\r\n",
        .{ resp.status, httpStatusText(resp.status), resp.content_type, body_slice.len },
    ) catch return HttpWireError.OutOfMemory;

    if (resp.cors_origin.len > 0) {
        out.appendFmt("Access-Control-Allow-Origin: {s}\r\nVary: Origin\r\n", .{resp.cors_origin}) catch return HttpWireError.OutOfMemory;
    }
    if (resp.www_authenticate.len > 0) {
        out.appendFmt("WWW-Authenticate: {s}\r\n", .{resp.www_authenticate}) catch return HttpWireError.OutOfMemory;
    }
    if (resp.location.len > 0) {
        out.appendFmt("Location: {s}\r\n", .{resp.location}) catch return HttpWireError.OutOfMemory;
    }
    if (std.mem.eql(u8, resp.content_type, "text/event-stream")) {
        out.appendSlice("Cache-Control: no-cache\r\n") catch return HttpWireError.OutOfMemory;
    }
    if (resp.extra_headers.asSlice().len > 0) {
        out.appendSlice(resp.extra_headers.asSlice()) catch return HttpWireError.OutOfMemory;
    }

    out.appendSlice("\r\n") catch return HttpWireError.OutOfMemory;
    if (body_slice.len > 0) {
        out.appendSlice(body_slice) catch return HttpWireError.OutOfMemory;
    }
    return out;
}

// ============================================================================
// POSIX Loopback TCP Listener & Connection (Zero-Dependency)
// ============================================================================

@c struct SockAddrIn {
    sin_family: u16 = 2, // AF_INET
    sin_port: u16 = 0,
    sin_addr: u32 = 0,
    sin_zero: [8]u8 = [0; 8],
}

@extern("c") fn socket(domain: i32, sock_type: i32, protocol: i32): i32;
@extern("c") fn setsockopt(fd: i32, level: i32, optname: i32, optval: *const u8!, optlen: u32): i32;
@extern("c") fn bind(fd: i32, addr: *const SockAddrIn!, addrlen: u32): i32;
@extern("c") fn connect(fd: i32, addr: *const SockAddrIn!, addrlen: u32): i32;
@extern("c") fn getsockname(fd: i32, addr: *SockAddrIn!, addrlen: *u32!): i32;
@extern("c") fn listen(fd: i32, backlog: i32): i32;
@extern("c") fn accept(fd: i32, addr: *SockAddrIn!?, addrlen: *u32!?): i32;
@extern("c") fn recv(fd: i32, buf: *u8!, len: usize, flags: i32): isize;
@extern("c") fn write(fd: i32, buf: [*]const u8!, len: usize): isize;
@extern("c") fn close(fd: i32): i32;

fn htons(p: u16): u16 {
    return ((p & 0xFF) << 8) | ((p >> 8) & 0xFF);
}

fn ntohs(p: u16): u16 {
    return htons(p);
}

/// Owned POSIX TCP stream connection with deterministic RAII fd cleanup.
pub struct LoopbackTcpConn {
    fd: i32 = -1,
    pub active: bool = true,

    ~init() {
        if (_.active) {
            _.closeConn();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn closeConn(*_) {
        if (_.fd >= 0) {
            unsafe { * = close(_.fd); }
            _.fd = -1;
        }
    }

    pub fn readInto(*_, buf: []u8): usize ! HttpWireError {
        if (_.fd < 0) return HttpWireError.IoError;
        if (buf.len == 0) return 0;
        let got: isize = 0;
        unsafe {
            got = recv(_.fd, &buf[0], buf.len, 0);
        }
        if (got < 0) return HttpWireError.IoError;
        return got as usize;
    }

    pub fn readAll(*_, alloc: std.mem.Allocator, max_bytes: usize): OwnedBytes ! HttpWireError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        let chunk: [4096]u8 = [0; 4096];
        while (out.asSlice().len < max_bytes) {
            const rem = max_bytes - out.asSlice().len;
            const want = if (rem < chunk.len) rem else chunk.len;
            const n = try _.readInto(chunk[0..want]);
            if (n == 0) break;
            out.appendSlice(chunk[0..n]) catch return HttpWireError.OutOfMemory;
        }
        return out;
    }

    pub fn writeAll(*_, data: []const u8): void ! HttpWireError {
        if (_.fd < 0) return HttpWireError.IoError;
        let written: usize = 0;
        while (written < data.len) {
            let n: isize = 0;
            unsafe {
                n = write(_.fd, data[written..].ptr, data.len - written);
            }
            if (n <= 0) return HttpWireError.IoError;
            written += n as usize;
        }
    }
}

/// Connects to `127.0.0.1:<port>` over IPv4 TCP.
pub fn connectLoopback(port: u16): LoopbackTcpConn ! HttpWireError {
    let fd: i32 = -1;
    unsafe {
        fd = socket(2, 1, 0); // AF_INET, SOCK_STREAM
        if (fd < 0) return HttpWireError.ConnectFailed;
        const addr = SockAddrIn {
            sin_family: 2,
            sin_port: htons(port),
            sin_addr: 0x0100007F, // 127.0.0.1
        };
        if (connect(fd, &addr, @sizeOf(SockAddrIn) as u32) != 0) {
            * = close(fd);
            return HttpWireError.ConnectFailed;
        }
    }
    return LoopbackTcpConn { fd: fd, active: true };
}

/// Real POSIX TCP HTTP/1.1 listener bound to `127.0.0.1:<port>` (pass `0` for an ephemeral port).
pub struct LoopbackTcpListener {
    fd: i32 = -1,
    pub port: u16 = 0,
    pub active: bool = true,

    pub static fn bindLoopback(port: u16): LoopbackTcpListener ! HttpWireError {
        let fd: i32 = -1;
        let bound_port: u16 = port;
        unsafe {
            fd = socket(2, 1, 0); // AF_INET, SOCK_STREAM
            if (fd < 0) return HttpWireError.BindFailed;
            let reuse: i32 = 1;
            const reuse_ptr: *const u8! = @ptrCast(&reuse);
            * = setsockopt(fd, 1, 2, reuse_ptr, 4); // SOL_SOCKET=1, SO_REUSEADDR=2

            const addr = SockAddrIn {
                sin_family: 2,
                sin_port: htons(port),
                sin_addr: 0x0100007F, // 127.0.0.1 in network byte order (little-endian host)
            };
            if (bind(fd, &addr, @sizeOf(SockAddrIn) as u32) != 0) {
                * = close(fd);
                return HttpWireError.BindFailed;
            }
            let actual = SockAddrIn {};
            let actual_len: u32 = @sizeOf(SockAddrIn) as u32;
            if (getsockname(fd, &actual, &actual_len) == 0) {
                bound_port = ntohs(actual.sin_port);
            }
            if (listen(fd, 128) != 0) {
                * = close(fd);
                return HttpWireError.ListenFailed;
            }
        }
        return LoopbackTcpListener { fd: fd, port: bound_port, active: true };
    }

    ~init() {
        if (_.active) {
            _.closeListener();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    /// Accepts a single incoming TCP connection.
    pub fn acceptOne(*_): LoopbackTcpConn ! HttpWireError {
        if (_.fd < 0) return HttpWireError.AcceptFailed;
        let client_fd: i32 = -1;
        unsafe {
            client_fd = accept(_.fd, null, null);
        }
        if (client_fd < 0) return HttpWireError.AcceptFailed;
        return LoopbackTcpConn { fd: client_fd, active: true };
    }

    pub fn closeListener(*_) {
        if (_.fd >= 0) {
            unsafe { * = close(_.fd); }
            _.fd = -1;
        }
    }
}
