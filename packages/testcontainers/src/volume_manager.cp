// Managed Docker volume registry, attachment ref-counting, and orphan pruning.

const std = @import("std");
import { strEq } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { TcErr } from "./error.cp";
import { StringKV } from "./image.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

pub struct ManagedVolume {
    name: []u8 = [],
    driver: []u8 = [],
    mountpoint: []u8 = [],
    labels: ManagedVec<StringKV> = ManagedVec<StringKV>.init(std.heap.page_allocator),
    attached_containers: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    created_by_tc: bool = true,

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, driver: []const u8): ManagedVolume! {
        const n = dupeBytes(alloc, name)?;
        errdefer freeBytes(alloc, n);
        const d = dupeBytes(alloc, if (driver.len > 0) driver else "local")?;
        errdefer freeBytes(alloc, d);
        return ManagedVolume{
            name: n,
            driver: d,
            mountpoint: std.fmt.allocPrint(alloc, "/var/lib/docker/volumes/{s}/_data", .{name})?,
            labels: ManagedVec<StringKV>.init(alloc),
            attached_containers: ManagedVec<[]u8>.init(alloc),
            created_by_tc: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) freeBytes(alloc, _.name);
        if (_.driver.len > 0) freeBytes(alloc, _.driver);
        if (_.mountpoint.len > 0) freeBytes(alloc, _.mountpoint);
        for (*kv of _.labels.items) kv.deinit(alloc);
        _.labels.deinit();
        for (cid of _.attached_containers.items) freeBytes(alloc, cid);
        _.attached_containers.deinit();
    }

    pub fn attach(*_, alloc: std.mem.Allocator, cid: []const u8): !void {
        for (existing of _.attached_containers.items) {
            if (strEq(existing, cid)) return;
        }
        if (_.attached_containers.buf.len == 0) _.attached_containers.alloc = alloc;
        _.attached_containers.push(dupeBytes(alloc, cid)?)?;
    }

    pub fn detach(*_, alloc: std.mem.Allocator, cid: []const u8): bool {
        for (i of 0.._.attached_containers.items.len) {
            if (strEq(_.attached_containers.items[i], cid)) {
                if (removed := _.attached_containers.swapRemove(@intCast(i))) {
                    freeBytes(alloc, removed);
                }
                return true;
            }
        }
        return false;
    }

    pub fn isUnused(): bool {
        return _.attached_containers.items.len == 0;
    }
}

/// Registry tracking Docker volumes created during test runs with automatic orphan pruning.
pub struct VolumeRegistry {
    volumes: ManagedVec<ManagedVolume> = ManagedVec<ManagedVolume>.init(std.heap.page_allocator),

    pub static fn init(): VolumeRegistry { return VolumeRegistry{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*v of _.volumes.items) v.deinit(alloc);
        _.volumes.deinit();
    }

    pub fn createVolume(*_, alloc: std.mem.Allocator, name: []const u8, driver: []const u8): !void {
        for (v of _.volumes.items) {
            if (strEq(v.name, name)) return;
        }
        if (_.volumes.buf.len == 0) _.volumes.alloc = alloc;
        _.volumes.push(ManagedVolume.init(alloc, name, driver)?)?;
    }

    pub fn find(*_, name: []const u8): (*ManagedVolume)? {
        for (i of 0.._.volumes.items.len) {
            if (strEq(_.volumes.items[i].name, name)) return &_.volumes.items[i];
        }
        return null;
    }

    pub fn attachContainer(*_, alloc: std.mem.Allocator, vol_name: []const u8, cid: []const u8): !void {
        const v = _.find(vol_name) orelse return TcErr.InvalidMount;
        v.attach(alloc, cid)?;
    }

    pub fn detachContainerEverywhere(*_, alloc: std.mem.Allocator, cid: []const u8) {
        for (*v of _.volumes.items) {
            * = v.detach(alloc, cid);
        }
    }

    /// Remove all Testcontainers-managed volumes that have zero attached containers.
    pub fn pruneUnused(*_, alloc: std.mem.Allocator): usize {
        let write_idx: usize = 0;
        let pruned: usize = 0;
        for (i of 0.._.volumes.items.len) {
            if (_.volumes.items[i].created_by_tc && _.volumes.items[i].isUnused()) {
                let dead = _.volumes.items[i];
                dead.deinit(alloc);
                pruned += 1;
            } else {
                _.volumes.items[write_idx] = _.volumes.items[i];
                write_idx += 1;
            }
        }
        _.volumes.len = write_idx;
        _.volumes.items = _.volumes.buf[0..write_idx];
        return pruned;
    }

    pub fn count(): usize { return _.volumes.items.len; }
}
