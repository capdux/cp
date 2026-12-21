// packages/layout-base/src/graph_manager.cp
// LGraphManager: arena-backed compound graph manager for hierarchy, LCA, depths, bounds, and connectivity
// Faithful port of src/LGraphManager.js + cross-object methods from LGraph.js, LNode.js, LEdge.js

const std = @import("std");
import { ManagedVec } from "cap:col";

import {
    LayoutError,
    Integer,
    LayoutConstants,
} from "./constants.cp";
import {
    DimensionD,
    Point,
    PointD,
    RectangleD,
} from "./geometry.cp";
import {
    LinkedList,
    LayoutHashSet,
} from "./collections.cp";
import {
    NodeId,
    EdgeId,
    GraphId,
    INVALID_ID,
    LGraphObject,
    LNode,
    LEdge,
} from "./graph_elements.cp";
import { LGraph } from "./graph.cp";

/// Compound graph manager owning all graphs, nodes, and edges.
/// Matches src/LGraphManager.js while providing safe, leak-free arena indexing.
pub struct LGraphManager {
    pub graphs_arena: std.ArrayListUnmanaged(LGraph) = .empty,
    pub nodes_arena: std.ArrayListUnmanaged(LNode) = .empty,
    pub edges_arena: std.ArrayListUnmanaged(LEdge) = .empty,

    /// Active graph IDs registered in this manager (mirrors LGraphManager.graphs)
    pub graphs: std.ArrayListUnmanaged(GraphId) = .empty,
    /// Inter-graph edge IDs (mirrors LGraphManager.edges)
    pub edges: std.ArrayListUnmanaged(EdgeId) = .empty,
    /// Root graph ID
    pub rootGraph: GraphId = INVALID_ID,

    /// Cached lists (invalidated via resetAllNodes / resetAllEdges / resetAllNodesToApplyGravitation)
    pub allNodes: std.ArrayListUnmanaged(NodeId) = .empty,
    pub allNodesValid: bool = false,
    pub allEdges: std.ArrayListUnmanaged(EdgeId) = .empty,
    pub allEdgesValid: bool = false,
    pub allNodesToApplyGravitation: std.ArrayListUnmanaged(NodeId) = .empty,
    pub hasGravitationNodes: bool = false,

    /// Whether node dimensions include labels when computing compound bounds
    pub nodeDimensionsIncludeLabels: bool = LayoutConstants.NODE_DIMENSIONS_INCLUDE_LABELS,

    pub static fn init(): LGraphManager {
        return LGraphManager{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.graphs_arena.items.len) {
            _.graphs_arena.items[i].deinit(alloc);
            i += 1;
        }
        _.graphs_arena.deinit(alloc);

        i = 0;
        while (i < _.nodes_arena.items.len) {
            _.nodes_arena.items[i].deinit(alloc);
            i += 1;
        }
        _.nodes_arena.deinit(alloc);

        i = 0;
        while (i < _.edges_arena.items.len) {
            _.edges_arena.items[i].deinit(alloc);
            i += 1;
        }
        _.edges_arena.deinit(alloc);

        _.graphs.deinit(alloc);
        _.edges.deinit(alloc);
        _.allNodes.deinit(alloc);
        _.allEdges.deinit(alloc);
        _.allNodesToApplyGravitation.deinit(alloc);
    }

    // -------------------------------------------------------------------------
    // Arena factory & accessor methods
    // -------------------------------------------------------------------------

    pub fn createGraph(*_, alloc: std.mem.Allocator, vGraph: LGraphObject): GraphId! {
        const id: GraphId = _.graphs_arena.items.len;
        try _.graphs_arena.append(alloc, LGraph.init(id, INVALID_ID, vGraph));
        return id;
    }

    pub fn createNode(*_, alloc: std.mem.Allocator, loc: PointD?, size: DimensionD?, vNode: LGraphObject): NodeId! {
        const id: NodeId = _.nodes_arena.items.len;
        try _.nodes_arena.append(alloc, LNode.init(id, loc, size, vNode));
        return id;
    }

    pub fn createEdge(*_, alloc: std.mem.Allocator, vEdge: LGraphObject): EdgeId! {
        const id: EdgeId = _.edges_arena.items.len;
        try _.edges_arena.append(alloc, LEdge.init(id, INVALID_ID, INVALID_ID, vEdge));
        return id;
    }

    pub fn getGraph(graph_id: GraphId): LGraph! {
        if (graph_id >= _.graphs_arena.items.len) return LayoutError.InvalidGraph;
        return _.graphs_arena.items[graph_id];
    }

    pub fn getGraphPtr(*_, graph_id: GraphId): *LGraph! {
        if (graph_id >= _.graphs_arena.items.len) return LayoutError.InvalidGraph;
        return *_.graphs_arena.items[graph_id];
    }

    pub fn getNode(node_id: NodeId): LNode! {
        if (node_id >= _.nodes_arena.items.len) return LayoutError.InvalidNode;
        return _.nodes_arena.items[node_id];
    }

