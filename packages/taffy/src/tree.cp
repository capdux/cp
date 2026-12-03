// Source: Absorbed from /data/dev/capsurf/vendor/taffy | Synced: 2026-12-03
// Core TaffyTree manager and recursive layout dispatcher for @cap/taffy.

import { Size, AvailableSpace, Layout } from "./geometry.cp";
import { Display, Style } from "./style.cp";
import {
    NodeId,
    TaffyError,
    RunMode,
    LayoutInput,
    LayoutOutput,
    TaffyStore,
    computeLeafLayout,
    markHiddenSubtree,
} from "./store.cp";
import { computeBlockLayout } from "./block.cp";
import { computeFlexboxLayout } from "./flexbox.cp";
import { computeGridLayout } from "./grid.cp";

fn dispatchComputeNode(store: *TaffyStore, node_id: NodeId, input: LayoutInput): LayoutOutput {
    const style = store.getStyle(node_id);
    if (style.display == .None) {
        if (input.run_mode == .PerformLayout) {
            markHiddenSubtree(store, node_id);
        }
        return LayoutOutput.zero();
    }

    const child_count = store.nodes[node_id as usize].children_len;
    if (child_count == 0) {
        return computeLeafLayout(store, node_id, input);
    }

    switch (style.display) {
        .Block => return computeBlockLayout(store, node_id, input, dispatchComputeNode),
        .Flex => return computeFlexboxLayout(store, node_id, input, dispatchComputeNode),
        .Grid => return computeGridLayout(store, node_id, input, dispatchComputeNode),
        .None => return LayoutOutput.zero(),
    }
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

    fn computeLayout(*_, root: NodeId, available_space: Size<AvailableSpace>): void!TaffyError {
        if (!_.store.isValid(root)) {
            return error.InvalidNode;
        }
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

    fn layout(node: NodeId): Layout!TaffyError {
        if (!_.store.isValid(node)) {
            return error.InvalidNode;
        }
        return _.store.getLayout(node);
    }
}
