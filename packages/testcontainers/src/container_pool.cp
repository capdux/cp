// Ephemeral port allocator, container label query filter, and session container pool.

const std = @import("std");
import { strEq } from "cap:ascii";
import { TcErr } from "./error.cp";
import { DockerClient, ContainerRecord, ContainerStatus } from "./client.cp";

/// Collision-free ephemeral host port allocator with release/reuse tracking.
pub struct EphemeralPortAllocator {
    range_start: u16 = 32768,
    range_end: u16 = 60999,
    cursor: u16 = 32768,
    allocated: std.ArrayList(u16) = std.ArrayList(u16).empty,

    pub static fn init(start: u16, end: u16): EphemeralPortAllocator {
        return EphemeralPortAllocator{
            range_start: start,
            range_end: end,
            cursor: start,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.allocated.deinit(alloc);
    }

    pub fn isAllocated(port: u16): bool {
        for (p of _.allocated.items) {
            if (p == port) return true;
        }
        return false;
    }

    pub fn reserve(*_, alloc: std.mem.Allocator, port: u16): !void {
        if (_.isAllocated(port)) return TcErr.PortNotMapped;
        _.allocated.append(alloc, port)?;
    }

    pub fn allocate(*_, alloc: std.mem.Allocator): u16! {
        const span: usize = @as(usize, _.range_end - _.range_start) + 1;
        for (step of 0..span) {
            * = step;
            const candidate = _.cursor;
            _.cursor = if (_.cursor >= _.range_end) _.range_start else _.cursor + 1;
            if (!_.isAllocated(candidate)) {
                _.allocated.append(alloc, candidate)?;
                return candidate;
            }
        }
        return TcErr.PortNotMapped;
    }

    pub fn release(*_, port: u16): bool {
        for (i of 0.._.allocated.items.len) {
            if (_.allocated.items[i] == port) {
                * = _.allocated.swapRemove(i);
                return true;
            }
        }
        return false;
    }

    pub fn activeCount(): usize {
        return _.allocated.items.len;
    }
}

/// Filter criteria for querying containers in a `DockerClient`.
pub struct ContainerFilter {
    status: ContainerStatus? = null,
    image_prefix: ([]const u8)? = null,
    label_key: ([]const u8)? = null,
    label_value: ([]const u8)? = null,

    pub static fn all(): ContainerFilter { return ContainerFilter{}; }

    pub fn withStatus(*_, st: ContainerStatus): *ContainerFilter { _.status = st; return _; }
    pub fn withImagePrefix(*_, pfx: []const u8): *ContainerFilter { _.image_prefix = pfx; return _; }
    pub fn withLabel(*_, key: []const u8, val: []const u8): *ContainerFilter {
        _.label_key = key;
        _.label_value = val;
        return _;
    }

    pub fn matches(rec: *const ContainerRecord): bool {
        if (st := _.status) {
            if (rec.status != st) return false;
        }
        if (pfx := _.image_prefix) {
            if (rec.image_ref.len < pfx.len) return false;
            if (!strEq(rec.image_ref[0..pfx.len], pfx)) return false;
        }
        if (lk := _.label_key) {
            const actual = rec.getLabel(lk) orelse return false;
            if (lv := _.label_value) {
                if (!strEq(actual, lv)) return false;
            }
        }
        return true;
    }
}

/// Query `client` for all container IDs matching `filter`.
pub fn listMatchingContainers(alloc: std.mem.Allocator, client: *const DockerClient, filter: ContainerFilter): std.ArrayList([]u8)! {
    let out: std.ArrayList([]u8) = std.ArrayList([]u8).empty;
    errdefer {
        for (cid of out.items) alloc.free(cid);
        out.deinit(alloc);
    }
    for (i of 0..client.containers.items.len) {
        if (filter.matches(&client.containers.items[i])) {
            out.append(alloc, alloc.dupe(u8, client.containers.items[i].id)?)?;
        }
    }
    return out;
}