    pub fn getNodePtr(*_, node_id: NodeId): *LNode! {
        if (node_id >= _.nodes_arena.items.len) return LayoutError.InvalidNode;
        return *_.nodes_arena.items[node_id];
    }

    pub fn getEdge(edge_id: EdgeId): LEdge! {
        if (edge_id >= _.edges_arena.items.len) return LayoutError.InvalidEdge;
        return _.edges_arena.items[edge_id];
    }

    pub fn getEdgePtr(*_, edge_id: EdgeId): *LEdge! {
        if (edge_id >= _.edges_arena.items.len) return LayoutError.InvalidEdge;
        return *_.edges_arena.items[edge_id];
    }

    pub fn containsGraph(graph_id: GraphId): bool {
        let i: usize = 0;
        while (i < _.graphs.items.len) {
            if (_.graphs.items[i] == graph_id) return true;
            i += 1;
        }
        return false;
    }

    pub fn indexOfGraph(graph_id: GraphId): usize? {
        let i: usize = 0;
        while (i < _.graphs.items.len) {
            if (_.graphs.items[i] == graph_id) return i;
            i += 1;
        }
        return null;
    }

    pub fn indexOfInterGraphEdge(edge_id: EdgeId): usize? {
        let i: usize = 0;
        while (i < _.edges.items.len) {
            if (_.edges.items[i] == edge_id) return i;
            i += 1;
        }
        return null;
    }

    // -------------------------------------------------------------------------
    // Root graph & topology mutation (matching LGraphManager.js)
    // -------------------------------------------------------------------------

    pub fn addRoot(*_, alloc: std.mem.Allocator): GraphId! {
        const ngraph = try _.createGraph(alloc, LGraphObject.empty());
        const nnode = try _.createNode(alloc, null, null, LGraphObject.init(0, "Root node"));
        const root = try _.addGraph(alloc, ngraph, nnode);
        try _.setRootGraph(alloc, root);
        return _.rootGraph;
    }

    pub fn getRoot(): GraphId {
        return _.rootGraph;
    }

    pub fn setRootGraph(*_, alloc: std.mem.Allocator, graph_id: GraphId): void! {
        if (graph_id == INVALID_ID) {
            _.rootGraph = INVALID_ID;
            return;
        }
        if (!_.containsGraph(graph_id)) {
            return LayoutError.GraphNotInManager;
        }
        _.rootGraph = graph_id;
        if (_.graphs_arena.items[graph_id].parent == INVALID_ID) {
            const root_node = try _.createNode(alloc, null, null, LGraphObject.init(0, "Root node"));
            _.graphs_arena.items[graph_id].parent = root_node;
            _.nodes_arena.items[root_node].child = graph_id;
        }
    }

    /// Add a child graph attached to a parent node (compound hierarchy)
    pub fn addGraph(*_, alloc: std.mem.Allocator, newGraph: GraphId, parentNode: NodeId): GraphId! {
        if (newGraph >= _.graphs_arena.items.len) return LayoutError.InvalidGraph;
        if (parentNode >= _.nodes_arena.items.len) return LayoutError.ParentNodeIsNull;
        if (_.containsGraph(newGraph)) return LayoutError.GraphAlreadyInManager;

        if (_.graphs_arena.items[newGraph].parent != INVALID_ID) {
            return LayoutError.AlreadyHasParent;
        }
        if (_.nodes_arena.items[parentNode].child != INVALID_ID) {
            return LayoutError.AlreadyHasChild;
        }

        try _.graphs.append(alloc, newGraph);
        _.graphs_arena.items[newGraph].parent = parentNode;
        _.nodes_arena.items[parentNode].child = newGraph;
        _.resetAllNodes();
        _.resetAllEdges();
        return newGraph;
    }

    /// Add a node to an existing graph (mirrors LGraph.add(newNode))
    pub fn addNodeToGraph(*_, alloc: std.mem.Allocator, graph_id: GraphId, node_id: NodeId): NodeId! {
        if (graph_id >= _.graphs_arena.items.len || !_.containsGraph(graph_id)) {
            return LayoutError.GraphNotInManager;
        }
        if (node_id >= _.nodes_arena.items.len) {
            return LayoutError.InvalidNode;
        }
        try _.graphs_arena.items[graph_id].addNodeId(alloc, node_id);
        _.nodes_arena.items[node_id].owner = graph_id;
        _.resetAllNodes();
        return node_id;
    }

    /// Convenience: create a node and add it directly to `graph_id`
    pub fn addNewNode(
        *_,
        alloc: std.mem.Allocator,
        graph_id: GraphId,
        loc: PointD?,
        size: DimensionD?,
        vNode: LGraphObject,
    ): NodeId! {
        const nid = try _.createNode(alloc, loc, size, vNode);
        return _.addNodeToGraph(alloc, graph_id, nid);
    }

