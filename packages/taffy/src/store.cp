// Source: 1:1 port from vendor/taffy/src/{tree/taffy_tree.rs, tree/node.rs, compute/leaf.rs, compute/common/scrollable_overflow.rs} | Synced: 2026-12-04
// Core arena node storage, 9-slot layout cache integration, dynamic CRUD, hoisted OOF tracking,
// custom MeasureFn callbacks, and shared box-sizing/leaf layout helpers.
//
// Contains [TaffyTree](crate::tree::TaffyTree): the default implementation of [LayoutTree](crate::tree::LayoutTree), and the error type for Taffy.
// UI node types and related data structures.
//
// Layouts are composed of multiple nodes, which live in a tree-like data structure.
// Final data structures that represent the high-level UI layout

import { ManagedVec } from "cap:col";
import {
    Point,
    Size,
    Rect,
    AvailableSpace,
    Layout,
    f32Max,
    f32Min,
    f32Clamp,
    rectHorizontalSum,
    rectVerticalSum,
} from "./geometry.cp";
import { ManagedVec } from "cap:col";
import {
    Overflow,
    Display,
    BoxSizing,
    Position,
    Dimension,
    TrackSizingFunction,
    NamedGridLine,
    Style,
    resolveRectLp,
    resolveRectLpa,
} from "./style.cp";
import { ManagedVec } from "cap:col";
import {
    CACHE_SIZE,
    RunMode,
    SizingMode,
    CollapsibleMarginSet,
    LayoutInput,
    LayoutOutput,
    CacheKey,
    LayoutCache,
} from "./cache.cp";

export {
    CACHE_SIZE,
    RunMode,
    SizingMode,
    CollapsibleMarginSet,
    LayoutInput,
    LayoutOutput,
    CacheKey,
    LayoutCache,
};

// A type representing the id of a single node in a tree of nodes
//
// Internally it is a wrapper around a u64 and a `NodeId` can be converted to and from
// and u64 if needed.
pub type NodeId = u32;

pub err TaffyError {
    InvalidNode,
    ChildIndexOutOfBounds,
    OutOfMemory,
}

/// Strongly-typed context handle for custom leaf measure functions (e.g. text metrics / font state).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MeasureContext {
    user_data: usize = 0;
    tag: u32 = 0;
    flags: u32 = 0;

    static fn fromId(id: usize): MeasureContext {
        return MeasureContext{ user_data: id, tag: 0, flags: 0 };
    }

    static fn withTag(id: usize, tag: u32): MeasureContext {
        return MeasureContext{ user_data: id, tag: tag, flags: 0 };
    }
}

/// Custom leaf measure callback (e.g. text shaping / line wrapping).
/// Receives known dimensions, available space (content-box), node id, and optional strongly-typed context.
pub type MeasureFn = fn (
    known_width: f32?,
    known_height: f32?,
    avail_width: AvailableSpace,
    avail_height: AvailableSpace,
    node_id: NodeId,
    context: MeasureContext?
) Size<f32>;

/// Extended leaf measure result carrying content-box size and optional first/last baselines.
/// Baselines are measured in content-box coordinates from the physical left (x) and top (y) edges.
@[Copy, Clone, PartialEq, Debug]
pub struct LeafMeasureOutput {
    size: Size<f32> = Size<f32>{ width: 0.0, height: 0.0 };
    first_baseline_x: f32? = null;
    first_baseline_y: f32? = null;
    last_baseline_x: f32? = null;
    last_baseline_y: f32? = null;
}

/// Custom leaf measure callback returning both content-box size and first/last baselines.
/// Enables CSS Grid and Flexbox baseline alignment with true text baselines without post-layout shims.
pub type MeasureWithBaselinesFn = fn (
    known_width: f32?,
    known_height: f32?,
    avail_width: AvailableSpace,
    avail_height: AvailableSpace,
    node_id: NodeId,
    context: MeasureContext?
) LeafMeasureOutput;

// Layout information for a given [`Node`](crate::node::Node)
//
// Stored in a [`TaffyTree`].
pub struct NodeData {
    // The layout strategy used by this node
    style: Style = Style.default();
    layout: Layout = Layout.zero();
    // The always unrounded results of the layout computation. We must store this separately from the rounded
    // layout to avoid errors from rounding already-rounded values. See <https://github.com/DioxusLabs/taffy/issues/501>.
    unrounded_layout: Layout = Layout.zero();
    parent: NodeId? = null;
    parent_id: NodeId? = null;
    children: []NodeId = [];
    children_len: usize = 0;
    // Out-of-flow (absolute/fixed) boxes whose containing block is this node,
    // as recorded by the out-of-flow positioning pass
    hoisted_children: std.ArrayList(NodeId) = .empty;
    owned_cols: []TrackSizingFunction = [];
    owned_rows: []TrackSizingFunction = [];
    owned_col_subtracks: []TrackSizingFunction = [];
    owned_row_subtracks: []TrackSizingFunction = [];
    owned_areas: []string = [];
    owned_col_names: []NamedGridLine = [];
    owned_row_names: []NamedGridLine = [];
    owned_subgrid_col_repeat_names: ManagedVec<NamedGridLine> = ManagedVec<NamedGridLine>.init(std.heap.page_allocator);
    owned_subgrid_row_repeat_names: ManagedVec<NamedGridLine> = ManagedVec<NamedGridLine>.init(std.heap.page_allocator);
    // The cached results of the layout computation
    cache: LayoutCache = LayoutCache.init();
    node_context: MeasureContext? = null;
    dirty: bool = true;
    removed: bool = false;
}

struct ClonedTrackSlices {
    main: []TrackSizingFunction = [];
    sub: []TrackSizingFunction = [];
}

