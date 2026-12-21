// packages/layout-base/src/fd_layout.cp
// FDLayout: force-directed graph layout engine with spring, repulsion (exact & FR-grid),
// gravitation, compound hierarchy, adaptive cooling, and convergence detection.
// Faithful port of src/fd/FDLayout.js

const std = @import("std");
import {
    LayoutError,
    LayoutConstants,
    FDLayoutConstants,
    FDLayoutOptions,
} from "./constants.cp";
import {
    IGeometry,
    IMath,
    PointD,
} from "./geometry.cp";
import { LayoutHashSet } from "./collections.cp";
import {
    NodeId,
    EdgeId,
    GraphId,
    INVALID_ID,
} from "./graph_elements.cp";
import { LGraphManager } from "./graph_manager.cp";
import { Layout } from "./layout.cp";

/// Spatial hash grid for Fruchterman-Reingold (FR) variant repulsion force calculation
pub struct FDGrid {
    pub sizeX: usize = 0,
    pub sizeY: usize = 0,
    pub cells: []std.ArrayListUnmanaged(NodeId) = &.{},

    pub static fn init(alloc: std.mem.Allocator, sizeX: usize, sizeY: usize): FDGrid! {
        const sx = if (sizeX == 0) 1 else sizeX;
        const sy = if (sizeY == 0) 1 else sizeY;
        const total = sx * sy;
        let cells = try unsafe { alloc.alloc(std.ArrayListUnmanaged(NodeId), total) };
        let i: usize = 0;
        while (i < total) {
            cells[i] = .empty;
            i += 1;
        }
        return FDGrid{ sizeX: sx, sizeY: sy, cells: cells };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.cells.len) {
            _.cells[i].deinit(alloc);
            i += 1;
        }
        if (_.cells.len > 0) {
            unsafe { alloc.free(_.cells); }
            _.cells = &.{};
        }
        _.sizeX = 0;
        _.sizeY = 0;
    }

    pub fn cellPtr(*_, x: usize, y: usize): *std.ArrayListUnmanaged(NodeId) {
        return *_.cells[x * _.sizeY + y];
    }

    pub fn cellItems(x: usize, y: usize): []const NodeId {
        return _.cells[x * _.sizeY + y].items;
    }
}

/// Force-directed layout engine matching src/fd/FDLayout.js
pub struct FDLayout {
    pub base: Layout = Layout.init(false),

    pub useSmartIdealEdgeLengthCalculation: bool = FDLayoutConstants.DEFAULT_USE_SMART_IDEAL_EDGE_LENGTH_CALCULATION,
    pub gravityConstant: f64 = FDLayoutConstants.DEFAULT_GRAVITY_STRENGTH,
    pub compoundGravityConstant: f64 = FDLayoutConstants.DEFAULT_COMPOUND_GRAVITY_STRENGTH,
    pub gravityRangeFactor: f64 = FDLayoutConstants.DEFAULT_GRAVITY_RANGE_FACTOR,
    pub compoundGravityRangeFactor: f64 = FDLayoutConstants.DEFAULT_COMPOUND_GRAVITY_RANGE_FACTOR,
    pub displacementThresholdPerNode: f64 = (3.0 * FDLayoutConstants.DEFAULT_EDGE_LENGTH) / 100.0,
    pub totalDisplacementThreshold: f64 = 0.0,
    pub coolingFactor: f64 = FDLayoutConstants.DEFAULT_COOLING_FACTOR_INCREMENTAL,
    pub initialCoolingFactor: f64 = FDLayoutConstants.DEFAULT_COOLING_FACTOR_INCREMENTAL,
    pub totalDisplacement: f64 = 0.0,
    pub oldTotalDisplacement: f64 = 0.0,
    pub maxIterations: usize = FDLayoutConstants.MAX_ITERATIONS,
    pub totalIterations: usize = 0,
    pub notAnimatedIterations: usize = 0,
    pub maxNodeDisplacement: f64 = FDLayoutConstants.MAX_NODE_DISPLACEMENT,
    pub repulsionRange: f64 = 0.0,
    pub useFRGridVariant: bool = FDLayoutConstants.DEFAULT_USE_SMART_REPULSION_RANGE_CALCULATION,
    pub idealEdgeLength: f64 = FDLayoutConstants.DEFAULT_EDGE_LENGTH,
    pub grid: FDGrid = FDGrid{},

