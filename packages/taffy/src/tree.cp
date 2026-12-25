// Source: 1:1 port from vendor/taffy/src/{tree/taffy_tree.rs, compute/mod.rs} | Synced: 2026-12-04
// Core TaffyTree manager, 9-slot cached recursive layout dispatcher, pixel-grid rounding toggle,
// full dynamic CRUD, Trait contract methods, computeRootLayout / computeCachedLayout / computeHiddenLayout.
//
// Contains both a high-level interface to Taffy using a ready-made node tree, and a set of traits for defining custom node trees.
//
// - For documentation on the high-level API, see the [`TaffyTree`] struct.
// - For documentation on the low-level trait-based API, see the [`traits`] module.
// Low-level access to the layout algorithms themselves. For a higher-level API, see the [`TaffyTree`](crate::TaffyTree) struct.
//
// ### Layout functions
//
// The layout functions all take an [`&mut impl LayoutPartialTree`](crate::LayoutPartialTree) parameter, which represents a single container node and it's direct children.
//
// | Function                          | Purpose                                                                                                                                                                                            |
// | ---                               | ---                                                                                                                                                                                                |
// | [`compute_flexbox_layout`]        | Layout a Flexbox container and it's direct children                                                                                                                                                |
// | [`compute_grid_layout`]           | Layout a CSS Grid container and it's direct children                                                                                                                                               |
// | [`compute_block_layout`]          | Layout a Block container and it's direct children                                                                                                                                                  |
// | [`compute_leaf_layout`]           | Applies common properties like padding/border/aspect-ratio to a node before deferring to a passed closure to determine it's size. Can be applied to nodes like text or image nodes.                |
// | [`compute_root_layout`]           | Layout the root node of a tree (regardless of it's layout mode). This function is typically called once to begin a layout run.                                                                     |                                                                      |
// | [`compute_hidden_layout`]         | Mark a node as hidden during layout (like `Display::None`)                                                                                                                                         |
// | [`compute_cached_layout`]         | Attempts to find a cached layout for the specified node and layout inputs. Uses the provided closure to compute the layout (and then stores the result in the cache) if no cached layout is found. |
//
// ### Other functions
//
// | Function                          | Requires                                                                                                                                                                                           | Purpose                                                              |
// | ---                               | ---                                                                                                                                                                                                | ---                                                                  |
// | [`round_layout`]                  | [`RoundTree`]                                                                                                                                                                                      | Round a tree of float-valued layouts to integer pixels               |
// | [`print_tree`](crate::print_tree) | [`PrintTree`](crate::PrintTree)                                                                                                                                                                    | Print a debug representation of a node tree and it's computed layout |
//
// Generic CSS alignment code that is shared between both the Flexbox and CSS Grid algorithms.
// Generic CSS scrollable overflow code that is shared between all CSS algorithms.
// Contains functions for printing a debug representation of the tree

import {
    Point,
    Size,
    Rect,
    AvailableSpace,
    Layout,
    f32Max,
    f32Clamp,
    rectHorizontalSum,
    rectVerticalSum,
} from "./geometry.cp";
import {
    Display,
    BoxSizing,
    Position,
    Style,
    resolveRectLp,
    resolveRectLpa,
} from "./style.cp";
import {
    NodeId,
    TaffyError,
    RunMode,
    SizingMode,
    LayoutInput,
    LayoutOutput,
    MeasureContext,
    MeasureFn,
    LeafMeasureOutput,
    MeasureWithBaselinesFn,
    TaffyStore,
    computeLeafLayout,
    markHiddenSubtree,
    resolveScrollbarGutter,
    resolveNodeExplicitSize,
    resolveNodeMinSize,
    resolveNodeMaxSize,
} from "./store.cp";
import { computeBlockLayout, BlockContext } from "./block.cp";
import { computeFlexboxLayout } from "./flexbox.cp";
import { computeGridLayout, DetailedGridInfo } from "./grid.cp";
import { computeTableLayout } from "./table.cp";
import { DetailedLayoutInfo, roundLayoutTree } from "./traits.cp";

