// packages/layout-base/src/layout.cp
// Layout: base graph layout engine with random positioning, transforms, forest detection,
// bendpoint dummy nodes, tree center, simple paths, and event emission.
// Faithful port of src/Layout.js

const std = @import("std");
import {
    LayoutError,
    LayoutConstants,
    LayoutOptions,
} from "./constants.cp";
import {
    DimensionD,
    PointD,
    Transform,
} from "./geometry.cp";
import {
    Emitter,
    EventCallback,
    LayoutHashSet,
    LayoutHashMap,
} from "./collections.cp";
import {
    NodeId,
    EdgeId,
    GraphId,
    INVALID_ID,
    LGraphObject,
} from "./graph_elements.cp";
import { LGraphManager } from "./graph_manager.cp";

/// A single tree in a flat forest (list of NodeIds)
pub struct FlatTree {
    pub nodes: []NodeId,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.nodes);
    }
}

/// Entry mapping an edge to its dummy bendpoint nodes
pub struct DummyNodePath {
    pub edge_id: EdgeId,
    pub dummy_nodes: std.ArrayListUnmanaged(NodeId) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.dummy_nodes.deinit(alloc);
    }
}

/// Base layout engine matching src/Layout.js
pub struct Layout {
    pub const RANDOM_SEED: f64 = 1.0;

    pub emitter: Emitter = Emitter.init(),
    pub graphManager: LGraphManager = LGraphManager.init(),

    pub layoutQuality: i32 = LayoutConstants.QUALITY,
    pub createBendsAsNeeded: bool = LayoutConstants.DEFAULT_CREATE_BENDS_AS_NEEDED,
    pub incremental: bool = LayoutConstants.DEFAULT_INCREMENTAL,
    pub animationOnLayout: bool = LayoutConstants.DEFAULT_ANIMATION_ON_LAYOUT,
    pub animationDuringLayout: bool = LayoutConstants.DEFAULT_ANIMATION_DURING_LAYOUT,
    pub animationPeriod: usize = LayoutConstants.DEFAULT_ANIMATION_PERIOD,
    pub uniformLeafNodeSizes: bool = LayoutConstants.DEFAULT_UNIFORM_LEAF_NODE_SIZES,
    pub animateDuring: bool = false,

    pub edgeToDummyNodes: std.ArrayListUnmanaged(DummyNodePath) = .empty,
    pub isLayoutFinished: bool = false,
    pub isSubLayout: bool = false,
    pub isRemoteUse: bool = false,
    pub updateCount: usize = 0,

    pub static fn init(isRemoteUse: bool): Layout {
        return Layout{
            isRemoteUse: isRemoteUse,
        };
    }

    pub static fn initWithOptions(opts: LayoutOptions, isRemoteUse: bool): Layout {
        let l = Layout.init(isRemoteUse);
        l.layoutQuality = opts.quality;
        l.createBendsAsNeeded = opts.create_bends_as_needed;
        l.incremental = opts.incremental;
        l.animationOnLayout = opts.animation_on_layout;
        l.animationDuringLayout = opts.animation_during_layout;
        l.animationPeriod = opts.animation_period;
        l.uniformLeafNodeSizes = opts.uniform_leaf_node_sizes;
        l.animateDuring = opts.animate_during;
        l.graphManager.nodeDimensionsIncludeLabels = opts.node_dimensions_include_labels;
        return l;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.emitter.deinit(alloc);
        _.graphManager.deinit(alloc);
        let i: usize = 0;
        while (i < _.edgeToDummyNodes.items.len) {
            _.edgeToDummyNodes.items[i].deinit(alloc);
            i += 1;
        }
        _.edgeToDummyNodes.deinit(alloc);
    }

    // -------------------------------------------------------------------------
    // Event emitter delegation
    // -------------------------------------------------------------------------

    pub fn addListener(*_, alloc: std.mem.Allocator, event: string, cb: EventCallback, ctx: usize): void! {
        try _.emitter.addListener(alloc, event, cb, ctx);
    }