    pub static fn init(): FDLayout {
        return FDLayout{};
    }

    pub static fn initWithOptions(opts: FDLayoutOptions): FDLayout {
        let fd = FDLayout{};
        fd.base = Layout.initWithOptions(opts.base, false);
        fd.maxIterations = opts.max_iterations;
        fd.idealEdgeLength = opts.ideal_edge_length;
        fd.gravityConstant = opts.gravity_strength;
        fd.compoundGravityConstant = opts.compound_gravity_strength;
        fd.gravityRangeFactor = opts.gravity_range_factor;
        fd.compoundGravityRangeFactor = opts.compound_gravity_range_factor;
        fd.useSmartIdealEdgeLengthCalculation = opts.use_smart_ideal_edge_length;
        fd.useFRGridVariant = opts.use_fr_grid_variant;
        fd.coolingFactor = opts.cooling_factor_incremental;
        fd.initialCoolingFactor = opts.cooling_factor_incremental;
        fd.displacementThresholdPerNode = (3.0 * opts.ideal_edge_length) / 100.0;
        return fd;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.grid.deinit(alloc);
        _.base.deinit(alloc);
    }

    pub fn getGraphManager(*_): *LGraphManager {
        return _.base.getGraphManager();
    }

    pub fn getAllNodes(*_, alloc: std.mem.Allocator): []const NodeId! {
        return _.base.getAllNodes(alloc);
    }

    pub fn getAllEdges(*_, alloc: std.mem.Allocator): []const EdgeId! {
        return _.base.getAllEdges(alloc);
    }

    pub fn getAllNodesToApplyGravitation(): []const NodeId {
        return _.base.getAllNodesToApplyGravitation();
    }

    /// Initialize FDLayout parameters (matching FDLayout.prototype.initParameters)
    pub fn initParameters(*_, alloc: std.mem.Allocator) {
        _.base.initParameters();
        _.totalIterations = 0;
        _.notAnimatedIterations = 0;
        _.useFRGridVariant = FDLayoutConstants.DEFAULT_USE_SMART_REPULSION_RANGE_CALCULATION;
        _.grid.deinit(alloc);
    }

    /// Computes ideal edge lengths accounting for compound hierarchy and LCA depths
    /// Matches FDLayout.prototype.calcIdealEdgeLengths
    pub fn calcIdealEdgeLengths(*_, alloc: std.mem.Allocator): void! {
        const allEdges = try _.getAllEdges(alloc);
        let i: usize = 0;
        while (i < allEdges.len) {
            const eid = allEdges[i];
            const originalIdealLength = _.base.graphManager.edges_arena.items[eid].idealLength;

            if (_.base.graphManager.edges_arena.items[eid].isInterGraph) {
                const source = _.base.graphManager.edges_arena.items[eid].source;
                const target = _.base.graphManager.edges_arena.items[eid].target;
                const sourceInLca = _.base.graphManager.edges_arena.items[eid].sourceInLca;
                const targetInLca = _.base.graphManager.edges_arena.items[eid].targetInLca;
                const lca = _.base.graphManager.edges_arena.items[eid].lca;

                const sizeOfSourceInLca = try _.base.graphManager.nodes_arena.items[sourceInLca].getEstimatedSize();
                const sizeOfTargetInLca = try _.base.graphManager.nodes_arena.items[targetInLca].getEstimatedSize();

                if (_.useSmartIdealEdgeLengthCalculation) {
                    _.base.graphManager.edges_arena.items[eid].idealLength +=
                        sizeOfSourceInLca + sizeOfTargetInLca - 2.0 * LayoutConstants.SIMPLE_NODE_SIZE;
                }

                const lcaDepth = try _.base.graphManager.getGraphInclusionTreeDepth(lca);
                const srcDepth = try _.base.graphManager.nodes_arena.items[source].getInclusionTreeDepth();
                const tgtDepth = try _.base.graphManager.nodes_arena.items[target].getInclusionTreeDepth();

                const depthDelta: f64 = @floatFromInt(srcDepth + tgtDepth - 2 * lcaDepth);
                _.base.graphManager.edges_arena.items[eid].idealLength +=
                    originalIdealLength * FDLayoutConstants.PER_LEVEL_IDEAL_EDGE_LENGTH_FACTOR * depthDelta;
            }
            i += 1;
        }
    }