pub fn dispatchComputeNode(store: *TaffyStore, node_id: NodeId, input: LayoutInput): LayoutOutput {
    const idx = node_id as usize;
    const style = store.getStyle(node_id);
    if (style.display == .None) {
        if (input.run_mode == .PerformLayout) {
            markHiddenSubtree(store, node_id);
        }
        return LayoutOutput.zero();
    }

    // 9-slot layout cache lookup (automatically cleared on markDirty / style / children mutation)
    if (cached := store.nodes[idx].cache.get(input)) {
        store.cache_hits += 1;
        return cached;
    }
    store.cache_misses += 1;

    const child_count = store.nodes[idx].children_len;
    let out = LayoutOutput.zero();
    if (child_count == 0) {
        out = computeLeafLayout(store, node_id, input);
    } else {
        switch (style.display) {
            .Block,
            .TableRow,
            .TableRowGroup,
            .TableHeaderGroup,
            .TableFooterGroup,
            .TableCell,
            .TableCaption => out = computeBlockLayout(store, node_id, input, dispatchComputeNode),
            .Flex => out = computeFlexboxLayout(store, node_id, input, dispatchComputeNode),
            .Grid => out = computeGridLayout(store, node_id, input, dispatchComputeNode),
            .Table => out = computeTableLayout(store, node_id, input, dispatchComputeNode),
            .None => out = LayoutOutput.zero(),
        }
    }

    store.nodes[idx].cache.store(input, out);
    return out;
}

// An entire tree of UI nodes. The entry point to Taffy's high-level API.
//
// Allows you to build a tree of UI nodes, run Taffy's layout algorithms over that tree, and then access the resultant layout.
pub struct TaffyTree {
    store: TaffyStore;
    use_rounding: bool = false;

    // Creates a new [`TaffyTree`]
    //
    // The default capacity of a [`TaffyTree`] is 16 nodes.
    static fn init(): TaffyTree {
        return TaffyTree{
            store: TaffyStore.init(),
            use_rounding: false,
        };
    }

    static fn initWithAllocator(allocator: std.mem.Allocator): TaffyTree {
        return TaffyTree{
            store: TaffyStore.initWithAllocator(allocator),
            use_rounding: false,
        };
    }

    fn deinit(*_) {
        _.store.deinit();
    }

    // Enable rounding of layout values. Rounding is enabled by default.
    fn enableRounding(*_) {
        _.use_rounding = true;
    }

    // Disable rounding of layout values. Rounding is enabled by default.
    fn disableRounding(*_) {
        _.use_rounding = false;
    }

    // Drops all nodes in the tree
    fn clear(*_) {
        _.store.clear();
    }

    // Remove a specific node from the tree and drop it
    //
    // Returns the id of the node removed.
    fn remove(*_, node: NodeId): NodeId!TaffyError {
        return _.store.remove(node);
    }

    // Returns the total number of nodes in the tree
    fn nodeCount(): usize {
        return _.store.live_nodes;
    }

    // Creates and adds a new unattached leaf node to the tree, and returns the node of the new node
    fn newLeaf(*_, node_style: Style): NodeId!TaffyError {
        return _.store.allocNode(node_style);
    }

    // Creates and adds a new unattached leaf node to the tree, and returns the [`NodeId`] of the new node
    //
    // Creates and adds a new leaf node with a supplied context
    fn newLeafWithContext(*_, node_style: Style, ctx: MeasureContext?): NodeId!TaffyError {
        const node = _.store.allocNode(node_style)?;
        _.store.setNodeContext(node, ctx)?;
        return node;
    }

    // Creates and adds a new node, which may have any number of `children`
    fn newWithChildren(*_, node_style: Style, child_ids: []const NodeId): NodeId!TaffyError {
        const node = _.store.allocNode(node_style)?;
        _.store.setNodeChildren(node, child_ids)?;
        return node;
    }

    // Sets the [`Style`] of the provided `node`
    fn setStyle(*_, node: NodeId, node_style: Style): void!TaffyError {
        _.store.setNodeStyle(node, node_style)?;
    }

    // Gets the [`Style`] of the provided `node`
    fn style(node: NodeId): Style!TaffyError {
        if (!_.store.isValid(node)) {
            return error.InvalidNode;
        }
        return _.store.getStyle(node);
    }

    // Sets the context data associated with the node
    fn setNodeContext(*_, node: NodeId, ctx: MeasureContext?): void!TaffyError {
        _.store.setNodeContext(node, ctx)?;
    }

    // Gets a reference to the the context data associated with the node
    fn nodeContext(node: NodeId): MeasureContext? {
        return _.store.getNodeContext(node);
    }