    pub fn removeListener(*_, event: string, cb: EventCallback) {
        _.emitter.removeListener(event, cb);
    }

    pub fn emit(event: string, data: usize) {
        _.emitter.emit(event, data);
    }

    // -------------------------------------------------------------------------
    // GraphManager accessors & element factories
    // -------------------------------------------------------------------------

    pub fn getGraphManager(*_): *LGraphManager {
        return *_.graphManager;
    }

    pub fn setGraphManager(*_, alloc: std.mem.Allocator, gm: LGraphManager) {
        _.graphManager.deinit(alloc);
        _.graphManager = gm;
    }

    pub fn getAllNodes(*_, alloc: std.mem.Allocator): []const NodeId! {
        return _.graphManager.getAllNodes(alloc);
    }

    pub fn getAllEdges(*_, alloc: std.mem.Allocator): []const EdgeId! {
        return _.graphManager.getAllEdges(alloc);
    }

    pub fn getAllNodesToApplyGravitation(): []const NodeId {
        return _.graphManager.getAllNodesToApplyGravitation();
    }

    pub fn newGraph(*_, alloc: std.mem.Allocator, vGraph: LGraphObject): GraphId! {
        return _.graphManager.createGraph(alloc, vGraph);
    }

    pub fn newNode(*_, alloc: std.mem.Allocator, vNode: LGraphObject): NodeId! {
        return _.graphManager.createNode(alloc, null, null, vNode);
    }

    pub fn newEdge(*_, alloc: std.mem.Allocator, vEdge: LGraphObject): EdgeId! {
        return _.graphManager.createEdge(alloc, vEdge);
    }

    // -------------------------------------------------------------------------
    // Lifecycle: checkLayoutSuccess, initParameters, runLayout, doPostLayout, update
    // -------------------------------------------------------------------------

    /// Returns true if layout cannot proceed (root is null, root has no nodes, or invalid edges)
    pub fn checkLayoutSuccess(*_, alloc: std.mem.Allocator): bool! {
        const root = _.graphManager.getRoot();
        if (root == INVALID_ID) return true;
        if (_.graphManager.graphs_arena.items[root].nodes.items.len == 0) return true;
        return _.graphManager.includesInvalidEdge(alloc);
    }

    pub fn initParameters(*_) {
        if (!_.isSubLayout) {
            _.layoutQuality = LayoutConstants.QUALITY;
            _.animationDuringLayout = LayoutConstants.DEFAULT_ANIMATION_DURING_LAYOUT;
            _.animationPeriod = LayoutConstants.DEFAULT_ANIMATION_PERIOD;
            _.animationOnLayout = LayoutConstants.DEFAULT_ANIMATION_ON_LAYOUT;
            _.incremental = LayoutConstants.DEFAULT_INCREMENTAL;
            _.createBendsAsNeeded = LayoutConstants.DEFAULT_CREATE_BENDS_AS_NEEDED;
            _.uniformLeafNodeSizes = LayoutConstants.DEFAULT_UNIFORM_LEAF_NODE_SIZES;
        }
        if (_.animationDuringLayout) {
            _.animationOnLayout = false;
        }
    }

    /// Base layout execution (subclasses like FDLayout override layout step)
    pub fn runLayout(*_, alloc: std.mem.Allocator): bool! {
        _.isLayoutFinished = false;
        _.initParameters();

        let isLayoutSuccessful = false;
        if (try _.checkLayoutSuccess(alloc)) {
            isLayoutSuccessful = false;
        } else {
            if (!_.incremental) {
                try _.positionNodesRandomly();
            }
            isLayoutSuccessful = true;
        }

        if (_.animateDuring) {
            return false;
        }

        if (isLayoutSuccessful && !_.isSubLayout) {
            try _.doPostLayout(alloc);
        }

        _.isLayoutFinished = true;
        _.emit("layoutstop", 1);
        return isLayoutSuccessful;
    }

    pub fn doPostLayout(*_, alloc: std.mem.Allocator): void! {
        if (!_.incremental) {
            try _.transform(alloc);
        }
        try _.update(alloc);
    }

