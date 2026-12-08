// packages/layout-base/src/graph.cp
// LGraph: compound graph container with nodes, intra-graph edges, bounds, and connectivity
// Faithful port of src/LGraph.js

const std = @import("std");
import {
    LayoutError,
    Integer,
    LayoutConstants,
} from "./constants.cp";
import {
    Point,
    RectangleD,
} from "./geometry.cp";
import {
    NodeId,
    EdgeId,
    GraphId,
    INVALID_ID,
    LGraphObject,
    LNode,
} from "./graph_elements.cp";

/// Compound graph container matching src/LGraph.js
pub struct LGraph {
    pub id: GraphId = INVALID_ID,
    pub vGraphObject: LGraphObject = LGraphObject{},
    pub parent: NodeId = INVALID_ID,
    pub nodes: std.ArrayListUnmanaged(NodeId) = .empty,
    pub edges: std.ArrayListUnmanaged(EdgeId) = .empty,
    pub margin: f64 = LayoutConstants.DEFAULT_GRAPH_MARGIN,
    pub estimatedSize: f64 = Integer.MIN_VALUE_F64,
    pub left: f64 = 0.0,
    pub right: f64 = 0.0,
    pub top: f64 = 0.0,
    pub bottom: f64 = 0.0,
    pub isConnectedFlag: bool = false,
    pub active: bool = true,

    pub static fn init(id: GraphId, parent: NodeId, vGraph: LGraphObject): LGraph {
        return LGraph{
            id: id,
            vGraphObject: vGraph,
            parent: parent,
            margin: LayoutConstants.DEFAULT_GRAPH_MARGIN,
            estimatedSize: Integer.MIN_VALUE_F64,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.nodes.deinit(alloc);
        _.edges.deinit(alloc);
    }

    pub fn getNodes(): []const NodeId {
        return _.nodes.items;
    }

    pub fn getEdges(): []const EdgeId {
        return _.edges.items;
    }

    pub fn getParent(): NodeId {
        return _.parent;
    }

    pub fn getLeft(): f64 {
        return _.left;
    }

    pub fn getRight(): f64 {
        return _.right;
    }

    pub fn getTop(): f64 {
        return _.top;
    }

    pub fn getBottom(): f64 {
        return _.bottom;
    }

    pub fn getWidth(): f64 {
        return _.right - _.left;
    }

    pub fn getHeight(): f64 {
        return _.bottom - _.top;
    }

    pub fn isConnected(): bool {
        return _.isConnectedFlag;
    }

    pub fn getEstimatedSize(): f64! {
        if (_.estimatedSize == Integer.MIN_VALUE_F64) {
            return LayoutError.AssertFailed;
        }
        return _.estimatedSize;
    }

    pub fn containsNode(node_id: NodeId): bool {
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            if (_.nodes.items[i] == node_id) return true;
            i += 1;
        }
        return false;
    }

    pub fn indexOfNode(node_id: NodeId): usize? {
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            if (_.nodes.items[i] == node_id) return i;
            i += 1;
        }
        return null;
    }

    pub fn containsEdge(edge_id: EdgeId): bool {
        let i: usize = 0;
        while (i < _.edges.items.len) {
            if (_.edges.items[i] == edge_id) return true;
            i += 1;
        }
        return false;
    }

    pub fn indexOfEdge(edge_id: EdgeId): usize? {
        let i: usize = 0;
        while (i < _.edges.items.len) {
            if (_.edges.items[i] == edge_id) return i;
            i += 1;
        }
        return null;
    }

    pub fn addNodeId(*_, alloc: std.mem.Allocator, node_id: NodeId): void! {
        if (_.containsNode(node_id)) {
            return LayoutError.NodeAlreadyInGraph;
        }
        try _.nodes.append(alloc, node_id);
    }

    pub fn removeNodeId(*_, node_id: NodeId): void! {
        const idx = _.indexOfNode(node_id);
        if (idx == null) {
            return LayoutError.NodeNotInGraph;
        }
        * = _.nodes.orderedRemove(idx.?);
    }

    pub fn addEdgeId(*_, alloc: std.mem.Allocator, edge_id: EdgeId): void! {
        if (_.containsEdge(edge_id)) {
            return LayoutError.EdgeAlreadyInList;
        }
        try _.edges.append(alloc, edge_id);
    }

    pub fn removeEdgeId(*_, edge_id: EdgeId): void! {
        const idx = _.indexOfEdge(edge_id);
        if (idx == null) {
            return LayoutError.EdgeNotInList;
        }
        * = _.edges.orderedRemove(idx.?);
    }

    /// Static helper: calculate bounding rectangle of a slice of LNode instances
    /// Matches LGraph.calculateBounds(nodes)
    pub static fn calculateBounds(nodes: []const LNode): RectangleD {
        let left = Integer.MAX_VALUE_F64;
        let right = -Integer.MAX_VALUE_F64;
        let top = Integer.MAX_VALUE_F64;
        let bottom = -Integer.MAX_VALUE_F64;

        let i: usize = 0;
        while (i < nodes.len) {
            const n = nodes[i];
            const nodeLeft = n.getLeft();
            const nodeRight = n.getRight();
            const nodeTop = n.getTop();
            const nodeBottom = n.getBottom();

            if (left > nodeLeft) left = nodeLeft;
            if (right < nodeRight) right = nodeRight;
            if (top > nodeTop) top = nodeTop;
            if (bottom < nodeBottom) bottom = nodeBottom;
            i += 1;
        }

        return RectangleD.init(left, top, right - left, bottom - top);
    }

    /// Static helper: calculate bounding rectangle for a list of node IDs in a node arena
    pub static fn calculateBoundsByIds(all_nodes: []const LNode, node_ids: []const NodeId): RectangleD {
        let left = Integer.MAX_VALUE_F64;
        let right = -Integer.MAX_VALUE_F64;
        let top = Integer.MAX_VALUE_F64;
        let bottom = -Integer.MAX_VALUE_F64;

        let i: usize = 0;
        while (i < node_ids.len) {
            const n = all_nodes[node_ids[i]];
            const nodeLeft = n.getLeft();
            const nodeRight = n.getRight();
            const nodeTop = n.getTop();
            const nodeBottom = n.getBottom();

            if (left > nodeLeft) left = nodeLeft;
            if (right < nodeRight) right = nodeRight;
            if (top > nodeTop) top = nodeTop;
            if (bottom < nodeBottom) bottom = nodeBottom;
            i += 1;
        }

        return RectangleD.init(left, top, right - left, bottom - top);
    }

    /// Update left and top coordinates of this graph from its nodes (matching LGraph.updateLeftTop)
    pub fn updateLeftTop(*_, all_nodes: []const LNode): Point? {
        let top = Integer.MAX_VALUE_F64;
        let left = Integer.MAX_VALUE_F64;

        let i: usize = 0;
        while (i < _.nodes.items.len) {
            const n = all_nodes[_.nodes.items[i]];
            const nodeTop = n.getTop();
            const nodeLeft = n.getLeft();
            if (top > nodeTop) top = nodeTop;
            if (left > nodeLeft) left = nodeLeft;
            i += 1;
        }

        if (top == Integer.MAX_VALUE_F64) {
            return null;
        }

        let margin = _.margin;
        if (_.parent != INVALID_ID && _.parent < all_nodes.len) {
            if (all_nodes[_.parent].paddingLeft != null) {
                margin = all_nodes[_.parent].paddingLeft.?;
            }
        }

        _.left = left - margin;
        _.top = top - margin;
        return Point.init(_.left, _.top);
    }
}