    /// Initializes cooling factor, max node displacement, iteration budget, and repulsion range
    /// Matches FDLayout.prototype.initSpringEmbedder
    pub fn initSpringEmbedder(*_, alloc: std.mem.Allocator): void! {
        const allNodes = try _.getAllNodes(alloc);
        const s = allNodes.len;
        const lower_f: f64 = @floatFromInt(FDLayoutConstants.ADAPTATION_LOWER_NODE_LIMIT);
        const upper_f: f64 = @floatFromInt(FDLayoutConstants.ADAPTATION_UPPER_NODE_LIMIT);
        const s_f: f64 = @floatFromInt(s);

        if (_.base.incremental) {
            if (s > FDLayoutConstants.ADAPTATION_LOWER_NODE_LIMIT) {
                const ratio = (s_f - lower_f) / (upper_f - lower_f);
                const adapted = _.coolingFactor - ratio * _.coolingFactor * (1.0 - FDLayoutConstants.COOLING_ADAPTATION_FACTOR);
                _.coolingFactor = @max(_.coolingFactor * FDLayoutConstants.COOLING_ADAPTATION_FACTOR, adapted);
            }
            _.maxNodeDisplacement = FDLayoutConstants.MAX_NODE_DISPLACEMENT_INCREMENTAL;
        } else {
            if (s > FDLayoutConstants.ADAPTATION_LOWER_NODE_LIMIT) {
                const ratio = (s_f - lower_f) / (upper_f - lower_f);
                const adapted = 1.0 - ratio * (1.0 - FDLayoutConstants.COOLING_ADAPTATION_FACTOR);
                _.coolingFactor = @max(FDLayoutConstants.COOLING_ADAPTATION_FACTOR, adapted);
            } else {
                _.coolingFactor = 1.0;
            }
            _.initialCoolingFactor = _.coolingFactor;
            _.maxNodeDisplacement = FDLayoutConstants.MAX_NODE_DISPLACEMENT;
        }

        _.maxIterations = @max(s * 5, _.maxIterations);
        _.displacementThresholdPerNode = (3.0 * FDLayoutConstants.DEFAULT_EDGE_LENGTH) / 100.0;
        _.totalDisplacementThreshold = _.displacementThresholdPerNode * s_f;
        _.repulsionRange = _.calcRepulsionRange();
    }

    /// Calculates spring forces for all edges
    pub fn calcSpringForces(*_, alloc: std.mem.Allocator): void! {
        const lEdges = try _.getAllEdges(alloc);
        let i: usize = 0;
        while (i < lEdges.len) {
            const eid = lEdges[i];
            const ideal = _.base.graphManager.edges_arena.items[eid].idealLength;
            _.calcSpringForce(eid, ideal);
            i += 1;
        }
    }

