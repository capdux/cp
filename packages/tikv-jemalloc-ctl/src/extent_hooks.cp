// tikv_jemalloc_ctl::extent_hooks — jemalloc tcache.* lifecycle & custom extent hook pool simulator
const std = @import("std");
import { JemallocError } from "./error.cp";

/// Explicit thread cache descriptor (`tcache.create` / `tcache.flush` / `tcache.destroy`).
pub struct TcacheDescriptor {
    pub id: u32,
    pub cached_bytes: usize = 0,
    pub flush_count: u64 = 0,
    pub destroyed: bool = false,
}

/// Registry managing explicit jemalloc thread caches (`tcache.*` mallctl namespace).
pub struct TcacheRegistry {
    pub caches: std.ArrayList(TcacheDescriptor),
    pub next_id: u32 = 1,

    pub static fn init(): TcacheRegistry {
        return .{ .caches = .empty, .next_id = 1 };
    }

    /// Create an explicit tcache (`tcache.create`) and return its identifier.
    pub fn create(*_, allocator: std.mem.Allocator): !u32 {
        const id = _.next_id;
        _.next_id += 1;
        try _.caches.append(allocator, .{ .id = id });
        return id;
    }

    fn findIdx(id: u32): usize? {
        let i: usize = 0;
        while (i < _.caches.items.len) : (i += 1) {
            if (_.caches.items[i].id == id and !_.caches.items[i].destroyed) return i;
        }
        return null;
    }

    /// Flush all cached objects in `id` back to their owning arenas (`tcache.flush`).
    pub fn flush(*_, id: u32): !usize {
        const idx = _.findIdx(id) orelse return JemallocError.InvalidArgument;
        const flushed = _.caches.items[idx].cached_bytes;
        _.caches.items[idx].cached_bytes = 0;
        _.caches.items[idx].flush_count += 1;
        return flushed;
    }

    /// Destroy an explicit tcache (`tcache.destroy`).
    pub fn destroy(*_, id: u32): !void {
        const idx = _.findIdx(id) orelse return JemallocError.InvalidArgument;
        _.caches.items[idx].cached_bytes = 0;
        _.caches.items[idx].destroyed = true;
    }

    pub fn activeCount(): usize {
        let count: usize = 0;
        for (c of _.caches.items) {
            if (!c.destroyed) count += 1;
        }
        return count;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.caches.deinit(allocator);
    }
}

/// Lifecycle state of a jemalloc virtual memory extent.
pub const ExtentState = enum {
    Active,
    Dirty,
    Muzzy,
    Retained,
    Destroyed,

    pub fn label(): []const u8 {
        return switch (_) {
            .Active => "active",
            .Dirty => "dirty",
            .Muzzy => "muzzy",
            .Retained => "retained",
            .Destroyed => "destroyed",
        };
    }
};

/// Single virtual memory extent managed by an arena's extent hooks (`arena.<i>.extent_hooks`).
pub struct ExtentRecord {
    pub addr: usize,
    pub size: usize,
    pub arena_index: u32,
    pub state: ExtentState,
    pub zeroed: bool,
    pub committed: bool,

    pub fn endAddr(): usize {
        return _.addr + _.size;
    }

    pub fn isAdjacentTo(other: ExtentRecord): bool {
        return _.endAddr() == other.addr and _.arena_index == other.arena_index;
    }
}

/// Capability flags describing a custom `extent_hooks_t` implementation.
pub struct ExtentHookCapabilities {
    pub supports_dalloc: bool = true,
    pub supports_destroy: bool = true,
    pub supports_commit: bool = true,
    pub supports_decommit: bool = true,
    pub supports_purge_lazy: bool = true,
    pub supports_purge_forced: bool = true,
    pub supports_split: bool = true,
    pub supports_merge: bool = true,

    pub static fn defaultPosix(): ExtentHookCapabilities {
        return .{};
    }

    pub static fn retainOnly(): ExtentHookCapabilities {
        return .{
            .supports_dalloc = false,
            .supports_destroy = false,
            .supports_commit = false,
            .supports_decommit = false,
            .supports_purge_lazy = true,
            .supports_purge_forced = true,
            .supports_split = true,
            .supports_merge = true,
        };
    }
}

/// Arena extent pool supporting alloc, dalloc, lazy/forced purge, split, and merge operations.
pub struct ExtentPool {
    pub arena_index: u32,
    pub page_size: usize,
    pub next_addr: usize,
    pub caps: ExtentHookCapabilities,
    pub extents: std.ArrayList(ExtentRecord),

    pub static fn init(arena_index: u32, page_size: usize, caps: ExtentHookCapabilities): ExtentPool {
        return .{
            .arena_index = arena_index,
            .page_size = if (page_size == 0) 4096 else page_size,
            .next_addr = 0x10000000,
            .caps = caps,
            .extents = .empty,
        };
    }