// An entire tree of UI nodes. The entry point to Taffy's high-level API.
//
// Allows you to build a tree of UI nodes, run Taffy's layout algorithms over that tree, and then access the resultant layout.
pub struct TaffyStore {
    allocator: std.mem.Allocator;
    // The [`NodeData`] for each node stored in this tree
    nodes: []NodeData = [];
    nodes_len: usize = 0;
    live_nodes: usize = 0;
    active_measure_fn: MeasureFn? = null;
    active_measure_baselines_fn: MeasureWithBaselinesFn? = null;
    active_measure_ctx: MeasureContext? = null;
    cache_hits: u64 = 0;
    cache_misses: u64 = 0;

    // Creates a new [`TaffyTree`]
    //
    // The default capacity of a [`TaffyTree`] is 16 nodes.
    static fn init(): TaffyStore {
        return TaffyStore{
            allocator: std.heap.page_allocator,
            nodes: [],
            nodes_len: 0,
            live_nodes: 0,
        };
    }

    static fn initWithAllocator(allocator: std.mem.Allocator): TaffyStore {
        return TaffyStore{
            allocator: allocator,
            nodes: [],
            nodes_len: 0,
            live_nodes: 0,
        };
    }

    fn freeNodeResources(*_, idx: usize) {
        if (_.nodes[idx].children.len > 0) {
            _.allocator.free(_.nodes[idx].children);
            _.nodes[idx].children = [];
            _.nodes[idx].children_len = 0;
        }
        _.nodes[idx].hoisted_children.deinit(_.allocator);
        _.nodes[idx].hoisted_children = .empty;
        if (_.nodes[idx].owned_cols.len > 0) {
            _.allocator.free(_.nodes[idx].owned_cols);
            _.nodes[idx].owned_cols = [];
        }
        if (_.nodes[idx].owned_rows.len > 0) {
            _.allocator.free(_.nodes[idx].owned_rows);
            _.nodes[idx].owned_rows = [];
        }
        if (_.nodes[idx].owned_col_subtracks.len > 0) {
            _.allocator.free(_.nodes[idx].owned_col_subtracks);
            _.nodes[idx].owned_col_subtracks = [];
        }
        if (_.nodes[idx].owned_row_subtracks.len > 0) {
            _.allocator.free(_.nodes[idx].owned_row_subtracks);
            _.nodes[idx].owned_row_subtracks = [];
        }
        if (_.nodes[idx].owned_areas.len > 0) {
            _.allocator.free(_.nodes[idx].owned_areas);
            _.nodes[idx].owned_areas = [];
        }
        if (_.nodes[idx].owned_col_names.len > 0) {
            _.allocator.free(_.nodes[idx].owned_col_names);
            _.nodes[idx].owned_col_names = [];
        }
        if (_.nodes[idx].owned_row_names.len > 0) {
            _.allocator.free(_.nodes[idx].owned_row_names);
            _.nodes[idx].owned_row_names = [];
        }
        _.nodes[idx].owned_subgrid_col_repeat_names.deinit();
        _.nodes[idx].owned_subgrid_col_repeat_names = ManagedVec<NamedGridLine>.init(_.allocator);
        _.nodes[idx].owned_subgrid_row_repeat_names.deinit();
        _.nodes[idx].owned_subgrid_row_repeat_names = ManagedVec<NamedGridLine>.init(_.allocator);
    }

    fn deinit(*_) {
        let i: usize = 0;
        while (i < _.nodes_len) {
            _.freeNodeResources(i);
            i += 1;
        }
        if (_.nodes.len > 0) {
            _.allocator.free(_.nodes);
            _.nodes = [];
        }
        _.nodes_len = 0;
        _.live_nodes = 0;
    }

    // Drops all nodes in the tree
    fn clear(*_) {
        let i: usize = 0;
        while (i < _.nodes_len) {
            _.freeNodeResources(i);
            i += 1;
        }
        if (_.nodes.len > 0) {
            _.allocator.free(_.nodes);
            _.nodes = [];
        }
        _.nodes_len = 0;
        _.live_nodes = 0;
        _.cache_hits = 0;
        _.cache_misses = 0;
    }

    fn isValid(id: NodeId): bool {
        const idx = id as usize;
        if (idx >= _.nodes_len) {
            return false;
        }
        return !_.nodes[idx].removed;
    }

    fn ensureNodeCapacity(*_, needed: usize): bool {
        if (needed <= _.nodes.len) {
            return true;
        }
        let new_cap: usize = if (_.nodes.len == 0) 16 else _.nodes.len * 2;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        let new_buf = _.allocator.alloc(NodeData, new_cap) catch return false;
        let i: usize = 0;
        while (i < _.nodes_len) {
            new_buf[i] = _.nodes[i];
            i += 1;
        }
        if (_.nodes.len > 0) {
            _.allocator.free(_.nodes);
        }
        _.nodes = new_buf;
        return true;
    }

    fn cloneTrackList(
        *_,
        src: []const TrackSizingFunction
    ): ClonedTrackSlices {
        if (src.len == 0) {
            return ClonedTrackSlices{};
        }

        let total_sub: usize = 0;
        let i: usize = 0;
        while (i < src.len) {
            total_sub += src[i].repeat_tracks.len;
            i += 1;
        }

        let main_copy = _.allocator.alloc(TrackSizingFunction, src.len) catch return ClonedTrackSlices{};
        let sub_copy: []TrackSizingFunction = [];
        if (total_sub > 0) {
            sub_copy = _.allocator.alloc(TrackSizingFunction, total_sub) catch {
                _.allocator.free(main_copy);
                return ClonedTrackSlices{};
            };
        }

        let sub_off: usize = 0;
        i = 0;
        while (i < src.len) {
            main_copy[i] = src[i];
            const sub_len = src[i].repeat_tracks.len;
            if (sub_len > 0) {
                let j: usize = 0;
                while (j < sub_len) {
                    sub_copy[sub_off + j] = src[i].repeat_tracks[j];
                    j += 1;
                }
                main_copy[i].repeat_tracks = sub_copy[sub_off..sub_off + sub_len];
                sub_off += sub_len;
            }
            i += 1;
        }

        return ClonedTrackSlices{ main: main_copy, sub: sub_copy };
    }

