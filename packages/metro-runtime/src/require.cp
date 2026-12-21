const std = @import("std");

pub const ID_MASK_SHIFT: u5 = 16;
pub const LOCAL_ID_MASK: u32 = 0xFFFF;

pub err MetroError {
    UnknownModule,
    ModuleLoadFailed,
    CycleDetected,
    InvalidSegment,
    FullRefreshRequired,
}

pub struct UnpackedModuleId {
    pub segment_id: u32,
    pub local_id: u32,
}

pub fn unpackModuleId(module_id: u32): UnpackedModuleId {
    return UnpackedModuleId {
        segment_id: module_id >> ID_MASK_SHIFT,
        local_id: module_id & LOCAL_ID_MASK,
    };
}

pub fn packModuleId(segment_id: u32, local_id: u32): u32 {
    return (segment_id << ID_MASK_SHIFT) + (local_id & LOCAL_ID_MASK);
}

pub type ModuleFactory = *const fn (*MetroRuntime, u32, *ModuleObject) anyerror!void;
pub type SegmentDefiner = *const fn (*MetroRuntime, u32) anyerror!void;
pub type HotCallback = *const fn () void;

pub struct HotReloadObject {
    pub did_accept: bool = false,
    pub accept_callback: HotCallback? = null,
    pub dispose_callback: HotCallback? = null,

    pub fn accept(*_, cb: HotCallback?) {
        _.did_accept = true;
        _.accept_callback = cb;
    }

    pub fn dispose(*_, cb: HotCallback?) {
        _.dispose_callback = cb;
    }
}

pub struct ModuleObject {
    pub id: u32 = 0,
    pub exports_value: i64 = 0,
    pub es_module: bool = false,
    pub default_export: i64 = 0,
    pub hot: HotReloadObject = HotReloadObject {},
}

pub struct ModuleRecord {
    pub id: u32,
    pub factory: ModuleFactory?,
    pub dependency_map: []const u32,
    pub verbose_name: ([]const u8)? = null,
    pub is_initialized: bool = false,
    pub has_error: bool = false,
    pub public_module: ModuleObject,
}

pub struct InverseEdge {
    pub module_id: u32,
    pub parents: []const u32,
}

pub enum HotUpdateOutcome {
    Updated,
    DeferredUninitialized,
    FullRefreshCycle,
    FullRefreshNoRootBoundary,
    IgnoredUnknown,
}

/// Topological sort with cycle detection (port of metro-runtime/src/polyfills/require.js).
pub fn topologicalSort(
    allocator: std.mem.Allocator,
    roots: []const u32,
    edges: []const InverseEdge,
): ![]u32 {
    let result = std.ArrayList(u32).empty;
    errdefer result.deinit(allocator);
    let visited = std.AutoHashMapUnmanaged(u32, u8).empty; // 1 = visiting, 2 = done
    defer visited.deinit(allocator);

    for (root of roots) {
        try topoVisit(allocator, root, edges, &visited, &result);
    }
    return try result.toOwnedSlice(allocator);
}

fn findParents(edges: []const InverseEdge, id: u32): []const u32 {
    for (e of edges) {
        if (e.module_id == id) return e.parents;
    }
    return &.{};
}

fn topoVisit(
    allocator: std.mem.Allocator,
    node: u32,
    edges: []const InverseEdge,
    visited: *std.AutoHashMapUnmanaged(u32, u8),
    result: *std.ArrayList(u32),
): !void {
    if (state := visited.get(node)) {
        if (state == 1) return error.CycleDetected;
        if (state == 2) return;
    }
    try visited.put(allocator, node, 1);
    const parents = findParents(edges, node);
    for (p of parents) {
        try topoVisit(allocator, p, edges, visited, result);
    }
    try visited.put(allocator, node, 2);
    try result.append(allocator, node);
}

