// tikv_jemalloc_ctl::raw — Core mallctl / mallctlnametomib / mallctlbymib engine (src/raw.rs)
const std = @import("std");
import { JemallocError } from "./error.cp";
import { Mib, MibTable } from "./keys.cp";

/// Access permission bitmask for a mallctl key.
pub const AccessMode = enum {
    ReadOnly,
    WriteOnly,
    ReadWrite,

    pub fn canRead(): bool {
        return _ == .ReadOnly or _ == .ReadWrite;
    }

    pub fn canWrite(): bool {
        return _ == .WriteOnly or _ == .ReadWrite;
    }
};

/// Dynamic value stored for a jemalloc `mallctl` key.
pub const MallctlValue = union(enum) {
    bool_val: bool,
    usize_val: usize,
    isize_val: isize,
    u64_val: u64,
    u32_val: u32,
    str_val: []u8,
    void_val: void,

    pub fn asBool(): !bool {
        return switch (_) {
            .bool_val => |b| b,
            else => JemallocError.InvalidArgument,
        };
    }

    pub fn asUsize(): !usize {
        return switch (_) {
            .usize_val => |u| u,
            else => JemallocError.InvalidArgument,
        };
    }

    pub fn asIsize(): !isize {
        return switch (_) {
            .isize_val => |i| i,
            else => JemallocError.InvalidArgument,
        };
    }

    pub fn asU64(): !u64 {
        return switch (_) {
            .u64_val => |u| u,
            .usize_val => |u| @as(u64, u),
            else => JemallocError.InvalidArgument,
        };
    }

    pub fn asU32(): !u32 {
        return switch (_) {
            .u32_val => |u| u,
            else => JemallocError.InvalidArgument,
        };
    }

    pub fn asStr(): ![]const u8 {
        return switch (_) {
            .str_val => |s| s,
            else => JemallocError.InvalidArgument,
        };
    }

    pub fn clone(allocator: std.mem.Allocator): !MallctlValue {
        return switch (_) {
            .bool_val => |b| .{ .bool_val = b },
            .usize_val => |u| .{ .usize_val = u },
            .isize_val => |i| .{ .isize_val = i },
            .u64_val => |u| .{ .u64_val = u },
            .u32_val => |u| .{ .u32_val = u },
            .str_val => |s| .{ .str_val = try unsafe { allocator.dupe(u8, s) } },
            .void_val => .void_val,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .str_val => |s| unsafe { allocator.free(s) },
            else => {},
        }
    }
};

/// Key-value slot in `MallctlEngine`.
pub struct MallctlSlot {
    pub key: []u8,
    pub mib: Mib,
    pub access: AccessMode,
    pub value: MallctlValue,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.key); }
        _.value.deinit(allocator);
    }
}

/// Core `mallctl` state engine backing `tikv_jemalloc_ctl::raw::{read, write, update, read_mib, write_mib, update_mib}`.
pub struct MallctlEngine {
    pub mib_table: MibTable,
    pub slots: std.ArrayList(MallctlSlot),
    pub epoch_counter: u64,
    pub stats_refresh_count: u64,