    fn cloneStringList(*_, src: []const string): []string {
        if (src.len == 0) {
            return [];
        }
        let copy = _.allocator.alloc(string, src.len) catch return [];
        let i: usize = 0;
        while (i < src.len) {
            copy[i] = src[i];
            i += 1;
        }
        return copy;
    }

    fn cloneNamedLineList(*_, src: []const NamedGridLine): []NamedGridLine {
        if (src.len == 0) {
            return [];
        }
        let copy = _.allocator.alloc(NamedGridLine, src.len) catch return [];
        let i: usize = 0;
        while (i < src.len) {
            copy[i] = src[i];
            i += 1;
        }
        return copy;
    }

    fn cloneStyleTracks(*_, node_idx: usize, style: Style) {
        _.nodes[node_idx].style = style;

        if (_.nodes[node_idx].owned_cols.len > 0) {
            _.allocator.free(_.nodes[node_idx].owned_cols);
            _.nodes[node_idx].owned_cols = [];
        }
        if (_.nodes[node_idx].owned_col_subtracks.len > 0) {
            _.allocator.free(_.nodes[node_idx].owned_col_subtracks);
            _.nodes[node_idx].owned_col_subtracks = [];
        }
        const cols = _.cloneTrackList(style.grid_template_columns);
        _.nodes[node_idx].owned_cols = cols.main;
        _.nodes[node_idx].owned_col_subtracks = cols.sub;
        _.nodes[node_idx].style.grid_template_columns = cols.main;

        if (_.nodes[node_idx].owned_rows.len > 0) {
            _.allocator.free(_.nodes[node_idx].owned_rows);
            _.nodes[node_idx].owned_rows = [];
        }
        if (_.nodes[node_idx].owned_row_subtracks.len > 0) {
            _.allocator.free(_.nodes[node_idx].owned_row_subtracks);
            _.nodes[node_idx].owned_row_subtracks = [];
        }
        const rows = _.cloneTrackList(style.grid_template_rows);
        _.nodes[node_idx].owned_rows = rows.main;
        _.nodes[node_idx].owned_row_subtracks = rows.sub;
        _.nodes[node_idx].style.grid_template_rows = rows.main;

        if (_.nodes[node_idx].owned_areas.len > 0) {
            _.allocator.free(_.nodes[node_idx].owned_areas);
            _.nodes[node_idx].owned_areas = [];
        }
        const areas = _.cloneStringList(style.grid_template_areas);
        _.nodes[node_idx].owned_areas = areas;
        _.nodes[node_idx].style.grid_template_areas = areas;

        if (_.nodes[node_idx].owned_col_names.len > 0) {
            _.allocator.free(_.nodes[node_idx].owned_col_names);
            _.nodes[node_idx].owned_col_names = [];
        }
        const col_names = _.cloneNamedLineList(style.grid_template_column_names);
        _.nodes[node_idx].owned_col_names = col_names;
        _.nodes[node_idx].style.grid_template_column_names = col_names;

        if (_.nodes[node_idx].owned_row_names.len > 0) {
            _.allocator.free(_.nodes[node_idx].owned_row_names);
            _.nodes[node_idx].owned_row_names = [];
        }
        const row_names = _.cloneNamedLineList(style.grid_template_row_names);
        _.nodes[node_idx].owned_row_names = row_names;
        _.nodes[node_idx].style.grid_template_row_names = row_names;

        _.nodes[node_idx].owned_subgrid_col_repeat_names.deinit();
        _.nodes[node_idx].owned_subgrid_col_repeat_names = ManagedVec<NamedGridLine>.init(_.allocator);
        {
            let ri: usize = 0;
            while (ri < style.grid_subgrid_column_repeat_names.len) : (ri += 1) {
                _.nodes[node_idx].owned_subgrid_col_repeat_names.push(style.grid_subgrid_column_repeat_names[ri]) catch break;
            }
        }
        _.nodes[node_idx].style.grid_subgrid_column_repeat_names = _.nodes[node_idx].owned_subgrid_col_repeat_names.items;

        _.nodes[node_idx].owned_subgrid_row_repeat_names.deinit();
        _.nodes[node_idx].owned_subgrid_row_repeat_names = ManagedVec<NamedGridLine>.init(_.allocator);
        {
            let ri: usize = 0;
            while (ri < style.grid_subgrid_row_repeat_names.len) : (ri += 1) {
                _.nodes[node_idx].owned_subgrid_row_repeat_names.push(style.grid_subgrid_row_repeat_names[ri]) catch break;
            }
        }
        _.nodes[node_idx].style.grid_subgrid_row_repeat_names = _.nodes[node_idx].owned_subgrid_row_repeat_names.items;
    }

    // Marks the layout of this node and its ancestors as outdated
    fn markDirty(*_, id: NodeId) {
        if (!_.isValid(id)) {
            return;
        }
        let cur: NodeId? = id;
        while (cid := cur) {
            const idx = cid as usize;
            _.nodes[idx].dirty = true;
            _.nodes[idx].cache.clear();
            cur = _.nodes[idx].parent;
        }
    }

    // Indicates whether the layout of this node needs to be recomputed
    fn isDirty(id: NodeId): bool {
        if (!_.isValid(id)) {
            return false;
        }
        return _.nodes[id as usize].dirty;
    }

    fn allocNode(*_, style: Style): NodeId!TaffyError {
        if (!_.ensureNodeCapacity(_.nodes_len + 1)) {
            return error.OutOfMemory;
        }
        const idx = _.nodes_len;
        _.nodes[idx] = NodeData{};
        _.nodes_len += 1;
        _.live_nodes += 1;
        _.cloneStyleTracks(idx, style);
        _.nodes[idx].dirty = true;
        return idx as u32;
    }

