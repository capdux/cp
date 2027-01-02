// packages/metro/src/bundler.cp — Bundler, Bundler/util, DeltaBundler, and IncrementalBundler
// Ports:
//   - src/Bundler.js
//   - src/Bundler/util.js
//   - src/DeltaBundler.js
//   - src/IncrementalBundler.js
const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap, ManagedAutoMap } from "cap:col";

import { strEq } from "cap:ascii";
import { MetroConfig } from "../../metro-config/src/index.cp";
import { JsTransformerConfig } from "../../metro-transform-worker/src/index.cp";
import {
    MetroError,
    GraphModule,
    MetroTransformOptions,
    MetroResolverOptions,
    GraphTraversalOptions,
    DeltaResult,
    RamModuleEntry,
    RamModuleGroup,
    MetroAssetData,
} from "./types.cp";
import { DependencyGraph } from "./nodeHaste.cp";
import {
    Graph,
    DeltaCalculator,
    MetroTransformer,
    TransformFileResult,
} from "./deltaBundler/graph.cp";
import {
    DynamicRoots,
    getGraphId,
    getPrependedScripts,
} from "./lib/utils.cp";

// ---------------------------------------------------------------------------
// Bundler/util.js — RAM bundle group helper & asset code generator
// ---------------------------------------------------------------------------

pub type RamGroupMemberList = ManagedVec<i64>;

pub fn createRamBundleGroups(
    allocator: std.mem.Allocator,
    group_root_ids: []const i64,
    group_members: []const RamModuleGroup,
): !ManagedAutoMap<i64, RamGroupMemberList> {
    let groups = ManagedAutoMap<i64, RamGroupMemberList>.init(allocator);

    for (g of group_members) {
        let matched = false;
        for (rid of group_root_ids) {
            if (rid == g.root_id) {
                matched = true;
                break;
            }
        }
        if (matched || group_root_ids.len == 0) {
            let list = ManagedVec<i64>.init(allocator);
            try list.appendSlice(g.member_ids.items);
            try groups.put(g.root_id, list);
        }
    }
    return groups;
}

pub fn generateAssetCodeFileJs(
    allocator: std.mem.Allocator,
    asset_registry_path: []const u8,
    asset: MetroAssetData,
): ![]u8 {
    let out = OwnedBytes.init(allocator);

    const header = try std.fmt.allocPrint(
        allocator,
        "module.exports = require(\"{s}\").registerAsset({{\"__packager_asset\":true,\"httpServerLocation\":\"{s}\",\"name\":\"{s}\",\"type\":\"{s}\",\"hash\":\"{s}\",\"scales\":[",
        .{ asset_registry_path, asset.http_server_location, asset.name, asset.asset_type, asset.hash },
    );
    defer { unsafe { allocator.free(header); } }
    try out.appendSlice(header);

    let idx: usize = 0;
    for (sc of asset.scales.items) {
        if (idx > 0) { try out.appendByte(','); }
        const s = try std.fmt.allocPrint(allocator, "{d}", .{sc});
        defer { unsafe { allocator.free(s); } }
        try out.appendSlice(s);
        idx += 1;
    }
    try out.appendByte(']');

    if (w := asset.width) {
        const ws = try std.fmt.allocPrint(allocator, ",\"width\":{d}", .{w});
        defer { unsafe { allocator.free(ws); } }
        try out.appendSlice(ws);
    }
    if (h := asset.height) {
        const hs = try std.fmt.allocPrint(allocator, ",\"height\":{d}", .{h});
        defer { unsafe { allocator.free(hs); } }
        try out.appendSlice(hs);
    }

    try out.appendSlice("});");
    return try out.toOwnedSlice();
}

// ---------------------------------------------------------------------------
// Bundler.js — Coordinates DependencyGraph + MetroTransformer + DynamicRoots
// ---------------------------------------------------------------------------