    /// Calculates spring force for a single edge (matching FDLayout.prototype.calcSpringForce)
    pub fn calcSpringForce(*_, edge_id: EdgeId, idealLength: f64) {
        const sourceId = _.base.graphManager.edges_arena.items[edge_id].source;
        const targetId = _.base.graphManager.edges_arena.items[edge_id].target;
        const srcRect = _.base.graphManager.nodes_arena.items[sourceId].rect;
        const tgtRect = _.base.graphManager.nodes_arena.items[targetId].rect;
        const srcChild = _.base.graphManager.nodes_arena.items[sourceId].child;
        const tgtChild = _.base.graphManager.nodes_arena.items[targetId].child;

        if (_.base.uniformLeafNodeSizes && srcChild == INVALID_ID && tgtChild == INVALID_ID) {
            _.base.graphManager.edges_arena.items[edge_id].updateLengthSimple(srcRect, tgtRect);
        } else {
            _.base.graphManager.edges_arena.items[edge_id].updateLength(srcRect, tgtRect);
            if (_.base.graphManager.edges_arena.items[edge_id].isOverlapingSourceAndTarget) {
                return;
            }
        }

        const length = _.base.graphManager.edges_arena.items[edge_id].length;
        if (length == 0.0) return;

        const elasticity = _.base.graphManager.edges_arena.items[edge_id].edgeElasticity;
        const springForce = elasticity * (length - idealLength);
        const lx = _.base.graphManager.edges_arena.items[edge_id].lengthX;
        const ly = _.base.graphManager.edges_arena.items[edge_id].lengthY;

        const springForceX = springForce * (lx / length);
        const springForceY = springForce * (ly / length);

        _.base.graphManager.nodes_arena.items[sourceId].springForceX += springForceX;
        _.base.graphManager.nodes_arena.items[sourceId].springForceY += springForceY;
        _.base.graphManager.nodes_arena.items[targetId].springForceX -= springForceX;
        _.base.graphManager.nodes_arena.items[targetId].springForceY -= springForceY;
    }

    /// Calculates repulsion forces between all pairs (either FR-grid variant or exact O(n^2))
    pub fn calcRepulsionForces(
        *_,
        alloc: std.mem.Allocator,
        gridUpdateAllowed: bool,
        forceToNodeSurroundingUpdate: bool,
    ): void! {
        const lNodes = try _.getAllNodes(alloc);

        if (_.useFRGridVariant && _.repulsionRange > 0.0) {
            if ((_.totalIterations % FDLayoutConstants.GRID_CALCULATION_CHECK_PERIOD == 1 && gridUpdateAllowed) || _.grid.cells.len == 0) {
                try _.updateGrid(alloc);
            }

            let processedNodeSet = LayoutHashSet.init();
            defer processedNodeSet.deinit(alloc);

            let i: usize = 0;
            while (i < lNodes.len) {
                const nodeA = lNodes[i];
                try _.calculateRepulsionForceOfANode(
                    alloc,
                    nodeA,
                    *processedNodeSet,
                    gridUpdateAllowed,
                    forceToNodeSurroundingUpdate,
                );
                try processedNodeSet.add(alloc, nodeA);
                i += 1;
            }
        } else {
            let i: usize = 0;
            while (i < lNodes.len) {
                const nodeA = lNodes[i];
                const ownerA = _.base.graphManager.nodes_arena.items[nodeA].owner;
                let j: usize = i + 1;
                while (j < lNodes.len) {
                    const nodeB = lNodes[j];
                    if (ownerA != _.base.graphManager.nodes_arena.items[nodeB].owner) {
                        j += 1;
                        continue;
                    }
                    try _.calcRepulsionForce(nodeA, nodeB);
                    j += 1;
                }
                i += 1;
            }
        }
    }