    // Remove a specific node from the tree and drop it
    //
    // Returns the id of the node removed.
    fn remove(*_, node: NodeId): NodeId!TaffyError {
        if (!_.isValid(node)) {
            return error.InvalidNode;
        }
        const idx = node as usize;
        if (parent := _.nodes[idx].parent) {
            if (_.isValid(parent)) {
                const pidx = parent as usize;
                let w: usize = 0;
                let r: usize = 0;
                while (r < _.nodes[pidx].children_len) {
                    const cid = _.nodes[pidx].children[r];
                    if (cid != node) {
                        _.nodes[pidx].children[w] = cid;
                        w += 1;
                    }
                    r += 1;
                }
                _.nodes[pidx].children_len = w;
                _.markDirty(parent);
            }
        }
        let c: usize = 0;
        while (c < _.nodes[idx].children_len) {
            const cid = _.nodes[idx].children[c];
            if (_.isValid(cid)) {
                _.nodes[cid as usize].parent = null;
                _.nodes[cid as usize].parent_id = null;
            }
            c += 1;
        }
        _.freeNodeResources(idx);
        _.nodes[idx].parent = null;
        _.nodes[idx].parent_id = null;
        _.nodes[idx].node_context = null;
        _.nodes[idx].cache.clear();
        _.nodes[idx].removed = true;
        if (_.live_nodes > 0) {
            _.live_nodes -= 1;
        }
        return node;
    }

    // Sets the [`Style`] of the provided `node`
    fn setNodeStyle(*_, id: NodeId, style: Style): void!TaffyError {
        if (!_.isValid(id)) {
            return error.InvalidNode;
        }
        const idx = id as usize;
        _.cloneStyleTracks(idx, style);
        _.markDirty(id);
    }

    // Sets the context data associated with the node
    fn setNodeContext(*_, id: NodeId, ctx: MeasureContext?): void!TaffyError {
        if (!_.isValid(id)) {
            return error.InvalidNode;
        }
        _.nodes[id as usize].node_context = ctx;
        _.markDirty(id);
    }

    // Gets a reference to the the context data associated with the node
    fn getNodeContext(id: NodeId): MeasureContext? {
        if (!_.isValid(id)) {
            return null;
        }
        return _.nodes[id as usize].node_context;
    }

    // Directly sets the `children` of the supplied `parent`
    fn setNodeChildren(*_, parent: NodeId, children: []const NodeId): void!TaffyError {
        if (!_.isValid(parent)) {
            return error.InvalidNode;
        }
        const idx = parent as usize;
        // Detach old children parent pointers
        let old_i: usize = 0;
        while (old_i < _.nodes[idx].children_len) {
            const old_cid = _.nodes[idx].children[old_i];
            if (_.isValid(old_cid)) {
                _.nodes[old_cid as usize].parent = null;
                _.nodes[old_cid as usize].parent_id = null;
            }
            old_i += 1;
        }
        if (_.nodes[idx].children.len > 0) {
            _.allocator.free(_.nodes[idx].children);
            _.nodes[idx].children = [];
            _.nodes[idx].children_len = 0;
        }
        if (children.len > 0) {
            let buf = _.allocator.alloc(NodeId, children.len) catch return error.OutOfMemory;
            let i: usize = 0;
            while (i < children.len) {
                buf[i] = children[i];
                if (_.isValid(children[i])) {
                    _.nodes[children[i] as usize].parent = parent;
                    _.nodes[children[i] as usize].parent_id = parent;
                }
                i += 1;
            }
            _.nodes[idx].children = buf;
            _.nodes[idx].children_len = children.len;
        }
        _.markDirty(parent);
    }

    // Adds a `child` node under the supplied `parent`
    fn appendNodeChild(*_, parent: NodeId, child: NodeId): void!TaffyError {
        if (!_.isValid(parent) || !_.isValid(child)) {
            return error.InvalidNode;
        }
        const idx = parent as usize;
        const old_len = _.nodes[idx].children_len;
        if (old_len >= _.nodes[idx].children.len) {
            const new_cap: usize = if (_.nodes[idx].children.len == 0) 4 else _.nodes[idx].children.len * 2;
            let new_buf = _.allocator.alloc(NodeId, new_cap) catch return error.OutOfMemory;
            let i: usize = 0;
            while (i < old_len) {
                new_buf[i] = _.nodes[idx].children[i];
                i += 1;
            }
            if (_.nodes[idx].children.len > 0) {
                _.allocator.free(_.nodes[idx].children);
            }
            _.nodes[idx].children = new_buf;
        }
        _.nodes[idx].children[old_len] = child;
        _.nodes[idx].children_len = old_len + 1;
        _.nodes[child as usize].parent = parent;
        _.nodes[child as usize].parent_id = parent;
        _.markDirty(parent);
    }

    // Inserts a `child` node at the given `child_index` under the supplied `parent`, shifting all children after it to the right.
    fn insertChildAtIndex(*_, parent: NodeId, child_index: usize, child: NodeId): void!TaffyError {
        if (!_.isValid(parent) || !_.isValid(child)) {
            return error.InvalidNode;
        }
        const idx = parent as usize;
        const old_len = _.nodes[idx].children_len;
        if (child_index > old_len) {
            return error.ChildIndexOutOfBounds;
        }
        if (old_len >= _.nodes[idx].children.len) {
            const new_cap: usize = if (_.nodes[idx].children.len == 0) 4 else _.nodes[idx].children.len * 2;
            let new_buf = _.allocator.alloc(NodeId, new_cap) catch return error.OutOfMemory;
            let i: usize = 0;
            while (i < old_len) {
                new_buf[i] = _.nodes[idx].children[i];
                i += 1;
            }
            if (_.nodes[idx].children.len > 0) {
                _.allocator.free(_.nodes[idx].children);
            }
            _.nodes[idx].children = new_buf;
        }
        let k: usize = old_len;
        while (k > child_index) {
            _.nodes[idx].children[k] = _.nodes[idx].children[k - 1];
            k -= 1;
        }
        _.nodes[idx].children[child_index] = child;
        _.nodes[idx].children_len = old_len + 1;
        _.nodes[child as usize].parent = parent;
        _.nodes[child as usize].parent_id = parent;
        _.markDirty(parent);
    }

