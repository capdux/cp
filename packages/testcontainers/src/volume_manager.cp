// Managed Docker volume registry, attachment ref-counting, and orphan pruning.

const std = @import("std");
import { strEq } from "cap:ascii";
import { TcErr } from "./error.cp";
import { StringKV } from "./image.cp";

pub struct ManagedVolume {
    name: []u8 = [],
    driver: []u8 = [],
    mountpoint: []u8 = [],
    labels: std.ArrayList(StringKV) = std.ArrayList(StringKV).empty,
    attached_containers: std.ArrayList([]u8) = std.ArrayList([]u8).empty,
    created_by_tc: bool = true,

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, driver: []const u8): ManagedVolume! {
        const n = alloc.dupe(u8, name)?;
        errdefer alloc.free(n);
        const d = alloc.dupe(u8, if (driver.len > 0) driver else "local")?;
        errdefer alloc.free(d);
        return ManagedVolume{
            name: n,
            driver: d,
            mountpoint: std.fmt.allocPrint(alloc, "/var/lib/docker/volumes/{s}/_data", .{name})?,
            created_by_tc: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) alloc.free(_.name);
        if (_.driver.len > 0) alloc.free(_.driver);
        if (_.mountpoint.len > 0) alloc.free(_.mountpoint);
        for (*kv of _.labels.items) kv.deinit(alloc);
        _.labels.deinit(alloc);
        for (cid of _.attached_containers.items) alloc.free(cid);
        _.attached_containers.deinit(alloc);
    }

    pub fn attach(*_, alloc: std.mem.Allocator, cid: []const u8): !void {
        for (existing of _.attached_containers.items) {
            if (strEq(existing, cid)) return;
        }
        _.attached_containers.append(alloc, alloc.dupe(u8, cid)?)?;
    }

    pub fn detach(*_, alloc: std.mem.Allocator, cid: []const u8): bool {
        for (i of 0.._.attached_containers.items.len) {
            if (strEq(_.attached_containers.items[i], cid)) {
                const removed = _.attached_containers.swapRemove(i);
                alloc.free(removed);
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
    volumes: std.ArrayList(ManagedVolume) = std.ArrayList(ManagedVolume).empty,

    pub static fn init(): VolumeRegistry { return VolumeRegistry{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*v of _.volumes.items) v.deinit(alloc);
        _.volumes.deinit(alloc);
    }

    pub fn createVolume(*_, alloc: std.mem.Allocator, name: []const u8, driver: []const u8): !void {
        for (v of _.volumes.items) {
            if (strEq(v.name, name)) return;
        }
        _.volumes.append(alloc, ManagedVolume.init(alloc, name, driver)?)?;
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
        _.volumes.items.len = write_idx;
        return pruned;
    }

    pub fn count(): usize { return _.volumes.items.len; }
}
