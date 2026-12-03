// Source: 1:1 port from vendor/taffy/src/{tree/taffy_tree.rs, compute/mod.rs} | Synced: 2026-12-04
// Core TaffyTree manager, 9-slot cached recursive layout dispatcher, pixel-grid rounding toggle,
// full dynamic CRUD, Trait contract methods, computeRootLayout / computeCachedLayout / computeHiddenLayout.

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

pub struct TaffyTree {
    store: TaffyStore;
    use_rounding: bool = false;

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

    fn enableRounding(*_) {
        _.use_rounding = true;
    }

    fn disableRounding(*_) {
        _.use_rounding = false;
    }

    fn clear(*_) {
        _.store.clear();
    }

    fn remove(*_, node: NodeId): NodeId!TaffyError {
        return _.store.remove(node);
    }

    fn nodeCount(): usize {
        return _.store.live_nodes;
    }

    fn newLeaf(*_, node_style: Style): NodeId!TaffyError {
        return _.store.allocNode(node_style);
    }

    fn newLeafWithContext(*_, node_style: Style, ctx: MeasureContext?): NodeId!TaffyError {
        const node = _.store.allocNode(node_style)?;
        _.store.setNodeContext(node, ctx)?;
        return node;
    }

    fn newWithChildren(*_, node_style: Style, child_ids: []const NodeId): NodeId!TaffyError {
        const node = _.store.allocNode(node_style)?;
        _.store.setNodeChildren(node, child_ids)?;
        return node;
    }

    fn setStyle(*_, node: NodeId, node_style: Style): void!TaffyError {
        _.store.setNodeStyle(node, node_style)?;
    }

    fn style(node: NodeId): Style!TaffyError {
        if (!_.store.isValid(node)) {
            return error.InvalidNode;
        }
        return _.store.getStyle(node);
    }

    fn setNodeContext(*_, node: NodeId, ctx: MeasureContext?): void!TaffyError {
        _.store.setNodeContext(node, ctx)?;
    }

    fn nodeContext(node: NodeId): MeasureContext? {
        return _.store.getNodeContext(node);
    }

    fn setChildren(*_, parent_id: NodeId, child_ids: []const NodeId): void!TaffyError {
        _.store.setNodeChildren(parent_id, child_ids)?;
    }

    fn addChild(*_, parent_id: NodeId, child: NodeId): void!TaffyError {
        _.store.appendNodeChild(parent_id, child)?;
    }

    fn insertChildAtIndex(*_, parent_id: NodeId, child_index: usize, child: NodeId): void!TaffyError {
        _.store.insertChildAtIndex(parent_id, child_index, child)?;
    }

    fn removeChild(*_, parent_id: NodeId, child: NodeId): NodeId!TaffyError {
        return _.store.removeChild(parent_id, child);
    }

    fn removeChildAtIndex(*_, parent_id: NodeId, child_index: usize): NodeId!TaffyError {
        return _.store.removeChildAtIndex(parent_id, child_index);
    }

    fn replaceChildAtIndex(*_, parent_id: NodeId, child_index: usize, new_child: NodeId): NodeId!TaffyError {
        return _.store.replaceChildAtIndex(parent_id, child_index, new_child);
    }

    fn parent(child: NodeId): NodeId? {
        return _.store.getParent(child);
    }

    fn hoistedChildren(node: NodeId): []const NodeId {
        return _.store.getHoistedChildren(node);
    }

    fn children(parent_id: NodeId): []const NodeId {
        return _.store.getChildren(parent_id);
    }

    fn childCount(parent_id: NodeId): usize {
        return _.store.getChildren(parent_id).len;
    }

    fn markDirty(*_, node: NodeId): void!TaffyError {
        if (!_.store.isValid(node)) {
            return error.InvalidNode;
        }
        _.store.markDirty(node);
    }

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

    fn computeLayout(*_, root: NodeId, available_space: Size<AvailableSpace>): void!TaffyError {
        if (!_.store.isValid(root)) {
            return error.InvalidNode;
        }
        _.store.active_measure_fn = null;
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
        _.store.active_measure_ctx = null;
    }

    fn layout(node: NodeId): Layout!TaffyError {
        if (!_.store.isValid(node)) {
            return error.InvalidNode;
        }
        return _.store.getLayout(node);
    }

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