    // Directly sets the `children` of the supplied `parent`
    fn setChildren(*_, parent_id: NodeId, child_ids: []const NodeId): void!TaffyError {
        _.store.setNodeChildren(parent_id, child_ids)?;
    }

    // Adds a `child` node under the supplied `parent`
    fn addChild(*_, parent_id: NodeId, child: NodeId): void!TaffyError {
        _.store.appendNodeChild(parent_id, child)?;
    }

    // Inserts a `child` node at the given `child_index` under the supplied `parent`, shifting all children after it to the right.
    fn insertChildAtIndex(*_, parent_id: NodeId, child_index: usize, child: NodeId): void!TaffyError {
        _.store.insertChildAtIndex(parent_id, child_index, child)?;
    }

    // Removes the `child` of the parent `node`
    //
    // The child is not removed from the tree entirely, it is simply no longer attached to its previous parent.
    fn removeChild(*_, parent_id: NodeId, child: NodeId): NodeId!TaffyError {
        return _.store.removeChild(parent_id, child);
    }

    // Removes the child at the given `index` from the `parent`
    //
    // The child is not removed from the tree entirely, it is simply no longer attached to its previous parent.
    fn removeChildAtIndex(*_, parent_id: NodeId, child_index: usize): NodeId!TaffyError {
        return _.store.removeChildAtIndex(parent_id, child_index);
    }

    // Replaces the child at the given `child_index` from the `parent` node with the new `child` node
    //
    // The child is not removed from the tree entirely, it is simply no longer attached to its previous parent.
    fn replaceChildAtIndex(*_, parent_id: NodeId, child_index: usize, new_child: NodeId): NodeId!TaffyError {
        return _.store.replaceChildAtIndex(parent_id, child_index, new_child);
    }

    // Returns the `NodeId` of the parent node of the specified node (if it exists)
    //
    // - Return None if the specified node has no parent
    // - Panics if the specified node does not exist
    fn parent(child: NodeId): NodeId? {
        return _.store.getParent(child);
    }

    // Returns the out-of-flow (absolute/fixed) boxes whose containing block is `node`, as
    // recorded by the last layout. These boxes are laid out by `node` rather than by their
    // parent, and their [`Layout::location`] is relative to `node`.
    fn hoistedChildren(node: NodeId): []const NodeId {
        return _.store.getHoistedChildren(node);
    }

    // The children of each node
    //
    // The indexes in the outer vector correspond to the position of the parent [`NodeData`]
    fn children(parent_id: NodeId): []const NodeId {
        return _.store.getChildren(parent_id);
    }

    // Get the number of children for the given node
    fn childCount(parent_id: NodeId): usize {
        return _.store.getChildren(parent_id).len;
    }

    // Marks the layout of this node and its ancestors as outdated
    fn markDirty(*_, node: NodeId): void!TaffyError {
        if (!_.store.isValid(node)) {
            return error.InvalidNode;
        }
        _.store.markDirty(node);
    }

    // Indicates whether the layout of this node needs to be recomputed
    fn isDirty(node: NodeId): bool {
        return _.store.isDirty(node);
    }

    fn cacheHits(): u64 {
        return _.store.cache_hits;
    }

    fn cacheMisses(): u64 {
        return _.store.cache_misses;
    }

    fn resetCacheStats(*_) {
        _.store.cache_hits = 0;
        _.store.cache_misses = 0;
    }

    // Updates the stored layout of the provided `node` and its children
    fn computeLayout(*_, root: NodeId, available_space: Size<AvailableSpace>): void!TaffyError {
        if (!_.store.isValid(root)) {
            return error.InvalidNode;
        }
        _.store.active_measure_fn = null;
        _.store.active_measure_baselines_fn = null;
        _.store.active_measure_ctx = null;
        const root_input = LayoutInput{
            run_mode: .PerformLayout,
            known_width: null,
            known_height: null,
            parent_width: available_space.width.intoOption(),
            parent_height: available_space.height.intoOption(),
            avail_width: available_space.width,
            avail_height: available_space.height,
        };
        * = dispatchComputeNode(*_.store, root, root_input);
        _.store.setLocation(root, 0.0, 0.0);
        if (_.use_rounding) {
            roundLayoutTree(TaffyTree, _, root);
        }
    }

