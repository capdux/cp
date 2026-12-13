// ContainerRequest diff diagnostics (for debugging reuse cache misses) and container FS change tracking.

const std = @import("std");
import { strEq } from "cap:ascii";
import { ContainerRequest } from "./image.cp";

/// Filesystem change kind returned by Docker `GET /containers/{id}/changes`.
pub enum FsChangeKind: u8 {
    Modified = 0,
    Added = 1,
    Deleted = 2,

    pub fn asChar(): u8 {
        return switch (_) {
            .Modified => 'C',
            .Added => 'A',
            .Deleted => 'D',
        };
    }
}

pub struct FsChangeEntry {
    path: []u8 = [],
    kind: FsChangeKind = .Modified,

    pub static fn init(alloc: std.mem.Allocator, path: []const u8, kind: FsChangeKind): FsChangeEntry! {
        return FsChangeEntry{ path: alloc.dupe(u8, path)?, kind: kind };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.path.len > 0) alloc.free(_.path);
    }
}

/// Lists human-readable field differences between two `ContainerRequest` instances
/// to explain why a reuse fingerprint matched or missed.
pub struct ContainerRequestDiff {
    differences: std.ArrayList([]u8) = std.ArrayList([]u8).empty,

    pub static fn compare(alloc: std.mem.Allocator, a: *ContainerRequest, b: *ContainerRequest): ContainerRequestDiff! {
        let diff = ContainerRequestDiff{};
        errdefer diff.deinit(alloc);

        if (!strEq(a.image.name, b.image.name) || !strEq(a.image.selection.value, b.image.selection.value)) {
            diff.differences.append(alloc, alloc.dupe(u8, "image")?)?;
        }
        if (a.privileged != b.privileged) {
            diff.differences.append(alloc, alloc.dupe(u8, "privileged")?)?;
        }
        if (a.readonly_rootfs != b.readonly_rootfs) {
            diff.differences.append(alloc, alloc.dupe(u8, "readonly_rootfs")?)?;
        }
        if (a.cmd.items.len != b.cmd.items.len) {
            diff.differences.append(alloc, alloc.dupe(u8, "cmd")?)?;
        } else {
            for (i of 0..a.cmd.items.len) {
                if (!strEq(a.cmd.items[i], b.cmd.items[i])) {
                    diff.differences.append(alloc, alloc.dupe(u8, "cmd")?)?;
                    break;
                }
            }
        }
        if (a.env_vars.items.len != b.env_vars.items.len) {
            diff.differences.append(alloc, alloc.dupe(u8, "env_vars")?)?;
        } else {
            for (kv of a.env_vars.items) {
                const bv = b.getEnvVar(kv.key);
                if (bv == null || !strEq(bv.?, kv.value)) {
                    diff.differences.append(alloc, std.fmt.allocPrint(alloc, "env:{s}", .{kv.key})?)?;
                }
            }
        }
        if (a.exposed_ports.items.len != b.exposed_ports.items.len) {
            diff.differences.append(alloc, alloc.dupe(u8, "exposed_ports")?)?;
        }
        if (a.mounts.items.len != b.mounts.items.len) {
            diff.differences.append(alloc, alloc.dupe(u8, "mounts")?)?;
        }
        if (!optStrEq(a.network, b.network)) {
            diff.differences.append(alloc, alloc.dupe(u8, "network")?)?;
        }
        if (!optStrEq(a.entrypoint, b.entrypoint)) {
            diff.differences.append(alloc, alloc.dupe(u8, "entrypoint")?)?;
        }
        if (!optStrEq(a.user, b.user)) {
            diff.differences.append(alloc, alloc.dupe(u8, "user")?)?;
        }
        if (!optStrEq(a.working_dir, b.working_dir)) {
            diff.differences.append(alloc, alloc.dupe(u8, "working_dir")?)?;
        }
        return diff;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (d of _.differences.items) alloc.free(d);
        _.differences.deinit(alloc);
    }

    pub fn isIdentical(): bool {
        return _.differences.items.len == 0;
    }

    pub fn diffCount(): usize {
        return _.differences.items.len;
    }
}

fn optStrEq(a: ([]u8)?, b: ([]u8)?): bool {
    if (va := a) {
        if (vb := b) return strEq(va, vb);
        return false;
    }
    return b == null;
}
