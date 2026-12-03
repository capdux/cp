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
import { computeBlockLayout } from "./block.cp";
import { computeFlexboxLayout } from "./flexbox.cp";
import { computeGridLayout } from "./grid.cp";
import { computeTableLayout } from "./table.cp";

fn dispatchComputeNode(store: *TaffyStore, node_id: NodeId, input: LayoutInput): LayoutOutput {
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
}