    /// Add an edge between sourceNode and targetNode (handles both intra-graph and inter-graph)
    pub fn addEdge(*_, alloc: std.mem.Allocator, newEdge: EdgeId, sourceNode: NodeId, targetNode: NodeId): EdgeId! {
        if (newEdge >= _.edges_arena.items.len) return LayoutError.InvalidEdge;
        if (sourceNode >= _.nodes_arena.items.len || targetNode >= _.nodes_arena.items.len) {
            return LayoutError.InvalidNode;
        }

        const sourceGraph = _.nodes_arena.items[sourceNode].owner;
        const targetGraph = _.nodes_arena.items[targetNode].owner;

        if (sourceGraph == INVALID_ID || !_.containsGraph(sourceGraph)) {
            return LayoutError.GraphNotInManager;
        }
        if (targetGraph == INVALID_ID || !_.containsGraph(targetGraph)) {
            return LayoutError.GraphNotInManager;
        }

        _.edges_arena.items[newEdge].source = sourceNode;
        _.edges_arena.items[newEdge].target = targetNode;

        if (sourceGraph == targetGraph) {
            // Intra-graph edge
            _.edges_arena.items[newEdge].isInterGraph = false;
            try _.graphs_arena.items[sourceGraph].addEdgeId(alloc, newEdge);
            try _.nodes_arena.items[sourceNode].edges.append(alloc, newEdge);
            if (targetNode != sourceNode) {
                try _.nodes_arena.items[targetNode].edges.append(alloc, newEdge);
            }
        } else {
            // Inter-graph edge
            _.edges_arena.items[newEdge].isInterGraph = true;
            if (_.indexOfInterGraphEdge(newEdge) != null) {
                return LayoutError.EdgeAlreadyInList;
            }
            try _.edges.append(alloc, newEdge);
            if (_.nodes_arena.items[sourceNode].hasEdge(newEdge) || _.nodes_arena.items[targetNode].hasEdge(newEdge)) {
                return LayoutError.EdgeAlreadyInList;
            }
            try _.nodes_arena.items[sourceNode].edges.append(alloc, newEdge);
            try _.nodes_arena.items[targetNode].edges.append(alloc, newEdge);
        }

        _.resetAllEdges();
        return newEdge;
    }

    /// Convenience: create an edge and add it between sourceNode and targetNode
    pub fn addNewEdge(*_, alloc: std.mem.Allocator, sourceNode: NodeId, targetNode: NodeId, vEdge: LGraphObject): EdgeId! {
        const eid = try _.createEdge(alloc, vEdge);
        return _.addEdge(alloc, eid, sourceNode, targetNode);
    }

    /// Remove an edge (automatically handles intra-graph and inter-graph edges)
    pub fn removeEdge(*_, edge_id: EdgeId): void! {
        if (edge_id >= _.edges_arena.items.len) return LayoutError.InvalidEdge;
        const edge = _.edges_arena.items[edge_id];
        if (edge.source == INVALID_ID || edge.target == INVALID_ID) {
            return LayoutError.InvalidNode;
        }

        const removed_src = _.nodes_arena.items[edge.source].removeEdgeId(edge_id);
        if (!removed_src) return LayoutError.EdgeNotInList;

        if (edge.target != edge.source) {
            const removed_tgt = _.nodes_arena.items[edge.target].removeEdgeId(edge_id);
            if (!removed_tgt) return LayoutError.EdgeNotInList;
        }

        if (edge.isInterGraph) {
            const idx = _.indexOfInterGraphEdge(edge_id);
            if (idx == null) return LayoutError.EdgeNotInList;
            * = _.edges.orderedRemove(idx.?);
        } else {
            const owner_graph = _.nodes_arena.items[edge.source].owner;
            if (owner_graph == INVALID_ID) return LayoutError.InvalidOwnerGraph;
            try _.graphs_arena.items[owner_graph].removeEdgeId(edge_id);
        }

        _.edges_arena.items[edge_id].active = false;
        _.resetAllEdges();
    }

    /// Remove a node from its owner graph (first removes all incident edges)
    pub fn removeNode(*_, alloc: std.mem.Allocator, node_id: NodeId): void! {
        if (node_id >= _.nodes_arena.items.len) return LayoutError.InvalidNode;
        const owner_graph = _.nodes_arena.items[node_id].owner;
        if (owner_graph == INVALID_ID || !_.containsGraph(owner_graph)) {
            return LayoutError.InvalidOwnerGraph;
        }

        // Copy incident edges before removing
        const edge_count = _.nodes_arena.items[node_id].edges.items.len;
        const edges_copy = try unsafe { alloc.alloc(EdgeId, edge_count) };
        defer { unsafe { alloc.free(edges_copy); } }
        if (edge_count > 0) {
            @memcpy(edges_copy, _.nodes_arena.items[node_id].edges.items);
        }

        let i: usize = 0;
        while (i < edges_copy.len) {
            try _.removeEdge(edges_copy[i]);
            i += 1;
        }

        try _.graphs_arena.items[owner_graph].removeNodeId(node_id);
        _.nodes_arena.items[node_id].owner = INVALID_ID;
        _.nodes_arena.items[node_id].active = false;
        _.resetAllNodes();
    }