    // Removes the child at the given `index` from the `parent`
    //
    // The child is not removed from the tree entirely, it is simply no longer attached to its previous parent.
    fn removeChildAtIndex(*_, parent: NodeId, child_index: usize): NodeId!TaffyError {
        if (!_.isValid(parent)) {
            return error.InvalidNode;
        }
        const idx = parent as usize;
        const old_len = _.nodes[idx].children_len;
        if (child_index >= old_len) {
            return error.ChildIndexOutOfBounds;
        }
        const child = _.nodes[idx].children[child_index];
        let k: usize = child_index;
        while (k + 1 < old_len) {
            _.nodes[idx].children[k] = _.nodes[idx].children[k + 1];
            k += 1;
        }
        _.nodes[idx].children_len = old_len - 1;
        if (_.isValid(child)) {
            _.nodes[child as usize].parent = null;
            _.nodes[child as usize].parent_id = null;
        }
        _.markDirty(parent);
        return child;
    }

    // Removes the `child` of the parent `node`
    //
    // The child is not removed from the tree entirely, it is simply no longer attached to its previous parent.
    fn removeChild(*_, parent: NodeId, child: NodeId): NodeId!TaffyError {
        if (!_.isValid(parent)) {
            return error.InvalidNode;
        }
        const idx = parent as usize;
        const old_len = _.nodes[idx].children_len;
        let i: usize = 0;
        while (i < old_len) {
            if (_.nodes[idx].children[i] == child) {
                return _.removeChildAtIndex(parent, i);
            }
            i += 1;
        }
        return error.InvalidNode;
    }

    // Replaces the child at the given `child_index` from the `parent` node with the new `child` node
    //
    // The child is not removed from the tree entirely, it is simply no longer attached to its previous parent.
    fn replaceChildAtIndex(*_, parent: NodeId, child_index: usize, new_child: NodeId): NodeId!TaffyError {
        if (!_.isValid(parent) || !_.isValid(new_child)) {
            return error.InvalidNode;
        }
        const idx = parent as usize;
        const old_len = _.nodes[idx].children_len;
        if (child_index >= old_len) {
            return error.ChildIndexOutOfBounds;
        }
        const old_child = _.nodes[idx].children[child_index];
        _.nodes[idx].children[child_index] = new_child;
        if (_.isValid(old_child)) {
            _.nodes[old_child as usize].parent = null;
            _.nodes[old_child as usize].parent_id = null;
        }
        _.nodes[new_child as usize].parent = parent;
        _.nodes[new_child as usize].parent_id = parent;
        _.markDirty(parent);
        return old_child;
    }

    // Returns the `NodeId` of the parent node of the specified node (if it exists)
    //
    // - Return None if the specified node has no parent
    // - Panics if the specified node does not exist
    fn getParent(child: NodeId): NodeId? {
        if (!_.isValid(child)) {
            return null;
        }
        return _.nodes[child as usize].parent;
    }

    // Returns the out-of-flow (absolute/fixed) boxes whose containing block is `node`, as
    // recorded by the last layout. These boxes are laid out by `node` rather than by their
    // parent, and their [`Layout::location`] is relative to `node`.
    fn getHoistedChildren(node: NodeId): []const NodeId {
        if (!_.isValid(node)) {
            return [];
        }
        return _.nodes[node as usize].hoisted_children.items;
    }

    fn setHoistedChildren(*_, node: NodeId, hoisted: []const NodeId) {
        if (!_.isValid(node)) {
            return;
        }
        const idx = node as usize;
        _.nodes[idx].hoisted_children.clearRetainingCapacity();
        if (hoisted.len > 0) {
            _.nodes[idx].hoisted_children.appendSlice(_.allocator, hoisted) catch {};
        }
    }

    // Append to the list of out-of-flow boxes whose containing block is `node_id`.
    //
    // This is called by each containing block for the boxes it lays out, and by
    // [`compute_root_layout`](crate::compute_root_layout) to record boxes (e.g. `position: fixed`
    // boxes) which are positioned by the final root positioning pass, which runs after the root
    // node's own layout algorithm has already recorded its list. The recorded lists are consumed
    // by [`round_layout`](crate::round_layout) (out-of-flow boxes are rounded via their
    // containing block rather than via their parent), and are also useful for consumers
    // implementing paint/hit-testing traversals.
    fn addHoistedChildren(*_, node: NodeId, hoisted: []const NodeId) {
        if (!_.isValid(node)) {
            return;
        }
        if (hoisted.len > 0) {
            _.nodes[node as usize].hoisted_children.appendSlice(_.allocator, hoisted) catch {};
        }
    }

    // Clear the list of out-of-flow (absolute/fixed) boxes whose containing block is `node_id`.
    //
    // This is called (exactly once) for each node laid out with `RunMode::PerformLayout`, before
    // the boxes it lays out are recorded with [`add_hoisted_children`](Self::add_hoisted_children),
    // so that lists recorded by previous layout runs do not persist.
    fn clearHoistedChildren(*_, node: NodeId) {
        if (!_.isValid(node)) {
            return;
        }
        _.nodes[node as usize].hoisted_children.clearRetainingCapacity();
    }

    // The children of each node
    //
    // The indexes in the outer vector correspond to the position of the parent [`NodeData`]
    fn getChildren(id: NodeId): []const NodeId {
        if (!_.isValid(id)) {
            return [];
        }
        const idx = id as usize;
        return _.nodes[idx].children[0.._.nodes[idx].children_len];
    }

    // Gets the [`Style`] of the provided `node`
    fn getStyle(id: NodeId): Style {
        return _.nodes[id as usize].style;
    }

    // Return this node layout relative to its parent
    fn getLayout(id: NodeId): Layout {
        return _.nodes[id as usize].layout;
    }

    // Get the node's unrounded layout
    fn getUnroundedLayout(id: NodeId): Layout {
        return _.nodes[id as usize].unrounded_layout;
    }

