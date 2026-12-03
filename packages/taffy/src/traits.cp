// Source: 1:1 port from vendor/taffy/src/tree/traits.rs
// Core low-level Taffy Trait abstractions enabling zero-copy custom tree layout
// (TraversePartialTree, TraverseTree, LayoutPartialTree, LayoutContainingBlock,
// CacheTree, RoundTree, PrintTree, LayoutFlexboxContainer, LayoutGridContainer,
// LayoutBlockContainer, LayoutPartialTreeExt helpers, roundLayoutTree & printLayoutTree).

import { Point, Size, Line, AvailableSpace, Layout } from "./geometry.cp";
import { Style, Display } from "./style.cp";
import {
    NodeId,
    RunMode,
    SizingMode,
    LayoutInput,
    LayoutOutput,
    TaffyStore,
} from "./store.cp";
import { BlockContext } from "./block.cp";
import { DetailedGridInfo } from "./grid.cp";

pub enum AbsoluteAxis: u8 {
    Horizontal = 0,
    Vertical = 1,
}

pub enum RequestedAxis: u8 {
    Horizontal = 0,
    Vertical = 1,
    Both = 2,

    pub static fn fromAbsolute(axis: AbsoluteAxis): RequestedAxis {
        return switch (axis) {
            .Horizontal => .Horizontal,
            .Vertical => .Vertical,
        };
    }
}

pub enum DetailedLayoutInfoKind: u8 {
    None = 0,
    Grid = 1,
}

/// Optional detailed layout info stored per container (e.g. resolved CSS Grid tracks & areas).
pub struct DetailedLayoutInfo {
    kind: DetailedLayoutInfoKind = .None,
    grid_info: DetailedGridInfo? = null,

    pub static fn none(): DetailedLayoutInfo {
        return DetailedLayoutInfo{ kind: .None, grid_info: null };
    }

    pub static fn grid(info: DetailedGridInfo): DetailedLayoutInfo {
        return DetailedLayoutInfo{ kind: .Grid, grid_info: info };
    }

    pub fn isGrid(): bool {
        return _.kind == .Grid && _.grid_info != null;
    }
}

// ============================================================================
// 1. Tree Traversal Traits (TraversePartialTree & TraverseTree)
// ============================================================================

/// Taffy's abstraction for downward tree traversal of a container's immediate children.
pub trait TraversePartialTree {
    /// Get the slice of child NodeIds for the given parent node.
    fn childIds(parent_node_id: NodeId): []const NodeId;

    /// Get the number of children for the given parent node.
    fn childCount(parent_node_id: NodeId): usize;

    /// Get a specific child of a node by zero-based index.
    fn getChildId(parent_node_id: NodeId, child_index: usize): NodeId;
}

/// Marker trait extending TraversePartialTree with the guarantee that full
/// recursive downward traversal is valid (required by RoundTree & PrintTree).
pub trait TraverseTree {
    fn childIds(parent_node_id: NodeId): []const NodeId;
    fn childCount(parent_node_id: NodeId): usize;
    fn getChildId(parent_node_id: NodeId, child_index: usize): NodeId;
}

// ============================================================================
// 2. Core Layout Traits (LayoutPartialTree, LayoutContainingBlock, CacheTree)
// ============================================================================

/// Any type implementing LayoutPartialTree can be laid out using Taffy's algorithms
/// (Block, Flexbox, Grid, Table, Leaf) without duplicating the user's DOM/UI tree.
pub trait LayoutPartialTree {
    /// Get the core container style for the node being laid out.
    fn getCoreContainerStyle(node_id: NodeId): Style;

    /// Resolve a CSS `calc()` value against a percentage basis (default returns 0.0).
    fn resolveCalcValue(val: usize, basis: f32): f32 {
        * = val;
        * = basis;
        return 0.0;
    }

    /// Store the node's unrounded float layout.
    fn setUnroundedLayout(*_, node_id: NodeId, layout: Layout);

    /// Compute the specified child node's size or full layout given constraints.
    fn computeChildLayout(*_, node_id: NodeId, inputs: LayoutInput): LayoutOutput;
}

/// Extends LayoutPartialTree with operations needed by the out-of-flow positioning pass
/// (`position: absolute` / `position: fixed`) for a containing block.
pub trait LayoutContainingBlock {
    /// Get the style of an out-of-flow box being positioned by its containing block.
    fn getOofItemStyle(node_id: NodeId): Style;

    /// Clear the list of out-of-flow boxes whose containing block is `node_id`.
    fn clearHoistedChildren(*_, node_id: NodeId);