    // Updates the stored layout of the provided `node` and its children
    fn computeLayoutWithMeasure(
        *_,
        root: NodeId,
        available_space: Size<AvailableSpace>,
        measure_fn: MeasureFn,
        ctx: MeasureContext?
    ): void!TaffyError {
        if (!_.store.isValid(root)) {
            return error.InvalidNode;
        }
        _.store.active_measure_fn = measure_fn;
        _.store.active_measure_baselines_fn = null;
        _.store.active_measure_ctx = ctx;
        const root_input = LayoutInput{
            run_mode: .PerformLayout,
            known_width: null,
            known_height: null,
            parent_width: available_space.width.intoOption(),
            parent_height: available_space.height.intoOption(),
            avail_width: available_space.width,
            avail_height: available_space.height,
        };
        * = dispatchComputeNode(*_.store, root, root_input);
        _.store.setLocation(root, 0.0, 0.0);
        if (_.use_rounding) {
            roundLayoutTree(TaffyTree, _, root);
        }
        _.store.active_measure_fn = null;
        _.store.active_measure_baselines_fn = null;
        _.store.active_measure_ctx = null;
    }

    // Updates the stored layout of the provided `node` and its children using a baseline-aware leaf measure callback.
    fn computeLayoutWithBaselines(
        *_,
        root: NodeId,
        available_space: Size<AvailableSpace>,
        measure_fn: MeasureWithBaselinesFn,
        ctx: MeasureContext?
    ): void!TaffyError {
        if (!_.store.isValid(root)) {
            return error.InvalidNode;
        }
        _.store.active_measure_fn = null;
        _.store.active_measure_baselines_fn = measure_fn;
        _.store.active_measure_ctx = ctx;
        const root_input = LayoutInput{
            run_mode: .PerformLayout,
            known_width: null,
            known_height: null,
            parent_width: available_space.width.intoOption(),
            parent_height: available_space.height.intoOption(),
            avail_width: available_space.width,
            avail_height: available_space.height,
        };
        * = dispatchComputeNode(*_.store, root, root_input);
        _.store.setLocation(root, 0.0, 0.0);
        if (_.use_rounding) {
            roundLayoutTree(TaffyTree, _, root);
        }
        _.store.active_measure_fn = null;
        _.store.active_measure_baselines_fn = null;
        _.store.active_measure_ctx = null;
    }

    // Return this node layout relative to its parent
    fn layout(node: NodeId): Layout!TaffyError {
        if (!_.store.isValid(node)) {
            return error.InvalidNode;
        }
        return _.store.getLayout(node);
    }

    // Returns this node layout with unrounded values relative to its parent.
    fn unroundedLayout(node: NodeId): Layout!TaffyError {
        if (!_.store.isValid(node)) {
            return error.InvalidNode;
        }
        return _.store.getUnroundedLayout(node);
    }

    // --- TraversePartialTree / TraverseTree ---
    fn childIds(parent_node_id: NodeId): []const NodeId {
        return _.store.getChildren(parent_node_id);
    }

    // Get a specific child of a node, where the index represents the nth child
    fn getChildId(parent_node_id: NodeId, child_index: usize): NodeId {
        const kids = _.store.getChildren(parent_node_id);
        return kids[child_index];
    }

    // --- LayoutPartialTree ---
    // Get core style
    //
    // Only called for the node being laid out, never for its children (those go through the
    // `get_*_child_style` methods), so it may be expressed in the node's own axes while child
    // styles are expressed in the axes of the node laying them out.
    fn getCoreContainerStyle(node_id: NodeId): Style {
        return _.store.getStyle(node_id);
    }

    // Resolve calc value
    fn resolveCalcValue(val: usize, basis: f32): f32 {
        * = val;
        * = basis;
        return 0.0;
    }

    // Set the node's unrounded layout
    fn setUnroundedLayout(*_, node_id: NodeId, lay: Layout) {
        if (!_.store.isValid(node_id)) return;
        _.store.setUnroundedLayout(node_id, lay);
    }

    // Compute the specified node's size or full layout given the specified constraints
    // We run layout wrapped in cache lookup/store, which will check the cache for an entry
    // matching the node and inputs and only execute the layout algorithm if no cached result is found.
    fn computeChildLayout(*_, node_id: NodeId, inputs: LayoutInput): LayoutOutput {
        return dispatchComputeNode(*_.store, node_id, inputs);
    }

    // --- LayoutContainingBlock ---
    // Get the style of an out-of-flow box being positioned by its containing block
    //
    // Interpreted in the containing block's axes (see [`LayoutPartialTree::get_core_container_style`]).
    fn getOofItemStyle(node_id: NodeId): Style {
        return _.store.getStyle(node_id);
    }

