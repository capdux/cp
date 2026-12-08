// packages/metro/src/deltaBundler/graph.cp — DeltaBundler Graph, buildSubgraph, DeltaCalculator,
// mergeDeltas, SharedTransformResults, getTransformCacheKey, WorkerFarm, and Transformer.
// Ports:
//   - src/DeltaBundler/Graph.js
//   - src/DeltaBundler/buildSubgraph.js
//   - src/DeltaBundler/DeltaCalculator.js
//   - src/DeltaBundler/mergeDeltas.js
//   - src/DeltaBundler/getTransformCacheKey.js
//   - src/DeltaBundler/SharedTransformResults.js
//   - src/DeltaBundler/WorkerFarm.js
//   - src/DeltaBundler/Transformer.js
const std = @import("std");
import { strEq } from "cap:ascii";
import { stableHashHex } from "../../../metro-cache/src/index.cp";
import {
    JsTransformerConfig,
    JsTransformOptions,
    TransformFileType,
    OutputType,
    transform as workerTransform,
    getCacheKey as workerGetCacheKey,
} from "../../../metro-transform-worker/src/index.cp";
import {
    MetroError,
    AsyncDepType,
    DependencyEdgeData,
    GraphDependency,
    GraphModule,
    MixedOutput,
    ModuleOutputType,
    MetroTransformOptions,
    GraphTraversalOptions,
    DeltaResult,
    SourceLocation,
} from "../types.cp";
import { DependencyGraph, ResolutionKind } from "../nodeHaste.cp";
import { countLines } from "../lib/utils.cp";

// ---------------------------------------------------------------------------
// getTransformCacheKey.js
// ---------------------------------------------------------------------------

pub fn getTransformCacheKey(
    allocator: std.mem.Allocator,
    transformer_config: JsTransformerConfig,
    project_root: []const u8,
    cache_version: []const u8,
): ![]u8 {
    const worker_key = try workerGetCacheKey(allocator, transformer_config, project_root);
    defer allocator.free(worker_key);
    const combined = try std.fmt.allocPrint(allocator, "\"{s}:{s}:{s}\"", .{
        cache_version,
        project_root,
        worker_key,
    });
    defer allocator.free(combined);
    return try stableHashHex(allocator, combined);
}

// ---------------------------------------------------------------------------
// SharedTransformResults.js — Deduplicates in-memory transform outputs by cache key
// ---------------------------------------------------------------------------

pub struct CachedTransformEntry {
    pub code: []const u8 = "",
    pub line_count: usize = 1,
    pub output_type: ModuleOutputType = ModuleOutputType.JsModule,
    pub dep_names: std.ArrayListUnmanaged([]const u8) = std.ArrayListUnmanaged([]const u8).empty,
    pub dep_async: std.ArrayListUnmanaged(bool) = std.ArrayListUnmanaged(bool).empty,
    pub dep_optional: std.ArrayListUnmanaged(bool) = std.ArrayListUnmanaged(bool).empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.dep_names.deinit(allocator);
        _.dep_async.deinit(allocator);
        _.dep_optional.deinit(allocator);
    }
}

pub struct SharedTransformResults {
    pub entries: std.StringHashMapUnmanaged(CachedTransformEntry) = std.StringHashMapUnmanaged(CachedTransformEntry).empty,
    pub hits: usize = 0,
    pub misses: usize = 0,

    pub static fn init(): SharedTransformResults {
        return SharedTransformResults{
            entries: std.StringHashMapUnmanaged(CachedTransformEntry).empty,
            hits: 0,
            misses: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let it = _.entries.valueIterator();
        while (v := it.next()) {
            v.deinit(allocator);
        }
        _.entries.deinit(allocator);
    }

    pub fn get(*_, key: []const u8): CachedTransformEntry? {
        if (val := _.entries.get(key)) {
            _.hits += 1;
            return val;
        }
        _.misses += 1;
        return null;
    }

    pub fn put(*_, allocator: std.mem.Allocator, key: []const u8, entry: CachedTransformEntry): !void {
        try _.entries.put(allocator, key, entry);
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        let it = _.entries.valueIterator();
        while (v := it.next()) {
            v.deinit(allocator);
        }
        _.entries.clearRetainingCapacity();
    }
}

// ---------------------------------------------------------------------------
// Transformer.js & WorkerFarm.js — Transforms source files via metro-transform-worker + cache
// ---------------------------------------------------------------------------

pub struct TransformFileResult {
    pub output: std.ArrayListUnmanaged(MixedOutput) = std.ArrayListUnmanaged(MixedOutput).empty,
    pub dependencies: std.ArrayListUnmanaged(GraphDependency) = std.ArrayListUnmanaged(GraphDependency).empty,