    pub fn allocExtent(*_, allocator: std.mem.Allocator, size: usize, zeroed: bool): !usize {
        if (size == 0 or (size % _.page_size) != 0) return JemallocError.InvalidArgument;
        const addr = _.next_addr;
        _.next_addr += size;
        try _.extents.append(allocator, .{
            .addr = addr,
            .size = size,
            .arena_index = _.arena_index,
            .state = .Active,
            .zeroed = zeroed,
            .committed = true,
        });
        return addr;
    }

    fn findByAddr(addr: usize): usize? {
        let i: usize = 0;
        while (i < _.extents.items.len) : (i += 1) {
            if (_.extents.items[i].addr == addr and _.extents.items[i].state != .Destroyed) return i;
        }
        return null;
    }

    pub fn dallocExtent(*_, addr: usize): !void {
        const idx = _.findByAddr(addr) orelse return JemallocError.InvalidArgument;
        _.extents.items[idx].state = if (_.caps.supports_dalloc) .Dirty else .Retained;
    }

    pub fn purgeLazy(*_, addr: usize): !void {
        if (!_.caps.supports_purge_lazy) return JemallocError.NotSupported;
        const idx = _.findByAddr(addr) orelse return JemallocError.InvalidArgument;
        _.extents.items[idx].state = .Muzzy;
    }

    pub fn purgeForced(*_, addr: usize): !void {
        if (!_.caps.supports_purge_forced) return JemallocError.NotSupported;
        const idx = _.findByAddr(addr) orelse return JemallocError.InvalidArgument;
        _.extents.items[idx].state = .Retained;
        _.extents.items[idx].zeroed = true;
    }

    pub fn splitExtent(*_, allocator: std.mem.Allocator, addr: usize, first_size: usize): !usize {
        if (!_.caps.supports_split) return JemallocError.NotSupported;
        const idx = _.findByAddr(addr) orelse return JemallocError.InvalidArgument;
        const orig = _.extents.items[idx];
        if (first_size == 0 or first_size >= orig.size or (first_size % _.page_size) != 0) {
            return JemallocError.InvalidArgument;
        }
        const second_addr = orig.addr + first_size;
        const second_size = orig.size - first_size;
        _.extents.items[idx].size = first_size;
        try _.extents.append(allocator, .{
            .addr = second_addr,
            .size = second_size,
            .arena_index = orig.arena_index,
            .state = orig.state,
            .zeroed = orig.zeroed,
            .committed = orig.committed,
        });
        return second_addr;
    }

    pub fn mergeExtents(*_, addr_a: usize, addr_b: usize): !usize {
        if (!_.caps.supports_merge) return JemallocError.NotSupported;
        const ia = _.findByAddr(addr_a) orelse return JemallocError.InvalidArgument;
        const ib = _.findByAddr(addr_b) orelse return JemallocError.InvalidArgument;
        if (ia == ib) return JemallocError.InvalidArgument;
        if (!_.extents.items[ia].isAdjacentTo(_.extents.items[ib])) return JemallocError.InvalidArgument;
        _.extents.items[ia].size += _.extents.items[ib].size;
        _.extents.items[ib].state = .Destroyed;
        return _.extents.items[ia].size;
    }

    pub fn bytesInState(state: ExtentState): usize {
        let total: usize = 0;
        for (e of _.extents.items) {
            if (e.state == state) total += e.size;
        }
        return total;
    }

    pub fn extentCount(): usize {
        let n: usize = 0;
        for (e of _.extents.items) {
            if (e.state != .Destroyed) n += 1;
        }
        return n;
    }

    pub fn totalMappedBytes(): usize {
        let total: usize = 0;
        for (e of _.extents.items) {
            if (e.state != .Destroyed) total += e.size;
        }
        return total;
    }

    pub fn purgeAllDirty(*_): usize {
        let purged: usize = 0;
        let i: usize = 0;
        while (i < _.extents.items.len) : (i += 1) {
            if (_.extents.items[i].state == .Dirty) {
                _.extents.items[i].state = .Retained;
                _.extents.items[i].zeroed = true;
                purged += _.extents.items[i].size;
            }
        }
        return purged;
    }

    pub fn decayAllMuzzy(*_): usize {
        let decayed: usize = 0;
        let i: usize = 0;
        while (i < _.extents.items.len) : (i += 1) {
            if (_.extents.items[i].state == .Muzzy) {
                _.extents.items[i].state = .Retained;
                decayed += _.extents.items[i].size;
            }
        }
        return decayed;
    }

    pub fn formatPoolSummary(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(
            allocator,
            "arena={d} extents={d} active={d}B dirty={d}B muzzy={d}B retained={d}B",
            .{
                _.arena_index,
                _.extentCount(),
                _.bytesInState(.Active),
                _.bytesInState(.Dirty),
                _.bytesInState(.Muzzy),
                _.bytesInState(.Retained),
            },
        );
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.extents.deinit(allocator);
    }
}