    /// Remove a graph from this manager (removes its edges and nodes first)
    pub fn removeGraph(*_, alloc: std.mem.Allocator, graph_id: GraphId): void! {
        if (!_.containsGraph(graph_id)) return LayoutError.GraphNotInManager;

        // Remove intra-graph edges
        const e_count = _.graphs_arena.items[graph_id].edges.items.len;
        const e_copy = try unsafe { alloc.alloc(EdgeId, e_count) };
        defer { unsafe { alloc.free(e_copy); } }
        if (e_count > 0) {
            @memcpy(e_copy, _.graphs_arena.items[graph_id].edges.items);
        }
        let i: usize = 0;
        while (i < e_copy.len) {
            try _.removeEdge(e_copy[i]);
            i += 1;
        }

        // Remove nodes
        const n_count = _.graphs_arena.items[graph_id].nodes.items.len;
        const n_copy = try unsafe { alloc.alloc(NodeId, n_count) };
        defer { unsafe { alloc.free(n_copy); } }
        if (n_count > 0) {
            @memcpy(n_copy, _.graphs_arena.items[graph_id].nodes.items);
        }
        i = 0;
        while (i < n_copy.len) {
            try _.removeNode(alloc, n_copy[i]);
            i += 1;
        }

        if (graph_id == _.rootGraph) {
            _.rootGraph = INVALID_ID;
        }

        const idx = _.indexOfGraph(graph_id);
        if (idx != null) {
            * = _.graphs.orderedRemove(idx.?);
        }

        const parent_id = _.graphs_arena.items[graph_id].parent;
        if (parent_id != INVALID_ID && parent_id < _.nodes_arena.items.len) {
            _.nodes_arena.items[parent_id].child = INVALID_ID;
        }
        _.graphs_arena.items[graph_id].parent = INVALID_ID;
        _.graphs_arena.items[graph_id].active = false;
        _.resetAllNodes();
        _.resetAllEdges();
    }

    // -------------------------------------------------------------------------
    // Cached collection getters & resets
    // -------------------------------------------------------------------------

    pub fn getGraphs(): []const GraphId {
        return _.graphs.items;
    }

    pub fn getInterGraphEdges(): []const EdgeId {
        return _.edges.items;
    }

    pub fn getAllNodes(*_, alloc: std.mem.Allocator): []const NodeId! {
        if (!_.allNodesValid) {
            _.allNodes.clearRetainingCapacity();
            let i: usize = 0;
            while (i < _.graphs.items.len) {
                const gid = _.graphs.items[i];
                const gnodes = _.graphs_arena.items[gid].nodes.items;
                let j: usize = 0;
                while (j < gnodes.len) {
                    try _.allNodes.append(alloc, gnodes[j]);
                    j += 1;
                }
                i += 1;
            }
            _.allNodesValid = true;
        }
        return _.allNodes.items;
    }

    pub fn resetAllNodes(*_) {
        _.allNodesValid = false;
    }

    pub fn getAllEdges(*_, alloc: std.mem.Allocator): []const EdgeId! {
        if (!_.allEdgesValid) {
            _.allEdges.clearRetainingCapacity();
            let i: usize = 0;
            while (i < _.graphs.items.len) {
                const gid = _.graphs.items[i];
                const gedges = _.graphs_arena.items[gid].edges.items;
                let j: usize = 0;
                while (j < gedges.len) {
                    try _.allEdges.append(alloc, gedges[j]);
                    j += 1;
                }
                i += 1;
            }
            i = 0;
            while (i < _.edges.items.len) {
                try _.allEdges.append(alloc, _.edges.items[i]);
                i += 1;
            }
            _.allEdgesValid = true;
        }
        return _.allEdges.items;
    }

    pub fn resetAllEdges(*_) {
        _.allEdgesValid = false;
    }

    pub fn resetAllNodesToApplyGravitation(*_) {
        _.allNodesToApplyGravitation.clearRetainingCapacity();
        _.hasGravitationNodes = false;
    }

    pub fn getAllNodesToApplyGravitation(): []const NodeId {
        return _.allNodesToApplyGravitation.items;
    }

    pub fn setAllNodesToApplyGravitation(*_, alloc: std.mem.Allocator, nodeList: []const NodeId): void! {
        if (_.hasGravitationNodes) {
            return LayoutError.AssertFailed;
        }
        _.allNodesToApplyGravitation.clearRetainingCapacity();
        let i: usize = 0;
        while (i < nodeList.len) {
            try _.allNodesToApplyGravitation.append(alloc, nodeList[i]);
            i += 1;
        }
        _.hasGravitationNodes = true;
    }

    // -------------------------------------------------------------------------
    // Hierarchy, Ancestor, LCA, Inclusion Depth, and Invalid Edge checks
    // -------------------------------------------------------------------------