/// Metro module loader & HMR runtime (port of metro-runtime/src/polyfills/require.js + asyncRequire.js).
pub struct MetroRuntime {
    allocator: std.mem.Allocator,
    pub dev_mode: bool = true,
    pub cycle_warning_count: usize = 0,
    pub full_refresh_count: usize = 0,
    modules: std.AutoHashMapUnmanaged(u32, ModuleRecord) = std.AutoHashMapUnmanaged(u32, ModuleRecord).empty,
    verbose_names: std.StringHashMapUnmanaged(u32) = std.StringHashMapUnmanaged(u32).empty,
    initializing_ids: std.ArrayList(u32) = std.ArrayList(u32).empty,
    segment_definers: std.AutoHashMapUnmanaged(u32, SegmentDefiner) = std.AutoHashMapUnmanaged(u32, SegmentDefiner).empty,
    defining_segment: std.AutoHashMapUnmanaged(u32, u32) = std.AutoHashMapUnmanaged(u32, u32).empty,
    bundle_paths: std.AutoHashMapUnmanaged(u32, []u8) = std.AutoHashMapUnmanaged(u32, []u8).empty,
    prefetched_bundles: std.ArrayList([]u8) = std.ArrayList([]u8).empty,

    pub static fn init(allocator: std.mem.Allocator, dev_mode: bool): MetroRuntime {
        return MetroRuntime {
            allocator: allocator,
            dev_mode: dev_mode,
        };
    }

    pub fn deinit(*_) {
        _.clear();
        _.modules.deinit(_.allocator);
        _.verbose_names.deinit(_.allocator);
        _.initializing_ids.deinit(_.allocator);
        _.segment_definers.deinit(_.allocator);
        _.defining_segment.deinit(_.allocator);
        let bit = _.bundle_paths.valueIterator();
        while (v := bit.next()) unsafe { _.allocator.free(v.*); }
        _.bundle_paths.deinit(_.allocator);
        for (p of _.prefetched_bundles.items) unsafe { _.allocator.free(p); }
        _.prefetched_bundles.deinit(_.allocator);
    }

    pub fn clear(*_) {
        let nit = _.verbose_names.keyIterator();
        while (k := nit.next()) unsafe { _.allocator.free(k.*); }
        _.verbose_names.clearRetainingCapacity();
        _.modules.clearRetainingCapacity();
        _.initializing_ids.clearRetainingCapacity();
    }

    pub fn define(
        *_,
        factory: ModuleFactory,
        module_id: u32,
        dependency_map: []const u32,
        verbose_name: ([]const u8)?,
    ): !void {
        if (_.modules.contains(module_id)) return;
        const rec = ModuleRecord {
            id: module_id,
            factory: factory,
            dependency_map: dependency_map,
            verbose_name: verbose_name,
            public_module: ModuleObject { id: module_id },
        };
        try _.modules.put(_.allocator, module_id, rec);
        if (_.dev_mode) {
            if (name := verbose_name) {
                const owned = try unsafe { _.allocator.dupe(u8, name) };
                errdefer { unsafe { _.allocator.free(owned); } }
                try _.verbose_names.put(_.allocator, owned, module_id);
            }
        }
    }

    pub fn registerSegment(*_, segment_id: u32, definer: SegmentDefiner, module_ids: ([]const u32)?): !void {
        if (_.dev_mode) {
            if (segment_id == 0 && module_ids != null) return error.InvalidSegment;
            if (segment_id != 0 && module_ids == null) return error.InvalidSegment;
        }
        try _.segment_definers.put(_.allocator, segment_id, definer);
        if (ids := module_ids) {
            for (mid of ids) {
                if (!_.modules.contains(mid) && !_.defining_segment.contains(mid)) {
                    try _.defining_segment.put(_.allocator, mid, segment_id);
                }
            }
        }
    }

    fn ensureRegistered(*_, module_id: u32): !void {
        if (_.modules.contains(module_id)) return;
        const seg_id = _.defining_segment.get(module_id) orelse 0;
        if (definer := _.segment_definers.get(seg_id)) {
            try definer(_, module_id);
            * = _.defining_segment.remove(module_id);
        }
    }