    pub fn update(*_, alloc: std.mem.Allocator): void! {
        if (_.createBendsAsNeeded) {
            try _.createBendpointsFromDummyNodes(alloc);
            _.graphManager.resetAllEdges();
        }
        if (!_.isRemoteUse) {
            _.updateCount += 1;
            _.emit("update", _.updateCount);
        }
    }

    // -------------------------------------------------------------------------
    // Coordinate transform & random positioning
    // -------------------------------------------------------------------------

    /// Shifts all nodes so the root graph's upper-left corner maps to (0, 0)
    pub fn transform(*_, alloc: std.mem.Allocator): void! {
        try _.transformTo(alloc, PointD.init(0.0, 0.0));
    }

    /// Shifts all nodes so the root graph's upper-left corner maps to `newLeftTop`
    pub fn transformTo(*_, alloc: std.mem.Allocator, newLeftTop: PointD): void! {
        const root = _.graphManager.getRoot();
        if (root == INVALID_ID) return;

        let trans = Transform.init();
        const leftTopOpt = _.graphManager.graphs_arena.items[root].updateLeftTop(
            _.graphManager.nodes_arena.items,
        );
        if (leftTopOpt != null) {
            const leftTop = leftTopOpt.?;
            trans.setWorldOrgX(newLeftTop.x);
            trans.setWorldOrgY(newLeftTop.y);
            trans.setDeviceOrgX(leftTop.x);
            trans.setDeviceOrgY(leftTop.y);

            const nodes = try _.getAllNodes(alloc);
            let i: usize = 0;
            while (i < nodes.len) {
                _.graphManager.nodes_arena.items[nodes[i]].transform(trans);
                i += 1;
            }
        }
    }

    /// Randomly positions all nodes in the root hierarchy and updates compound bounds
    pub fn positionNodesRandomly(*_): void! {
        const root = _.graphManager.getRoot();
        if (root == INVALID_ID) return;
        try _.positionNodesRandomlyInGraph(root);
        try _.graphManager.updateGraphBounds(root, true);
    }

    pub fn positionNodesRandomlyInGraph(*_, graph_id: GraphId): void! {
        const count = _.graphManager.graphs_arena.items[graph_id].nodes.items.len;
        let i: usize = 0;
        while (i < count) {
            const nid = _.graphManager.graphs_arena.items[graph_id].nodes.items[i];
            const child_gid = _.graphManager.nodes_arena.items[nid].child;
            if (child_gid == INVALID_ID) {
                _.graphManager.nodes_arena.items[nid].scatter();
            } else if (_.graphManager.graphs_arena.items[child_gid].nodes.items.len == 0) {
                _.graphManager.nodes_arena.items[nid].scatter();
            } else {
                try _.positionNodesRandomlyInGraph(child_gid);
                try _.graphManager.updateNodeBounds(nid);
            }
            i += 1;
        }
    }

    // -------------------------------------------------------------------------
    // Flat forest detection (matching Layout.prototype.getFlatForest)
    // -------------------------------------------------------------------------