    /// Calculates pairwise repulsion force between two nodes (matching FDLayout.prototype.calcRepulsionForce)
    pub fn calcRepulsionForce(*_, nodeA: NodeId, nodeB: NodeId): void! {
        const rectA = _.base.graphManager.nodes_arena.items[nodeA].rect;
        const rectB = _.base.graphManager.nodes_arena.items[nodeB].rect;
        const childrenA: f64 = @floatFromInt(_.base.graphManager.nodes_arena.items[nodeA].noOfChildren);
        const childrenB: f64 = @floatFromInt(_.base.graphManager.nodes_arena.items[nodeB].noOfChildren);

        if (rectA.intersects(rectB)) {
            let overlapAmount: [2]f64 = [0.0, 0.0];
            try IGeometry.calcSeparationAmount(
                rectA,
                rectB,
                *overlapAmount,
                FDLayoutConstants.DEFAULT_EDGE_LENGTH / 2.0,
            );

            const repulsionForceX = 2.0 * overlapAmount[0];
            const repulsionForceY = 2.0 * overlapAmount[1];
            const childrenConstant = (childrenA * childrenB) / (childrenA + childrenB);

            _.base.graphManager.nodes_arena.items[nodeA].repulsionForceX -= childrenConstant * repulsionForceX;
            _.base.graphManager.nodes_arena.items[nodeA].repulsionForceY -= childrenConstant * repulsionForceY;
            _.base.graphManager.nodes_arena.items[nodeB].repulsionForceX += childrenConstant * repulsionForceX;
            _.base.graphManager.nodes_arena.items[nodeB].repulsionForceY += childrenConstant * repulsionForceY;
        } else {
            let distanceX: f64 = 0.0;
            let distanceY: f64 = 0.0;

            const childA = _.base.graphManager.nodes_arena.items[nodeA].child;
            const childB = _.base.graphManager.nodes_arena.items[nodeB].child;

            if (_.base.uniformLeafNodeSizes && childA == INVALID_ID && childB == INVALID_ID) {
                distanceX = rectB.getCenterX() - rectA.getCenterX();
                distanceY = rectB.getCenterY() - rectA.getCenterY();
            } else {
                let clipPoints: [4]f64 = [0.0, 0.0, 0.0, 0.0];
                * = IGeometry.getIntersection2(rectA, rectB, *clipPoints);
                distanceX = clipPoints[2] - clipPoints[0];
                distanceY = clipPoints[3] - clipPoints[1];
            }

            if (@abs(distanceX) < FDLayoutConstants.MIN_REPULSION_DIST) {
                const sgnX = IMath.sign(distanceX);
                distanceX = (if (sgnX == 0.0) 1.0 else sgnX) * FDLayoutConstants.MIN_REPULSION_DIST;
            }
            if (@abs(distanceY) < FDLayoutConstants.MIN_REPULSION_DIST) {
                const sgnY = IMath.sign(distanceY);
                distanceY = (if (sgnY == 0.0) 1.0 else sgnY) * FDLayoutConstants.MIN_REPULSION_DIST;
            }

            const distanceSquared = distanceX * distanceX + distanceY * distanceY;
            const distance = std.math.sqrt(distanceSquared);

            const repA = _.base.graphManager.nodes_arena.items[nodeA].nodeRepulsion;
            const repB = _.base.graphManager.nodes_arena.items[nodeB].nodeRepulsion;
            const repulsionForce = (repA / 2.0 + repB / 2.0) * childrenA * childrenB / distanceSquared;

            const repulsionForceX = repulsionForce * distanceX / distance;
            const repulsionForceY = repulsionForce * distanceY / distance;

            _.base.graphManager.nodes_arena.items[nodeA].repulsionForceX -= repulsionForceX;
            _.base.graphManager.nodes_arena.items[nodeA].repulsionForceY -= repulsionForceY;
            _.base.graphManager.nodes_arena.items[nodeB].repulsionForceX += repulsionForceX;
            _.base.graphManager.nodes_arena.items[nodeB].repulsionForceY += repulsionForceY;
        }
    }

    /// Calculates gravitational forces for all nodes marked for gravitation
    pub fn calcGravitationalForces(*_): void! {
        const lNodes = _.getAllNodesToApplyGravitation();
        let i: usize = 0;
        while (i < lNodes.len) {
            try _.calcGravitationalForce(lNodes[i]);
            i += 1;
        }
    }