    pub fn getNodeParent(node_id: NodeId): NodeId {
        if (node_id >= _.nodes_arena.items.len) return INVALID_ID;
        const owner = _.nodes_arena.items[node_id].owner;
        if (owner == INVALID_ID || owner >= _.graphs_arena.items.len) return INVALID_ID;
        return _.graphs_arena.items[owner].parent;
    }

    /// Returns true if firstNode == secondNode or one is an ancestor of the other
    pub fn isOneAncestorOfOther(firstNode: NodeId, secondNode: NodeId): bool! {
        if (firstNode >= _.nodes_arena.items.len || secondNode >= _.nodes_arena.items.len) {
            return LayoutError.AssertFailed;
        }
        if (firstNode == secondNode) {
            return true;
        }

        // Is secondNode an ancestor of firstNode?
        let ownerGraph = _.nodes_arena.items[firstNode].owner;
        while (ownerGraph != INVALID_ID && ownerGraph < _.graphs_arena.items.len) {
            const parentNode = _.graphs_arena.items[ownerGraph].parent;
            if (parentNode == INVALID_ID) break;
            if (parentNode == secondNode) return true;
            ownerGraph = _.nodes_arena.items[parentNode].owner;
        }

        // Is firstNode an ancestor of secondNode?
        ownerGraph = _.nodes_arena.items[secondNode].owner;
        while (ownerGraph != INVALID_ID && ownerGraph < _.graphs_arena.items.len) {
            const parentNode = _.graphs_arena.items[ownerGraph].parent;
            if (parentNode == INVALID_ID) break;
            if (parentNode == firstNode) return true;
            ownerGraph = _.nodes_arena.items[parentNode].owner;
        }

        return false;
    }

    /// Computes LCA, sourceInLca, and targetInLca for every edge in the graph manager
    pub fn calcLowestCommonAncestors(*_, alloc: std.mem.Allocator): void! {
        const all_edges = try _.getAllEdges(alloc);
        let i: usize = 0;
        while (i < all_edges.len) {
            const eid = all_edges[i];
            const sourceNode = _.edges_arena.items[eid].source;
            const targetNode = _.edges_arena.items[eid].target;

            _.edges_arena.items[eid].lca = INVALID_ID;
            _.edges_arena.items[eid].sourceInLca = sourceNode;
            _.edges_arena.items[eid].targetInLca = targetNode;

            if (sourceNode == targetNode) {
                _.edges_arena.items[eid].lca = _.nodes_arena.items[sourceNode].owner;
                i += 1;
                continue;
            }

            let sourceAncestorGraph = _.nodes_arena.items[sourceNode].owner;

            while (_.edges_arena.items[eid].lca == INVALID_ID) {
                _.edges_arena.items[eid].targetInLca = targetNode;
                let targetAncestorGraph = _.nodes_arena.items[targetNode].owner;

                while (_.edges_arena.items[eid].lca == INVALID_ID) {
                    if (targetAncestorGraph == sourceAncestorGraph) {
                        _.edges_arena.items[eid].lca = targetAncestorGraph;
                        break;
                    }
                    if (targetAncestorGraph == _.rootGraph) {
                        break;
                    }
                    const next_target = _.graphs_arena.items[targetAncestorGraph].parent;
                    _.edges_arena.items[eid].targetInLca = next_target;
                    targetAncestorGraph = _.nodes_arena.items[next_target].owner;
                }

                if (sourceAncestorGraph == _.rootGraph) {
                    break;
                }

                if (_.edges_arena.items[eid].lca == INVALID_ID) {
                    const next_source = _.graphs_arena.items[sourceAncestorGraph].parent;
                    _.edges_arena.items[eid].sourceInLca = next_source;
                    sourceAncestorGraph = _.nodes_arena.items[next_source].owner;
                }
            }

            if (_.edges_arena.items[eid].lca == INVALID_ID) {
                return LayoutError.AssertFailed;
            }
            i += 1;
        }
    }

    /// Calculates the lowest common ancestor graph of two nodes
    pub fn calcLowestCommonAncestor(firstNode: NodeId, secondNode: NodeId): GraphId {
        if (firstNode == secondNode) {
            return _.nodes_arena.items[firstNode].owner;
        }
        let firstOwnerGraph = _.nodes_arena.items[firstNode].owner;

        while (firstOwnerGraph != INVALID_ID) {
            let secondOwnerGraph = _.nodes_arena.items[secondNode].owner;
            while (secondOwnerGraph != INVALID_ID) {
                if (secondOwnerGraph == firstOwnerGraph) {
                    return secondOwnerGraph;
                }
                const p2 = _.graphs_arena.items[secondOwnerGraph].parent;
                if (p2 == INVALID_ID) break;
                secondOwnerGraph = _.nodes_arena.items[p2].owner;
            }
            const p1 = _.graphs_arena.items[firstOwnerGraph].parent;
            if (p1 == INVALID_ID) break;
            firstOwnerGraph = _.nodes_arena.items[p1].owner;
        }

        return firstOwnerGraph;
    }