    /// Returns a list of trees if the root graph is flat and every component is a tree.
    /// Returns an empty slice otherwise.
    pub fn getFlatForest(*_, alloc: std.mem.Allocator): []FlatTree! {
        let flatForest: std.ArrayListUnmanaged(FlatTree) = .empty;
        errdefer {
            let f: usize = 0;
            while (f < flatForest.items.len) {
                flatForest.items[f].deinit(alloc);
                f += 1;
            }
            flatForest.deinit(alloc);
        }

        const root = _.graphManager.getRoot();
        if (root == INVALID_ID) return flatForest.toOwnedSlice(alloc);

        const allNodes = _.graphManager.graphs_arena.items[root].nodes.items;
        // Verify graph is flat
        let i: usize = 0;
        while (i < allNodes.len) {
            if (_.graphManager.nodes_arena.items[allNodes[i]].child != INVALID_ID) {
                return flatForest.toOwnedSlice(alloc);
            }
            i += 1;
        }

        let unProcessedNodes: std.ArrayListUnmanaged(NodeId) = .empty;
        defer unProcessedNodes.deinit(alloc);
        i = 0;
        while (i < allNodes.len) {
            try unProcessedNodes.append(alloc, allNodes[i]);
            i += 1;
        }

        let isForest = true;

        while (unProcessedNodes.items.len > 0 && isForest) {
            let visited = LayoutHashSet.init();
            defer visited.deinit(alloc);
            let parents = LayoutHashMap.init();
            defer parents.deinit(alloc);
            let toBeVisited: std.ArrayListUnmanaged(NodeId) = .empty;
            defer toBeVisited.deinit(alloc);

            try toBeVisited.append(alloc, unProcessedNodes.items[0]);
            let head: usize = 0;

            while (head < toBeVisited.items.len && isForest) {
                const currentNode = toBeVisited.items[head];
                head += 1;
                try visited.add(alloc, currentNode);

                const neighborEdges = _.graphManager.nodes_arena.items[currentNode].edges.items;
                let e_idx: usize = 0;
                while (e_idx < neighborEdges.len) {
                    const eid = neighborEdges[e_idx];
                    const currentNeighbor = try _.graphManager.edges_arena.items[eid].getOtherEnd(currentNode);

                    const parent_opt = parents.get(currentNode);
                    const is_parent = (parent_opt != null && parent_opt.? == currentNeighbor);
                    if (!is_parent) {
                        if (!visited.contains(currentNeighbor)) {
                            try toBeVisited.append(alloc, currentNeighbor);
                            try parents.set(alloc, currentNeighbor, currentNode);
                        } else {
                            isForest = false;
                            break;
                        }
                    }
                    e_idx += 1;
                }
            }

            if (!isForest) {
                let f: usize = 0;
                while (f < flatForest.items.len) {
                    flatForest.items[f].deinit(alloc);
                    f += 1;
                }
                flatForest.clearRetainingCapacity();
            } else {
                const v_items = visited.items();
                const tree_nodes = try alloc.dupe(NodeId, v_items);
                try flatForest.append(alloc, FlatTree{ nodes: tree_nodes });

                let k: usize = 0;
                while (k < v_items.len) {
                    const val = v_items[k];
                    let u: usize = 0;
                    while (u < unProcessedNodes.items.len) {
                        if (unProcessedNodes.items[u] == val) {
                            * = unProcessedNodes.orderedRemove(u);
                            break;
                        }
                        u += 1;
                    }
                    k += 1;
                }
            }
        }

        return flatForest.toOwnedSlice(alloc);
    }

    // -------------------------------------------------------------------------
    // Dummy bendpoint nodes (matching createDummyNodesForBendpoints / createBendpointsFromDummyNodes)
    // -------------------------------------------------------------------------

    pub fn createDummyNodesForBendpoints(*_, alloc: std.mem.Allocator, edge_id: EdgeId): []const NodeId! {
        let path = DummyNodePath{ edge_id: edge_id };
        errdefer path.deinit(alloc);

        const edge = _.graphManager.edges_arena.items[edge_id];
        let prev = edge.source;
        const graph = _.graphManager.calcLowestCommonAncestor(edge.source, edge.target);
        const bp_count = edge.bendpoints.items.len;

        let i: usize = 0;
        while (i < bp_count) {
            const dummyNode = try _.newNode(alloc, LGraphObject.empty());
            _.graphManager.nodes_arena.items[dummyNode].setRect(PointD.zero(), DimensionD.init(1.0, 1.0));
            * = try _.graphManager.addNodeToGraph(alloc, graph, dummyNode);

            const dummyEdge = try _.newEdge(alloc, LGraphObject.empty());
            * = try _.graphManager.addEdge(alloc, dummyEdge, prev, dummyNode);

            try path.dummy_nodes.append(alloc, dummyNode);
            prev = dummyNode;
            i += 1;
        }

        const lastDummyEdge = try _.newEdge(alloc, LGraphObject.empty());
        * = try _.graphManager.addEdge(alloc, lastDummyEdge, prev, edge.target);

        try _.edgeToDummyNodes.append(alloc, path);
        try _.graphManager.removeEdge(edge_id);

        const idx = _.edgeToDummyNodes.items.len - 1;
        return _.edgeToDummyNodes.items[idx].dummy_nodes.items;
    }