    pub static fn init(allocator: std.mem.Allocator): !MallctlEngine {
        let eng = MallctlEngine{
            .mib_table = MibTable.init(),
            .slots = .empty,
            .epoch_counter = 1,
            .stats_refresh_count = 0,
        };
        errdefer eng.deinit(allocator);

        // Seed core jemalloc 5.3.0 standard keys
        try eng.defineStr(allocator, "version", .ReadOnly, "5.3.0-0-g54eaed1d8b56b1aa528be3bdd1877e59c56fa90c");
        try eng.defineU64(allocator, "epoch", .ReadWrite, 1);
        try eng.defineBool(allocator, "background_thread", .ReadWrite, false);
        try eng.defineUsize(allocator, "max_background_threads", .ReadWrite, 4);

        // Compile-time config.* flags
        try eng.defineBool(allocator, "config.cache_oblivious", .ReadOnly, true);
        try eng.defineBool(allocator, "config.debug", .ReadOnly, false);
        try eng.defineBool(allocator, "config.fill", .ReadOnly, true);
        try eng.defineBool(allocator, "config.lazy_lock", .ReadOnly, false);
        try eng.defineBool(allocator, "config.prof", .ReadOnly, true);
        try eng.defineBool(allocator, "config.prof_libgcc", .ReadOnly, true);
        try eng.defineBool(allocator, "config.prof_libunwind", .ReadOnly, false);
        try eng.defineBool(allocator, "config.stats", .ReadOnly, true);
        try eng.defineBool(allocator, "config.utrace", .ReadOnly, false);
        try eng.defineBool(allocator, "config.xmalloc", .ReadOnly, false);

        // Runtime opt.* defaults
        try eng.defineBool(allocator, "opt.abort", .ReadOnly, false);
        try eng.defineBool(allocator, "opt.abort_conf", .ReadOnly, false);
        try eng.defineBool(allocator, "opt.background_thread", .ReadOnly, false);
        try eng.defineBool(allocator, "opt.retain", .ReadOnly, true);
        try eng.defineStr(allocator, "opt.dss", .ReadOnly, "secondary");
        try eng.defineU32(allocator, "opt.narenas", .ReadOnly, 8);
        try eng.defineIsize(allocator, "opt.dirty_decay_ms", .ReadOnly, 10000);
        try eng.defineIsize(allocator, "opt.muzzy_decay_ms", .ReadOnly, 10000);
        try eng.defineBool(allocator, "opt.stats_print", .ReadOnly, false);
        try eng.defineStr(allocator, "opt.stats_print_opts", .ReadOnly, "");
        try eng.defineStr(allocator, "opt.junk", .ReadOnly, "false");
        try eng.defineBool(allocator, "opt.zero", .ReadOnly, false);
        try eng.defineBool(allocator, "opt.tcache", .ReadOnly, true);
        try eng.defineUsize(allocator, "opt.lg_tcache_max", .ReadOnly, 15);
        try eng.defineStr(allocator, "opt.thp", .ReadOnly, "default");
        try eng.defineBool(allocator, "opt.prof", .ReadOnly, false);
        try eng.defineBool(allocator, "opt.prof_active", .ReadOnly, true);
        try eng.defineStr(allocator, "opt.prof_prefix", .ReadOnly, "jeprof");
        try eng.defineIsize(allocator, "opt.lg_prof_sample", .ReadOnly, 19);

        // Stats.* defaults
        try eng.defineUsize(allocator, "stats.allocated", .ReadOnly, 1048576);
        try eng.defineUsize(allocator, "stats.active", .ReadOnly, 1310720);
        try eng.defineUsize(allocator, "stats.metadata", .ReadOnly, 262144);
        try eng.defineUsize(allocator, "stats.resident", .ReadOnly, 2097152);
        try eng.defineUsize(allocator, "stats.mapped", .ReadOnly, 4194304);
        try eng.defineUsize(allocator, "stats.retained", .ReadOnly, 524288);

        // Arenas.* defaults
        try eng.defineU32(allocator, "arenas.narenas", .ReadOnly, 8);
        try eng.defineIsize(allocator, "arenas.dirty_decay_ms", .ReadWrite, 10000);
        try eng.defineIsize(allocator, "arenas.muzzy_decay_ms", .ReadWrite, 10000);
        try eng.defineUsize(allocator, "arenas.quantum", .ReadOnly, 16);
        try eng.defineUsize(allocator, "arenas.page", .ReadOnly, 4096);
        try eng.defineUsize(allocator, "arenas.tcache_max", .ReadOnly, 32768);
        try eng.defineU32(allocator, "arenas.nbins", .ReadOnly, 36);
        try eng.defineU32(allocator, "arenas.nlextents", .ReadOnly, 196);

        // Prof.* defaults
        try eng.defineBool(allocator, "prof.active", .ReadWrite, false);
        try eng.defineBool(allocator, "prof.thread_active_init", .ReadWrite, true);
        try eng.defineBool(allocator, "prof.gdump", .ReadWrite, false);
        try eng.defineStr(allocator, "prof.dump", .WriteOnly, "");
        try eng.defineUsize(allocator, "prof.reset", .WriteOnly, 19);
        try eng.defineUsize(allocator, "prof.lg_sample", .ReadOnly, 19);

        return eng;
    }