    /// Calculates gravitational force for a single node toward its owner graph center
    pub fn calcGravitationalForce(*_, node_id: NodeId): void! {
        const ownerGraph = _.base.graphManager.nodes_arena.items[node_id].owner;
        if (ownerGraph == INVALID_ID) return;

        const g = _.base.graphManager.graphs_arena.items[ownerGraph];
        const ownerCenterX = (g.right + g.left) / 2.0;
        const ownerCenterY = (g.top + g.bottom) / 2.0;

        const node = _.base.graphManager.nodes_arena.items[node_id];
        const distanceX = node.getCenterX() - ownerCenterX;
        const distanceY = node.getCenterY() - ownerCenterY;
        const absDistanceX = @abs(distanceX) + node.getWidth() / 2.0;
        const absDistanceY = @abs(distanceY) + node.getHeight() / 2.0;

        const estSizeBase = try g.getEstimatedSize();

        if (ownerGraph == _.base.graphManager.getRoot()) {
            const estimatedSize = estSizeBase * _.gravityRangeFactor;
            if (absDistanceX > estimatedSize || absDistanceY > estimatedSize) {
                _.base.graphManager.nodes_arena.items[node_id].gravitationForceX = -_.gravityConstant * distanceX;
                _.base.graphManager.nodes_arena.items[node_id].gravitationForceY = -_.gravityConstant * distanceY;
            }
        } else {
            const estimatedSize = estSizeBase * _.compoundGravityRangeFactor;
            if (absDistanceX > estimatedSize || absDistanceY > estimatedSize) {
                _.base.graphManager.nodes_arena.items[node_id].gravitationForceX =
                    -_.gravityConstant * distanceX * _.compoundGravityConstant;
                _.base.graphManager.nodes_arena.items[node_id].gravitationForceY =
                    -_.gravityConstant * distanceY * _.compoundGravityConstant;
            }
        }
    }

    /// Moves all leaf nodes according to accumulated forces and cooling factor,
    /// accumulating `totalDisplacement`.
    pub fn moveNodes(*_, alloc: std.mem.Allocator): void! {
        const lNodes = try _.getAllNodes(alloc);
        _.totalDisplacement = 0.0;
        let i: usize = 0;
        while (i < lNodes.len) {
            const nid = lNodes[i];
            if (_.base.graphManager.nodes_arena.items[nid].child == INVALID_ID) {
                const disp = _.base.graphManager.nodes_arena.items[nid].moveWithCooling(
                    _.coolingFactor,
                    _.maxNodeDisplacement,
                );
                _.totalDisplacement += disp;
            } else {
                _.base.graphManager.nodes_arena.items[nid].resetForces();
            }
            i += 1;
        }
    }

    /// Convergence & oscillation detection (matching FDLayout.prototype.isConverged)
    pub fn isConverged(*_): bool {
        let oscillating = false;
        if (_.totalIterations > _.maxIterations / 3) {
            oscillating = @abs(_.totalDisplacement - _.oldTotalDisplacement) < 2.0;
        }
        const converged = _.totalDisplacement < _.totalDisplacementThreshold;
        _.oldTotalDisplacement = _.totalDisplacement;
        return converged || oscillating;
    }

    pub fn animate(*_, alloc: std.mem.Allocator): void! {
        if (_.base.animationDuringLayout && !_.base.isSubLayout) {
            if (_.notAnimatedIterations == _.base.animationPeriod) {
                try _.base.update(alloc);
                _.notAnimatedIterations = 0;
            } else {
                _.notAnimatedIterations += 1;
            }
        }
    }

    /// Computes noOfChildren weight for every node in the graph manager
    pub fn calcNoOfChildrenForAllNodes(*_, alloc: std.mem.Allocator): void! {
        const allNodes = try _.getAllNodes(alloc);
        let i: usize = 0;
        while (i < allNodes.len) {
            const nid = allNodes[i];
            _.base.graphManager.nodes_arena.items[nid].noOfChildren =
                _.base.graphManager.getNoOfChildren(nid);
            i += 1;
        }
    }

    // -------------------------------------------------------------------------
    // FR-Grid Variant Repulsion Force Calculation
    // -------------------------------------------------------------------------

    pub fn calcRepulsionRange(): f64 {
        return 2.0 * (1.0 + 1.0) * _.idealEdgeLength;
    }

    pub fn calcGrid(alloc: std.mem.Allocator, graph_id: GraphId): FDGrid! {
        const g = _.base.graphManager.graphs_arena.items[graph_id];
        const width = @max(g.right - g.left, _.repulsionRange);
        const height = @max(g.bottom - g.top, _.repulsionRange);
        const sx_f = @ceil(width / _.repulsionRange);
        const sy_f = @ceil(height / _.repulsionRange);
        const sizeX: usize = @max(1, @as(usize, @intFromFloat(sx_f)));
        const sizeY: usize = @max(1, @as(usize, @intFromFloat(sy_f)));
        return FDGrid.init(alloc, sizeX, sizeY);
    }