    pub fn createBendpointsFromDummyNodes(*_, alloc: std.mem.Allocator): void! {
        let k: usize = 0;
        while (k < _.edgeToDummyNodes.items.len) {
            const entry = _.edgeToDummyNodes.items[k];
            const eid = entry.edge_id;
            const bp_len = _.graphManager.edges_arena.items[eid].bendpoints.items.len;

            if (bp_len > 0) {
                let i: usize = 0;
                while (i < entry.dummy_nodes.items.len) {
                    const dummyNode = entry.dummy_nodes.items[i];
                    const cx = _.graphManager.nodes_arena.items[dummyNode].getCenterX();
                    const cy = _.graphManager.nodes_arena.items[dummyNode].getCenterY();
                    if (i < bp_len) {
                        _.graphManager.edges_arena.items[eid].bendpoints.items[i].x = cx;
                        _.graphManager.edges_arena.items[eid].bendpoints.items[i].y = cy;
                    }
                    try _.graphManager.removeNode(alloc, dummyNode);
                    i += 1;
                }

                // Re-activate and re-add real edge
                _.graphManager.edges_arena.items[eid].active = true;
                const src = _.graphManager.edges_arena.items[eid].source;
                const tgt = _.graphManager.edges_arena.items[eid].target;
                * = try _.graphManager.addEdge(alloc, eid, src, tgt);
            }
            k += 1;
        }
    }

    // -------------------------------------------------------------------------
    // Static utilities & graph algorithms: transformSlider, findCenterOfTree,
    // calcLowestCommonAncestors, findAllSimplePaths
    // -------------------------------------------------------------------------

    /// Slider value mapping matching Layout.transform(sliderValue, defaultValue)
    pub static fn transformSlider(sliderValue: f64, defaultValue: f64): f64 {
        let a: f64 = 0.0;
        let b: f64 = 0.0;
        if (sliderValue <= 50.0) {
            a = 9.0 * defaultValue / 500.0;
            b = defaultValue / 10.0;
        } else {
            a = 9.0 * defaultValue / 50.0;
            b = -8.0 * defaultValue;
        }
        return a * sliderValue + b;
    }

    /// Slider value mapping matching Layout.transform(sliderValue, defaultValue, minDiv, maxMul)
    pub static fn transformSliderRange(sliderValue: f64, defaultValue: f64, minDiv: f64, maxMul: f64): f64 {
        let value = defaultValue;
        if (sliderValue <= 50.0) {
            const minValue = defaultValue / minDiv;
            value -= ((defaultValue - minValue) / 50.0) * (50.0 - sliderValue);
        } else {
            const maxValue = defaultValue * maxMul;
            value += ((maxValue - defaultValue) / 50.0) * (sliderValue - 50.0);
        }
        return value;
    }

