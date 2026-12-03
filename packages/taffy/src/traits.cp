// Source: 1:1 port from vendor/taffy/src/tree/traits.rs
// Core low-level Taffy Trait abstractions enabling zero-copy custom tree layout
// (TraversePartialTree, TraverseTree, LayoutPartialTree, LayoutContainingBlock,
// CacheTree, RoundTree, PrintTree, LayoutFlexboxContainer, LayoutGridContainer,
// LayoutBlockContainer, LayoutPartialTreeExt helpers, roundLayoutTree & printLayoutTree).
//
// The abstractions that make up the core of Taffy's low-level API
//
// ## Examples
//
// The following examples demonstrate end-to-end implementation of Taffy's traits and usage of the low-level compute APIs:
//
//   - [custom_tree_vec](https://github.com/DioxusLabs/taffy/blob/main/examples/custom_tree_vec.rs) which implements a custom Taffy tree using a `Vec` as an arena with NodeId's being index's into the Vec.
//   - [custom_tree_owned_partial](https://github.com/DioxusLabs/taffy/blob/main/examples/custom_tree_owned_partial.rs) which implements a custom Taffy tree using directly owned children with NodeId's being index's into vec on parent node.
//   - [custom_tree_owned_unsafe](https://github.com/DioxusLabs/taffy/blob/main/examples/custom_tree_owned_unsafe.rs) which implements a custom Taffy tree using directly owned children with NodeId's being pointers.
//
// ## Overview
//
// ### Trait dependency tree
//
// The tree below illustrates which traits depend on which other traits.
//
// ```text
// TraversePartialTree     - Access a node's children
// ├──  LayoutPartialTree  - Run layout algorithms on a node and it's direct children
// └──  TraverseTree       - Recursively access a node's descendants
//     ├──  RoundTree      - Round a float-valued`  layout to integer pixels
//     └──  PrintTree      - Print a debug representation of a node tree
// ```
//
// ### A table of traits
//
// | Trait                 | Requires                | Enables                                                                                                                                                                                                                                                                                                                                                                                                                   |
// | ---                   | ---                     | ---                                                                                                                                                                                                                                                                                                                                                                                                                       |
// | [`LayoutPartialTree`] | [`TraversePartialTree`] | [`compute_flexbox_layout`](crate::compute_flexbox_layout)<br />[`compute_grid_layout`](crate::compute_grid_layout)<br />[`compute_block_layout`](crate::compute_block_layout)<br />[`compute_root_layout`](crate::compute_root_layout)<br />[`compute_leaf_layout`](crate::compute_leaf_layout)<br />[`compute_hidden_layout`](crate::compute_hidden_layout)<br />[`compute_cached_layout`](crate::compute_cached_layout) |
// | [`RoundTree`]         | [`TraverseTree`]        | [`round_layout`](crate::round_layout)                                                                                                                                                                                                                                                                                                                                                                                     |
// | [`PrintTree`]         | [`TraverseTree`]        | [`print_tree`](crate::print_tree)                                                                                                                                                                                                                                                                                                                                                                                         |
//
// ## All of the traits on one page
//
// ### TraversePartialTree and TraverseTree
// These traits are Taffy's abstraction for downward tree traversal:
//  - [`TraversePartialTree`] allows access to a single container node, and it's immediate children. This is the only "traverse" trait that is required
//    for use of Taffy's core layout algorithms (flexbox, grid, etc).
//  - [`TraverseTree`] is a marker trait which uses the same API signature as `TraversePartialTree`, but extends it with a guarantee that the child/children methods can be used to recurse
//    infinitely down the tree. It is required by the `RoundTree` and
//    the `PrintTree` traits.
// ```rust
// # use taffy::*;
// pub trait TraversePartialTree {
//     /// Type representing an iterator of the children of a node
//     type ChildIter<'a>: Iterator<Item = NodeId>
//     where
//         Self: 'a;
//
//     /// Get the list of children IDs for the given node
//     fn child_ids(&self, parent_node_id: NodeId) -> Self::ChildIter<'_>;
//
//     /// Get the number of children for the given node
//     fn child_count(&self, parent_node_id: NodeId) -> usize;
//
//     /// Get a specific child of a node, where the index represents the nth child
//     fn get_child_id(&self, parent_node_id: NodeId, child_index: usize) -> NodeId;
// }
//
// pub trait TraverseTree: TraversePartialTree {}
// ```
//
// You must implement [`TraversePartialTree`] to access any of Taffy's low-level API. If your tree implementation allows you to implement [`TraverseTree`] with
// the correct semantics (full recursive traversal is available) then you should.
//
// ### LayoutPartialTree
//
// **Requires:** `TraversePartialTree`<br />
// **Enables:** Flexbox, Grid, Block and Leaf layout algorithms from the [`crate::compute`] module
//
// Any type that implements [`LayoutPartialTree`] can be laid out using [Taffy's algorithms](crate::compute)
//
// Note that this trait extends [`TraversePartialTree`] (not [`TraverseTree`]). Taffy's algorithm implementations have been designed such that they can be used for a laying out a single
// node that only has access to it's immediate children.
//
// ```rust
// # use taffy::*;
// pub trait LayoutPartialTree: TraversePartialTree {
//     /// Get a reference to the [`Style`] for this node.
//     fn get_style(&self, node_id: NodeId) -> &Style;
//
//     /// Set the node's unrounded layout
//     fn set_unrounded_layout(&mut self, node_id: NodeId, layout: &Layout);
//
//     /// Get a mutable reference to the [`Cache`] for this node.
//     fn get_cache_mut(&mut self, node_id: NodeId) -> &mut Cache;
//
//     /// Compute the specified node's size or full layout given the specified constraints
//     fn compute_child_layout(&mut self, node_id: NodeId, inputs: LayoutInput) -> LayoutOutput;
// }
// ```
//
// ### RoundTree
//
// **Requires:** `TraverseTree`
//
// Trait used by the `round_layout` method which takes a tree of unrounded float-valued layouts and performs
// rounding to snap the values to the pixel grid.
//
// As indicated by it's dependence on `TraverseTree`, it required full recursive access to the tree.
//
// ```rust
// # use taffy::*;
// pub trait RoundTree: TraverseTree {
//     /// Get the node's unrounded layout
//     fn get_unrounded_layout(&self, node_id: NodeId) -> Layout;
//     /// Get a reference to the node's final layout
//     fn set_final_layout(&mut self, node_id: NodeId, layout: &Layout);
// }
// ```
//
// ### PrintTree
//
// **Requires:** `TraverseTree`
//
// ```rust
// /// Trait used by the `print_tree` method which prints a debug representation
// ///
// /// As indicated by it's dependence on `TraverseTree`, it required full recursive access to the tree.
// # use taffy::*;
// pub trait PrintTree: TraverseTree {
//     /// Get a debug label for the node (typically the type of node: flexbox, grid, text, image, etc)
//     fn get_debug_label(&self, node_id: NodeId) -> &'static str;
//     /// Get a reference to the node's final layout
//     fn get_final_layout(&self, node_id: NodeId) -> Layout;
// }
// ```
//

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

