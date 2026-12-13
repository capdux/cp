// Linux capability set calculator and security_opt validator for Docker containers.

const std = @import("std");
import { strEq, eqIgnoreCase } from "cap:ascii";

pub const DEFAULT_DOCKER_CAPS: [14][]const u8 = [
    "AUDIT_WRITE",
    "CHOWN",
    "DAC_OVERRIDE",
    "FOWNER",
    "FSETID",
    "KILL",
    "MKNOD",
    "NET_BIND_SERVICE",
    "NET_RAW",
    "SETFCAP",
    "SETGID",
    "SETPCAP",
    "SETUID",
    "SYS_CHROOT",
];

/// Computes the effective Linux capability set of a container given Docker's
/// default capabilities plus `cap_add` and `cap_drop` lists.
pub struct CapabilitySet {
    caps: std.ArrayList([]u8) = std.ArrayList([]u8).empty,

    pub static fn dockerDefault(alloc: std.mem.Allocator): CapabilitySet! {
        let set = CapabilitySet{};
        errdefer set.deinit(alloc);
        for (c of DEFAULT_DOCKER_CAPS) {
            set.caps.append(alloc, alloc.dupe(u8, c)?)?;
        }
        return set;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (c of _.caps.items) alloc.free(c);
        _.caps.deinit(alloc);
    }

    pub fn has(cap: []const u8): bool {
        const norm = stripCapPrefix(cap);
        for (c of _.caps.items) {
            if (eqIgnoreCase(c, norm)) return true;
        }
        return false;
    }

    pub fn add(*_, alloc: std.mem.Allocator, cap: []const u8): !void {
        const norm = stripCapPrefix(cap);
        if (_.has(norm)) return;
        _.caps.append(alloc, alloc.dupe(u8, norm)?)?;
    }

    pub fn drop(*_, alloc: std.mem.Allocator, cap: []const u8) {
        const norm = stripCapPrefix(cap);
        if (eqIgnoreCase(norm, "ALL")) {
            for (c of _.caps.items) alloc.free(c);
            _.caps.clearRetainingCapacity();
            return;
        }
        for (i of 0.._.caps.items.len) {
            if (eqIgnoreCase(_.caps.items[i], norm)) {
                const removed = _.caps.swapRemove(i);
                alloc.free(removed);
                return;
            }
        }
    }

    pub fn count(): usize { return _.caps.items.len; }
}

fn stripCapPrefix(s: []const u8): []const u8 {
    if (s.len > 4 && eqIgnoreCase(s[0..4], "CAP_")) {
        return s[4..];
    }
    return s;
}