    pub static fn init(): TransformFileResult {
        return TransformFileResult{
            output: std.ArrayListUnmanaged(MixedOutput).empty,
            dependencies: std.ArrayListUnmanaged(GraphDependency).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.output.deinit(allocator);
        _.dependencies.deinit(allocator);
    }
}

pub struct MetroTransformer {
    pub project_root: []const u8 = "/",
    pub worker_config: JsTransformerConfig = JsTransformerConfig{},
    pub cache: SharedTransformResults = SharedTransformResults.init(),
    pub cache_version: []const u8 = "1.0",
    pub base_cache_key: []const u8 = "",
    pub max_workers: usize = 4,
    pub transform_count: usize = 0,

    pub static fn init(
        allocator: std.mem.Allocator,
        project_root: []const u8,
        worker_config: JsTransformerConfig,
        max_workers: usize,
    ): !MetroTransformer {
        const base_key = try getTransformCacheKey(allocator, worker_config, project_root, "1.0");
        return MetroTransformer{
            project_root: project_root,
            worker_config: worker_config,
            cache: SharedTransformResults.init(),
            cache_version: "1.0",
            base_cache_key: base_key,
            max_workers: if (max_workers == 0) 1 else max_workers,
            transform_count: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.cache.deinit(allocator);
    }

    /// Transform a file using metro-transform-worker, caching by (base_cache_key + file_path + sha1 + options).
    pub fn transformFile(
        *_,
        allocator: std.mem.Allocator,
        file_path: []const u8,
        source_code: []const u8,
        file_sha1: []const u8,
        is_asset: bool,
        options: MetroTransformOptions,
    ): !TransformFileResult {
        const plat = options.platform ?? "ios";
        const dev_b: u8 = if (options.dev) 1 else 0;
        const min_b: u8 = if (options.minify) 1 else 0;
        const hot_b: u8 = if (options.hot) 1 else 0;
        const asset_b: u8 = if (is_asset) 1 else 0;
        const key_input = try std.fmt.allocPrint(
            allocator,
            "\"{s}|{s}|{s}|dev={d}|min={d}|hot={d}|plat={s}|asset={d}\"",
            .{
                _.base_cache_key,
                file_path,
                file_sha1,
                dev_b,
                min_b,
                hot_b,
                plat,
                asset_b,
            },
        );
        defer allocator.free(key_input);
        const cache_key = try stableHashHex(allocator, key_input);

        if (cached := _.cache.get(cache_key)) {
            let res = TransformFileResult.init();
            try res.output.append(allocator, MixedOutput{
                output_type: cached.output_type,
                code: cached.code,
                line_count: cached.line_count,
            });
            let idx: usize = 0;
            for (dname of cached.dep_names.items) {
                try res.dependencies.append(allocator, GraphDependency{
                    name: dname,
                    absolute_path: "",
                    is_resolved: false,
                    data: DependencyEdgeData{
                        key: dname,
                        async_type: if (cached.dep_async.items[idx]) AsyncDepType.Async else AsyncDepType.None,
                        is_optional: cached.dep_optional.items[idx],
                    },
                });
                idx += 1;
            }
            return res;
        }

        const file_type = if (is_asset)
            TransformFileType.Asset
        else if (strEq(options.type_kind, "script"))
            TransformFileType.Script
        else
            TransformFileType.Module;

        const w_opts = JsTransformOptions{
            dev: options.dev,
            experimental_import_support: options.experimental_import_support,
            hot: options.hot,
            inline_platform: options.inline_platform,
            inline_requires: options.inline_requires,
            minify: options.minify,
            platform: plat,
            file_type: file_type,
            unstable_transform_profile: options.unstable_transform_profile,
        };

        const w_res = workerTransform(
            allocator,
            _.worker_config,
            _.project_root,
            file_path,
            source_code,
            w_opts,
            null,
        ) catch return MetroError.TransformFailed;

        _.transform_count += 1;

        let res = TransformFileResult.init();
        let cache_entry = CachedTransformEntry{};

        for (w_out of w_res.output) {
            const m_type = switch (w_out.output_type) {
                OutputType.JsModule => ModuleOutputType.JsModule,
                OutputType.JsModuleAsset => ModuleOutputType.JsModuleAsset,
                OutputType.JsScript => ModuleOutputType.JsScript,
            };
            const mixed = MixedOutput{
                output_type: m_type,
                code: w_out.data.code,
                line_count: w_out.data.line_count,
                map: w_out.data.map,
                is_es_module: w_out.data.is_es_module,
                has_cjs_exports: w_out.data.has_cjs_exports,
            };
            try res.output.append(allocator, mixed);
            cache_entry.code = w_out.data.code;
            cache_entry.line_count = w_out.data.line_count;
            cache_entry.output_type = m_type;
        }

        for (dep of w_res.dependencies) {
            try res.dependencies.append(allocator, GraphDependency{
                name: dep.name,
                absolute_path: "",
                is_resolved: false,
                data: DependencyEdgeData{
                    key: dep.name,
                    async_type: if (dep.is_async) AsyncDepType.Async else AsyncDepType.None,
                    is_optional: dep.is_optional,
                },
            });
            try cache_entry.dep_names.append(allocator, dep.name);
            try cache_entry.dep_async.append(allocator, dep.is_async);
            try cache_entry.dep_optional.append(allocator, dep.is_optional);
        }

        try _.cache.put(allocator, cache_key, cache_entry);
        return res;
    }
}

// ---------------------------------------------------------------------------
// mergeDeltas.js — Merges two sequential DeltaResults into one combined DeltaResult
// ---------------------------------------------------------------------------

pub fn mergeDeltas(
    allocator: std.mem.Allocator,
    delta1: DeltaResult,
    delta2: DeltaResult,
): !DeltaResult {
    if (delta2.reset) {
        let out = DeltaResult.init(true);
        try out.added.appendSlice(allocator, delta2.added.items);
        try out.modified.appendSlice(allocator, delta2.modified.items);
        try out.deleted.appendSlice(allocator, delta2.deleted.items);
        return out;
    }

    let added_set = std.StringHashMapUnmanaged(bool).empty;
    defer added_set.deinit(allocator);
    let modified_set = std.StringHashMapUnmanaged(bool).empty;
    defer modified_set.deinit(allocator);
    let deleted_set = std.StringHashMapUnmanaged(bool).empty;
    defer deleted_set.deinit(allocator);

    // Seed from delta1
    for (p of delta1.added.items) { try added_set.put(allocator, p, true); }
    for (p of delta1.modified.items) { try modified_set.put(allocator, p, true); }
    for (p of delta1.deleted.items) { try deleted_set.put(allocator, p, true); }

    // Apply delta2.added
    for (p of delta2.added.items) {
        if (deleted_set.contains(p)) {
            * = deleted_set.remove(p);
            try modified_set.put(allocator, p, true);
        } else {
            try added_set.put(allocator, p, true);
        }
    }

    // Apply delta2.modified
    for (p of delta2.modified.items) {
        if (!added_set.contains(p)) {
            try modified_set.put(allocator, p, true);
        }
    }

    // Apply delta2.deleted
    for (p of delta2.deleted.items) {
        if (added_set.contains(p)) {
            * = added_set.remove(p);
        } else {
            * = modified_set.remove(p);
            try deleted_set.put(allocator, p, true);
        }
    }

    let out = DeltaResult.init(delta1.reset);
    let it_a = added_set.keyIterator();
    while (k := it_a.next()) { try out.added.append(allocator, k.*); }
    let it_m = modified_set.keyIterator();
    while (k := it_m.next()) { try out.modified.append(allocator, k.*); }
    let it_d = deleted_set.keyIterator();
    while (k := it_d.next()) { try out.deleted.append(allocator, k.*); }
    return out;
}

// ---------------------------------------------------------------------------
// Graph.js & buildSubgraph.js — Incremental Dependency Graph with Cycle GC & Reordering
// ---------------------------------------------------------------------------

pub struct Graph {
    pub entry_points: std.ArrayListUnmanaged([]const u8) = std.ArrayListUnmanaged([]const u8).empty,
    pub transform_options: MetroTransformOptions = MetroTransformOptions{},
    pub dependencies: std.StringHashMapUnmanaged(GraphModule) = std.StringHashMapUnmanaged(GraphModule).empty,
    pub import_bundle_nodes: std.StringHashMapUnmanaged(bool) = std.StringHashMapUnmanaged(bool).empty,
    pub virtual_sources: std.StringHashMapUnmanaged([]const u8) = std.StringHashMapUnmanaged([]const u8).empty,