// The simple absolute horizontal and vertical axis
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AbsoluteAxis: u8 {
    // The horizontal axis
    Horizontal = 0,
    // The vertical axis
    Vertical = 1,
}

// An axis that layout algorithms can be requested to compute a size for
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum RequestedAxis: u8 {
    // The horizontal axis
    Horizontal = 0,
    // The vertical axis
    Vertical = 1,
    // Both axes
    Both = 2,

    pub static fn fromAbsolute(axis: AbsoluteAxis): RequestedAxis {
        return switch (axis) {
            .Horizontal => .Horizontal,
            .Vertical => .Vertical,
        };
    }
}

// The additional information from layout algorithm
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DetailedLayoutInfoKind: u8 {
    // For node that hasn't had any detailed information yet
    None = 0,
    // Enum variant for [`DetailedGridInfo`](crate::compute::grid::DetailedGridInfo)
    Grid = 1,
}

/// Optional detailed layout info stored per container (e.g. resolved CSS Grid tracks & areas).
pub struct DetailedLayoutInfo {
    kind: DetailedLayoutInfoKind = .None,
    grid_info: DetailedGridInfo? = null,

    // For node that hasn't had any detailed information yet
    pub static fn none(): DetailedLayoutInfo {
        return DetailedLayoutInfo{ kind: .None, grid_info: null };
    }