pub struct Bundler {
    pub project_root: []const u8 = "/",
    pub dep_graph: DependencyGraph,
    pub transformer: MetroTransformer,
    pub dynamic_roots: DynamicRoots = DynamicRoots.init(),
    pub is_ready: bool = true,
    pub is_ended: bool = false,

    pub static fn init(
        allocator: std.mem.Allocator,
        project_root: []const u8,
        worker_config: JsTransformerConfig,
        max_workers: usize,
    ): !Bundler {
        let dg = try DependencyGraph.init(allocator, project_root);
        errdefer dg.deinit(allocator);
        let tx = try MetroTransformer.init(allocator, project_root, worker_config, max_workers);
        return Bundler{
            project_root: project_root,
            dep_graph: dg,
            transformer: tx,
            dynamic_roots: DynamicRoots.init(),
            is_ready: true,
            is_ended: false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.dep_graph.deinit(allocator);
        _.transformer.deinit(allocator);
        _.dynamic_roots.deinit(allocator);
        _.is_ended = true;
    }

    pub fn getDependencyGraph(*_): *DependencyGraph {
        return &_.dep_graph;
    }

    pub fn getDynamicRoots(): []const []const u8 {
        return _.dynamic_roots.roots.items;
    }

    pub fn transformFile(
        *_,
        allocator: std.mem.Allocator,
        file_path: []const u8,
        options: MetroTransformOptions,
    ): !TransformFileResult {
        const content = _.dep_graph.getFileContent(file_path) ?? return MetroError.ResourceNotFound;
        const sha1 = _.dep_graph.getSha1(file_path) ?? "unknown";
        const is_asset = _.dep_graph.isAssetFile(file_path);
        return try _.transformer.transformFile(allocator, file_path, content, sha1, is_asset, options);
    }

    pub fn hasFile(file_path: []const u8): bool {
        return _.dep_graph.hasFile(file_path);
    }

    pub fn end(*_) {
        _.is_ended = true;
    }
}

// ---------------------------------------------------------------------------
// DeltaBundler.js — Manages active DeltaCalculator instances keyed by ID
// ---------------------------------------------------------------------------

pub struct DeltaBundler {
    pub bundler: *Bundler,
    pub calculators: ManagedAutoMap<u64, *DeltaCalculator> = ManagedAutoMap<u64, *DeltaCalculator>.init(std.heap.page_allocator),
    pub next_graph_handle: u64 = 1,

