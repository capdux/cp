// packages/layout-base/src/graph_elements.cp
// LGraphObject, LNode, LEdge, FDLayoutNode, FDLayoutEdge
// Faithful port of LGraphObject.js, LNode.js, LEdge.js, fd/FDLayoutNode.js, fd/FDLayoutEdge.js

const std = @import("std");
import {
    LayoutError,
    Integer,
    LayoutConstants,
    FDLayoutConstants,
} from "./constants.cp";
import {
    DimensionD,
    PointD,
    RectangleD,
    Transform,
    IGeometry,
    IMath,
} from "./geometry.cp";
import { RandomSeed } from "./collections.cp";

pub type NodeId = usize;
pub type EdgeId = usize;
pub type GraphId = usize;

pub const INVALID_ID: usize = std.math.maxInt(usize);

/// Horizontal label placement for compound nodes
pub enum LabelPosHorizontal {
    None,
    Left,
    Center,
    Right,
}

/// Vertical label placement for compound nodes
pub enum LabelPosVertical {
    None,
    Top,
    Center,
    Bottom,
}

/// Base wrapper for visual/view-level graph object metadata matching LGraphObject.js
pub struct LGraphObject {
    pub tag: usize = 0,
    pub label: string = "",
    pub has_v_object: bool = false,

    pub static fn init(tag: usize, label: string): LGraphObject {
        return LGraphObject{
            tag: tag,
            label: label,
            has_v_object: true,
        };
    }

    pub static fn empty(): LGraphObject {
        return LGraphObject{
            tag: 0,
            label: "",
            has_v_object: false,
        };
    }

    pub fn isNull(): bool {
        return !_.has_v_object;
    }
}

/// Layout node matching LNode.js + FDLayoutNode.js force/grid attributes
pub struct LNode {
    pub id: NodeId = INVALID_ID,
    pub vGraphObject: LGraphObject = LGraphObject{},
    pub rect: RectangleD = RectangleD{},
    pub edges: std.ArrayListUnmanaged(EdgeId) = .empty,
    pub owner: GraphId = INVALID_ID,
    pub child: GraphId = INVALID_ID,
    pub estimatedSize: f64 = Integer.MIN_VALUE_F64,
    pub inclusionTreeDepth: i32 = Integer.MAX_VALUE,
    pub noOfChildren: usize = 1,
    pub paddingLeft: f64? = null,
    pub labelWidth: f64 = 0.0,
    pub labelHeight: f64 = 0.0,
    pub labelPosHorizontal: LabelPosHorizontal = .None,
    pub labelPosVertical: LabelPosVertical = .None,
    pub active: bool = true,

    // Force-directed layout state (from FDLayoutNode.js)
    pub nodeRepulsion: f64 = FDLayoutConstants.DEFAULT_REPULSION_STRENGTH,
    pub springForceX: f64 = 0.0,
    pub springForceY: f64 = 0.0,
    pub repulsionForceX: f64 = 0.0,
    pub repulsionForceY: f64 = 0.0,
    pub gravitationForceX: f64 = 0.0,
    pub gravitationForceY: f64 = 0.0,
    pub displacementX: f64 = 0.0,
    pub displacementY: f64 = 0.0,
    pub startX: isize = 0,
    pub finishX: isize = 0,
    pub startY: isize = 0,
    pub finishY: isize = 0,
    pub surrounding: std.ArrayListUnmanaged(NodeId) = .empty,

    pub static fn init(id: NodeId, loc: PointD?, size: DimensionD?, vNode: LGraphObject): LNode {
        let r = RectangleD.zero();
        if (loc != null && size != null) {
            r = RectangleD.init(loc.?.x, loc.?.y, size.?.width, size.?.height);
        } else {
            r = RectangleD.init(0.0, 0.0, LayoutConstants.SIMPLE_NODE_SIZE, LayoutConstants.SIMPLE_NODE_SIZE);
        }
        return LNode{
            id: id,
            vGraphObject: vNode,
            rect: r,
        };
    }