    // Enum variant for [`DetailedGridInfo`](crate::compute::grid::DetailedGridInfo)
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
// Taffy's abstraction for downward tree traversal.
//
// However, this trait does *not* require access to any node's other than a single container node's immediate children unless you also intend to implement `TraverseTree`.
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
// A marker trait which extends `TraversePartialTree`
//
// Implementing this trait implies the additional guarantee that the child/children methods can be used to recurse
// infinitely down the tree. Is required by the `RoundTree` and the `PrintTree` traits.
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
// Any type that implements [`LayoutPartialTree`] can be laid out using [Taffy's algorithms](crate::compute)
//
// Note that this trait extends [`TraversePartialTree`] (not [`TraverseTree`]). Taffy's algorithm implementations have been designed such that they can be used for a laying out a single
// node that only has access to it's immediate children.
pub trait LayoutPartialTree {
    /// Get the core container style for the node being laid out.
    // Get core style
    //
    // Only called for the node being laid out, never for its children (those go through the
    // `get_*_child_style` methods), so it may be expressed in the node's own axes while child
    // styles are expressed in the axes of the node laying them out.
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
// Extends [`LayoutPartialTree`] with the operations needed by the out-of-flow positioning pass
// ([`compute_oof_layout`](crate::compute_oof_layout)), which lays out the absolute/fixed boxes
// for which a node acts as the containing block.
//
// This trait is required by [`compute_oof_layout`](crate::compute_oof_layout) and
// [`compute_root_layout`](crate::compute_root_layout).
pub trait LayoutContainingBlock {
    /// Get the style of an out-of-flow box being positioned by its containing block.
    // Get the style of an out-of-flow box being positioned by its containing block
    //
    // Interpreted in the containing block's axes (see [`LayoutPartialTree::get_core_container_style`]).
    fn getOofItemStyle(node_id: NodeId): Style;

    /// Clear the list of out-of-flow boxes whose containing block is `node_id`.
    // Clear the list of out-of-flow (absolute/fixed) boxes whose containing block is `node_id`.
    //
    // This is called (exactly once) for each node laid out with `RunMode::PerformLayout`, before
    // the boxes it lays out are recorded with [`add_hoisted_children`](Self::add_hoisted_children),
    // so that lists recorded by previous layout runs do not persist.
    fn clearHoistedChildren(*_, node_id: NodeId);

    /// Append out-of-flow boxes whose containing block is `node_id`.
    // Append to the list of out-of-flow boxes whose containing block is `node_id`.
    //
    // This is called by each containing block for the boxes it lays out, and by
    // [`compute_root_layout`](crate::compute_root_layout) to record boxes (e.g. `position: fixed`
    // boxes) which are positioned by the final root positioning pass, which runs after the root
    // node's own layout algorithm has already recorded its list. The recorded lists are consumed
    // by [`round_layout`](crate::round_layout) (out-of-flow boxes are rounded via their
    // containing block rather than via their parent), and are also useful for consumers
    // implementing paint/hit-testing traversals.
    fn addHoistedChildren(*_, node_id: NodeId, hoisted: []const NodeId);