    /// Recursively computes inclusion tree depths starting from root (depth = 1)
    pub fn calcInclusionTreeDepths(*_) {
        if (_.rootGraph == INVALID_ID) return;
        _.calcInclusionTreeDepthsFrom(_.rootGraph, 1);
    }

    pub fn calcInclusionTreeDepthsFrom(*_, graph_id: GraphId, depth: i32) {
        const node_count = _.graphs_arena.items[graph_id].nodes.items.len;
        let i: usize = 0;
        while (i < node_count) {
            const nid = _.graphs_arena.items[graph_id].nodes.items[i];
            _.nodes_arena.items[nid].inclusionTreeDepth = depth;
            const child_gid = _.nodes_arena.items[nid].child;
            if (child_gid != INVALID_ID) {
                _.calcInclusionTreeDepthsFrom(child_gid, depth + 1);
            }
            i += 1;
        }
    }

    pub fn getGraphInclusionTreeDepth(graph_id: GraphId): i32! {
        if (graph_id == _.rootGraph) {
            return 1;
        }
        const parent_id = _.graphs_arena.items[graph_id].parent;
        if (parent_id == INVALID_ID) return LayoutError.AssertFailed;
        return _.nodes_arena.items[parent_id].getInclusionTreeDepth();
    }

    /// Removes any invalid inter-graph edges where one endpoint is an ancestor of the other.
    /// Matches LGraphManager.includesInvalidEdge() (clears invalid edges and returns false).
    pub fn includesInvalidEdge(*_, alloc: std.mem.Allocator): bool! {
        let edgesToRemove = ManagedVec<EdgeId>.init(alloc);

        let i: usize = 0;
        while (i < _.edges.items.len) {
            const eid = _.edges.items[i];
            const e = _.edges_arena.items[eid];
            if (try _.isOneAncestorOfOther(e.source, e.target)) {
                try edgesToRemove.push(eid);
            }
            i += 1;
        }

        i = 0;
        while (i < edgesToRemove.items.len) {
            try _.removeEdge(edgesToRemove.items[i]);
            i += 1;
        }

        return false;
    }

    // -------------------------------------------------------------------------
    // Node/Edge/Graph queries & recursive bounds / estimatedSize / connectivity
    // -------------------------------------------------------------------------

    pub fn getOtherEndInGraph(edge_id: EdgeId, node_id: NodeId, graph_id: GraphId): NodeId?! {
        let otherEnd = try _.edges_arena.items[edge_id].getOtherEnd(node_id);
        const root = _.rootGraph;

        while (true) {
            const otherOwner = _.nodes_arena.items[otherEnd].owner;
            if (otherOwner == graph_id) {
                return otherEnd;
            }
            if (otherOwner == root || otherOwner == INVALID_ID) {
                break;
            }
            const nextParent = _.graphs_arena.items[otherOwner].parent;
            if (nextParent == INVALID_ID) break;
            otherEnd = nextParent;
        }
        return null;
    }

    pub fn getEdgeListToNode(alloc: std.mem.Allocator, from_node: NodeId, to_node: NodeId): []EdgeId! {
        let list: std.ArrayListUnmanaged(EdgeId) = .empty;
        errdefer list.deinit(alloc);
        const edges = _.nodes_arena.items[from_node].edges.items;
        let i: usize = 0;
        while (i < edges.len) {
            const eid = edges[i];
            const e = _.edges_arena.items[eid];
            if (e.target == to_node) {
                if (e.source != from_node) return LayoutError.IncorrectIncidency;
                try list.append(alloc, eid);
            }
            i += 1;
        }
        return list.toOwnedSlice(alloc);
    }

    pub fn getEdgesBetween(alloc: std.mem.Allocator, node_a: NodeId, node_b: NodeId): []EdgeId! {
        let list: std.ArrayListUnmanaged(EdgeId) = .empty;
        errdefer list.deinit(alloc);
        const edges = _.nodes_arena.items[node_a].edges.items;
        let i: usize = 0;
        while (i < edges.len) {
            const eid = edges[i];
            const e = _.edges_arena.items[eid];
            if (e.source != node_a && e.target != node_a) return LayoutError.IncorrectIncidency;
            if (e.target == node_b || e.source == node_b) {
                try list.append(alloc, eid);
            }
            i += 1;
        }
        return list.toOwnedSlice(alloc);
    }

    pub fn getNeighborsList(alloc: std.mem.Allocator, node_id: NodeId): LayoutHashSet! {
        let neighbors = LayoutHashSet.init();
        errdefer neighbors.deinit(alloc);
        const edges = _.nodes_arena.items[node_id].edges.items;
        let i: usize = 0;
        while (i < edges.len) {
            const e = _.edges_arena.items[edges[i]];
            if (e.source == node_id) {
                try neighbors.add(alloc, e.target);
            } else {
                if (e.target != node_id) return LayoutError.IncorrectIncidency;
                try neighbors.add(alloc, e.source);
            }
            i += 1;
        }
        return neighbors;
    }