    fn getChildId(parent_node_id: NodeId, child_index: usize): NodeId {
        const kids = _.store.getChildren(parent_node_id);
        return kids[child_index];
    }

    // --- LayoutPartialTree ---
    fn getCoreContainerStyle(node_id: NodeId): Style {
        return _.store.getStyle(node_id);
    }

    fn resolveCalcValue(val: usize, basis: f32): f32 {
        * = val;
        * = basis;
        return 0.0;
    }

    fn setUnroundedLayout(*_, node_id: NodeId, lay: Layout) {
        if (!_.store.isValid(node_id)) return;
        _.store.setUnroundedLayout(node_id, lay);
    }

    fn computeChildLayout(*_, node_id: NodeId, inputs: LayoutInput): LayoutOutput {
        return dispatchComputeNode(*_.store, node_id, inputs);
    }

    // --- LayoutContainingBlock ---
    fn getOofItemStyle(node_id: NodeId): Style {
        return _.store.getStyle(node_id);
    }

    fn clearHoistedChildren(*_, node_id: NodeId) {
        _.store.clearHoistedChildren(node_id);
    }

    fn addHoistedChildren(*_, node_id: NodeId, hoisted: []const NodeId) {
        _.store.addHoistedChildren(node_id, hoisted);
    }

    fn getDetailedLayoutInfo(node_id: NodeId): DetailedLayoutInfo {
        * = node_id;
        return DetailedLayoutInfo.none();
    }

    // --- CacheTree ---
    fn cacheGet(node_id: NodeId, input: LayoutInput): LayoutOutput? {
        if (!_.store.isValid(node_id)) return null;
        return _.store.nodes[node_id as usize].cache.get(input);
    }

    fn cacheStore(*_, node_id: NodeId, input: LayoutInput, layout_output: LayoutOutput) {
        if (!_.store.isValid(node_id)) return;
        _.store.nodes[node_id as usize].cache.store(input, layout_output);
    }

    fn cacheClear(*_, node_id: NodeId) {
        if (!_.store.isValid(node_id)) return;
        _.store.nodes[node_id as usize].cache.clear();
    }

    // --- RoundTree ---
    fn getUnroundedLayout(node_id: NodeId): Layout {
        if (!_.store.isValid(node_id)) return Layout.zero();
        return _.store.getUnroundedLayout(node_id);
    }

    fn setFinalLayout(*_, node_id: NodeId, lay: Layout) {
        if (!_.store.isValid(node_id)) return;
        _.store.setFinalLayout(node_id, lay);
    }

    fn isOutOfFlow(node_id: NodeId): bool {
        if (!_.store.isValid(node_id)) return false;
        const st = _.store.getStyle(node_id);
        return st.display != .None && st.position.isOutOfFlow();
    }

    fn hoistedChildCount(node_id: NodeId): usize {
        return _.store.getHoistedChildren(node_id).len;
    }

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

    fn getFinalLayout(node_id: NodeId): Layout {
        if (!_.store.isValid(node_id)) return Layout.zero();
        return _.store.getLayout(node_id);
    }

    // --- LayoutFlexboxContainer / LayoutGridContainer / LayoutBlockContainer ---
    fn getFlexboxContainerStyle(node_id: NodeId): Style {
        return _.store.getStyle(node_id);
    }

    fn getFlexboxChildStyle(child_node_id: NodeId): Style {
        return _.store.getStyle(child_node_id);
    }

    fn getGridContainerStyle(node_id: NodeId): Style {
        return _.store.getStyle(node_id);
    }

    fn getGridChildStyle(child_node_id: NodeId): Style {
        return _.store.getStyle(child_node_id);
    }

    fn setDetailedGridInfo(*_, node_id: NodeId, detailed_grid_info: DetailedGridInfo) {
        * = node_id;
        * = detailed_grid_info;
    }

    fn getBlockContainerStyle(node_id: NodeId): Style {
        return _.store.getStyle(node_id);
    }

    fn getBlockChildStyle(child_node_id: NodeId): Style {
        return _.store.getStyle(child_node_id);
    }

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

    const output = tree.computeChildLayout(root, inputs);

    let loc_x: f32 = margin.left;
    let loc_y: f32 = margin.top;
    if (style.direction == .Rtl) {
        if (aw := parent_w) {
            loc_x = aw - output.size.width - margin.right;
        }
    }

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