    // Set the node's unrounded layout
    fn setUnroundedLayout(*_, id: NodeId, layout: Layout) {
        _.nodes[id as usize].unrounded_layout = layout;
        _.nodes[id as usize].layout = layout;
        _.nodes[id as usize].dirty = false;
    }

    // Get a reference to the node's final layout
    fn setFinalLayout(*_, id: NodeId, layout: Layout) {
        _.nodes[id as usize].layout = layout;
        _.nodes[id as usize].dirty = false;
    }

    fn setLayout(*_, id: NodeId, layout: Layout) {
        _.nodes[id as usize].unrounded_layout = layout;
        _.nodes[id as usize].layout = layout;
        _.nodes[id as usize].dirty = false;
    }

    fn setLocation(*_, id: NodeId, x: f32, y: f32) {
        _.nodes[id as usize].layout.location.x = x;
        _.nodes[id as usize].layout.location.y = y;
        _.nodes[id as usize].unrounded_layout.location.x = x;
        _.nodes[id as usize].unrounded_layout.location.y = y;
    }
}

pub type ComputeChildFn = fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput;

// Compute scrollbar gutter size (transposed: vertical scroll reserves horizontal width, horizontal scroll reserves vertical height).
pub fn resolveScrollbarGutter(style: Style): Size<f32> {
    const sb_w: f32 = if (style.overflow.y == .Scroll) f32Max(0.0, style.scrollbar_width) else 0.0;
    const sb_h: f32 = if (style.overflow.x == .Scroll) f32Max(0.0, style.scrollbar_width) else 0.0;
    return Size<f32>{ width: sb_w, height: sb_h };
}

pub fn resolveDimBorderBox(dim: Dimension, parent_size: f32?, pb_sum: f32, box_sizing: BoxSizing): f32? {
    if (v := dim.resolve(parent_size)) {
        if (box_sizing == .ContentBox) {
            return v + pb_sum;
        }
        return v;
    }
    return null;
}

/// Apply CSS aspect_ratio (width / height) to an optional Size, respecting BoxSizing.
/// In ContentBox mode, ratio applies to content dimensions before adding padding+border.
/// In BorderBox mode, ratio applies directly to border-box dimensions.
pub fn applyAspectRatioToSize(
    size: Size<f32?>,
    aspect_ratio: f32?,
    pb_w: f32,
    pb_h: f32,
    box_sizing: BoxSizing
): Size<f32?> {
    if (ar := aspect_ratio) {
        if (ar <= 0.0) {
            return size;
        }
        if (w := size.width) {
            if (size.height == null) {
                if (box_sizing == .ContentBox) {
                    const cw = f32Max(0.0, w - pb_w);
                    return Size<f32?>{ width: w, height: (cw / ar) + pb_h };
                }
                return Size<f32?>{ width: w, height: w / ar };
            }
        } else if (h := size.height) {
            if (box_sizing == .ContentBox) {
                const ch = f32Max(0.0, h - pb_h);
                return Size<f32?>{ width: (ch * ar) + pb_w, height: h };
            }
            return Size<f32?>{ width: h * ar, height: h };
        }
    }
    return size;
}

pub fn resolveNodeExplicitSize(
    style: Style,
    parent_w: f32?,
    parent_h: f32?,
    pb_w: f32,
    pb_h: f32
): Size<f32?> {
    const raw = Size<f32?>{
        width: resolveDimBorderBox(style.size.width, parent_w, pb_w, style.box_sizing),
        height: resolveDimBorderBox(style.size.height, parent_h, pb_h, style.box_sizing),
    };
    return applyAspectRatioToSize(raw, style.aspect_ratio, pb_w, pb_h, style.box_sizing);
}

pub fn resolveNodeMinSize(
    style: Style,
    parent_w: f32?,
    parent_h: f32?,
    pb_w: f32,
    pb_h: f32
): Size<f32?> {
    const raw = Size<f32?>{
        width: resolveDimBorderBox(style.min_size.width, parent_w, pb_w, style.box_sizing),
        height: resolveDimBorderBox(style.min_size.height, parent_h, pb_h, style.box_sizing),
    };
    return applyAspectRatioToSize(raw, style.aspect_ratio, pb_w, pb_h, style.box_sizing);
}

pub fn resolveNodeMaxSize(
    style: Style,
    parent_w: f32?,
    parent_h: f32?,
    pb_w: f32,
    pb_h: f32
): Size<f32?> {
    return Size<f32?>{
        width: resolveDimBorderBox(style.max_size.width, parent_w, pb_w, style.box_sizing),
        height: resolveDimBorderBox(style.max_size.height, parent_h, pb_h, style.box_sizing),
    };
}

// Recursively set a node and all of its descendants to zero-sized hidden layout.
pub fn markHiddenSubtree(store: *TaffyStore, node_id: NodeId) {
    store.setLayout(node_id, Layout.zero());
    const child_count = store.nodes[node_id as usize].children_len;
    let i: usize = 0;
    while (i < child_count) {
        const cid = store.nodes[node_id as usize].children[i];
        markHiddenSubtree(store, cid);
        i += 1;
    }
}