    pub static fn initSimple(id: NodeId, vNode: LGraphObject): LNode {
        return LNode{
            id: id,
            vGraphObject: vNode,
            rect: RectangleD.zero(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.edges.deinit(alloc);
        _.surrounding.deinit(alloc);
    }

    pub fn getEdges(): []const EdgeId {
        return _.edges.items;
    }

    pub fn getChild(): GraphId {
        return _.child;
    }

    pub fn hasChild(): bool {
        return _.child != INVALID_ID;
    }

    pub fn getOwner(): GraphId {
        return _.owner;
    }

    pub fn getWidth(): f64 {
        return _.rect.width;
    }

    pub fn setWidth(*_, width: f64) {
        _.rect.width = width;
    }

    pub fn getHeight(): f64 {
        return _.rect.height;
    }

    pub fn setHeight(*_, height: f64) {
        _.rect.height = height;
    }

    pub fn getCenterX(): f64 {
        return _.rect.x + _.rect.width / 2.0;
    }

    pub fn getCenterY(): f64 {
        return _.rect.y + _.rect.height / 2.0;
    }

    pub fn getCenter(): PointD {
        return PointD.init(_.rect.x + _.rect.width / 2.0, _.rect.y + _.rect.height / 2.0);
    }

    pub fn getLocation(): PointD {
        return PointD.init(_.rect.x, _.rect.y);
    }

    pub fn getRect(): RectangleD {
        return _.rect;
    }

    pub fn getDiagonal(): f64 {
        return std.math.sqrt(_.rect.width * _.rect.width + _.rect.height * _.rect.height);
    }

    pub fn getHalfTheDiagonal(): f64 {
        return std.math.sqrt(_.rect.height * _.rect.height + _.rect.width * _.rect.width) / 2.0;
    }

    pub fn setRect(*_, upperLeft: PointD, dimension: DimensionD) {
        _.rect.x = upperLeft.x;
        _.rect.y = upperLeft.y;
        _.rect.width = dimension.width;
        _.rect.height = dimension.height;
    }

    pub fn setCenter(*_, cx: f64, cy: f64) {
        _.rect.x = cx - _.rect.width / 2.0;
        _.rect.y = cy - _.rect.height / 2.0;
    }

    pub fn setLocation(*_, x: f64, y: f64) {
        _.rect.x = x;
        _.rect.y = y;
    }

    pub fn moveBy(*_, dx: f64, dy: f64) {
        _.rect.x += dx;
        _.rect.y += dy;
    }

    pub fn getLeft(): f64 {
        return _.rect.x;
    }

    pub fn getRight(): f64 {
        return _.rect.x + _.rect.width;
    }

    pub fn getTop(): f64 {
        return _.rect.y;
    }

    pub fn getBottom(): f64 {
        return _.rect.y + _.rect.height;
    }

    pub fn getEstimatedSize(): f64! {
        if (_.estimatedSize == Integer.MIN_VALUE_F64) {
            return LayoutError.AssertFailed;
        }
        return _.estimatedSize;
    }

    pub fn getInclusionTreeDepth(): i32! {
        if (_.inclusionTreeDepth == Integer.MAX_VALUE) {
            return LayoutError.AssertFailed;
        }
        return _.inclusionTreeDepth;
    }

    /// Randomly position this node inside the initial world boundary
    pub fn scatter(*_) {
        const minX = -LayoutConstants.INITIAL_WORLD_BOUNDARY;
        const maxX = LayoutConstants.INITIAL_WORLD_BOUNDARY;
        const randomCenterX = LayoutConstants.WORLD_CENTER_X +
            (RandomSeed.nextDouble() * (maxX - minX)) + minX;

        const minY = -LayoutConstants.INITIAL_WORLD_BOUNDARY;
        const maxY = LayoutConstants.INITIAL_WORLD_BOUNDARY;
        const randomCenterY = LayoutConstants.WORLD_CENTER_Y +
            (RandomSeed.nextDouble() * (maxY - minY)) + minY;

        _.rect.x = randomCenterX;
        _.rect.y = randomCenterY;
    }

    /// Clamp node coordinates to WORLD_BOUNDARY and apply inverse Transform
    pub fn transform(*_, trans: Transform) {
        let left = _.rect.x;
        if (left > LayoutConstants.WORLD_BOUNDARY) {
            left = LayoutConstants.WORLD_BOUNDARY;
        } else if (left < -LayoutConstants.WORLD_BOUNDARY) {
            left = -LayoutConstants.WORLD_BOUNDARY;
        }

        let top = _.rect.y;
        if (top > LayoutConstants.WORLD_BOUNDARY) {
            top = LayoutConstants.WORLD_BOUNDARY;
        } else if (top < -LayoutConstants.WORLD_BOUNDARY) {
            top = -LayoutConstants.WORLD_BOUNDARY;
        }

        const leftTop = PointD.init(left, top);
        const vLeftTop = trans.inverseTransformPoint(leftTop);
        _.setLocation(vLeftTop.x, vLeftTop.y);
    }

    /// Set FR-grid cell coordinates (from FDLayoutNode.js)
    pub fn setGridCoordinates(*_, startX: isize, finishX: isize, startY: isize, finishY: isize) {
        _.startX = startX;
        _.finishX = finishX;
        _.startY = startY;
        _.finishY = finishY;
    }

    /// Reset all accumulated force-directed forces and displacement to zero
    pub fn resetForces(*_) {
        _.springForceX = 0.0;
        _.springForceY = 0.0;
        _.repulsionForceX = 0.0;
        _.repulsionForceY = 0.0;
        _.gravitationForceX = 0.0;
        _.gravitationForceY = 0.0;
        _.displacementX = 0.0;
        _.displacementY = 0.0;
    }

    /// Apply accumulated spring + repulsion + gravitation forces with cooling and clamping.
    /// Returns the Euclidean displacement magnitude applied.
    pub fn moveWithCooling(*_, coolingFactor: f64, maxNodeDisplacement: f64): f64 {
        const totalForceX = _.springForceX + _.repulsionForceX + _.gravitationForceX;
        const totalForceY = _.springForceY + _.repulsionForceY + _.gravitationForceY;

        let dx = coolingFactor * totalForceX;
        let dy = coolingFactor * totalForceY;

        if (@abs(dx) > maxNodeDisplacement) {
            dx = IMath.sign(dx) * maxNodeDisplacement;
        }
        if (@abs(dy) > maxNodeDisplacement) {
            dy = IMath.sign(dy) * maxNodeDisplacement;
        }

        _.displacementX = dx;
        _.displacementY = dy;
        _.moveBy(dx, dy);

        // Reset forces for next iteration
        _.springForceX = 0.0;
        _.springForceY = 0.0;
        _.repulsionForceX = 0.0;
        _.repulsionForceY = 0.0;
        _.gravitationForceX = 0.0;
        _.gravitationForceY = 0.0;

        return @abs(dx) + @abs(dy);
    }

    pub fn hasEdge(edge_id: EdgeId): bool {
        let i: usize = 0;
        while (i < _.edges.items.len) {
            if (_.edges.items[i] == edge_id) return true;
            i += 1;
        }
        return false;
    }

    pub fn removeEdgeId(*_, edge_id: EdgeId): bool {
        let i: usize = 0;
        while (i < _.edges.items.len) {
            if (_.edges.items[i] == edge_id) {
                * = _.edges.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }
}

/// Layout edge matching LEdge.js + FDLayoutEdge.js attributes
pub struct LEdge {
    pub id: EdgeId = INVALID_ID,
    pub vGraphObject: LGraphObject = LGraphObject{},
    pub source: NodeId = INVALID_ID,
    pub target: NodeId = INVALID_ID,
    pub isInterGraph: bool = false,
    pub isOverlapingSourceAndTarget: bool = false,
    pub length: f64 = 0.0,
    pub lengthX: f64 = 0.0,
    pub lengthY: f64 = 0.0,
    pub bendpoints: std.ArrayListUnmanaged(PointD) = .empty,
    pub lca: GraphId = INVALID_ID,
    pub sourceInLca: NodeId = INVALID_ID,
    pub targetInLca: NodeId = INVALID_ID,
    pub active: bool = true,

    // Force-directed edge attributes (from FDLayoutEdge.js)
    pub idealLength: f64 = FDLayoutConstants.DEFAULT_EDGE_LENGTH,
    pub edgeElasticity: f64 = FDLayoutConstants.DEFAULT_SPRING_STRENGTH,

    pub static fn init(id: EdgeId, source: NodeId, target: NodeId, vEdge: LGraphObject): LEdge {
        return LEdge{
            id: id,
            vGraphObject: vEdge,
            source: source,
            target: target,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.bendpoints.deinit(alloc);
    }

    pub fn getSource(): NodeId {
        return _.source;
    }

    pub fn getTarget(): NodeId {
        return _.target;
    }

    pub fn getIsInterGraph(): bool {
        return _.isInterGraph;
    }

    pub fn getLength(): f64 {
        return _.length;
    }

    pub fn getIsOverlapingSourceAndTarget(): bool {
        return _.isOverlapingSourceAndTarget;
    }

    pub fn getBendpoints(): []const PointD {
        return _.bendpoints.items;
    }

    pub fn addBendpoint(*_, alloc: std.mem.Allocator, pt: PointD): void! {
        try _.bendpoints.append(alloc, pt);
    }

    pub fn getLca(): GraphId {
        return _.lca;
    }

    pub fn getSourceInLca(): NodeId {
        return _.sourceInLca;
    }

    pub fn getTargetInLca(): NodeId {
        return _.targetInLca;
    }

    pub fn getOtherEnd(node_id: NodeId): NodeId! {
        if (_.source == node_id) {
            return _.target;
        } else if (_.target == node_id) {
            return _.source;
        } else {
            return LayoutError.NodeNotIncidentWithEdge;
        }
    }

    /// Update edge length using rectangle clipping points (matching LEdge.updateLength)
    pub fn updateLength(*_, sourceRect: RectangleD, targetRect: RectangleD) {
        let clipPointCoordinates: [4]f64 = [0.0, 0.0, 0.0, 0.0];

        _.isOverlapingSourceAndTarget = IGeometry.getIntersection2(
            targetRect,
            sourceRect,
            *clipPointCoordinates,
        );

        if (!_.isOverlapingSourceAndTarget) {
            _.lengthX = clipPointCoordinates[0] - clipPointCoordinates[2];
            _.lengthY = clipPointCoordinates[1] - clipPointCoordinates[3];

            if (@abs(_.lengthX) < 1.0) {
                _.lengthX = IMath.sign(_.lengthX);
            }
            if (@abs(_.lengthY) < 1.0) {
                _.lengthY = IMath.sign(_.lengthY);
            }

            _.length = std.math.sqrt(_.lengthX * _.lengthX + _.lengthY * _.lengthY);
        }
    }

    /// Update edge length using node centers directly (matching LEdge.updateLengthSimple)
    pub fn updateLengthSimple(*_, sourceRect: RectangleD, targetRect: RectangleD) {
        _.lengthX = targetRect.getCenterX() - sourceRect.getCenterX();
        _.lengthY = targetRect.getCenterY() - sourceRect.getCenterY();

        if (@abs(_.lengthX) < 1.0) {
            _.lengthX = IMath.sign(_.lengthX);
        }
        if (@abs(_.lengthY) < 1.0) {
            _.lengthY = IMath.sign(_.lengthY);
        }

        _.length = std.math.sqrt(_.lengthX * _.lengthX + _.lengthY * _.lengthY);
    }
}

/// Force-directed layout node alias/type matching fd/FDLayoutNode.js
pub type FDLayoutNode = LNode;

/// Force-directed layout edge alias/type matching fd/FDLayoutEdge.js
pub type FDLayoutEdge = LEdge;
