// tikv_jemalloc_ctl::opt & config — Typed opt.* and config.* accessors (src/opt.rs & src/config.rs)
const std = @import("std");
import { MallctlEngine } from "./raw.cp";

/// Compile-time jemalloc `config.*` flags (`tikv_jemalloc_ctl::config`).
pub struct ConfigSnapshot {
    pub cache_oblivious: bool,
    pub debug: bool,
    pub fill: bool,
    pub lazy_lock: bool,
    pub prof: bool,
    pub prof_libgcc: bool,
    pub prof_libunwind: bool,
    pub stats: bool,
    pub utrace: bool,
    pub xmalloc: bool,

    pub static fn read(allocator: std.mem.Allocator, eng: *const MallctlEngine): !ConfigSnapshot {
        * = allocator;
        return .{
            .cache_oblivious = try eng.readBool("config.cache_oblivious"),
            .debug = try eng.readBool("config.debug"),
            .fill = try eng.readBool("config.fill"),
            .lazy_lock = try eng.readBool("config.lazy_lock"),
            .prof = try eng.readBool("config.prof"),
            .prof_libgcc = try eng.readBool("config.prof_libgcc"),
            .prof_libunwind = try eng.readBool("config.prof_libunwind"),
            .stats = try eng.readBool("config.stats"),
            .utrace = try eng.readBool("config.utrace"),
            .xmalloc = try eng.readBool("config.xmalloc"),
        };
    }

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(
            allocator,
            "config(prof={}, stats={}, debug={}, fill={}, cache_oblivious={})",
            .{ _.prof, _.stats, _.debug, _.fill, _.cache_oblivious },
        );
    }
}

/// Runtime jemalloc `opt.*` snapshot (`tikv_jemalloc_ctl::opt`).
pub struct OptSnapshot {
    pub abort: bool,
    pub abort_conf: bool,
    pub background_thread: bool,
    pub retain: bool,
    pub dss: []u8,
    pub narenas: u32,
    pub dirty_decay_ms: isize,
    pub muzzy_decay_ms: isize,
    pub stats_print: bool,
    pub stats_print_opts: []u8,
    pub junk: []u8,
    pub zero: bool,
    pub tcache: bool,
    pub lg_tcache_max: usize,
    pub thp: []u8,
    pub prof: bool,
    pub prof_active: bool,
    pub prof_prefix: []u8,
    pub lg_prof_sample: isize,

    pub static fn read(allocator: std.mem.Allocator, eng: *const MallctlEngine): !OptSnapshot {
        let dss_v = try eng.read(allocator, "opt.dss");
        errdefer dss_v.deinit(allocator);
        let spo_v = try eng.read(allocator, "opt.stats_print_opts");
        errdefer spo_v.deinit(allocator);
        let junk_v = try eng.read(allocator, "opt.junk");
        errdefer junk_v.deinit(allocator);
        let thp_v = try eng.read(allocator, "opt.thp");
        errdefer thp_v.deinit(allocator);
        let pp_v = try eng.read(allocator, "opt.prof_prefix");
        errdefer pp_v.deinit(allocator);

        const dss = try unsafe { allocator.dupe(u8, try dss_v.asStr()) };
        dss_v.deinit(allocator);
        errdefer { unsafe { allocator.free(dss); } }

        const spo = try unsafe { allocator.dupe(u8, try spo_v.asStr()) };
        spo_v.deinit(allocator);
        errdefer { unsafe { allocator.free(spo); } }

        const junk = try unsafe { allocator.dupe(u8, try junk_v.asStr()) };
        junk_v.deinit(allocator);
        errdefer { unsafe { allocator.free(junk); } }

        const thp = try unsafe { allocator.dupe(u8, try thp_v.asStr()) };
        thp_v.deinit(allocator);
        errdefer { unsafe { allocator.free(thp); } }

        const pp = try unsafe { allocator.dupe(u8, try pp_v.asStr()) };
        pp_v.deinit(allocator);

        return .{
            .abort = try eng.readBool("opt.abort"),
            .abort_conf = try eng.readBool("opt.abort_conf"),
            .background_thread = try eng.readBool("opt.background_thread"),
            .retain = try eng.readBool("opt.retain"),
            .dss = dss,
            .narenas = try eng.readU32("opt.narenas"),
            .dirty_decay_ms = try eng.readIsize("opt.dirty_decay_ms"),
            .muzzy_decay_ms = try eng.readIsize("opt.muzzy_decay_ms"),
            .stats_print = try eng.readBool("opt.stats_print"),
            .stats_print_opts = spo,
            .junk = junk,
            .zero = try eng.readBool("opt.zero"),
            .tcache = try eng.readBool("opt.tcache"),
            .lg_tcache_max = try eng.readUsize("opt.lg_tcache_max"),
            .thp = thp,
            .prof = try eng.readBool("opt.prof"),
            .prof_active = try eng.readBool("opt.prof_active"),
            .prof_prefix = pp,
            .lg_prof_sample = try eng.readIsize("opt.lg_prof_sample"),
        };
    }

    pub fn tcacheMaxBytes(): usize {
        if (_.lg_tcache_max >= 63) return 0;
        const sh: u6 = @intCast(_.lg_tcache_max);
        return @as(usize, 1) << sh;
    }

    pub fn profSampleIntervalBytes(): usize {
        if (_.lg_prof_sample < 0 or _.lg_prof_sample >= 63) return 0;
        const sh: u6 = @intCast(_.lg_prof_sample);
        return @as(usize, 1) << sh;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.dss); }
        unsafe { allocator.free(_.stats_print_opts); }
        unsafe { allocator.free(_.junk); }
        unsafe { allocator.free(_.thp); }
        unsafe { allocator.free(_.prof_prefix); }
    }
}

/// Top-level `background_thread` and `max_background_threads` helpers (`tikv_jemalloc_ctl`).
pub fn readBackgroundThread(allocator: std.mem.Allocator, eng: *const MallctlEngine): !bool {
    * = allocator;
    return try eng.readBool("background_thread");
}

pub fn writeBackgroundThread(allocator: std.mem.Allocator, eng: *MallctlEngine, enabled: bool): !void {
    try eng.write(allocator, "background_thread", .{ .bool_val = enabled });
}

pub fn readMaxBackgroundThreads(allocator: std.mem.Allocator, eng: *const MallctlEngine): !usize {
    * = allocator;
    return try eng.readUsize("max_background_threads");
}

pub fn writeMaxBackgroundThreads(allocator: std.mem.Allocator, eng: *MallctlEngine, count: usize): !void {
    try eng.write(allocator, "max_background_threads", .{ .usize_val = count });
}

pub fn readVersion(allocator: std.mem.Allocator, eng: *const MallctlEngine): ![]u8 {
    let v = try eng.read(allocator, "version");
    defer v.deinit(allocator);
    return try unsafe { allocator.dupe(u8, try v.asStr()) };
}