    pub fn addNodeToGrid(*_, alloc: std.mem.Allocator, node_id: NodeId, left: f64, top: f64): void! {
        const rect = _.base.graphManager.nodes_arena.items[node_id].rect;
        const max_x: isize = @intCast(_.grid.sizeX - 1);
        const max_y: isize = @intCast(_.grid.sizeY - 1);

        let startX: isize = @intFromFloat(@floor((rect.x - left) / _.repulsionRange));
        let finishX: isize = @intFromFloat(@floor((rect.width + rect.x - left) / _.repulsionRange));
        let startY: isize = @intFromFloat(@floor((rect.y - top) / _.repulsionRange));
        let finishY: isize = @intFromFloat(@floor((rect.height + rect.y - top) / _.repulsionRange));

        startX = @max(0, @min(startX, max_x));
        finishX = @max(startX, @min(finishX, max_x));
        startY = @max(0, @min(startY, max_y));
        finishY = @max(startY, @min(finishY, max_y));

        _.base.graphManager.nodes_arena.items[node_id].setGridCoordinates(startX, finishX, startY, finishY);

        let i: isize = startX;
        while (i <= finishX) {
            let j: isize = startY;
            while (j <= finishY) {
                const cell = _.grid.cellPtr(@intCast(i), @intCast(j));
                try cell.append(alloc, node_id);
                j += 1;
            }
            i += 1;
        }
    }

    pub fn updateGrid(*_, alloc: std.mem.Allocator): void! {
        const root = _.base.graphManager.getRoot();
        if (root == INVALID_ID) return;

        _.grid.deinit(alloc);
        _.grid = try _.calcGrid(alloc, root);

        const rootLeft = _.base.graphManager.graphs_arena.items[root].left;
        const rootTop = _.base.graphManager.graphs_arena.items[root].top;
        const lNodes = try _.getAllNodes(alloc);

        let i: usize = 0;
        while (i < lNodes.len) {
            try _.addNodeToGrid(alloc, lNodes[i], rootLeft, rootTop);
            i += 1;
        }
    }

    pub fn calculateRepulsionForceOfANode(
        *_,
        alloc: std.mem.Allocator,
        nodeA: NodeId,
        processedNodeSet: *LayoutHashSet,
        gridUpdateAllowed: bool,
        forceToNodeSurroundingUpdate: bool,
    ): void! {
        const shouldRefresh =
            (_.totalIterations % FDLayoutConstants.GRID_CALCULATION_CHECK_PERIOD == 1 && gridUpdateAllowed) ||
            forceToNodeSurroundingUpdate;

        if (shouldRefresh) {
            let surrounding = LayoutHashSet.init();
            defer surrounding.deinit(alloc);
            _.base.graphManager.nodes_arena.items[nodeA].surrounding.clearRetainingCapacity();

            const nA = _.base.graphManager.nodes_arena.items[nodeA];
            const sizeX_i: isize = @intCast(_.grid.sizeX);
            const sizeY_i: isize = @intCast(_.grid.sizeY);

            let i: isize = nA.startX - 1;
            while (i < nA.finishX + 2) {
                let j: isize = nA.startY - 1;
                while (j < nA.finishY + 2) {
                    if (!(i < 0 || j < 0 || i >= sizeX_i || j >= sizeY_i)) {
                        const cell_nodes = _.grid.cellItems(@intCast(i), @intCast(j));
                        let k: usize = 0;
                        while (k < cell_nodes.len) {
                            const nodeB = cell_nodes[k];
                            if (nA.owner != _.base.graphManager.nodes_arena.items[nodeB].owner || nodeA == nodeB) {
                                k += 1;
                                continue;
                            }
                            if (!processedNodeSet.contains(nodeB) && !surrounding.contains(nodeB)) {
                                const nB = _.base.graphManager.nodes_arena.items[nodeB];
                                const distanceX = @abs(nA.getCenterX() - nB.getCenterX()) -
                                    ((nA.getWidth() / 2.0) + (nB.getWidth() / 2.0));
                                const distanceY = @abs(nA.getCenterY() - nB.getCenterY()) -
                                    ((nA.getHeight() / 2.0) + (nB.getHeight() / 2.0));
                                if (distanceX <= _.repulsionRange && distanceY <= _.repulsionRange) {
                                    try surrounding.add(alloc, nodeB);
                                }
                            }
                            k += 1;
                        }
                    }
                    j += 1;
                }
                i += 1;
            }

            const s_items = surrounding.items();
            let s_idx: usize = 0;
            while (s_idx < s_items.len) {
                try _.base.graphManager.nodes_arena.items[nodeA].surrounding.append(alloc, s_items[s_idx]);
                s_idx += 1;
            }
        }

        const surr_len = _.base.graphManager.nodes_arena.items[nodeA].surrounding.items.len;
        let idx: usize = 0;
        while (idx < surr_len) {
            const nodeB = _.base.graphManager.nodes_arena.items[nodeA].surrounding.items[idx];
            try _.calcRepulsionForce(nodeA, nodeB);
            idx += 1;
        }
    }