// Compute the size of a leaf node (node with no children)
//
// A definite `inputs.available_space` is treated as the space available to the node's border box:
// the caller is expected to have already subtracted the node's margins from it.
pub fn computeLeafLayout(store: *TaffyStore, node_id: NodeId, input: LayoutInput): LayoutOutput {
    const style = store.getStyle(node_id);
    // Note: both horizontal and vertical percentage padding/borders are resolved against the container's inline size (i.e. width).
    // This is not a bug, but is how CSS is specified (see: https://developer.mozilla.org/en-US/docs/Web/CSS/padding#values)
    const padding = resolveRectLp(style.padding, input.parent_width);
    const border = resolveRectLp(style.border, input.parent_width);
    const margin = resolveRectLpa(style.margin, input.parent_width);
    const pb_w = rectHorizontalSum(padding) + rectHorizontalSum(border);
    const pb_h = rectVerticalSum(padding) + rectVerticalSum(border);
    // Scrollbar gutters are reserved when the `overflow` property is set to `Overflow::Scroll`.
    // However, the axis are switched (transposed) because a node that scrolls vertically needs
    // *horizontal* space to be reserved for a scrollbar
    const scrollbar = resolveScrollbarGutter(style);
    const inset_w = pb_w + scrollbar.width;
    const inset_h = pb_h + scrollbar.height;

    let min_s = Size<f32?>{ width: null, height: null };
    let max_s = Size<f32?>{ width: null, height: null };
    let exp_s = Size<f32?>{ width: null, height: null };
    let aspect_ratio: f32? = null;

    // Resolve node's preferred/min/max sizes (width/heights) against the available space (percentages resolve to pixel values)
    // For ContentSize mode, we pretend that the node has no size styles as these should be ignored.
    if (input.sizing_mode == .InherentSize) {
        aspect_ratio = style.aspect_ratio;
        min_s = resolveNodeMinSize(style, input.parent_width, input.parent_height, pb_w, pb_h);
        max_s = resolveNodeMaxSize(style, input.parent_width, input.parent_height, pb_w, pb_h);
        exp_s = resolveNodeExplicitSize(style, input.parent_width, input.parent_height, pb_w, pb_h);
    }

    // Merge known_dimensions with explicit style size, then apply aspect_ratio if one axis is known
    let node_w: f32? = input.known_width orelse exp_s.width;
    let node_h: f32? = input.known_height orelse exp_s.height;
    const ar_merged = applyAspectRatioToSize(
        Size<f32?>{ width: node_w, height: node_h },
        aspect_ratio,
        pb_w,
        pb_h,
        style.box_sizing
    );
    node_w = ar_merged.width;
    node_h = ar_merged.height;

    let measured = Size<f32>{ width: 0.0, height: 0.0 };
    let leaf_fb_x: f32? = null;
    let leaf_fb_y: f32? = null;
    let leaf_lb_x: f32? = null;
    let leaf_lb_y: f32? = null;
    if (store.active_measure_baselines_fn != null || store.active_measure_fn != null) {
        // Compute content-box available space for measure callback
        let m_avail_w = input.avail_width;
        if (nw := node_w) {
            const cw = f32Max(0.0, f32Clamp(nw, min_s.width, max_s.width) - inset_w);
            m_avail_w = AvailableSpace.definite(cw);
        } else if (aw := input.avail_width.intoOption()) {
            const cw = f32Max(0.0, f32Clamp(aw, min_s.width, max_s.width) - inset_w);
            m_avail_w = AvailableSpace.definite(cw);
        }

        let m_avail_h = input.avail_height;
        if (nh := node_h) {
            const ch = f32Max(0.0, f32Clamp(nh, min_s.height, max_s.height) - inset_h);
            m_avail_h = AvailableSpace.definite(ch);
        } else if (ah := input.avail_height.intoOption()) {
            const ch = f32Max(0.0, f32Clamp(ah, min_s.height, max_s.height) - inset_h);
            m_avail_h = AvailableSpace.definite(ch);
        }

        const m_known_w: f32? = if (nw := node_w) f32Max(0.0, nw - inset_w) else null;
        const m_known_h: f32? = if (nh := node_h) f32Max(0.0, nh - inset_h) else null;
        const ctx: MeasureContext? = store.nodes[node_id as usize].node_context orelse store.active_measure_ctx;
        // Measure node
        if (mbfn := store.active_measure_baselines_fn) {
            const mout = mbfn(m_known_w, m_known_h, m_avail_w, m_avail_h, node_id, ctx);
            measured = mout.size;
            if (!style.contain.suppressesBaseline() && !style.is_replaced) {
                const x_origin = border.left + padding.left + (if (style.direction == .Rtl) scrollbar.width else 0.0);
                const y_origin = border.top + padding.top;
                if (bx := mout.first_baseline_x) {
                    leaf_fb_x = x_origin + bx;
                }
                if (lbx := mout.last_baseline_x) {
                    leaf_lb_x = x_origin + lbx;
                } else {
                    leaf_lb_x = leaf_fb_x;
                }
                if (by := mout.first_baseline_y) {
                    leaf_fb_y = y_origin + by;
                }
                if (lby := mout.last_baseline_y) {
                    leaf_lb_y = y_origin + lby;
                } else {
                    leaf_lb_y = leaf_fb_y;
                }
            }
        } else if (mfn := store.active_measure_fn) {
            measured = mfn(m_known_w, m_known_h, m_avail_w, m_avail_h, node_id, ctx);
        }
    }

    let w: f32 = node_w orelse (measured.width + inset_w);
    w = f32Max(inset_w, f32Clamp(w, min_s.width, max_s.width));

    let h: f32 = node_h orelse (measured.height + inset_h);
    if (node_h == null) {
        if (ar := aspect_ratio) {
            if (ar > 0.0) {
                const ar_h = if (style.box_sizing == .ContentBox) (f32Max(0.0, w - pb_w) / ar + pb_h) else (w / ar);
                h = f32Max(h, ar_h);
            }
        }
    }
    h = f32Max(inset_h, f32Clamp(h, min_s.height, max_s.height));

    const prevents_collapse_through = style.display != .Block
        || style.overflow.x.establishesBfc()
        || style.overflow.y.establishesBfc()
        || style.position == .Absolute
        || padding.top > 0.0
        || padding.bottom > 0.0
        || border.top > 0.0
        || border.bottom > 0.0
        || h > 0.0
        || measured.height > 0.0;

    if (input.run_mode == .PerformLayout) {
        let lay = Layout.zero();
        lay.size = Size<f32>{ width: w, height: h };
        // A scroll container's own padding at the end of the content is part of its scrollable
        // overflow region, so it is included in the overflow rect.
        lay.content_size = Size<f32>{ width: f32Max(w, measured.width + inset_w), height: f32Max(h, measured.height + inset_h) };
        lay.scrollbar_size = scrollbar;
        lay.padding = padding;
        lay.border = border;
        lay.margin = margin;
        store.setLayout(node_id, lay);
    }

    return LayoutOutput{
        size: Size<f32>{ width: w, height: h },
        content_size: Size<f32>{ width: f32Max(w, measured.width + inset_w), height: f32Max(h, measured.height + inset_h) },
        first_baseline_x: leaf_fb_x,
        first_baseline_y: leaf_fb_y,
        last_baseline_x: leaf_lb_x,
        last_baseline_y: leaf_lb_y,
        margins_can_collapse_through: !prevents_collapse_through,
    };
}

