// tikv_jemalloc_ctl::key_catalog — Complete jemalloc 5.3 mallctl key specification & introspection catalog
const std = @import("std");
import { AccessMode } from "./raw.cp";

/// Value type tag advertised by a jemalloc `mallctl` key.
pub const KeyValueType = enum {
    Bool,
    Usize,
    Isize,
    U64,
    U32,
    Str,
    Void,

    pub fn label(): []const u8 {
        return switch (_) {
            .Bool => "bool",
            .Usize => "usize",
            .Isize => "isize",
            .U64 => "u64",
            .U32 => "u32",
            .Str => "str",
            .Void => "void",
        };
    }
};

/// Static specification entry for a documented jemalloc mallctl key.
pub struct KeySpec {
    pub name: []const u8,
    pub namespace: []const u8,
    pub value_type: KeyValueType,
    pub access: AccessMode,
    pub summary: []const u8,
}

/// Complete catalog of 48 core jemalloc 5.3 mallctl keys exposed by `tikv-jemalloc-ctl`.
pub const JEMALLOC_KEY_CATALOG: [48]KeySpec = .{
    .{ .name = "version", .namespace = "root", .value_type = .Str, .access = .ReadOnly, .summary = "jemalloc version string" },
    .{ .name = "epoch", .namespace = "root", .value_type = .U64, .access = .ReadWrite, .summary = "Refresh cached statistics and return current epoch" },
    .{ .name = "background_thread", .namespace = "root", .value_type = .Bool, .access = .ReadWrite, .summary = "Enable or disable internal background worker threads" },
    .{ .name = "max_background_threads", .namespace = "root", .value_type = .Usize, .access = .ReadWrite, .summary = "Maximum number of background purge threads" },
    .{ .name = "config.cache_oblivious", .namespace = "config", .value_type = .Bool, .access = .ReadOnly, .summary = "Cache-oblivious large allocation alignment" },
    .{ .name = "config.debug", .namespace = "config", .value_type = .Bool, .access = .ReadOnly, .summary = "Built with --enable-debug" },
    .{ .name = "config.fill", .namespace = "config", .value_type = .Bool, .access = .ReadOnly, .summary = "Built with --enable-fill" },
    .{ .name = "config.lazy_lock", .namespace = "config", .value_type = .Bool, .access = .ReadOnly, .summary = "Built with --enable-lazy-lock" },
    .{ .name = "config.prof", .namespace = "config", .value_type = .Bool, .access = .ReadOnly, .summary = "Built with --enable-prof heap profiling" },
    .{ .name = "config.prof_libgcc", .namespace = "config", .value_type = .Bool, .access = .ReadOnly, .summary = "Built with libgcc backtrace support" },
    .{ .name = "config.prof_libunwind", .namespace = "config", .value_type = .Bool, .access = .ReadOnly, .summary = "Built with libunwind backtrace support" },
    .{ .name = "config.stats", .namespace = "config", .value_type = .Bool, .access = .ReadOnly, .summary = "Built with statistics collection enabled" },
    .{ .name = "config.utrace", .namespace = "config", .value_type = .Bool, .access = .ReadOnly, .summary = "Built with utrace support" },
    .{ .name = "config.xmalloc", .namespace = "config", .value_type = .Bool, .access = .ReadOnly, .summary = "Built with xmalloc abort-on-OOM support" },
    .{ .name = "opt.abort", .namespace = "opt", .value_type = .Bool, .access = .ReadOnly, .summary = "Abort on warning" },
    .{ .name = "opt.abort_conf", .namespace = "opt", .value_type = .Bool, .access = .ReadOnly, .summary = "Abort on invalid configuration options" },
    .{ .name = "opt.background_thread", .namespace = "opt", .value_type = .Bool, .access = .ReadOnly, .summary = "Initial background_thread setting" },
    .{ .name = "opt.retain", .namespace = "opt", .value_type = .Bool, .access = .ReadOnly, .summary = "Retain virtual memory for reuse" },
    .{ .name = "opt.dss", .namespace = "opt", .value_type = .Str, .access = .ReadOnly, .summary = "dss (sbrk) allocation precedence" },
    .{ .name = "opt.narenas", .namespace = "opt", .value_type = .U32, .access = .ReadOnly, .summary = "Maximum automatic arena count" },
    .{ .name = "opt.dirty_decay_ms", .namespace = "opt", .value_type = .Isize, .access = .ReadOnly, .summary = "Default dirty page decay time in ms" },
    .{ .name = "opt.muzzy_decay_ms", .namespace = "opt", .value_type = .Isize, .access = .ReadOnly, .summary = "Default muzzy page decay time in ms" },
    .{ .name = "opt.stats_print", .namespace = "opt", .value_type = .Bool, .access = .ReadOnly, .summary = "Print allocator stats at process exit" },
    .{ .name = "opt.stats_print_opts", .namespace = "opt", .value_type = .Str, .access = .ReadOnly, .summary = "Default options for stats_print" },
    .{ .name = "opt.junk", .namespace = "opt", .value_type = .Str, .access = .ReadOnly, .summary = "Junk filling mode (false/alloc/free/true)" },
    .{ .name = "opt.zero", .namespace = "opt", .value_type = .Bool, .access = .ReadOnly, .summary = "Zero-fill newly allocated memory" },
    .{ .name = "opt.tcache", .namespace = "opt", .value_type = .Bool, .access = .ReadOnly, .summary = "Thread-specific caching enabled" },
    .{ .name = "opt.lg_tcache_max", .namespace = "opt", .value_type = .Usize, .access = .ReadOnly, .summary = "Log2 of max tcache size class" },
    .{ .name = "opt.thp", .namespace = "opt", .value_type = .Str, .access = .ReadOnly, .summary = "Transparent huge pages policy" },
    .{ .name = "opt.prof", .namespace = "opt", .value_type = .Bool, .access = .ReadOnly, .summary = "Heap profiling enabled at startup" },
    .{ .name = "opt.prof_active", .namespace = "opt", .value_type = .Bool, .access = .ReadOnly, .summary = "Heap profiling active at startup" },
    .{ .name = "opt.prof_prefix", .namespace = "opt", .value_type = .Str, .access = .ReadOnly, .summary = "Filename prefix for profile dumps" },
    .{ .name = "opt.lg_prof_sample", .namespace = "opt", .value_type = .Isize, .access = .ReadOnly, .summary = "Log2 of average bytes between samples" },
    .{ .name = "stats.allocated", .namespace = "stats", .value_type = .Usize, .access = .ReadOnly, .summary = "Total bytes allocated by application" },
    .{ .name = "stats.active", .namespace = "stats", .value_type = .Usize, .access = .ReadOnly, .summary = "Total bytes in active pages" },
    .{ .name = "stats.metadata", .namespace = "stats", .value_type = .Usize, .access = .ReadOnly, .summary = "Total bytes dedicated to jemalloc metadata" },
    .{ .name = "stats.resident", .namespace = "stats", .value_type = .Usize, .access = .ReadOnly, .summary = "Maximum bytes in physically resident data pages" },
    .{ .name = "stats.mapped", .namespace = "stats", .value_type = .Usize, .access = .ReadOnly, .summary = "Total bytes in active extents mapped by allocator" },
    .{ .name = "stats.retained", .namespace = "stats", .value_type = .Usize, .access = .ReadOnly, .summary = "Total bytes in virtual memory mappings retained for reuse" },
    .{ .name = "arenas.narenas", .namespace = "arenas", .value_type = .U32, .access = .ReadOnly, .summary = "Current limit on number of arenas" },
    .{ .name = "arenas.dirty_decay_ms", .namespace = "arenas", .value_type = .Isize, .access = .ReadWrite, .summary = "Default dirty decay time for new arenas" },
    .{ .name = "arenas.muzzy_decay_ms", .namespace = "arenas", .value_type = .Isize, .access = .ReadWrite, .summary = "Default muzzy decay time for new arenas" },
    .{ .name = "arenas.quantum", .namespace = "arenas", .value_type = .Usize, .access = .ReadOnly, .summary = "Quantum size in bytes" },
    .{ .name = "arenas.page", .namespace = "arenas", .value_type = .Usize, .access = .ReadOnly, .summary = "OS page size in bytes" },
    .{ .name = "arenas.tcache_max", .namespace = "arenas", .value_type = .Usize, .access = .ReadOnly, .summary = "Maximum thread-cached size class in bytes" },
    .{ .name = "prof.active", .namespace = "prof", .value_type = .Bool, .access = .ReadWrite, .summary = "Toggle runtime heap profile sampling" },
    .{ .name = "prof.dump", .namespace = "prof", .value_type = .Str, .access = .WriteOnly, .summary = "Dump heap profile to given file path" },
    .{ .name = "prof.reset", .namespace = "prof", .value_type = .Usize, .access = .WriteOnly, .summary = "Reset accumulated profile data with new lg_sample" },
};

/// Look up a `KeySpec` by exact mallctl key name.
pub fn lookupKeySpec(name: []const u8): KeySpec? {
    for (spec of JEMALLOC_KEY_CATALOG) {
        if (std.mem.eql(u8, spec.name, name)) return spec;
    }
    return null;
}

/// Count how many keys belong to a given namespace (`"stats"`, `"opt"`, `"config"`, `"arenas"`, `"prof"`).
pub fn countKeysInNamespace(ns: []const u8): usize {
    let count: usize = 0;
    for (spec of JEMALLOC_KEY_CATALOG) {
        if (std.mem.eql(u8, spec.namespace, ns)) count += 1;
    }
    return count;
}

/// Format documentation lines for all keys in a given namespace.
pub fn formatNamespaceDocs(allocator: std.mem.Allocator, ns: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    for (spec of JEMALLOC_KEY_CATALOG) {
        if (!std.mem.eql(u8, spec.namespace, ns)) continue;
        const line = try std.fmt.allocPrint(
            allocator,
            "{s} ({s}): {s}\n",
            .{ spec.name, spec.value_type.label(), spec.summary },
        );
        defer allocator.free(line);
        try out.appendSlice(allocator, line);
    }
    return try out.toOwnedSlice(allocator);
}