    /// Read back detailed layout info most recently recorded for `node_id`.
    // Read back the detailed layout information most recently recorded for `node_id`
    // (as stored by [`LayoutGridContainer::set_detailed_grid_info`]).
    //
    // This is used by the out-of-flow positioning pass to resolve the grid area of absolutely
    // positioned boxes whose containing block is a grid container. Implementing this method is
    // optional: the default implementation returns [`DetailedLayoutInfo::None`], in which case
    // such boxes are positioned relative to the grid container's padding box instead of their
    // grid area.
    fn getDetailedLayoutInfo(node_id: NodeId): DetailedLayoutInfo {
        * = node_id;
        return DetailedLayoutInfo.none();
    }
}

/// Per-node layout cache contract compatible with Taffy's 9-slot Cache.
// Trait used by the `compute_cached_layout` method which allows cached layout results to be stored and retrieved.
//
// The `Cache` struct implements a per-node cache that is compatible with this trait.
pub trait CacheTree {
    // Try to retrieve a cached result from the cache
    fn cacheGet(node_id: NodeId, input: LayoutInput): LayoutOutput?;
    // Store a computed size in the cache
    fn cacheStore(*_, node_id: NodeId, input: LayoutInput, layout_output: LayoutOutput);
    // Clear all cache entries for the node
    fn cacheClear(*_, node_id: NodeId);
}

// ============================================================================
// 3. Post-Layout Traits (RoundTree & PrintTree)
// ============================================================================

/// Trait used by `roundLayoutTree` to snap float layouts to the integer pixel grid.
// Trait used by the `round_layout` method which takes a tree of unrounded float-valued layouts and performs
// rounding to snap the values to the pixel grid.
//
// As indicated by it's dependence on `TraverseTree`, it required full recursive access to the tree.
pub trait RoundTree {
    // Get the node's unrounded layout
    fn getUnroundedLayout(node_id: NodeId): Layout;
    // Get a reference to the node's final layout
    fn setFinalLayout(*_, node_id: NodeId, layout: Layout);
    // Whether the node is an out-of-flow (absolute/fixed) box. Out-of-flow boxes are hoisted to
    // their containing block, so [`round_layout`](crate::round_layout) skips them when visiting a
    // node's children and instead visits them via their containing block's hoisted child list.
    //
    // This should return `true` for box-generating nodes whose position style is `absolute` or
    // `fixed`, and `false` otherwise (including for `display: none` nodes).
    fn isOutOfFlow(node_id: NodeId): bool;
    // The number of out-of-flow boxes whose containing block is `node_id`
    // (as recorded by [`LayoutContainingBlock::add_hoisted_children`])
    fn hoistedChildCount(node_id: NodeId): usize;
    // Get the nth out-of-flow box whose containing block is `node_id`
    // (as recorded by [`LayoutContainingBlock::add_hoisted_children`])
    fn getHoistedChildId(node_id: NodeId, index: usize): NodeId;
}

/// Trait used by `printLayoutTree` to render a human-readable layout debug tree.
// Trait used by the `print_tree` method which prints a debug representation
//
// As indicated by it's dependence on `TraverseTree`, it required full recursive access to the tree.
pub trait PrintTree {
    // Get a debug label for the node (typically the type of node: flexbox, grid, text, image, etc)
    fn getDebugLabel(node_id: NodeId): []const u8;
    // Get a reference to the node's final layout
    fn getFinalLayout(node_id: NodeId): Layout;
}

// ============================================================================
// 4. Algorithm-Specific Container Traits (Flexbox, Grid, Block)
// ============================================================================

/// Extends LayoutPartialTree with getters for Flexbox layout styles.
pub trait LayoutFlexboxContainer {
    // Get the container's styles
    fn getFlexboxContainerStyle(node_id: NodeId): Style;
    // Get the child's styles
    //
    // Interpreted in the container's axes (see [`LayoutPartialTree::get_core_container_style`]).
    fn getFlexboxChildStyle(child_node_id: NodeId): Style;
}

/// Extends LayoutPartialTree with getters for CSS Grid layout styles & detailed grid info.
pub trait LayoutGridContainer {
    // Get the container's styles
    fn getGridContainerStyle(node_id: NodeId): Style;
    // Get the child's styles
    //
    // Interpreted in the container's axes (see [`LayoutPartialTree::get_core_container_style`]).
    fn getGridChildStyle(child_node_id: NodeId): Style;

    // Set the node's detailed grid information
    //
    // Implementing this method is optional. Doing so allows you to access details about the the grid such as
    // the computed size of each grid track and the computed placement of each grid item.
    fn setDetailedGridInfo(*_, node_id: NodeId, detailed_grid_info: DetailedGridInfo) {
        * = node_id;
        * = detailed_grid_info;
    }
}

/// Extends LayoutPartialTree with getters for CSS Block layout styles & BFC context propagation.
pub trait LayoutBlockContainer {
    // Get the container's styles
    fn getBlockContainerStyle(node_id: NodeId): Style;
    // Get the child's styles
    //
    // Interpreted in the container's axes (see [`LayoutPartialTree::get_core_container_style`]).
    fn getBlockChildStyle(child_node_id: NodeId): Style;
    // Compute the specified node's size or full layout given the specified constraints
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

// Compute the size of the node given the specified constraints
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

// Compute the size of the node given the specified constraints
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

// Perform a full layout on the node given the specified constraints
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