pub fn layoutAbsoluteChildren(
    store: *TaffyStore,
    parent_id: NodeId,
    container_size: Size<f32>,
    border: Rect<f32>,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
) {
    const pstyle = store.getStyle(parent_id);
    const psb = resolveScrollbarGutter(pstyle);
    const pad_box_w = f32Max(0.0, container_size.width - border.left - border.right - psb.width);
    const pad_box_h = f32Max(0.0, container_size.height - border.top - border.bottom - psb.height);
    const child_count = store.nodes[parent_id as usize].children_len;
    let i: usize = 0;
    while (i < child_count) {
        const cid = store.nodes[parent_id as usize].children[i];
        const cstyle = store.getStyle(cid);
        if (cstyle.display == .None) {
            markHiddenSubtree(store, cid);
            i += 1;
            continue;
        }
        if (cstyle.position != .Absolute) {
            i += 1;
            continue;
        }

        const cpad = resolveRectLp(cstyle.padding, pad_box_w);
        const cborder = resolveRectLp(cstyle.border, pad_box_w);
        const cmargin = resolveRectLpa(cstyle.margin, pad_box_w);
        const cpb_w = rectHorizontalSum(cpad) + rectHorizontalSum(cborder);
        const cpb_h = rectVerticalSum(cpad) + rectVerticalSum(cborder);

        const cmin = resolveNodeMinSize(cstyle, pad_box_w, pad_box_h, cpb_w, cpb_h);
        const cmax = resolveNodeMaxSize(cstyle, pad_box_w, pad_box_h, cpb_w, cpb_h);

        const ins_left = cstyle.inset.left.resolve(pad_box_w);
        const ins_right = cstyle.inset.right.resolve(pad_box_w);
        const ins_top = cstyle.inset.top.resolve(pad_box_h);
        const ins_bottom = cstyle.inset.bottom.resolve(pad_box_h);

        let known_w = resolveDimBorderBox(cstyle.size.width, pad_box_w, cpb_w, cstyle.box_sizing);
        if (kw := known_w) {
            known_w = f32Max(cpb_w, f32Clamp(kw, cmin.width, cmax.width));
        } else if (il := ins_left) {
            if (ir := ins_right) {
                const stretched = f32Max(0.0, pad_box_w - il - ir - cmargin.left - cmargin.right);
                known_w = f32Max(cpb_w, f32Clamp(stretched, cmin.width, cmax.width));
            }
        }

        let known_h = resolveDimBorderBox(cstyle.size.height, pad_box_h, cpb_h, cstyle.box_sizing);
        if (kh := known_h) {
            known_h = f32Max(cpb_h, f32Clamp(kh, cmin.height, cmax.height));
        } else if (it := ins_top) {
            if (ib := ins_bottom) {
                const stretched = f32Max(0.0, pad_box_h - it - ib - cmargin.top - cmargin.bottom);
                known_h = f32Max(cpb_h, f32Clamp(stretched, cmin.height, cmax.height));
            }
        }

        // Apply aspect_ratio when one axis is known/stretched
        const ar_sz = applyAspectRatioToSize(
            Size<f32?>{ width: known_w, height: known_h },
            cstyle.aspect_ratio,
            cpb_w,
            cpb_h,
            cstyle.box_sizing
        );
        known_w = ar_sz.width;
        known_h = ar_sz.height;

        const cinput = LayoutInput{
            run_mode: .PerformLayout,
            known_width: known_w,
            known_height: known_h,
            parent_width: pad_box_w,
            parent_height: pad_box_h,
            avail_width: AvailableSpace.definite(pad_box_w),
            avail_height: AvailableSpace.definite(pad_box_h),
        };
        const out = compute_child(store, cid, cinput);

        // Horizontal inset + auto-margin centering
        const m_left_auto = cstyle.margin.left.isAuto();
        const m_right_auto = cstyle.margin.right.isAuto();
        let x: f32 = border.left + cmargin.left;
        if (il := ins_left) {
            if (ir := ins_right) {
                const free_x = pad_box_w - il - ir - out.size.width - cmargin.left - cmargin.right;
                if (m_left_auto && m_right_auto) {
                    x = border.left + il + free_x * 0.5;
                } else if (m_left_auto) {
                    x = border.left + il + free_x;
                } else {
                    x = border.left + il + cmargin.left;
                }
            } else {
                x = border.left + il + cmargin.left;
            }
        } else if (ir := ins_right) {
            x = border.left + pad_box_w - ir - cmargin.right - out.size.width;
        }

        // Vertical inset + auto-margin centering
        const m_top_auto = cstyle.margin.top.isAuto();
        const m_bottom_auto = cstyle.margin.bottom.isAuto();
        let y: f32 = border.top + cmargin.top;
        if (it := ins_top) {
            if (ib := ins_bottom) {
                const free_y = pad_box_h - it - ib - out.size.height - cmargin.top - cmargin.bottom;
                if (m_top_auto && m_bottom_auto) {
                    y = border.top + it + free_y * 0.5;
                } else if (m_top_auto) {
                    y = border.top + it + free_y;
                } else {
                    y = border.top + it + cmargin.top;
                }
            } else {
                y = border.top + it + cmargin.top;
            }
        } else if (ib := ins_bottom) {
            y = border.top + pad_box_h - ib - cmargin.bottom - out.size.height;
        }

        store.setLocation(cid, x, y);
        i += 1;
    }
}
