// Origin: Inspired by _ref/Moltskin-Browser proxy-bridge.mjs + RFC 9110 CONNECT / RFC 1928 / RFC 1929
// lib/net/_proxyTcp.cp
// Private Pure Safe CP POSIX TCP transport helpers for authenticated proxy tunneling.
// Pure Safe CP Strict-RAII POSIX TCP transport helpers for authenticated proxy tunneling.

const std = @import("std");
const builtin = @import("builtin");

pub err ProxyTcpError {
    InvalidHost,
    ConnectFailed,
    Timeout,
    IoError,
}

const IPPROTO_TCP: c_int = 6;
const TCP_NODELAY: c_int = 1;

fn isTimeoutErrno(err_code: c_int): bool {
    const e_again: c_int = @intFromEnum(std.c.E.AGAIN);
    const e_timedout: c_int = @intFromEnum(std.c.E.TIMEDOUT);
    return err_code == e_again || err_code == e_timedout;
}

fn isIntrErrno(err_code: c_int): bool {
    const e_intr: c_int = @intFromEnum(std.c.E.INTR);
    return err_code == e_intr;
}

pub fn proxyTcpSetTimeout(fd: i32, timeout_ms: u32) {
    if (fd < 0) return;
    let tv: std.c.timeval = std.mem.zeroes(std.c.timeval);
    tv.sec = @intCast(timeout_ms / 1000);
    tv.usec = @intCast((timeout_ms % 1000) * 1000);
    const tv_bytes = std.mem.asBytes(&tv);
    * = std.c.setsockopt(fd, std.c.SOL.SOCKET, std.c.SO.RCVTIMEO, tv_bytes.ptr, @intCast(tv_bytes.len));
    * = std.c.setsockopt(fd, std.c.SOL.SOCKET, std.c.SO.SNDTIMEO, tv_bytes.ptr, @intCast(tv_bytes.len));
}

/// Connects a blocking IPv4/IPv6 TCP socket via `getaddrinfo`, enabling `TCP_NODELAY`
/// and applying `SO_RCVTIMEO` / `SO_SNDTIMEO`.
pub fn proxyTcpConnect(host: []const u8, port: u16, timeout_ms: u32): i32!ProxyTcpError {
    let clean_host = host;
    if (clean_host.len >= 2 && clean_host[0] == '[' && clean_host[clean_host.len - 1] == ']') {
        clean_host = clean_host[1 .. clean_host.len - 1];
    }
    if (clean_host.len == 0 || clean_host.len >= 512 || port == 0) {
        return ProxyTcpError.InvalidHost;
    }

    let host_z: [512]u8 = [0; 512];
    @memcpy(host_z[0..clean_host.len], clean_host);
    host_z[clean_host.len] = 0;

    let port_z: [16]u8 = [0; 16];
    const port_slice = std.fmt.bufPrint(port_z[0..15], "{d}", .{port}) catch return ProxyTcpError.InvalidHost;
    port_z[port_slice.len] = 0;

    const host_cptr: [*:0]const u8 = unsafe { @ptrCast(&host_z[0]) };
    const port_cptr: [*:0]const u8 = unsafe { @ptrCast(&port_z[0]) };

    let hints: std.c.addrinfo = std.mem.zeroes(std.c.addrinfo);
    hints.family = std.c.AF.UNSPEC;
    hints.socktype = std.c.SOCK.STREAM;

    let res_ptr: (*std.c.addrinfo)? = null;
    const gai_rc = std.c.getaddrinfo(host_cptr, port_cptr, &hints, &res_ptr);
    if (@intFromEnum(gai_rc) != 0 || res_ptr == null) {
        return ProxyTcpError.ConnectFailed;
    }
    defer std.c.freeaddrinfo(res_ptr.?);

    let sock_fd: i32 = -1;
    let cur: (*std.c.addrinfo)? = res_ptr;
    while (cur != null) {
        const ai = cur.?;
        const fd = std.c.socket(@intCast(ai.family), @intCast(ai.socktype), @intCast(ai.protocol));
        if (fd >= 0) {
            let one: c_int = 1;
            const one_bytes = std.mem.asBytes(&one);
            * = std.c.setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, one_bytes.ptr, @intCast(one_bytes.len));
            if (timeout_ms > 0) {
                proxyTcpSetTimeout(fd, timeout_ms);
            }
            if (ai.addr != null && std.c.connect(fd, ai.addr.?, ai.addrlen) == 0) {
                sock_fd = fd;
                break;
            }
            * = std.c.close(fd);
        }
        cur = ai.next;
    }

    if (sock_fd < 0) return ProxyTcpError.ConnectFailed;
    return sock_fd;
}

pub fn proxyTcpSendAll(fd: i32, data: []const u8): void!ProxyTcpError {
    if (fd < 0) return ProxyTcpError.IoError;
    const flags: c_int = if (builtin.os.tag == .linux) 0x4000 else 0; // MSG_NOSIGNAL on Linux
    let sent: usize = 0;
    while (sent < data.len) {
        const n = std.c.send(fd, data.ptr + sent, data.len - sent, flags);
        if (n < 0) {
            const code = std.c._errno().*;
            if (isIntrErrno(code)) continue;
            if (isTimeoutErrno(code)) return ProxyTcpError.Timeout;
            return ProxyTcpError.IoError;
        }
        if (n == 0) return ProxyTcpError.IoError;
        const written: usize = @intCast(n);
        sent += written;
    }
}

pub fn proxyTcpRecv(fd: i32, buf: []u8): usize!ProxyTcpError {
    if (fd < 0) return ProxyTcpError.IoError;
    if (buf.len == 0) return 0;
    while (true) {
        const n = std.c.recv(fd, buf.ptr, buf.len, 0);
        if (n < 0) {
            const code = std.c._errno().*;
            if (isIntrErrno(code)) continue;
            if (isTimeoutErrno(code)) return ProxyTcpError.Timeout;
            return ProxyTcpError.IoError;
        }
        return @intCast(n);
    }
}

pub fn proxyTcpClose(fd: i32) {
    if (fd >= 0) {
        * = std.c.close(fd);
    }
}
