import { MetroRuntime } from "./require.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub type BundleLoaderFn = *const fn (*MetroRuntime, []const u8) anyerror!void;

/// Filters require-cycle warnings by substring/prefix patterns (port of shouldPrintRequireCycle).
pub struct RequireCycleFilter {
    allocator: std.mem.Allocator,
    ignore_patterns: std.ArrayList([]u8) = std.ArrayList([]u8).empty,

    pub static fn init(allocator: std.mem.Allocator): RequireCycleFilter {
        return RequireCycleFilter { allocator: allocator };
    }

    pub fn deinit(*_) {
        for (p of _.ignore_patterns.items) unsafe { _.allocator.free(p); }
        _.ignore_patterns.deinit(_.allocator);
    }

    pub fn addIgnorePattern(*_, pattern: []const u8): !void {
        const owned = try unsafe { _.allocator.dupe(u8, pattern) };
        try _.ignore_patterns.append(_.allocator, owned);
    }

    pub fn shouldPrintCycle(cycle_modules: []const []const u8): bool {
        if (_.ignore_patterns.items.len == 0) return true;
        for (mod_name of cycle_modules) {
            for (pat of _.ignore_patterns.items) {
                if (std.mem.indexOf(u8, mod_name, pat) != null) {
                    return false;
                }
            }
        }
        return true;
    }

    pub static fn formatCycle(allocator: std.mem.Allocator, cycle_modules: []const []const u8): ![]u8 {
        if (cycle_modules.len == 0) return try unsafe { allocator.dupe(u8, "") };
        let buf = OwnedBytes.init(allocator);
        try buf.appendSlice("Require cycle: ");
        let i: usize = 0;
        while (i < cycle_modules.len) {
            if (i > 0) try buf.appendSlice(" -> ");
            try buf.appendSlice(cycle_modules[i]);
            i += 1;
        }
        try buf.appendSlice(" -> ");
        try buf.appendSlice(cycle_modules[0]);
        return try buf.toOwnedSlice();
    }
}

/// React Fast Refresh boundary registry (port of require.js Refresh integration).
pub struct RefreshRegistry {
    allocator: std.mem.Allocator,
    pub global_prefix: []const u8 = "",
    registered: std.StringHashMapUnmanaged(u64) = std.StringHashMapUnmanaged(u64).empty,
    pub refresh_count: usize = 0,

    pub static fn init(allocator: std.mem.Allocator, global_prefix: []const u8): RefreshRegistry {
        return RefreshRegistry {
            allocator: allocator,
            global_prefix: global_prefix,
        };
    }

    pub fn deinit(*_) {
        let it = _.registered.keyIterator();
        while (k := it.next()) unsafe { _.allocator.free(k.*); }
        _.registered.deinit(_.allocator);
    }

    pub fn register(*_, module_id: u32, export_name: []const u8, type_hash: u64): !void {
        const key = try std.fmt.allocPrint(_.allocator, "{s} {d} {s}", .{ _.global_prefix, module_id, export_name });
        errdefer { unsafe { _.allocator.free(key); } }
        if (_.registered.getPtr(key) != null) {
            let ptr = _.registered.getPtr(key).?;
            ptr.* = type_hash;
            unsafe { _.allocator.free(key); }
            return;
        }
        try _.registered.put(_.allocator, key, type_hash);
    }

    pub fn isRegistered(module_id: u32, export_name: []const u8): !bool {
        const key = try std.fmt.allocPrint(_.allocator, "{s} {d} {s}", .{ _.global_prefix, module_id, export_name });
        defer { unsafe { _.allocator.free(key); } }
        return _.registered.contains(key);
    }

    pub fn getTypeHash(module_id: u32, export_name: []const u8): !u64? {
        const key = try std.fmt.allocPrint(_.allocator, "{s} {d} {s}", .{ _.global_prefix, module_id, export_name });
        defer { unsafe { _.allocator.free(key); } }
        return _.registered.get(key);
    }

    pub fn performReactRefresh(*_): usize {
        _.refresh_count += 1;
        return _.refresh_count;
    }

    pub fn registeredCount(): usize {
        return _.registered.count();
    }
}

/// Async bundle loader & asyncRequire facade (port of metro-runtime/src/modules/asyncRequire.js).
pub struct AsyncRequire {
    allocator: std.mem.Allocator,
    loader: BundleLoaderFn? = null,
    paths: std.AutoHashMapUnmanaged(u32, []u8) = std.AutoHashMapUnmanaged(u32, []u8).empty,
    loaded_bundles: std.StringHashMapUnmanaged(u8) = std.StringHashMapUnmanaged(u8).empty,

    pub static fn init(allocator: std.mem.Allocator, loader: BundleLoaderFn?): AsyncRequire {
        return AsyncRequire {
            allocator: allocator,
            loader: loader,
        };
    }

    pub fn deinit(*_) {
        let pit = _.paths.valueIterator();
        while (v := pit.next()) unsafe { _.allocator.free(v.*); }
        _.paths.deinit(_.allocator);
        let lit = _.loaded_bundles.keyIterator();
        while (k := lit.next()) unsafe { _.allocator.free(k.*); }
        _.loaded_bundles.deinit(_.allocator);
    }

    pub fn setBundlePath(*_, module_id: u32, bundle_path: []const u8): !void {
        const owned = try unsafe { _.allocator.dupe(u8, bundle_path) };
        errdefer { unsafe { _.allocator.free(owned); } }
        if (old := _.paths.fetchRemove(module_id)) {
            unsafe { _.allocator.free(old.value); }
        }
        try _.paths.put(_.allocator, module_id, owned);
    }

    pub fn maybeLoadBundle(*_, rt: *MetroRuntime, module_id: u32): anyerror!bool {
        const loader_fn = _.loader orelse return false;
        const bundle_path = _.paths.get(module_id) orelse return false;
        if (_.loaded_bundles.contains(bundle_path)) return false;
        try loader_fn(rt, bundle_path);
        const owned = try unsafe { _.allocator.dupe(u8, bundle_path) };
        errdefer { unsafe { _.allocator.free(owned); } }
        try _.loaded_bundles.put(_.allocator, owned, 1);
        return true;
    }

    pub fn asyncRequire(*_, rt: *MetroRuntime, module_id: u32): anyerror!i64 {
        * = try _.maybeLoadBundle(rt, module_id);
        return try rt.require(module_id);
    }

    pub fn unstableImportMaybeSync(*_, rt: *MetroRuntime, module_id: u32): anyerror!i64 {
        return try _.asyncRequire(rt, module_id);
    }

    pub fn prefetch(*_, rt: *MetroRuntime, module_id: u32): bool {
        return _.maybeLoadBundle(rt, module_id) catch false;
    }

    pub fn loadedBundleCount(): usize {
        return _.loaded_bundles.count();
    }
}