    /// Append out-of-flow boxes whose containing block is `node_id`.
    fn addHoistedChildren(*_, node_id: NodeId, hoisted: []const NodeId);

    /// Read back detailed layout info most recently recorded for `node_id`.
    fn getDetailedLayoutInfo(node_id: NodeId): DetailedLayoutInfo {
        * = node_id;
        return DetailedLayoutInfo.none();
    }
}

/// Per-node layout cache contract compatible with Taffy's 9-slot Cache.
pub trait CacheTree {
    fn cacheGet(node_id: NodeId, input: LayoutInput): LayoutOutput?;
    fn cacheStore(*_, node_id: NodeId, input: LayoutInput, layout_output: LayoutOutput);
    fn cacheClear(*_, node_id: NodeId);
}

// ============================================================================
// 3. Post-Layout Traits (RoundTree & PrintTree)
// ============================================================================

/// Trait used by `roundLayoutTree` to snap float layouts to the integer pixel grid.
pub trait RoundTree {
    fn getUnroundedLayout(node_id: NodeId): Layout;
    fn setFinalLayout(*_, node_id: NodeId, layout: Layout);
    fn isOutOfFlow(node_id: NodeId): bool;
    fn hoistedChildCount(node_id: NodeId): usize;
    fn getHoistedChildId(node_id: NodeId, index: usize): NodeId;
}

/// Trait used by `printLayoutTree` to render a human-readable layout debug tree.
pub trait PrintTree {
    fn getDebugLabel(node_id: NodeId): []const u8;
    fn getFinalLayout(node_id: NodeId): Layout;
}

// ============================================================================
// 4. Algorithm-Specific Container Traits (Flexbox, Grid, Block)
// ============================================================================

/// Extends LayoutPartialTree with getters for Flexbox layout styles.
pub trait LayoutFlexboxContainer {
    fn getFlexboxContainerStyle(node_id: NodeId): Style;
    fn getFlexboxChildStyle(child_node_id: NodeId): Style;
}

/// Extends LayoutPartialTree with getters for CSS Grid layout styles & detailed grid info.
pub trait LayoutGridContainer {
    fn getGridContainerStyle(node_id: NodeId): Style;
    fn getGridChildStyle(child_node_id: NodeId): Style;

    fn setDetailedGridInfo(*_, node_id: NodeId, detailed_grid_info: DetailedGridInfo) {
        * = node_id;
        * = detailed_grid_info;
    }
}

/// Extends LayoutPartialTree with getters for CSS Block layout styles & BFC context propagation.
pub trait LayoutBlockContainer {
    fn getBlockContainerStyle(node_id: NodeId): Style;
    fn getBlockChildStyle(child_node_id: NodeId): Style;
    fn computeBlockChildLayout(
        *_,
        node_id: NodeId,
        inputs: LayoutInput,
        block_ctx: (*BlockContext)?
    ): LayoutOutput;
}

// ============================================================================
// 5. LayoutPartialTreeExt Helpers (1:1 port of traits.rs:393-493)
// ============================================================================

pub fn measureChildSize(
    comptime Tree: type,
    tree: *Tree,
    node_id: NodeId,
    known_width: f32?,
    known_height: f32?,
    parent_width: f32?,
    parent_height: f32?,
    avail_width: AvailableSpace,
    avail_height: AvailableSpace,
    sizing_mode: SizingMode,
    axis: AbsoluteAxis
): f32 {
    const out = tree.computeChildLayout(node_id, LayoutInput{
        run_mode: .ComputeSize,
        sizing_mode: sizing_mode,
        known_width: known_width,
        known_height: known_height,
        parent_width: parent_width,
        parent_height: parent_height,
        avail_width: avail_width,
        avail_height: avail_height,
    });
    return switch (axis) {
        .Horizontal => out.size.width,
        .Vertical => out.size.height,
    };
}

pub fn measureChildSizeBoth(
    comptime Tree: type,
    tree: *Tree,
    node_id: NodeId,
    known_width: f32?,
    known_height: f32?,
    parent_width: f32?,
    parent_height: f32?,
    avail_width: AvailableSpace,
    avail_height: AvailableSpace,
    sizing_mode: SizingMode
): Size<f32> {
    const out = tree.computeChildLayout(node_id, LayoutInput{
        run_mode: .ComputeSize,
        sizing_mode: sizing_mode,
        known_width: known_width,
        known_height: known_height,
        parent_width: parent_width,
        parent_height: parent_height,
        avail_width: avail_width,
        avail_height: avail_height,
    });
    return out.size;
}