    // -------------------------------------------------------------------------
    // Complete runnable force-directed layout step & driver
    // -------------------------------------------------------------------------

    /// Prepares the graph manager and spring embedder before stepping iterations
    pub fn prepareLayout(*_, alloc: std.mem.Allocator): void! {
        _.base.graphManager.calcInclusionTreeDepths();
        const root = _.base.graphManager.getRoot();
        if (root != INVALID_ID) {
            * = _.base.graphManager.calcGraphEstimatedSize(root);
        }
        try _.base.graphManager.calcLowestCommonAncestors(alloc);
        try _.calcNoOfChildrenForAllNodes(alloc);
        try _.calcIdealEdgeLengths(alloc);

        if (!_.base.incremental) {
            try _.base.positionNodesRandomly();
        } else {
            try _.base.graphManager.updateBounds();
        }

        _.base.graphManager.resetAllNodesToApplyGravitation();
        const allNodes = try _.getAllNodes(alloc);
        try _.base.graphManager.setAllNodesToApplyGravitation(alloc, allNodes);

        try _.initSpringEmbedder(alloc);
    }

    /// Executes a single force-directed iteration (spring + repulsion + gravity + move + bounds + cooling).
    /// Returns true if the layout has converged or reached maxIterations.
    pub fn step(*_, alloc: std.mem.Allocator): bool! {
        _.totalIterations += 1;

        try _.calcSpringForces(alloc);
        try _.calcRepulsionForces(alloc, true, false);
        try _.calcGravitationalForces();
        try _.moveNodes(alloc);
        try _.base.graphManager.updateBounds();

        // Linear cooling schedule
        const max_f: f64 = @floatFromInt(@max(1, _.maxIterations));
        const iter_f: f64 = @floatFromInt(_.totalIterations);
        _.coolingFactor = _.initialCoolingFactor * @max(0.01, (max_f - iter_f) / max_f);

        try _.animate(alloc);

        if (_.totalIterations >= _.maxIterations) {
            return true;
        }
        if (_.totalIterations % FDLayoutConstants.CONVERGENCE_CHECK_PERIOD == 0) {
            return _.isConverged();
        }
        return false;
    }

    /// Runs the full force-directed layout to convergence (or maxIterations)
    pub fn runLayout(*_, alloc: std.mem.Allocator): bool! {
        _.base.isLayoutFinished = false;
        if (try _.base.checkLayoutSuccess(alloc)) {
            _.base.isLayoutFinished = true;
            return false;
        }

        try _.prepareLayout(alloc);

        while (true) {
            const done = try _.step(alloc);
            if (done) break;
        }

        if (!_.base.isSubLayout) {
            try _.base.doPostLayout(alloc);
        }

        _.base.isLayoutFinished = true;
        _.base.emit("layoutstop", _.totalIterations);
        return true;
    }
}
