// Source: Absorbed from /data/dev/capsurf/vendor/taffy | Synced: 2026-12-03
// Core TaffyTree manager, 9-slot cached recursive layout dispatcher, and custom MeasureFn entrypoints for @cap/taffy.

import { Size, AvailableSpace, Layout } from "./geometry.cp";
import { Display, Style } from "./style.cp";
import {
    NodeId,
    TaffyError,
    RunMode,
    LayoutInput,
    LayoutOutput,
    MeasureContext,
    MeasureFn,
    TaffyStore,
    computeLeafLayout,
    markHiddenSubtree,
} from "./store.cp";
import { computeBlockLayout, BlockContext } from "./block.cp";
import { computeFlexboxLayout } from "./flexbox.cp";
import { computeGridLayout, DetailedGridInfo } from "./grid.cp";
import { computeTableLayout } from "./table.cp";
import { DetailedLayoutInfo } from "./traits.cp";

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

    static fn init(): TaffyTree {
        return TaffyTree{
            store: TaffyStore.init(),
        };
    }

    static fn initWithAllocator(allocator: std.mem.Allocator): TaffyTree {
        return TaffyTree{
            store: TaffyStore.initWithAllocator(allocator),
        };
    }

    fn deinit(*_) {
        _.store.deinit();
    }

    fn nodeCount(): usize {
        return _.store.nodes_len;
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

    fn setChildren(*_, parent: NodeId, child_ids: []const NodeId): void!TaffyError {
        _.store.setNodeChildren(parent, child_ids)?;
    }

    fn addChild(*_, parent: NodeId, child: NodeId): void!TaffyError {
        _.store.appendNodeChild(parent, child)?;
    }

    fn children(parent: NodeId): []const NodeId {
        return _.store.getChildren(parent);
    }

    fn childCount(parent: NodeId): usize {
        return _.store.getChildren(parent).len;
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
        _.store.active_measure_fn = null;
        _.store.active_measure_ctx = null;
    }

    fn layout(node: NodeId): Layout!TaffyError {
        if (!_.store.isValid(node)) {
            return error.InvalidNode;
        }
        return _.store.getLayout(node);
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
        _.store.setLayout(node_id, lay);
    }

    fn computeChildLayout(*_, node_id: NodeId, inputs: LayoutInput): LayoutOutput {
        return dispatchComputeNode(*_.store, node_id, inputs);
    }

    // --- LayoutContainingBlock ---
    fn getOofItemStyle(node_id: NodeId): Style {
        return _.store.getStyle(node_id);
    }

    fn clearHoistedChildren(*_, node_id: NodeId) {
        * = node_id;
    }

    fn addHoistedChildren(*_, node_id: NodeId, hoisted: []const NodeId) {
        * = node_id;
        * = hoisted;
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
        return _.store.getLayout(node_id);
    }

    fn setFinalLayout(*_, node_id: NodeId, lay: Layout) {
        if (!_.store.isValid(node_id)) return;
        _.store.setLayout(node_id, lay);
    }

    fn isOutOfFlow(node_id: NodeId): bool {
        if (!_.store.isValid(node_id)) return false;
        const st = _.store.getStyle(node_id);
        return st.display != .None && st.position.isOutOfFlow();
    }

    fn hoistedChildCount(node_id: NodeId): usize {
        * = node_id;
        return 0;
    }

    fn getHoistedChildId(node_id: NodeId, index: usize): NodeId {
        * = node_id;
        * = index;
        return 0;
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