    pub fn withChildren(alloc: std.mem.Allocator, node_id: NodeId): LayoutHashSet! {
        let result = LayoutHashSet.init();
        errdefer result.deinit(alloc);
        try _.collectWithChildren(alloc, node_id, *result);
        return result;
    }

    fn collectWithChildren(alloc: std.mem.Allocator, node_id: NodeId, out: *LayoutHashSet): void! {
        try out.add(alloc, node_id);
        const child_gid = _.nodes_arena.items[node_id].child;
        if (child_gid != INVALID_ID) {
            const child_nodes = _.graphs_arena.items[child_gid].nodes.items;
            let i: usize = 0;
            while (i < child_nodes.len) {
                try _.collectWithChildren(alloc, child_nodes[i], out);
                i += 1;
            }
        }
    }

    pub fn getNoOfChildren(node_id: NodeId): usize {
        const child_gid = _.nodes_arena.items[node_id].child;
        if (child_gid == INVALID_ID) {
            return 1;
        }
        let total: usize = 0;
        const child_nodes = _.graphs_arena.items[child_gid].nodes.items;
        let i: usize = 0;
        while (i < child_nodes.len) {
            total += _.getNoOfChildren(child_nodes[i]);
            i += 1;
        }
        return if (total == 0) 1 else total;
    }

    pub fn calcNodeEstimatedSize(*_, node_id: NodeId): f64 {
        const child_gid = _.nodes_arena.items[node_id].child;
        if (child_gid == INVALID_ID) {
            const est = (_.nodes_arena.items[node_id].rect.width + _.nodes_arena.items[node_id].rect.height) / 2.0;
            _.nodes_arena.items[node_id].estimatedSize = est;
            return est;
        } else {
            const est = _.calcGraphEstimatedSize(child_gid);
            _.nodes_arena.items[node_id].estimatedSize = est;
            _.nodes_arena.items[node_id].rect.width = est;
            _.nodes_arena.items[node_id].rect.height = est;
            return est;
        }
    }

    pub fn calcGraphEstimatedSize(*_, graph_id: GraphId): f64 {
        let size_sum: f64 = 0.0;
        const count = _.graphs_arena.items[graph_id].nodes.items.len;
        let i: usize = 0;
        while (i < count) {
            const nid = _.graphs_arena.items[graph_id].nodes.items[i];
            size_sum += _.calcNodeEstimatedSize(nid);
            i += 1;
        }

        if (size_sum == 0.0) {
            _.graphs_arena.items[graph_id].estimatedSize = LayoutConstants.EMPTY_COMPOUND_NODE_SIZE;
        } else {
            _.graphs_arena.items[graph_id].estimatedSize = size_sum / std.math.sqrt(@as(f64, @floatFromInt(count)));
        }
        return _.graphs_arena.items[graph_id].estimatedSize;
    }

    pub fn updateNodeBounds(*_, node_id: NodeId): void! {
        const child_gid = _.nodes_arena.items[node_id].child;
        if (child_gid == INVALID_ID) {
            return LayoutError.AssertFailed;
        }
        if (_.graphs_arena.items[child_gid].nodes.items.len != 0) {
            try _.updateGraphBounds(child_gid, true);
            const cg = _.graphs_arena.items[child_gid];
            _.nodes_arena.items[node_id].rect.x = cg.left;
            _.nodes_arena.items[node_id].rect.y = cg.top;
            const width = cg.right - cg.left;
            const height = cg.bottom - cg.top;
            _.nodes_arena.items[node_id].setWidth(width);
            _.nodes_arena.items[node_id].setHeight(height);

            if (_.nodeDimensionsIncludeLabels) {
                const lw = _.nodes_arena.items[node_id].labelWidth;
                const lh = _.nodes_arena.items[node_id].labelHeight;
                if (lw > 0.0) {
                    const hpos = _.nodes_arena.items[node_id].labelPosHorizontal;
                    if (hpos == .Left) {
                        _.nodes_arena.items[node_id].rect.x -= lw;
                        _.nodes_arena.items[node_id].setWidth(width + lw);
                    } else if (hpos == .Center && lw > width) {
                        _.nodes_arena.items[node_id].rect.x -= (lw - width) / 2.0;
                        _.nodes_arena.items[node_id].setWidth(lw);
                    } else if (hpos == .Right) {
                        _.nodes_arena.items[node_id].setWidth(width + lw);
                    }
                }
                if (lh > 0.0) {
                    const vpos = _.nodes_arena.items[node_id].labelPosVertical;
                    if (vpos == .Top) {
                        _.nodes_arena.items[node_id].rect.y -= lh;
                        _.nodes_arena.items[node_id].setHeight(height + lh);
                    } else if (vpos == .Center && lh > height) {
                        _.nodes_arena.items[node_id].rect.y -= (lh - height) / 2.0;
                        _.nodes_arena.items[node_id].setHeight(lh);
                    } else if (vpos == .Bottom) {
                        _.nodes_arena.items[node_id].setHeight(height + lh);
                    }
                }
            }
        }
    }