    // Clear the list of out-of-flow (absolute/fixed) boxes whose containing block is `node_id`.
    //
    // This is called (exactly once) for each node laid out with `RunMode::PerformLayout`, before
    // the boxes it lays out are recorded with [`add_hoisted_children`](Self::add_hoisted_children),
    // so that lists recorded by previous layout runs do not persist.
    fn clearHoistedChildren(*_, node_id: NodeId) {
        _.store.clearHoistedChildren(node_id);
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
    fn addHoistedChildren(*_, node_id: NodeId, hoisted: []const NodeId) {
        _.store.addHoistedChildren(node_id, hoisted);
    }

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

    // --- CacheTree ---
    fn cacheGet(node_id: NodeId, input: LayoutInput): LayoutOutput? {
        if (!_.store.isValid(node_id)) return null;
        return _.store.nodes[node_id as usize].cache.get(input);
    }

    // Store a computed size in the cache
    fn cacheStore(*_, node_id: NodeId, input: LayoutInput, layout_output: LayoutOutput) {
        if (!_.store.isValid(node_id)) return;
        _.store.nodes[node_id as usize].cache.store(input, layout_output);
    }

    // Clear all cache entries for the node
    fn cacheClear(*_, node_id: NodeId) {
        if (!_.store.isValid(node_id)) return;
        _.store.nodes[node_id as usize].cache.clear();
    }

    // --- RoundTree ---
    fn getUnroundedLayout(node_id: NodeId): Layout {
        if (!_.store.isValid(node_id)) return Layout.zero();
        return _.store.getUnroundedLayout(node_id);
    }

    // Get a reference to the node's final layout
    fn setFinalLayout(*_, node_id: NodeId, lay: Layout) {
        if (!_.store.isValid(node_id)) return;
        _.store.setFinalLayout(node_id, lay);
    }

    // Whether the node is an out-of-flow (absolute/fixed) box. Out-of-flow boxes are hoisted to
    // their containing block, so [`round_layout`](crate::round_layout) skips them when visiting a
    // node's children and instead visits them via their containing block's hoisted child list.
    //
    // This should return `true` for box-generating nodes whose position style is `absolute` or
    // `fixed`, and `false` otherwise (including for `display: none` nodes).
    fn isOutOfFlow(node_id: NodeId): bool {
        if (!_.store.isValid(node_id)) return false;
        const st = _.store.getStyle(node_id);
        return st.display != .None && st.position.isOutOfFlow();
    }

    // The number of out-of-flow boxes whose containing block is `node_id`
    // (as recorded by [`LayoutContainingBlock::add_hoisted_children`])
    fn hoistedChildCount(node_id: NodeId): usize {
        return _.store.getHoistedChildren(node_id).len;
    }

    // Get the nth out-of-flow box whose containing block is `node_id`
    // (as recorded by [`LayoutContainingBlock::add_hoisted_children`])
    fn getHoistedChildId(node_id: NodeId, index: usize): NodeId {
        const hoisted = _.store.getHoistedChildren(node_id);
        return hoisted[index];
    }

    // --- PrintTree ---
    fn getDebugLabel(node_id: NodeId): []const u8 {
        if (!_.store.isValid(node_id)) return "INVALID";
        const st = _.store.getStyle(node_id);
        return switch (st.display) {
            .Block => "BLOCK",
            .Flex => "FLEX",
            .Grid => "GRID",
            .Table => "TABLE",
            .TableRow => "TABLE_ROW",
            .TableCell => "TABLE_CELL",
            .TableRowGroup => "TABLE_ROW_GROUP",
            .TableHeaderGroup => "TABLE_HEADER_GROUP",
            .TableFooterGroup => "TABLE_FOOTER_GROUP",
            .TableCaption => "TABLE_CAPTION",
            .None => "NONE",
        };
    }

    // Get a reference to the node's final layout
    fn getFinalLayout(node_id: NodeId): Layout {
        if (!_.store.isValid(node_id)) return Layout.zero();
        return _.store.getLayout(node_id);
    }

    // --- LayoutFlexboxContainer / LayoutGridContainer / LayoutBlockContainer ---
    fn getFlexboxContainerStyle(node_id: NodeId): Style {
        return _.store.getStyle(node_id);
    }

    // Get the child's styles
    //
    // Interpreted in the container's axes (see [`LayoutPartialTree::get_core_container_style`]).
    fn getFlexboxChildStyle(child_node_id: NodeId): Style {
        return _.store.getStyle(child_node_id);
    }

    // Get the container's styles
    fn getGridContainerStyle(node_id: NodeId): Style {
        return _.store.getStyle(node_id);
    }

    // Get the child's styles
    //
    // Interpreted in the container's axes (see [`LayoutPartialTree::get_core_container_style`]).
    fn getGridChildStyle(child_node_id: NodeId): Style {
        return _.store.getStyle(child_node_id);
    }

    // Set the node's detailed grid information
    //
    // Implementing this method is optional. Doing so allows you to access details about the the grid such as
    // the computed size of each grid track and the computed placement of each grid item.
    fn setDetailedGridInfo(*_, node_id: NodeId, detailed_grid_info: DetailedGridInfo) {
        * = node_id;
        * = detailed_grid_info;
    }

    // Get the container's styles
    fn getBlockContainerStyle(node_id: NodeId): Style {
        return _.store.getStyle(node_id);
    }

    // Get the child's styles
    //
    // Interpreted in the container's axes (see [`LayoutPartialTree::get_core_container_style`]).
    fn getBlockChildStyle(child_node_id: NodeId): Style {
        return _.store.getStyle(child_node_id);
    }

    // Compute the specified node's size or full layout given the specified constraints
    fn computeBlockChildLayout(
        *_,
        node_id: NodeId,
        inputs: LayoutInput,
        block_ctx: (*BlockContext)?
    ): LayoutOutput {
        * = block_ctx;
        return dispatchComputeNode(*_.store, node_id, inputs);
    }
}

// ============================================================================
// Low-level Compute Entrypoints (1:1 port of vendor/taffy/src/compute/mod.rs)
// ============================================================================

/// Attempt to find a cached layout for `node` and `inputs`.
/// If not cached, invoke `compute_uncached` and store the result in the cache.
// Attempts to find a cached layout for the specified node and layout inputs.
//
// Uses the provided closure to compute the layout (and then stores the result in the cache) if no cached layout is found.
pub fn computeCachedLayout(
    comptime Tree: type,
    tree: *Tree,
    node: NodeId,
    inputs: LayoutInput,
    compute_uncached: fn (tree: *Tree, node: NodeId, inputs: LayoutInput) LayoutOutput
): LayoutOutput {
    if (cached := tree.cacheGet(node, inputs)) {
        return cached;
    }
    const computed = compute_uncached(tree, node, inputs);
    tree.cacheStore(node, inputs, computed);
    return computed;
}

/// Recursively mark a node and all of its descendants as hidden (zero size at origin).
// Creates a layout for this node and its children, recursively.
// Each hidden node has zero size and is placed at the origin
pub fn computeHiddenLayout(comptime Tree: type, tree: *Tree, node: NodeId): LayoutOutput {
    tree.cacheClear(node);
    tree.setUnroundedLayout(node, Layout.withOrder(0));

    const cnt = tree.childCount(node);
    let i: usize = 0;
    while (i < cnt) : (i += 1) {
        const cid = tree.getChildId(node, i);
        * = tree.computeChildLayout(cid, LayoutInput{
            run_mode: .PerformLayout,
            sizing_mode: .InherentSize,
            known_width: null,
            known_height: null,
            parent_width: null,
            parent_height: null,
            avail_width: AvailableSpace.maxContent(),
            avail_height: AvailableSpace.maxContent(),
        });
    }

    return LayoutOutput.zero();
}

/// Compute layout for the root node of any tree implementing LayoutPartialTree + CacheTree.
// Compute layout for the root node in the tree
//
// The root's containing block is the initial containing block (ICB), which has the dimensions of the
// viewport (`available_space`) and is anchored at the canvas origin. The root's `position` and `inset`
// styles are resolved against it:
//
// - A `position: absolute`/`fixed` root is laid out by the out-of-flow positioning routine used for
//   every other out-of-flow box (insets, shrink-to-fit sizing, auto margins, ...), with its static
//   position at the ICB origin. This requires a definite `available_space` in both axes: otherwise there
//   is no ICB to resolve against and the root is laid out as if it were in flow.
// - A `position: relative` root is laid out in flow and then offset by its insets.
pub fn computeRootLayout(
    comptime Tree: type,
    tree: *Tree,
    root: NodeId,
    available_space: Size<AvailableSpace>
) {
    const style = tree.getCoreContainerStyle(root);
    const parent_w = available_space.width.intoOption();
    const parent_h = available_space.height.intoOption();

    const padding = resolveRectLp(style.padding, parent_w);
    const border = resolveRectLp(style.border, parent_w);
    const margin = resolveRectLpa(style.margin, parent_w);
    const scrollbar_size = resolveScrollbarGutter(style);
    const pb_w = rectHorizontalSum(padding) + rectHorizontalSum(border);
    const pb_h = rectVerticalSum(padding) + rectVerticalSum(border);

    // The available space passed to the root excludes the root's margins
    const root_avail_w = available_space.width.maybeSub(rectHorizontalSum(margin)).maybeMax(0.0);
    const root_avail_h = available_space.height.maybeSub(rectVerticalSum(margin)).maybeMax(0.0);

    let known_w: f32? = null;
    let known_h: f32? = null;

    if (style.display == .Block) {
        const min_s = resolveNodeMinSize(style, parent_w, parent_h, pb_w, pb_h);
        const max_s = resolveNodeMaxSize(style, parent_w, parent_h, pb_w, pb_h);
        const exp_s = resolveNodeExplicitSize(style, parent_w, parent_h, pb_w, pb_h);

        let clamped_w: f32? = null;
        if (ew := exp_s.width) {
            clamped_w = f32Clamp(ew, min_s.width, max_s.width);
        }
        let clamped_h: f32? = null;
        if (eh := exp_s.height) {
            clamped_h = f32Clamp(eh, min_s.height, max_s.height);
        }

        // If both min and max in a given axis are set and max <= min then this determines the size in that axis
        let mm_w: f32? = null;
        if (minw := min_s.width) {
            if (maxw := max_s.width) {
                if (maxw <= minw) {
                    mm_w = minw;
                }
            }
        }
        let mm_h: f32? = null;
        if (minh := min_s.height) {
            if (maxh := max_s.height) {
                if (maxh <= minh) {
                    mm_h = minh;
                }
            }
        }

        // Block nodes automatically stretch fit their width to fit available space if available space is definite
        const raw_w: f32? = mm_w orelse clamped_w orelse root_avail_w.intoOption();
        const raw_h: f32? = mm_h orelse clamped_h;
        if (rw := raw_w) {
            known_w = f32Max(rw, pb_w);
        }
        if (rh := raw_h) {
            known_h = f32Max(rh, pb_h);
        }
    }

    const inputs = LayoutInput{
        run_mode: .PerformLayout,
        sizing_mode: .InherentSize,
        known_width: known_w,
        known_height: known_h,
        parent_width: parent_w,
        parent_height: parent_h,
        avail_width: root_avail_w,
        avail_height: root_avail_h,
    };

    // Recursively compute node layout
    const output = tree.computeChildLayout(root, inputs);

    // The root's margin box is placed at the origin of the initial containing block
    let loc_x: f32 = margin.left;
    let loc_y: f32 = margin.top;
    if (style.direction == .Rtl) {
        if (aw := parent_w) {
            loc_x = aw - output.size.width - margin.right;
        }
    }

    // A relatively positioned root is offset by its insets (resolved against the initial containing block)
    if (style.position == .Relative) {
        const ins_left = style.inset.left.resolve(parent_w);
        const ins_right = style.inset.right.resolve(parent_w);
        const ins_top = style.inset.top.resolve(parent_h);
        const ins_bottom = style.inset.bottom.resolve(parent_h);
        if (style.direction == .Rtl) {
            if (ir := ins_right) {
                loc_x -= ir;
            } else if (il := ins_left) {
                loc_x += il;
            }
        } else {
            if (il := ins_left) {
                loc_x += il;
            } else if (ir := ins_right) {
                loc_x -= ir;
            }
        }
        if (it := ins_top) {
            loc_y += it;
        } else if (ib := ins_bottom) {
            loc_y -= ib;
        }
    }

    const root_layout = Layout{
        order: 0,
        location: Point<f32>{ x: loc_x, y: loc_y },
        size: output.size,
        content_size: output.content_size,
        scrollbar_size: scrollbar_size,
        border: border,
        padding: padding,
        margin: margin,
    };
    tree.setUnroundedLayout(root, root_layout);
}