    pub static fn init(
        allocator: std.mem.Allocator,
        entry_points: []const []const u8,
        transform_options: MetroTransformOptions,
    ): !Graph {
        let g = Graph{
            entry_points: std.ArrayListUnmanaged([]const u8).empty,
            transform_options: transform_options,
            dependencies: std.StringHashMapUnmanaged(GraphModule).empty,
            import_bundle_nodes: std.StringHashMapUnmanaged(bool).empty,
            virtual_sources: std.StringHashMapUnmanaged([]const u8).empty,
        };
        for (ep of entry_points) {
            try g.entry_points.append(allocator, ep);
        }
        return g;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.entry_points.deinit(allocator);
        let it = _.dependencies.valueIterator();
        while (mod := it.next()) {
            mod.deinit(allocator);
        }
        _.dependencies.deinit(allocator);
        _.import_bundle_nodes.deinit(allocator);
        _.virtual_sources.deinit(allocator);
    }

    fn isEntryPoint(path: []const u8): bool {
        for (ep of _.entry_points.items) {
            if (strEq(ep, path)) { return true; }
        }
        return false;
    }

    fn isWeakOrLazy(dep: GraphDependency, opts: GraphTraversalOptions): bool {
        return dep.data.async_type == AsyncDepType.Weak ||
            (dep.data.async_type != AsyncDepType.None && opts.lazy);
    }