    pub fn require(*_, module_id: u32): anyerror!i64 {
        if (_.dev_mode) {
            for (init_id of _.initializing_ids.items) {
                if (init_id == module_id) {
                    _.cycle_warning_count += 1;
                    break;
                }
            }
        }
        try _.ensureRegistered(module_id);
        if (_.modules.getPtr(module_id) == null) return error.UnknownModule;
        let mod_ptr = _.modules.getPtr(module_id).?;
        if (mod_ptr.is_initialized) return mod_ptr.public_module.exports_value;
        if (mod_ptr.has_error) return error.ModuleLoadFailed;

        mod_ptr.is_initialized = true;
        const factory = mod_ptr.factory orelse return error.ModuleLoadFailed;
        if (_.dev_mode) try _.initializing_ids.append(_.allocator, module_id);

        let local_obj = mod_ptr.public_module;
        factory(_, module_id, &local_obj) catch |e| {
            if (_.dev_mode && _.initializing_ids.items.len > 0) * = _.initializing_ids.pop();
            let err_ptr = _.modules.getPtr(module_id).?;
            err_ptr.has_error = true;
            err_ptr.is_initialized = false;
            return e;
        };

        if (_.dev_mode && _.initializing_ids.items.len > 0) * = _.initializing_ids.pop();
        let done_ptr = _.modules.getPtr(module_id).?;
        done_ptr.public_module = local_obj;
        if (!_.dev_mode) done_ptr.factory = null;
        return done_ptr.public_module.exports_value;
    }

    pub fn requireByName(*_, verbose_name: []const u8): anyerror!i64 {
        const id = _.verbose_names.get(verbose_name) orelse return error.UnknownModule;
        return try _.require(id);
    }

    pub fn importDefault(*_, module_id: u32): anyerror!i64 {
        const exp = try _.require(module_id);
        const mod = _.modules.get(module_id) orelse return exp;
        return if (mod.public_module.es_module) mod.public_module.default_export else exp;
    }

    pub fn hotUpdateModule(
        *_,
        module_id: u32,
        new_factory: ModuleFactory,
        new_deps: []const u32,
        inverse_edges: []const InverseEdge,
    ): !HotUpdateOutcome {
        if (_.modules.getPtr(module_id) == null) return HotUpdateOutcome.IgnoredUnknown;
        let mod_ptr = _.modules.getPtr(module_id).?;
        if (!mod_ptr.has_error && !mod_ptr.is_initialized) {
            mod_ptr.factory = new_factory;
            mod_ptr.dependency_map = new_deps;
            return HotUpdateOutcome.DeferredUninitialized;
        }

        const roots: [1]u32 = [ module_id ];
        const sorted = topologicalSort(_.allocator, &roots, inverse_edges) catch |e| {
            if (std.mem.eql(u8, @errorName(e), "CycleDetected")) {
                _.full_refresh_count += 1;
                return HotUpdateOutcome.FullRefreshCycle;
            }
            return e;
        };
        defer { unsafe { _.allocator.free(sorted); } }

        let has_boundary = false;
        for (uid of sorted) {
            if (m := _.modules.get(uid)) {
                if (m.public_module.hot.did_accept) {
                    has_boundary = true;
                    break;
                }
            }
        }
        if (!has_boundary) {
            _.full_refresh_count += 1;
            return HotUpdateOutcome.FullRefreshNoRootBoundary;
        }

        // Re-execute updated modules in reverse topological order
        let idx: usize = sorted.len;
        while (idx > 0) {
            idx -= 1;
            const uid = sorted[idx];
            if (_.modules.getPtr(uid) != null) {
                let p = _.modules.getPtr(uid).?;
                if (uid == module_id) {
                    p.factory = new_factory;
                    p.dependency_map = new_deps;
                }
                if (dispose_cb := p.public_module.hot.dispose_callback) {
                    dispose_cb();
                }
                p.is_initialized = false;
                p.has_error = false;
                * = try _.require(uid);
                if (accept_cb := _.modules.get(uid).?.public_module.hot.accept_callback) {
                    accept_cb();
                }
            }
        }
        return HotUpdateOutcome.Updated;
    }

    pub fn registerBundlePath(*_, module_id: u32, bundle_path: []const u8): !void {
        const owned = try unsafe { _.allocator.dupe(u8, bundle_path) };
        errdefer { unsafe { _.allocator.free(owned); } }
        if (old := _.bundle_paths.fetchRemove(module_id)) {
            unsafe { _.allocator.free(old.value); }
        }
        try _.bundle_paths.put(_.allocator, module_id, owned);
    }

    pub fn prefetch(*_, module_id: u32): !bool {
        const path = _.bundle_paths.get(module_id) orelse return false;
        const owned = try unsafe { _.allocator.dupe(u8, path) };
        try _.prefetched_bundles.append(_.allocator, owned);
        return true;
    }

    pub fn moduleCount(): usize {
        return _.modules.count();
    }

    pub fn isInitialized(module_id: u32): bool {
        const m = _.modules.get(module_id) orelse return false;
        return m.is_initialized;
    }
}
