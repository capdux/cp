// Interface change notification monitor (`PosixIfChangeNotifier`, `IfChangeNotifier`, `diffInterfaces`).
// Ported 1:1 from crates.io/if-addrs@0.16.0 src/lib.rs & src/posix_not_apple.rs.

import {
    Interface,
    IfChangeKind,
    IfChangeType,
    freeInterfaces,
    freeChanges,
} from "./types.cp";
import {
    NetlinkSocket,
    RTNLGRP_LINK,
    RTNLGRP_IPV4_IFADDR,
    RTNLGRP_IPV6_IFADDR,
    RECV_BUFFER_LEN,
} from "./netlink.cp";
import { getIfAddrs } from "./posix.cp";

const std = @import("std");

/// Compute the set difference between `prev` and `next` interface snapshots,
/// returning `Added` entries for interfaces in `next` not in `prev` and
/// `Removed` entries for interfaces in `prev` not in `next`.
pub fn diffInterfaces(
    alloc: std.mem.Allocator,
    prev: []const Interface,
    next: []const Interface,
): ![]IfChangeType {
    let changes = std.ArrayList(IfChangeType).empty;
    errdefer {
        let k: usize = 0;
        while (k < changes.items.len) {
            changes.items[k].deinit(alloc);
            k += 1;
        }
        changes.deinit(alloc);
    }

    // Added: present in `next` but not in `prev`
    let i: usize = 0;
    while (i < next.len) {
        let found = false;
        let j: usize = 0;
        while (j < prev.len) {
            if (next[i].eql(prev[j])) {
                found = true;
                break;
            }
            j += 1;
        }
        if (!found) {
            const cloned = try next[i].clone(alloc);
            try changes.append(alloc, IfChangeType {
                kind: IfChangeKind.Added,
                iface: cloned,
            });
        }
        i += 1;
    }

    // Removed: present in `prev` but not in `next`
    let r: usize = 0;
    while (r < prev.len) {
        let found = false;
        let j: usize = 0;
        while (j < next.len) {
            if (prev[r].eql(next[j])) {
                found = true;
                break;
            }
            j += 1;
        }
        if (!found) {
            const cloned = try prev[r].clone(alloc);
            try changes.append(alloc, IfChangeType {
                kind: IfChangeKind.Removed,
                iface: cloned,
            });
        }
        r += 1;
    }

    return changes.toOwnedSlice(alloc);
}

/// Low-level Linux Netlink listener subscribed to `RTNLGRP_LINK` notifications.
/// Mirrors `if_addrs::posix_not_apple::PosixIfChangeNotifier`.
pub struct PosixIfChangeNotifier {
    pub sock: NetlinkSocket,

    pub static fn init(): !PosixIfChangeNotifier {
        const groups: u32 = RTNLGRP_LINK | RTNLGRP_IPV4_IFADDR | RTNLGRP_IPV6_IFADDR;
        const sock = try NetlinkSocket.open(groups);
        return PosixIfChangeNotifier { sock: sock };
    }

    pub fn deinit(*_) {
        _.sock.close();
    }

    /// Wait up to `timeout_ms` milliseconds for a Netlink interface event.
    /// Returns `true` if an event was received, `false` on timeout (`EAGAIN`/`EWOULDBLOCK`).
    /// Pass `null` for an indefinite blocking wait.
    pub fn wait(*_, alloc: std.mem.Allocator, timeout_ms: u64?): !bool {
        let tv: std.os.linux.timeval = std.mem.zeroes(std.os.linux.timeval);
        tv.sec = 0;
        tv.usec = 0;
        if (timeout_ms != null) {
            const ms = timeout_ms.?;
            tv.sec = @intCast(ms / 1000);
            tv.usec = @intCast((ms % 1000) * 1000);
            // A zero timeval means infinite timeout in SO_RCVTIMEO; clamp to 1us.
            if (tv.sec == 0 && tv.usec == 0) {
                tv.usec = 1;
            }
        }
        const opt_rc = std.os.linux.setsockopt(
            _.sock.fd,
            std.os.linux.SOL.SOCKET,
            std.os.linux.SO.RCVTIMEO,
            unsafe { @ptrCast(&tv) },
            @sizeOf(std.os.linux.timeval),
        );
        if (std.os.linux.errno(opt_rc) != .SUCCESS) {
            return error.SetSockOptFailed;
        }

        const buf = try unsafe { alloc.alloc(u8, RECV_BUFFER_LEN) };
        defer { unsafe { alloc.free(buf); } }

        const n_rc = std.os.linux.recvfrom(_.sock.fd, buf.ptr, buf.len, 0, null, null);
        const err = std.os.linux.errno(n_rc);
        if (err == .AGAIN) return false;
        if (err == .INTR) return false;
        if (err != .SUCCESS) return error.NetlinkRecvFailed;
        return true;
    }
}

/// High-level monitor for network interface changes (`if_addrs::IfChangeNotifier`).
pub struct IfChangeNotifier {
    pub inner: PosixIfChangeNotifier,
    pub last_ifs: []Interface,
    pub alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator): !IfChangeNotifier {
        let inner = try PosixIfChangeNotifier.init();
        errdefer inner.deinit();
        const init_ifs = try getIfAddrs(alloc);
        return IfChangeNotifier {
            inner: inner,
            last_ifs: init_ifs,
            alloc: alloc,
        };
    }

    pub fn deinit(*_) {
        _.inner.deinit();
        freeInterfaces(_.alloc, _.last_ifs);
        _.last_ifs = _.last_ifs[0..0];
    }

    /// Return the current cached snapshot of interfaces.
    pub fn snapshot(): []const Interface {
        return _.last_ifs;
    }

    /// Refresh the snapshot immediately and return any `Added`/`Removed` changes since last check.
    pub fn poll(*_): ![]IfChangeType {
        const new_ifs = try getIfAddrs(_.alloc);
        errdefer freeInterfaces(_.alloc, new_ifs);
        const changes = try diffInterfaces(_.alloc, _.last_ifs, new_ifs);
        freeInterfaces(_.alloc, _.last_ifs);
        _.last_ifs = new_ifs;
        return changes;
    }

    /// Wait up to `timeout_ms` for an OS notification and return the resulting interface changes.
    /// Returns `error.WouldBlock` on timeout.
    pub fn wait(*_, timeout_ms: u64?): ![]IfChangeType {
        const got_event = try _.inner.wait(_.alloc, timeout_ms);
        if (!got_event) return error.WouldBlock;
        return _.poll();
    }
}