pub fn performChildLayout(
    comptime Tree: type,
    tree: *Tree,
    node_id: NodeId,
    known_width: f32?,
    known_height: f32?,
    parent_width: f32?,
    parent_height: f32?,
    avail_width: AvailableSpace,
    avail_height: AvailableSpace,
    sizing_mode: SizingMode
): LayoutOutput {
    return tree.computeChildLayout(node_id, LayoutInput{
        run_mode: .PerformLayout,
        sizing_mode: sizing_mode,
        known_width: known_width,
        known_height: known_height,
        parent_width: parent_width,
        parent_height: parent_height,
        avail_width: avail_width,
        avail_height: avail_height,
    });
}

// ============================================================================
// 6. Generic Pixel-Grid Rounding (`roundLayoutTree`) & Debug Printing
// ============================================================================

fn roundCoord(v: f32): f32 {
    return @round(v);
}

fn roundLayoutRecursive(
    comptime Tree: type,
    tree: *Tree,
    node_id: NodeId,
    cumulative_x: f32,
    cumulative_y: f32
) {
    const unrounded = tree.getUnroundedLayout(node_id);
    const abs_x = cumulative_x + unrounded.location.x;
    const abs_y = cumulative_y + unrounded.location.y;

    let rounded = unrounded;
    rounded.location.x = roundCoord(unrounded.location.x);
    rounded.location.y = roundCoord(unrounded.location.y);
    rounded.size.width = roundCoord(abs_x + unrounded.size.width) - roundCoord(abs_x);
    rounded.size.height = roundCoord(abs_y + unrounded.size.height) - roundCoord(abs_y);
    rounded.padding.left = roundCoord(unrounded.padding.left);
    rounded.padding.right = roundCoord(unrounded.padding.right);
    rounded.padding.top = roundCoord(unrounded.padding.top);
    rounded.padding.bottom = roundCoord(unrounded.padding.bottom);
    rounded.border.left = roundCoord(unrounded.border.left);
    rounded.border.right = roundCoord(unrounded.border.right);
    rounded.border.top = roundCoord(unrounded.border.top);
    rounded.border.bottom = roundCoord(unrounded.border.bottom);
    tree.setFinalLayout(node_id, rounded);

    const child_count = tree.childCount(node_id);
    let i: usize = 0;
    while (i < child_count) : (i += 1) {
        const cid = tree.getChildId(node_id, i);
        if (!tree.isOutOfFlow(cid)) {
            roundLayoutRecursive(Tree, tree, cid, abs_x, abs_y);
        }
    }

    const hoisted_count = tree.hoistedChildCount(node_id);
    let h: usize = 0;
    while (h < hoisted_count) : (h += 1) {
        const hid = tree.getHoistedChildId(node_id, h);
        roundLayoutRecursive(Tree, tree, hid, abs_x, abs_y);
    }
}

/// Round float-valued layouts across any tree implementing TraverseTree + RoundTree.
pub fn roundLayoutTree(comptime Tree: type, tree: *Tree, root_node_id: NodeId) {
    roundLayoutRecursive(Tree, tree, root_node_id, 0.0, 0.0);
}

fn formatNodeLine(
    comptime Tree: type,
    tree: *const Tree,
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    node_id: NodeId,
    depth: usize
): void! {
    let d: usize = 0;
    while (d < depth) : (d += 1) {
        out.appendSlice(alloc, "  ")?;
    }
    const label = tree.getDebugLabel(node_id);
    const lay = tree.getFinalLayout(node_id);
    let buf: [160]u8 = undefined;
    const line = std.fmt.bufPrint(&buf, "{s} [x:{d:.1} y:{d:.1} w:{d:.1} h:{d:.1}]\n", .{
        label,
        lay.location.x,
        lay.location.y,
        lay.size.width,
        lay.size.height,
    }) catch "";
    out.appendSlice(alloc, line)?;
    const cnt = tree.childCount(node_id);
    let i: usize = 0;
    while (i < cnt) : (i += 1) {
        const cid = tree.getChildId(node_id, i);
        formatNodeLine(Tree, tree, alloc, out, cid, depth + 1)?;
    }
}

/// Format a human-readable layout tree string for any tree implementing TraverseTree + PrintTree.
pub fn formatLayoutTree(comptime Tree: type, tree: *const Tree, alloc: std.mem.Allocator, root_node_id: NodeId): []u8! {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    formatNodeLine(Tree, tree, alloc, *out, root_node_id, 0)?;
    return out.toOwnedSlice(alloc);
}
