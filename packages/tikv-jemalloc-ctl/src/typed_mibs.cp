// tikv_jemalloc_ctl::typed_mibs — Strongly-typed MIB handles mirroring src/macros.rs & src/lib.rs
const std = @import("std");
import { Mib } from "./keys.cp";
import { MallctlEngine } from "./raw.cp";

/// Strongly-typed handle for the `epoch` mallctl (`tikv_jemalloc_ctl::epoch`).
pub struct EpochMib {
    pub mib: Mib,

    pub static fn lookup(eng: *const MallctlEngine): !EpochMib {
        return .{ .mib = try eng.nameToMib("epoch") };
    }

    pub fn read(eng: *const MallctlEngine): !u64 {
        return try eng.readU64("epoch");
    }

    pub fn advance(allocator: std.mem.Allocator, eng: *MallctlEngine): !u64 {
        return try eng.advanceEpoch(allocator);
    }
}

/// Generic read-only `usize` stat MIB handle (`stats.{allocated,active,metadata,resident,mapped,retained}`).
pub struct UsizeStatMib {
    pub key: []const u8,
    pub mib: Mib,

    pub static fn lookup(eng: *const MallctlEngine, key: []const u8): !UsizeStatMib {
        return .{
            .key = key,
            .mib = try eng.nameToMib(key),
        };
    }

    pub fn read(eng: *const MallctlEngine): !usize {
        return try eng.readUsize(_.key);
    }
}

/// Convenience constructors mirroring `tikv_jemalloc_ctl::stats::*::mib()`.
pub fn allocatedMib(eng: *const MallctlEngine): !UsizeStatMib {
    return try UsizeStatMib.lookup(eng, "stats.allocated");
}

pub fn activeMib(eng: *const MallctlEngine): !UsizeStatMib {
    return try UsizeStatMib.lookup(eng, "stats.active");
}

pub fn metadataMib(eng: *const MallctlEngine): !UsizeStatMib {
    return try UsizeStatMib.lookup(eng, "stats.metadata");
}

pub fn residentMib(eng: *const MallctlEngine): !UsizeStatMib {
    return try UsizeStatMib.lookup(eng, "stats.resident");
}

pub fn mappedMib(eng: *const MallctlEngine): !UsizeStatMib {
    return try UsizeStatMib.lookup(eng, "stats.mapped");
}

pub fn retainedMib(eng: *const MallctlEngine): !UsizeStatMib {
    return try UsizeStatMib.lookup(eng, "stats.retained");
}

/// Strongly-typed read-write `bool` MIB handle (`background_thread`, `prof.active`, `prof.gdump`).
pub struct BoolRwMib {
    pub key: []const u8,
    pub mib: Mib,

    pub static fn lookup(eng: *const MallctlEngine, key: []const u8): !BoolRwMib {
        return .{
            .key = key,
            .mib = try eng.nameToMib(key),
        };
    }

    pub fn read(eng: *const MallctlEngine): !bool {
        return try eng.readBool(_.key);
    }

    pub fn write(allocator: std.mem.Allocator, eng: *MallctlEngine, val: bool): !void {
        try eng.write(allocator, _.key, .{ .bool_val = val });
    }

    pub fn update(allocator: std.mem.Allocator, eng: *MallctlEngine, val: bool): !bool {
        const old = try eng.update(allocator, _.key, .{ .bool_val = val });
        return try old.asBool();
    }
}

/// Strongly-typed read-write `isize` MIB handle (`arenas.dirty_decay_ms`, `arenas.muzzy_decay_ms`).
pub struct IsizeRwMib {
    pub key: []const u8,
    pub mib: Mib,

    pub static fn lookup(eng: *const MallctlEngine, key: []const u8): !IsizeRwMib {
        return .{
            .key = key,
            .mib = try eng.nameToMib(key),
        };
    }

    pub fn read(eng: *const MallctlEngine): !isize {
        return try eng.readIsize(_.key);
    }

    pub fn write(allocator: std.mem.Allocator, eng: *MallctlEngine, val: isize): !void {
        try eng.write(allocator, _.key, .{ .isize_val = val });
    }

