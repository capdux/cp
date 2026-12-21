// Thin wrapper around libc `getnameinfo`.
// Ported 1:1 from crates.io/dns-lookup@4.0.2 src/nameinfo.rs.

import { SocketAddress } from "../../../lib/net/address.cp";
import { LookupError, setErrOut } from "./err.cp";
import { socketAddressToSockaddr } from "./addrinfo.cp";

const std = @import("std");

/// Resolved `(host, service)` pair returned by `getnameinfo`.
pub struct NameInfo {
    pub host: []u8,
    pub service: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.host); }
        unsafe { alloc.free(_.service); }
    }
}

/// Retrieve the hostname and service name for a given `SocketAddress` via libc `getnameinfo`.
/// Mirrors `dns_lookup::getnameinfo`.
pub fn getnameinfo(
    alloc: std.mem.Allocator,
    sock: SocketAddress,
    flags: i32,
    err_out: *(LookupError?),
): !NameInfo {
    let storage: std.c.sockaddr.storage = undefined;
    const sock_len = socketAddressToSockaddr(sock, &storage);
    const sa_ptr: *const std.c.sockaddr = unsafe { @ptrCast(&storage) };

    let c_host: [1024]u8 = [0; 1024];
    let c_serv: [32]u8 = [0; 32];
    const ni_flags: std.c.NI = @bitCast(@as(u32, @intCast(flags)));

    const rc_eai = std.c.getnameinfo(
        sa_ptr,
        sock_len,
        &c_host,
        @intCast(c_host.len),
        &c_serv,
        @intCast(c_serv.len),
        ni_flags,
    );
    const rc_code: i32 = @intFromEnum(rc_eai);
    if (rc_code != 0) {
        setErrOut(err_out, LookupError.init(rc_code));
        return error.GetNameInfoFailed;
    }

    let host_len: usize = 0;
    while (host_len < c_host.len && c_host[host_len] != 0) {
        host_len += 1;
    }
    let serv_len: usize = 0;
    while (serv_len < c_serv.len && c_serv[serv_len] != 0) {
        serv_len += 1;
    }

    if (!std.unicode.utf8ValidateSlice(c_host[0..host_len])) {
        setErrOut(err_out, LookupError.fromIo("Host UTF8 parsing failed"));
        return error.InvalidUtf8Host;
    }
    if (!std.unicode.utf8ValidateSlice(c_serv[0..serv_len])) {
        setErrOut(err_out, LookupError.fromIo("Service UTF8 parsing failed"));
        return error.InvalidUtf8Service;
    }

    const host_out = try unsafe { alloc.dupe(u8, c_host[0..host_len]) };
    errdefer { unsafe { alloc.free(host_out); } }
    const serv_out = try unsafe { alloc.dupe(u8, c_serv[0..serv_len]) };

    return NameInfo {
        host: host_out,
        service: serv_out,
    };
}