    /// Build or incrementally update the graph starting from `roots` (entry points or modified files).
    pub fn traverseDependencies(
        *_,
        allocator: std.mem.Allocator,
        roots: []const []const u8,
        dep_graph: *DependencyGraph,
        transformer: *MetroTransformer,
        opts: GraphTraversalOptions,
    ): !DeltaResult {
        let delta = DeltaResult.init(_.dependencies.count() == 0);
        errdefer delta.deinit(allocator);

        let queue = std.ArrayListUnmanaged([]const u8).empty;
        defer queue.deinit(allocator);
        let queued_set = std.StringHashMapUnmanaged(bool).empty;
        defer queued_set.deinit(allocator);

        for (r of roots) {
            if (!queued_set.contains(r)) {
                try queue.append(allocator, r);
                try queued_set.put(allocator, r, true);
            }
        }

        let added_set = std.StringHashMapUnmanaged(bool).empty;
        defer added_set.deinit(allocator);
        let modified_set = std.StringHashMapUnmanaged(bool).empty;
        defer modified_set.deinit(allocator);

        let head: usize = 0;
        while (head < queue.items.len) : (head += 1) {
            const mod_path = queue.items[head];
            const existed = _.dependencies.contains(mod_path);

            // Load source code from DependencyGraph or virtual_sources
            const source_code = dep_graph.getFileContent(mod_path) ??
                _.virtual_sources.get(mod_path) ??
                return MetroError.ResourceNotFound;
            const sha1 = dep_graph.getSha1(mod_path) ?? "virtual";
            const is_asset = dep_graph.isAssetFile(mod_path);

            let tx_res = try transformer.transformFile(
                allocator,
                mod_path,
                source_code,
                sha1,
                is_asset,
                _.transform_options,
            );
            defer tx_res.deinit(allocator);

            // Collect old dependency targets before replacing so we can update inverse edges
            let old_targets = std.ArrayListUnmanaged([]const u8).empty;
            defer old_targets.deinit(allocator);
            if (existing_mod := _.dependencies.getPtr(mod_path)) {
                for (dep_key of existing_mod.dependency_order.items) {
                    if (d := existing_mod.dependencies.get(dep_key)) {
                        if (d.is_resolved && d.absolute_path.len > 0) {
                            try old_targets.append(allocator, d.absolute_path);
                        }
                    }
                }
            }

            // Build updated GraphModule (preserving existing inverse_dependencies)
            let new_mod = GraphModule.init(mod_path);
            new_mod.sha1 = sha1;
            if (existing_mod := _.dependencies.getPtr(mod_path)) {
                let inv_it = existing_mod.inverse_dependencies.iterator();
                while (entry := inv_it.next()) {
                    try new_mod.inverse_dependencies.put(allocator, entry.key_ptr.*, entry.value_ptr.*);
                }
            }
            for (out_item of tx_res.output.items) {
                try new_mod.output.append(allocator, out_item);
            }

            // Resolve every discovered dependency
            for (raw_dep of tx_res.dependencies.items) {
                if (opts.shallow) {
                    continue;
                }
                const resolved_or_err = dep_graph.resolveDependency(
                    allocator,
                    mod_path,
                    raw_dep.name,
                    _.transform_options.platform,
                ) catch null;
                if (res := resolved_or_err) {
                    const edge = GraphDependency{
                        absolute_path: res.file_path,
                        name: raw_dep.name,
                        is_resolved: true,
                        data: raw_dep.data,
                    };
                    try new_mod.addDependency(allocator, edge);

                    if (vcode := res.virtual_code) {
                        try _.virtual_sources.put(allocator, res.file_path, vcode);
                    }

                    if (edge.data.async_type == AsyncDepType.Async) {
                        try _.import_bundle_nodes.put(allocator, res.file_path, true);
                    }

                    if (!_.isWeakOrLazy(edge, opts)) {
                        if (!_.dependencies.contains(res.file_path) && !queued_set.contains(res.file_path)) {
                            try queue.append(allocator, res.file_path);
                            try queued_set.put(allocator, res.file_path, true);
                        }
                    }
                } else {
                    if (raw_dep.data.is_optional) {
                        const edge = GraphDependency{
                            absolute_path: raw_dep.absolute_path,
                            name: raw_dep.name,
                            is_resolved: false,
                            data: raw_dep.data,
                        };
                        try new_mod.addDependency(allocator, edge);
                    } else {
                        return MetroError.UnableToResolve;
                    }
                }
            }

            // Commit module into graph
            if (existing_ptr := _.dependencies.getPtr(mod_path)) {
                existing_ptr.deinit(allocator);
                existing_ptr.* = new_mod;
                if (!added_set.contains(mod_path)) {
                    try modified_set.put(allocator, mod_path, true);
                }
            } else {
                try _.dependencies.put(allocator, mod_path, new_mod);
                try added_set.put(allocator, mod_path, true);
            }

            // Update inverse dependency links: decrement old, increment new
            for (old_t of old_targets.items) {
                if (target_mod := _.dependencies.getPtr(old_t)) {
                    * = target_mod.removeInverseDependency(mod_path);
                }
            }
            if (committed := _.dependencies.getPtr(mod_path)) {
                for (dep_key of committed.dependency_order.items) {
                    if (d := committed.dependencies.get(dep_key)) {
                        if (d.is_resolved && d.absolute_path.len > 0 && !_.isWeakOrLazy(d, opts)) {
                            if (target_mod := _.dependencies.getPtr(d.absolute_path)) {
                                try target_mod.addInverseDependency(allocator, mod_path);
                            }
                        }
                    }
                }
            }

            * = existed;
        }

        // Second pass: ensure all newly added modules have inverse edges wired from their parents
        let all_it = _.dependencies.iterator();
        while (entry := all_it.next()) {
            const parent_path = entry.key_ptr.*;
            const parent_mod = entry.value_ptr.*;
            for (dep_key of parent_mod.dependency_order.items) {
                if (d := parent_mod.dependencies.get(dep_key)) {
                    if (d.is_resolved && d.absolute_path.len > 0 && !_.isWeakOrLazy(d, opts)) {
                        if (target_mod := _.dependencies.getPtr(d.absolute_path)) {
                            if (!target_mod.inverse_dependencies.contains(parent_path)) {
                                try target_mod.addInverseDependency(allocator, parent_path);
                            }
                        }
                    }
                }
            }
        }

        // Mark-and-sweep cycle GC: prune any modules no longer reachable from entry_points
        let deleted_list = try _.collectUnreachableCycles(allocator, opts);
        defer deleted_list.deinit(allocator);
        for (del_path of deleted_list.items) {
            * = added_set.remove(del_path);
            * = modified_set.remove(del_path);
            try delta.deleted.append(allocator, del_path);
        }

        let it_a = added_set.keyIterator();
        while (k := it_a.next()) { try delta.added.append(allocator, k.*); }
        let it_m = modified_set.keyIterator();
        while (k := it_m.next()) { try delta.modified.append(allocator, k.*); }

        return delta;
    }