    pub fn update(allocator: std.mem.Allocator, eng: *MallctlEngine, val: isize): !isize {
        const old = try eng.update(allocator, _.key, .{ .isize_val = val });
        return try old.asIsize();
    }
}

/// Strongly-typed read-write `usize` MIB handle (`max_background_threads`).
pub struct UsizeRwMib {
    pub key: []const u8,
    pub mib: Mib,

    pub static fn lookup(eng: *const MallctlEngine, key: []const u8): !UsizeRwMib {
        return .{
            .key = key,
            .mib = try eng.nameToMib(key),
        };
    }

    pub fn read(eng: *const MallctlEngine): !usize {
        return try eng.readUsize(_.key);
    }

    pub fn write(allocator: std.mem.Allocator, eng: *MallctlEngine, val: usize): !void {
        try eng.write(allocator, _.key, .{ .usize_val = val });
    }

    pub fn update(allocator: std.mem.Allocator, eng: *MallctlEngine, val: usize): !usize {
        const old = try eng.update(allocator, _.key, .{ .usize_val = val });
        return try old.asUsize();
    }
}

/// Bundled fast-path MIB cache for hot-loop metrics collection (avoids repeated string lookup).
pub struct MetricsMibBundle {
    pub epoch: EpochMib,
    pub allocated: UsizeStatMib,
    pub active: UsizeStatMib,
    pub metadata: UsizeStatMib,
    pub resident: UsizeStatMib,
    pub mapped: UsizeStatMib,
    pub retained: UsizeStatMib,

    pub static fn init(eng: *const MallctlEngine): !MetricsMibBundle {
        return .{
            .epoch = try EpochMib.lookup(eng),
            .allocated = try allocatedMib(eng),
            .active = try activeMib(eng),
            .metadata = try metadataMib(eng),
            .resident = try residentMib(eng),
            .mapped = try mappedMib(eng),
            .retained = try retainedMib(eng),
        };
    }

    pub fn refreshAndReadAllocated(allocator: std.mem.Allocator, eng: *MallctlEngine): !usize {
        * = try _.epoch.advance(allocator, eng);
        return try _.allocated.read(eng);
    }

    pub fn refreshAndReadResident(allocator: std.mem.Allocator, eng: *MallctlEngine): !usize {
        * = try _.epoch.advance(allocator, eng);
        return try _.resident.read(eng);
    }
}

/// Pre-resolved profiling MIB bundle (`prof.active`, `prof.gdump`, `prof.thread_active_init`).
pub struct ProfMibBundle {
    pub active: BoolRwMib,
    pub gdump: BoolRwMib,
    pub thread_active_init: BoolRwMib,

    pub static fn init(eng: *const MallctlEngine): !ProfMibBundle {
        return .{
            .active = try BoolRwMib.lookup(eng, "prof.active"),
            .gdump = try BoolRwMib.lookup(eng, "prof.gdump"),
            .thread_active_init = try BoolRwMib.lookup(eng, "prof.thread_active_init"),
        };
    }
}

/// Pre-resolved decay tuning MIB bundle (`arenas.dirty_decay_ms`, `arenas.muzzy_decay_ms`, `background_thread`).
pub struct DecayMibBundle {
    pub dirty_decay_ms: IsizeRwMib,
    pub muzzy_decay_ms: IsizeRwMib,
    pub background_thread: BoolRwMib,
    pub max_background_threads: UsizeRwMib,

    pub static fn init(eng: *const MallctlEngine): !DecayMibBundle {
        return .{
            .dirty_decay_ms = try IsizeRwMib.lookup(eng, "arenas.dirty_decay_ms"),
            .muzzy_decay_ms = try IsizeRwMib.lookup(eng, "arenas.muzzy_decay_ms"),
            .background_thread = try BoolRwMib.lookup(eng, "background_thread"),
            .max_background_threads = try UsizeRwMib.lookup(eng, "max_background_threads"),
        };
    }

    pub fn enableAggressiveReclaim(allocator: std.mem.Allocator, eng: *MallctlEngine): !void {
        try _.dirty_decay_ms.write(allocator, eng, 1000);
        try _.muzzy_decay_ms.write(allocator, eng, 1000);
        try _.background_thread.write(allocator, eng, true);
    }
}