    pub fn updateGraphBounds(*_, graph_id: GraphId, recursive: bool): void! {
        let left = Integer.MAX_VALUE_F64;
        let right = -Integer.MAX_VALUE_F64;
        let top = Integer.MAX_VALUE_F64;
        let bottom = -Integer.MAX_VALUE_F64;

        const count = _.graphs_arena.items[graph_id].nodes.items.len;
        let i: usize = 0;
        while (i < count) {
            const nid = _.graphs_arena.items[graph_id].nodes.items[i];
            if (recursive && _.nodes_arena.items[nid].child != INVALID_ID) {
                try _.updateNodeBounds(nid);
            }
            const n = _.nodes_arena.items[nid];
            const nl = n.getLeft();
            const nr = n.getRight();
            const nt = n.getTop();
            const nb = n.getBottom();

            if (left > nl) left = nl;
            if (right < nr) right = nr;
            if (top > nt) top = nt;
            if (bottom < nb) bottom = nb;
            i += 1;
        }

        if (left == Integer.MAX_VALUE_F64) {
            const parent_id = _.graphs_arena.items[graph_id].parent;
            if (parent_id != INVALID_ID) {
                const pn = _.nodes_arena.items[parent_id];
                _.graphs_arena.items[graph_id].left = pn.getLeft();
                _.graphs_arena.items[graph_id].right = pn.getRight();
                _.graphs_arena.items[graph_id].top = pn.getTop();
                _.graphs_arena.items[graph_id].bottom = pn.getBottom();
            }
            return;
        }

        let margin = _.graphs_arena.items[graph_id].margin;
        const parent_id = _.graphs_arena.items[graph_id].parent;
        if (parent_id != INVALID_ID && _.nodes_arena.items[parent_id].paddingLeft != null) {
            margin = _.nodes_arena.items[parent_id].paddingLeft.?;
        }

        _.graphs_arena.items[graph_id].left = left - margin;
        _.graphs_arena.items[graph_id].right = right + margin;
        _.graphs_arena.items[graph_id].top = top - margin;
        _.graphs_arena.items[graph_id].bottom = bottom + margin;
    }

    pub fn updateBounds(*_): void! {
        if (_.rootGraph != INVALID_ID) {
            try _.updateGraphBounds(_.rootGraph, true);
        }
    }

    /// BFS connectivity check matching LGraph.updateConnected()
    pub fn updateGraphConnected(*_, alloc: std.mem.Allocator, graph_id: GraphId): bool! {
        const gnodes = _.graphs_arena.items[graph_id].nodes.items;
        if (gnodes.len == 0) {
            _.graphs_arena.items[graph_id].isConnectedFlag = true;
            return true;
        }

        let queue = LinkedList.init();
        defer queue.deinit(alloc);
        let visited = LayoutHashSet.init();
        defer visited.deinit(alloc);

        let first_children = try _.withChildren(alloc, gnodes[0]);
        defer first_children.deinit(alloc);
        const fc_items = first_children.items();
        let i: usize = 0;
        while (i < fc_items.len) {
            * = try queue.push(alloc, fc_items[i]);
            try visited.add(alloc, fc_items[i]);
            i += 1;
        }

        while (queue.size() != 0) {
            const currentNode = try queue.shift(alloc);
            const neighborEdges = _.nodes_arena.items[currentNode].edges.items;
            let e_idx: usize = 0;
            while (e_idx < neighborEdges.len) {
                const eid = neighborEdges[e_idx];
                const currentNeighbor = try _.getOtherEndInGraph(eid, currentNode, graph_id);
                if (currentNeighbor != null && !visited.contains(currentNeighbor.?)) {
                    let neigh_children = try _.withChildren(alloc, currentNeighbor.?);
                    defer neigh_children.deinit(alloc);
                    const nc_items = neigh_children.items();
                    let k: usize = 0;
                    while (k < nc_items.len) {
                        * = try queue.push(alloc, nc_items[k]);
                        try visited.add(alloc, nc_items[k]);
                        k += 1;
                    }
                }
                e_idx += 1;
            }
        }

        _.graphs_arena.items[graph_id].isConnectedFlag = false;
        if (visited.size() >= gnodes.len) {
            let noOfVisitedInThisGraph: usize = 0;
            const v_items = visited.items();
            let v_idx: usize = 0;
            while (v_idx < v_items.len) {
                if (_.nodes_arena.items[v_items[v_idx]].owner == graph_id) {
                    noOfVisitedInThisGraph += 1;
                }
                v_idx += 1;
            }
            if (noOfVisitedInThisGraph == gnodes.len) {
                _.graphs_arena.items[graph_id].isConnectedFlag = true;
            }
        }
        return _.graphs_arena.items[graph_id].isConnectedFlag;
    }
}