    pub static fn init(bundler: *Bundler): DeltaBundler {
        return DeltaBundler{
            bundler: bundler,
            calculators: ManagedAutoMap<u64, *DeltaCalculator>.init(std.heap.page_allocator),
            next_graph_handle: 1,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let slot: usize = 0;
        while (slot < _.calculators.slotCount()) : (slot += 1) {
            if (_.calculators.isOccupied(slot)) {
                const calc_ptr = _.calculators.valueAt(slot);
                calc_ptr.deinit(allocator);
                unsafe { allocator.destroy(calc_ptr); }
            }
        }
        _.calculators.deinit();
    }

    pub fn buildGraph(
        *_,
        allocator: std.mem.Allocator,
        entry_points: []const []const u8,
        transform_options: MetroTransformOptions,
        traversal_options: GraphTraversalOptions,
    ): !struct { handle: u64, delta: DeltaResult } {
        let calc = try unsafe { allocator.create(DeltaCalculator) };
        calc.* = try DeltaCalculator.init(allocator, entry_points, transform_options, traversal_options);
        const delta = try calc.getDelta(allocator, &_.bundler.dep_graph, &_.bundler.transformer, true);
        const handle = _.next_graph_handle;
        _.next_graph_handle += 1;
        if (_.calculators.capacity() == 0) { _.calculators.alloc = allocator; }
        try _.calculators.put(handle, calc);
        return .{ .handle = handle, .delta = delta };
    }

    pub fn getDelta(
        *_,
        allocator: std.mem.Allocator,
        handle: u64,
        reset: bool,
    ): !DeltaResult {
        const calc = _.calculators.get(handle) ?? return MetroError.GraphNotFound;
        return try calc.getDelta(allocator, &_.bundler.dep_graph, &_.bundler.transformer, reset);
    }

    pub fn getGraph(handle: u64): !*Graph {
        const calc = _.calculators.get(handle) ?? return MetroError.GraphNotFound;
        return &calc.graph;
    }

    pub fn notifyFileChanged(*_, allocator: std.mem.Allocator, file_path: []const u8): !void {
        let slot: usize = 0;
        while (slot < _.calculators.slotCount()) : (slot += 1) {
            if (_.calculators.isOccupied(slot)) {
                const calc_ptr = _.calculators.valueAt(slot);
                try calc_ptr.markFileChanged(allocator, file_path);
            }
        }
    }

    pub fn notifyFileDeleted(*_, allocator: std.mem.Allocator, file_path: []const u8): !void {
        let slot: usize = 0;
        while (slot < _.calculators.slotCount()) : (slot += 1) {
            if (_.calculators.isOccupied(slot)) {
                const calc_ptr = _.calculators.valueAt(slot);
                try calc_ptr.markFileDeleted(allocator, file_path);
            }
        }
    }

    pub fn endGraph(*_, allocator: std.mem.Allocator, handle: u64) {
        if (calc := _.calculators.fetchRemove(handle)) {
            calc.deinit(allocator);
            unsafe { allocator.destroy(calc); }
        }
    }
}

// ---------------------------------------------------------------------------
// IncrementalBundler.js — Tracks GraphRevisions by revisionId and graphId
// ---------------------------------------------------------------------------

pub struct GraphRevision {
    pub id: []const u8 = "",
    pub graph_id: []const u8 = "",
    pub handle: u64 = 0,
    pub date_ms: i64 = 0,
    pub pre: ManagedVec<GraphModule> = ManagedVec<GraphModule>.init(std.heap.page_allocator),
    pub entry_file: []const u8 = "",

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.pre.deinit();
    }
}

pub struct IncrementalBundler {
    pub project_root: []const u8 = "/",
    pub global_prefix: []const u8 = "",
    pub bundler: Bundler,
    pub delta_bundler: DeltaBundler,
    pub revisions_by_id: ManagedStringMap<GraphRevision> = ManagedStringMap<GraphRevision>.init(std.heap.page_allocator),
    pub revisions_by_graph_id: ManagedStringMap<[]const u8> = ManagedStringMap<[]const u8>.init(std.heap.page_allocator),
    pub next_revision_seq: u64 = 1,

    pub static fn init(
        allocator: std.mem.Allocator,
        project_root: []const u8,
        worker_config: JsTransformerConfig,
        max_workers: usize,
    ): !*IncrementalBundler {
        let ib = try unsafe { allocator.create(IncrementalBundler) };
        ib.* = IncrementalBundler{
            project_root: project_root,
            global_prefix: worker_config.global_prefix,
            bundler: try Bundler.init(allocator, project_root, worker_config, max_workers),
            delta_bundler: undefined,
            revisions_by_id: ManagedStringMap<GraphRevision>.init(allocator),
            revisions_by_graph_id: ManagedStringMap<[]const u8>.init(allocator),
            next_revision_seq: 1,
        };
        ib.delta_bundler = DeltaBundler.init(&ib.bundler);
        return ib;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let slot: usize = 0;
        while (slot < _.revisions_by_id.slotCount()) : (slot += 1) {
            if (_.revisions_by_id.isOccupied(slot)) {
                _.revisions_by_id.valuePtrAt(slot).deinit(allocator);
            }
        }
        _.revisions_by_id.deinit();
        _.revisions_by_graph_id.deinit();
        _.delta_bundler.deinit(allocator);
        _.bundler.deinit(allocator);
    }