    /// Mark-and-sweep reachability GC from entry_points (handles orphan reference cycles).
    pub fn collectUnreachableCycles(
        *_,
        allocator: std.mem.Allocator,
        opts: GraphTraversalOptions,
    ): !std.ArrayListUnmanaged([]const u8) {
        let reachable = std.StringHashMapUnmanaged(bool).empty;
        defer reachable.deinit(allocator);

        let stack = std.ArrayListUnmanaged([]const u8).empty;
        defer stack.deinit(allocator);

        for (ep of _.entry_points.items) {
            if (_.dependencies.contains(ep) && !reachable.contains(ep)) {
                try reachable.put(allocator, ep, true);
                try stack.append(allocator, ep);
            }
        }

        while (stack.items.len > 0) {
            const cur = stack.pop().?;
            if (mod := _.dependencies.get(cur)) {
                for (dep_key of mod.dependency_order.items) {
                    if (d := mod.dependencies.get(dep_key)) {
                        if (d.is_resolved && d.absolute_path.len > 0 && !_.isWeakOrLazy(d, opts)) {
                            if (_.dependencies.contains(d.absolute_path) && !reachable.contains(d.absolute_path)) {
                                try reachable.put(allocator, d.absolute_path, true);
                                try stack.append(allocator, d.absolute_path);
                            }
                        }
                    }
                }
            }
        }

        let to_delete = std.ArrayListUnmanaged([]const u8).empty;
        errdefer to_delete.deinit(allocator);

        let it = _.dependencies.keyIterator();
        while (k := it.next()) {
            if (!reachable.contains(k.*)) {
                try to_delete.append(allocator, k.*);
            }
        }

        for (del_path of to_delete.items) {
            if (kv := _.dependencies.fetchRemove(del_path)) {
                let m = kv.value;
                m.deinit(allocator);
            }
        }

        return to_delete;
    }

