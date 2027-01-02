// ContainerRequest diff diagnostics (for debugging reuse cache misses) and container FS change tracking.

const std = @import("std");
import { strEq } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { ContainerRequest } from "./image.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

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
        return FsChangeEntry{ path: dupeBytes(alloc, path)?, kind: kind };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.path);
    }
}

/// Lists human-readable field differences between two `ContainerRequest` instances
/// to explain why a reuse fingerprint matched or missed.
pub struct ContainerRequestDiff {
    differences: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),

    pub static fn compare(alloc: std.mem.Allocator, a: *ContainerRequest, b: *ContainerRequest): ContainerRequestDiff! {
        let diff = ContainerRequestDiff{
            differences: ManagedVec<[]u8>.init(alloc),
        };
        errdefer diff.deinit(alloc);

        if (!strEq(a.image.name, b.image.name) || !strEq(a.image.selection.value, b.image.selection.value)) {
            diff.differences.push(dupeBytes(alloc, "image")?)?;
        }
        if (a.privileged != b.privileged) {
            diff.differences.push(dupeBytes(alloc, "privileged")?)?;
        }
        if (a.readonly_rootfs != b.readonly_rootfs) {
            diff.differences.push(dupeBytes(alloc, "readonly_rootfs")?)?;
        }
        if (a.cmd.items.len != b.cmd.items.len) {
            diff.differences.push(dupeBytes(alloc, "cmd")?)?;
        } else {
            for (i of 0..a.cmd.items.len) {
                if (!strEq(a.cmd.items[i], b.cmd.items[i])) {
                    diff.differences.push(dupeBytes(alloc, "cmd")?)?;
                    break;
                }
            }
        }
        if (a.env_vars.items.len != b.env_vars.items.len) {
            diff.differences.push(dupeBytes(alloc, "env_vars")?)?;
        } else {
            for (kv of a.env_vars.items) {
                const bv = b.getEnvVar(kv.key);
                if (bv == null || !strEq(bv.?, kv.value)) {
                    let eb = OwnedBytes.init(alloc);
                    errdefer eb.deinit();
                    eb.appendFmt("env:{s}", .{kv.key})?;
                    diff.differences.push(eb.toOwnedSlice()?)?;
                }
            }
        }
        if (a.exposed_ports.items.len != b.exposed_ports.items.len) {
            diff.differences.push(dupeBytes(alloc, "exposed_ports")?)?;
        }
        if (a.mounts.items.len != b.mounts.items.len) {
            diff.differences.push(dupeBytes(alloc, "mounts")?)?;
        }
        if (!optStrEq(a.network, b.network)) {
            diff.differences.push(dupeBytes(alloc, "network")?)?;
        }
        if (!optStrEq(a.entrypoint, b.entrypoint)) {
            diff.differences.push(dupeBytes(alloc, "entrypoint")?)?;
        }
        if (!optStrEq(a.user, b.user)) {
            diff.differences.push(dupeBytes(alloc, "user")?)?;
        }
        if (!optStrEq(a.working_dir, b.working_dir)) {
            diff.differences.push(dupeBytes(alloc, "working_dir")?)?;
        }
        return diff;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (d of _.differences.items) freeBytes(alloc, d);
        _.differences.deinit();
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