    pub fn getBundler(*_): *Bundler {
        return &_.bundler;
    }

    pub fn getDeltaBundler(*_): *DeltaBundler {
        return &_.delta_bundler;
    }

    pub fn hasFile(file_path: []const u8): bool {
        return _.bundler.hasFile(file_path);
    }

    fn allocRevisionId(*_, allocator: std.mem.Allocator): ![]u8 {
        const id = try std.fmt.allocPrint(allocator, "rev-{d}", .{_.next_revision_seq});
        _.next_revision_seq += 1;
        return id;
    }

    /// Initialize a new GraphRevision for `entry_file` and return (revision_id, delta).
    pub fn initializeGraph(
        *_,
        allocator: std.mem.Allocator,
        entry_file: []const u8,
        transform_options: MetroTransformOptions,
        resolver_options: MetroResolverOptions,
        traversal_options: GraphTraversalOptions,
    ): !struct { revision_id: []const u8, delta: DeltaResult } {
        const graph_id = try getGraphId(
            allocator,
            entry_file,
            transform_options,
            resolver_options,
            traversal_options.shallow,
            traversal_options.lazy,
        );

        const entries: [1][]const u8 = .{entry_file};
        const built = try _.delta_bundler.buildGraph(allocator, &entries, transform_options, traversal_options);
        const pre = try getPrependedScripts(allocator, transform_options.dev, _.global_prefix, &.{}, true);
        const rev_id = try _.allocRevisionId(allocator);

        const rev = GraphRevision{
            id: rev_id,
            graph_id: graph_id,
            handle: built.handle,
            date_ms: 0,
            pre: pre,
            entry_file: entry_file,
        };
        try _.revisions_by_id.put(rev_id, rev);
        try _.revisions_by_graph_id.put(graph_id, rev_id);

        return .{ .revision_id = rev_id, .delta = built.delta };
    }

    /// Incrementally update an existing revision, producing a new revision_id and DeltaResult.
    pub fn updateGraph(
        *_,
        allocator: std.mem.Allocator,
        revision_id: []const u8,
        reset: bool,
    ): !struct { revision_id: []const u8, delta: DeltaResult } {
        const old_rev = _.revisions_by_id.get(revision_id) ?? return MetroError.RevisionNotFound;
        const delta = try _.delta_bundler.getDelta(allocator, old_rev.handle, reset);

        if (delta.isEmpty()) {
            return .{ .revision_id = revision_id, .delta = delta };
        }

        const new_rev_id = try _.allocRevisionId(allocator);
        let new_pre = ManagedVec<GraphModule>.init(allocator);
        try new_pre.appendSlice(old_rev.pre.items);

        const new_rev = GraphRevision{
            id: new_rev_id,
            graph_id: old_rev.graph_id,
            handle: old_rev.handle,
            date_ms: old_rev.date_ms + 1,
            pre: new_pre,
            entry_file: old_rev.entry_file,
        };
        try _.revisions_by_id.put(new_rev_id, new_rev);
        try _.revisions_by_graph_id.put(old_rev.graph_id, new_rev_id);

        return .{ .revision_id = new_rev_id, .delta = delta };
    }

    pub fn getRevision(revision_id: []const u8): GraphRevision? {
        return _.revisions_by_id.get(revision_id);
    }

    pub fn getRevisionByGraphId(graph_id: []const u8): GraphRevision? {
        const rev_id = _.revisions_by_graph_id.get(graph_id) ?? return null;
        return _.revisions_by_id.get(rev_id);
    }

    pub fn getGraphForRevision(revision_id: []const u8): !*Graph {
        const rev = _.revisions_by_id.get(revision_id) ?? return MetroError.RevisionNotFound;
        return try _.delta_bundler.getGraph(rev.handle);
    }

    pub fn end(*_) {
        _.bundler.end();
    }
}