    /// Depth-first deterministic module ordering starting from `entry_points` (Graph.reorderGraph).
    pub fn reorderGraph(allocator: std.mem.Allocator, opts: GraphTraversalOptions): !std.ArrayListUnmanaged([]const u8) {
        let ordered = std.ArrayListUnmanaged([]const u8).empty;
        errdefer ordered.deinit(allocator);

        let visited = std.StringHashMapUnmanaged(bool).empty;
        defer visited.deinit(allocator);

        for (ep of _.entry_points.items) {
            try _.dfsOrder(allocator, ep, opts, &visited, &ordered);
        }
        return ordered;
    }

    fn dfsOrder(
        allocator: std.mem.Allocator,
        path: []const u8,
        opts: GraphTraversalOptions,
        visited: *std.StringHashMapUnmanaged(bool),
        ordered: *std.ArrayListUnmanaged([]const u8),
    ): !void {
        if (visited.contains(path)) {
            return;
        }
        if (mod := _.dependencies.get(path)) {
            try visited.put(allocator, path, true);
            try ordered.append(allocator, path);
            for (dep_key of mod.dependency_order.items) {
                if (d := mod.dependencies.get(dep_key)) {
                    if (d.is_resolved && d.absolute_path.len > 0 && !_.isWeakOrLazy(d, opts)) {
                        try _.dfsOrder(allocator, d.absolute_path, opts, visited, ordered);
                    }
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------
// DeltaCalculator.js — Tracks dirty files between delta calls on a Graph
// ---------------------------------------------------------------------------

pub struct DeltaCalculator {
    pub graph: Graph,
    pub modified_files: std.StringHashMapUnmanaged(bool) = std.StringHashMapUnmanaged(bool).empty,
    pub deleted_files: std.StringHashMapUnmanaged(bool) = std.StringHashMapUnmanaged(bool).empty,
    pub initialized: bool = false,
    pub traversal_options: GraphTraversalOptions = GraphTraversalOptions{},

    pub static fn init(
        allocator: std.mem.Allocator,
        entry_points: []const []const u8,
        transform_options: MetroTransformOptions,
        traversal_options: GraphTraversalOptions,
    ): !DeltaCalculator {
        return DeltaCalculator{
            graph: try Graph.init(allocator, entry_points, transform_options),
            modified_files: std.StringHashMapUnmanaged(bool).empty,
            deleted_files: std.StringHashMapUnmanaged(bool).empty,
            initialized: false,
            traversal_options: traversal_options,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.graph.deinit(allocator);
        _.modified_files.deinit(allocator);
        _.deleted_files.deinit(allocator);
    }

    pub fn markFileChanged(*_, allocator: std.mem.Allocator, file_path: []const u8): !void {
        if (_.graph.dependencies.contains(file_path)) {
            try _.modified_files.put(allocator, file_path, true);
        }
    }

    pub fn markFileDeleted(*_, allocator: std.mem.Allocator, file_path: []const u8): !void {
        if (mod := _.graph.dependencies.get(file_path)) {
            let it = mod.inverse_dependencies.keyIterator();
            while (parent := it.next()) {
                try _.modified_files.put(allocator, parent.*, true);
            }
            try _.deleted_files.put(allocator, file_path, true);
        }
    }

    /// Compute the next DeltaResult (full build on reset or first call; incremental otherwise).
    pub fn getDelta(
        *_,
        allocator: std.mem.Allocator,
        dep_graph: *DependencyGraph,
        transformer: *MetroTransformer,
        reset: bool,
    ): !DeltaResult {
        if (!_.initialized || reset) {
            if (reset) {
                let it = _.graph.dependencies.valueIterator();
                while (m := it.next()) { m.deinit(allocator); }
                _.graph.dependencies.clearRetainingCapacity();
            }
            _.modified_files.clearRetainingCapacity();
            _.deleted_files.clearRetainingCapacity();
            _.initialized = true;
            let d = try _.graph.traverseDependencies(
                allocator,
                _.graph.entry_points.items,
                dep_graph,
                transformer,
                _.traversal_options,
            );
            d.reset = true;
            return d;
        }

        if (_.modified_files.count() == 0 && _.deleted_files.count() == 0) {
            return DeltaResult.init(false);
        }

        let roots = std.ArrayListUnmanaged([]const u8).empty;
        defer roots.deinit(allocator);
        let it = _.modified_files.keyIterator();
        while (k := it.next()) {
            try roots.append(allocator, k.*);
        }
        _.modified_files.clearRetainingCapacity();
        _.deleted_files.clearRetainingCapacity();

        return try _.graph.traverseDependencies(
            allocator,
            roots.items,
            dep_graph,
            transformer,
            _.traversal_options,
        );
    }
}
