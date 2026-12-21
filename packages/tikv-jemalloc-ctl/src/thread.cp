// tikv_jemalloc_ctl::thread — Per-thread allocated/deallocated counters, arena binding & tcache control (src/thread.rs)
const std = @import("std");
import { JemallocError } from "./error.cp";

/// Per-thread jemalloc state (`thread.{allocated,deallocated,arena,tcache.enabled,tcache.flush,prof.active,prof.name}`).
pub struct ThreadAllocState {
    pub thread_id: u64,
    pub allocated: u64 = 0,
    pub deallocated: u64 = 0,
    pub arena_index: u32 = 0,
    pub tcache_enabled: bool = true,
    pub tcache_flush_count: u64 = 0,
    pub prof_active: bool = true,
    pub prof_name: []u8,

    pub static fn init(allocator: std.mem.Allocator, tid: u64, arena_index: u32): !ThreadAllocState {
        return .{
            .thread_id = tid,
            .allocated = 0,
            .deallocated = 0,
            .arena_index = arena_index,
            .tcache_enabled = true,
            .tcache_flush_count = 0,
            .prof_active = true,
            .prof_name = try unsafe { allocator.dupe(u8, "") },
        };
    }

    pub fn recordAlloc(*_, bytes: u64) {
        _.allocated += bytes;
    }

    pub fn recordDealloc(*_, bytes: u64) {
        _.deallocated += bytes;
    }

    /// Net live bytes attributed to this thread (`allocated - deallocated`).
    pub fn netAllocated(): i64 {
        return @as(i64, @intCast(_.allocated)) - @as(i64, @intCast(_.deallocated));
    }

    pub fn setArena(*_, arena_idx: u32) {
        _.arena_index = arena_idx;
    }

    pub fn setTcacheEnabled(*_, enabled: bool) {
        _.tcache_enabled = enabled;
    }

    pub fn flushTcache(*_) {
        _.tcache_flush_count += 1;
    }

    pub fn setProfActive(*_, active: bool) {
        _.prof_active = active;
    }

    pub fn setProfName(*_, allocator: std.mem.Allocator, name: []const u8): !void {
        unsafe { allocator.free(_.prof_name); }
        _.prof_name = try unsafe { allocator.dupe(u8, name) };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.prof_name); }
    }
}

/// Multi-thread registry tracking per-thread allocation counters across worker pools.
pub struct ThreadRegistry {
    pub threads: std.ArrayList(ThreadAllocState),

    pub static fn init(): ThreadRegistry {
        return .{ .threads = .empty };
    }

    pub fn registerThread(*_, allocator: std.mem.Allocator, tid: u64, arena_idx: u32): !void {
        for (t of _.threads.items) {
            if (t.thread_id == tid) return JemallocError.InvalidArgument;
        }
        try _.threads.append(allocator, try ThreadAllocState.init(allocator, tid, arena_idx));
    }

    pub fn getMut(*_, tid: u64): (*ThreadAllocState)? {
        let i: usize = 0;
        while (i < _.threads.items.len) : (i += 1) {
            if (_.threads.items[i].thread_id == tid) return &_.threads.items[i];
        }
        return null;
    }

    pub fn totalAllocatedAllThreads(): u64 {
        let sum: u64 = 0;
        for (t of _.threads.items) sum += t.allocated;
        return sum;
    }

    pub fn totalDeallocatedAllThreads(): u64 {
        let sum: u64 = 0;
        for (t of _.threads.items) sum += t.deallocated;
        return sum;
    }

    pub fn threadCount(): usize {
        return _.threads.items.len;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.threads.items.len) : (i += 1) _.threads.items[i].deinit(allocator);
        _.threads.deinit(allocator);
    }
}