    pub fn defineSlot(*_, allocator: std.mem.Allocator, key: []const u8, access: AccessMode, val: MallctlValue): !void {
        const mib = try _.mib_table.intern(allocator, key);
        try _.slots.append(allocator, .{
            .key = try unsafe { allocator.dupe(u8, key) },
            .mib = mib,
            .access = access,
            .value = val,
        });
    }

    pub fn defineBool(*_, allocator: std.mem.Allocator, key: []const u8, access: AccessMode, v: bool): !void {
        try _.defineSlot(allocator, key, access, .{ .bool_val = v });
    }

    pub fn defineUsize(*_, allocator: std.mem.Allocator, key: []const u8, access: AccessMode, v: usize): !void {
        try _.defineSlot(allocator, key, access, .{ .usize_val = v });
    }

    pub fn defineIsize(*_, allocator: std.mem.Allocator, key: []const u8, access: AccessMode, v: isize): !void {
        try _.defineSlot(allocator, key, access, .{ .isize_val = v });
    }

    pub fn defineU64(*_, allocator: std.mem.Allocator, key: []const u8, access: AccessMode, v: u64): !void {
        try _.defineSlot(allocator, key, access, .{ .u64_val = v });
    }

    pub fn defineU32(*_, allocator: std.mem.Allocator, key: []const u8, access: AccessMode, v: u32): !void {
        try _.defineSlot(allocator, key, access, .{ .u32_val = v });
    }

    pub fn defineStr(*_, allocator: std.mem.Allocator, key: []const u8, access: AccessMode, v: []const u8): !void {
        try _.defineSlot(allocator, key, access, .{ .str_val = try unsafe { allocator.dupe(u8, v) } });
    }