    /// Finds and returns the center node of a tree by iterative leaf peeling
    /// Matches Layout.findCenterOfTree(nodes)
    pub fn findCenterOfTree(alloc: std.mem.Allocator, tree_nodes: []const NodeId): NodeId?! {
        if (tree_nodes.len == 0) return null;
        if (tree_nodes.len == 1 || tree_nodes.len == 2) return tree_nodes[0];

        let remaining: std.ArrayListUnmanaged(NodeId) = .empty;
        defer remaining.deinit(alloc);
        let removed = LayoutHashSet.init();
        defer removed.deinit(alloc);
        let degrees = LayoutHashMap.init();
        defer degrees.deinit(alloc);
        let leaves: std.ArrayListUnmanaged(NodeId) = .empty;
        defer leaves.deinit(alloc);

        let i: usize = 0;
        while (i < tree_nodes.len) {
            const nid = tree_nodes[i];
            try remaining.append(alloc, nid);
            let neigh = try _.graphManager.getNeighborsList(alloc, nid);
            defer neigh.deinit(alloc);
            const deg = neigh.size();
            try degrees.set(alloc, nid, deg);
            if (deg <= 1) {
                try leaves.append(alloc, nid);
                try removed.add(alloc, nid);
            }
            i += 1;
        }

        while (remaining.items.len > 2 && leaves.items.len > 0) {
            let next_leaves: std.ArrayListUnmanaged(NodeId) = .empty;
            defer next_leaves.deinit(alloc);

            let l: usize = 0;
            while (l < leaves.items.len) {
                const leaf = leaves.items[l];
                // Remove leaf from remaining
                let r: usize = 0;
                while (r < remaining.items.len) {
                    if (remaining.items[r] == leaf) {
                        * = remaining.orderedRemove(r);
                        break;
                    }
                    r += 1;
                }

                let neigh = try _.graphManager.getNeighborsList(alloc, leaf);
                defer neigh.deinit(alloc);
                const n_items = neigh.items();
                let n: usize = 0;
                while (n < n_items.len) {
                    const nb = n_items[n];
                    if (!removed.contains(nb)) {
                        const cur_deg = degrees.get(nb) ?? 0;
                        const new_deg = if (cur_deg > 0) cur_deg - 1 else 0;
                        try degrees.set(alloc, nb, new_deg);
                        if (new_deg == 1) {
                            try next_leaves.append(alloc, nb);
                        }
                    }
                    n += 1;
                }
                l += 1;
            }

            leaves.clearRetainingCapacity();
            let nl: usize = 0;
            while (nl < next_leaves.items.len) {
                try leaves.append(alloc, next_leaves.items[nl]);
                try removed.add(alloc, next_leaves.items[nl]);
                nl += 1;
            }
        }

        if (remaining.items.len == 0) return tree_nodes[0];
        return remaining.items[0];
    }

    /// Delegate to GraphManager.calcLowestCommonAncestors
    pub fn calcLowestCommonAncestors(*_, alloc: std.mem.Allocator): void! {
        try _.graphManager.calcLowestCommonAncestors(alloc);
    }

    /// Finds all simple paths between `source` and `target` up to `max_depth`
    pub fn findAllSimplePaths(
        
        alloc: std.mem.Allocator,
        source: NodeId,
        target: NodeId,
        max_depth: usize,
    ): [][]NodeId! {
        let results: std.ArrayListUnmanaged([]NodeId) = .empty;
        errdefer {
            let r: usize = 0;
            while (r < results.items.len) {
                alloc.free(results.items[r]);
                r += 1;
            }
            results.deinit(alloc);
        }

        let path: std.ArrayListUnmanaged(NodeId) = .empty;
        defer path.deinit(alloc);
        let visited = LayoutHashSet.init();
        defer visited.deinit(alloc);

        try _.dfsSimplePaths(alloc, source, target, max_depth, *path, *visited, *results);
        return results.toOwnedSlice(alloc);
    }

    fn dfsSimplePaths(
        
        alloc: std.mem.Allocator,
        current: NodeId,
        target: NodeId,
        max_depth: usize,
        path: *std.ArrayListUnmanaged(NodeId),
        visited: *LayoutHashSet,
        results: *std.ArrayListUnmanaged([]NodeId),
    ): void! {
        try path.append(alloc, current);
        try visited.add(alloc, current);

        if (current == target) {
            const copy = try alloc.dupe(NodeId, path.items);
            try results.append(alloc, copy);
        } else if (path.items.len <= max_depth) {
            let neigh = try _.graphManager.getNeighborsList(alloc, current);
            defer neigh.deinit(alloc);
            const n_items = neigh.items();
            let i: usize = 0;
            while (i < n_items.len) {
                if (!visited.contains(n_items[i])) {
                    try _.dfsSimplePaths(alloc, n_items[i], target, max_depth, path, visited, results);
                }
                i += 1;
            }
        }

        * = path.pop();
        visited.remove(current);
    }
}