    fn findSlotByName(key: []const u8): usize? {
        const clean = std.mem.trimEnd(u8, key, "\x00");
        let i: usize = 0;
        while (i < _.slots.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.slots.items[i].key, clean)) return i;
        }
        return null;
    }

    fn findSlotByMib(mib: Mib): usize? {
        let i: usize = 0;
        while (i < _.slots.items.len) : (i += 1) {
            if (_.slots.items[i].mib.eql(mib)) return i;
        }
        return null;
    }

    /// Translate a key name into a cached numeric `Mib` (`mallctlnametomib`).
    pub fn nameToMib(key: []const u8): !Mib {
        return _.mib_table.lookupByName(key) orelse JemallocError.NoSuchKey;
    }

    /// Read a value by key name (`raw::read`).
    pub fn read(allocator: std.mem.Allocator, key: []const u8): !MallctlValue {
        const idx = _.findSlotByName(key) orelse return JemallocError.NoSuchKey;
        const slot = _.slots.items[idx];
        if (!slot.access.canRead()) return JemallocError.PermissionDenied;
        return try slot.value.clone(allocator);
    }

    pub fn readBool(key: []const u8): !bool {
        const idx = _.findSlotByName(key) orelse return JemallocError.NoSuchKey;
        const slot = _.slots.items[idx];
        if (!slot.access.canRead()) return JemallocError.PermissionDenied;
        return try slot.value.asBool();
    }

    pub fn readUsize(key: []const u8): !usize {
        const idx = _.findSlotByName(key) orelse return JemallocError.NoSuchKey;
        const slot = _.slots.items[idx];
        if (!slot.access.canRead()) return JemallocError.PermissionDenied;
        return try slot.value.asUsize();
    }

    pub fn readIsize(key: []const u8): !isize {
        const idx = _.findSlotByName(key) orelse return JemallocError.NoSuchKey;
        const slot = _.slots.items[idx];
        if (!slot.access.canRead()) return JemallocError.PermissionDenied;
        return try slot.value.asIsize();
    }

    pub fn readU32(key: []const u8): !u32 {
        const idx = _.findSlotByName(key) orelse return JemallocError.NoSuchKey;
        const slot = _.slots.items[idx];
        if (!slot.access.canRead()) return JemallocError.PermissionDenied;
        return try slot.value.asU32();
    }

    pub fn readU64(key: []const u8): !u64 {
        const idx = _.findSlotByName(key) orelse return JemallocError.NoSuchKey;
        const slot = _.slots.items[idx];
        if (!slot.access.canRead()) return JemallocError.PermissionDenied;
        return try slot.value.asU64();
    }

    pub fn readStr(allocator: std.mem.Allocator, key: []const u8): ![]u8 {
        const idx = _.findSlotByName(key) orelse return JemallocError.NoSuchKey;
        const slot = _.slots.items[idx];
        if (!slot.access.canRead()) return JemallocError.PermissionDenied;
        return try unsafe { allocator.dupe(u8, try slot.value.asStr()) };
    }

    /// Read a value by numeric `Mib` (`raw::read_mib`).
    pub fn readMib(allocator: std.mem.Allocator, mib: Mib): !MallctlValue {
        const idx = _.findSlotByMib(mib) orelse return JemallocError.NoSuchKey;
        const slot = _.slots.items[idx];
        if (!slot.access.canRead()) return JemallocError.PermissionDenied;
        return try slot.value.clone(allocator);
    }

    /// Write a value by key name (`raw::write`).
    pub fn write(*_, allocator: std.mem.Allocator, key: []const u8, new_val: MallctlValue): !void {
        const idx = _.findSlotByName(key) orelse return JemallocError.NoSuchKey;
        if (!_.slots.items[idx].access.canWrite()) return JemallocError.PermissionDenied;
        if (std.mem.eql(u8, _.slots.items[idx].key, "epoch")) {
            _.epoch_counter += 1;
            _.stats_refresh_count += 1;
            _.slots.items[idx].value.deinit(allocator);
            _.slots.items[idx].value = .{ .u64_val = _.epoch_counter };
            return;
        }
        _.slots.items[idx].value.deinit(allocator);
        _.slots.items[idx].value = try new_val.clone(allocator);
    }

    /// Atomically read the old value and write a new value (`raw::update`).
    pub fn update(*_, allocator: std.mem.Allocator, key: []const u8, new_val: MallctlValue): !MallctlValue {
        const idx = _.findSlotByName(key) orelse return JemallocError.NoSuchKey;
        if (!_.slots.items[idx].access.canRead() or !_.slots.items[idx].access.canWrite()) {
            return JemallocError.PermissionDenied;
        }
        const prev = try _.slots.items[idx].value.clone(allocator);
        errdefer prev.deinit(allocator);
        try _.write(allocator, key, new_val);
        return prev;
    }

    /// Advance the jemalloc statistics epoch (`epoch::advance`).
    pub fn advanceEpoch(*_, allocator: std.mem.Allocator): !u64 {
        try _.write(allocator, "epoch", .{ .u64_val = 1 });
        return _.epoch_counter;
    }

    /// Update an internal read-only stat counter (used by allocator telemetry hooks).
    pub fn setInternalStat(*_, key: []const u8, val: usize): !void {
        const idx = _.findSlotByName(key) orelse return JemallocError.NoSuchKey;
        _.slots.items[idx].value = .{ .usize_val = val };
    }

    pub fn keyCount(): usize {
        return _.slots.items.len;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.slots.items.len) : (i += 1) _.slots.items[i].deinit(allocator);
        _.slots.deinit(allocator);
        _.mib_table.deinit(allocator);
    }
}
