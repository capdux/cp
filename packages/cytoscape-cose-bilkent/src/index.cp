// Source: npm/cytoscape-cose-bilkent@4.1.0 (https://github.com/cytoscape/cytoscape.js-cose-bilkent, MIT) | Upstream LOC: 390 -> CP LOC: 466 (119.5%)
// Pure-CP port of cytoscape-cose-bilkent@4.1.0 built on layout-base

const std = @import("std");
import {
    LayoutQuality,
    LayoutConstants,
    FDLayoutConstants,
    PointD,
    DimensionD,
    RectangleD,
    NodeId,
    EdgeId,
    GraphId,
    INVALID_ID,
} from "layout-base";

pub const VERSION: string = "4.1.0";

/// Layout quality presets matching upstream 'draft', 'default', 'proof'.
pub enum CoseQuality {
    Draft = 0,
    Default = 1,
    Proof = 2,
}

/// Animation mode matching upstream 'during', 'end', or false (None).
pub enum CoseAnimateMode {
    None = 0,
    End = 1,
    During = 2,
}

/// CoSE-Bilkent runtime constants derived from user options.
pub struct CoSEConstants {
    pub repulsionStrength: f64 = FDLayoutConstants.DEFAULT_REPULSION_STRENGTH;
    pub idealEdgeLength: f64 = FDLayoutConstants.DEFAULT_EDGE_LENGTH;
    pub edgeElasticity: f64 = FDLayoutConstants.DEFAULT_SPRING_STRENGTH;
    pub nestingFactor: f64 = FDLayoutConstants.PER_LEVEL_IDEAL_EDGE_LENGTH_FACTOR;
    pub gravityStrength: f64 = FDLayoutConstants.DEFAULT_GRAVITY_STRENGTH;
    pub maxIterations: i32 = 2500;
    pub gravityRangeFactor: f64 = FDLayoutConstants.DEFAULT_GRAVITY_RANGE_FACTOR;
    pub compoundGravityStrength: f64 = FDLayoutConstants.DEFAULT_COMPOUND_GRAVITY_STRENGTH;
    pub compoundGravityRangeFactor: f64 = FDLayoutConstants.DEFAULT_COMPOUND_GRAVITY_RANGE_FACTOR;
    pub coolingFactorIncremental: f64 = 0.5;
    pub quality: i32 = 1;
    pub nodeDimensionsIncludeLabels: bool = false;
    pub defaultIncremental: bool = false;
    pub animate: CoseAnimateMode = CoseAnimateMode.End;
    pub tile: bool = true;
    pub tilingPaddingVertical: f64 = 10.0;
    pub tilingPaddingHorizontal: f64 = 10.0;
}

/// User-facing CoSE-Bilkent layout options matching upstream `defaults`.
pub struct CoseBilkentOptions {
    pub quality: CoseQuality = CoseQuality.Default;
    pub nodeDimensionsIncludeLabels: bool = false;
    pub refresh: usize = 30;
    pub fit: bool = true;
    pub padding: f64 = 10.0;
    pub randomize: bool = true;
    pub nodeRepulsion: f64 = 4500.0;
    pub idealEdgeLength: f64 = 50.0;
    pub edgeElasticity: f64 = 0.45;
    pub nestingFactor: f64 = 0.1;
    pub gravity: f64 = 0.25;
    pub numIter: i32 = 2500;
    pub tile: bool = true;
    pub animate: CoseAnimateMode = CoseAnimateMode.End;
    pub animationDuration: u32 = 500;
    pub tilingPaddingVertical: f64 = 10.0;
    pub tilingPaddingHorizontal: f64 = 10.0;
    pub gravityRangeCompound: f64 = 1.5;
    pub gravityCompound: f64 = 1.0;
    pub gravityRange: f64 = 3.8;
    pub initialEnergyOnIncremental: f64 = 0.5;
}

pub fn defaultOptions(): CoseBilkentOptions {
    return CoseBilkentOptions{};
}

/// Translate user options into CoSEConstants (matching upstream `getUserOptions`).
pub fn applyUserOptions(options: CoseBilkentOptions): CoSEConstants {
    let c = CoSEConstants{};
    c.repulsionStrength = options.nodeRepulsion;
    c.idealEdgeLength = options.idealEdgeLength;
    c.edgeElasticity = options.edgeElasticity;
    c.nestingFactor = options.nestingFactor;
    c.gravityStrength = options.gravity;
    c.maxIterations = options.numIter;
    c.gravityRangeFactor = options.gravityRange;
    c.compoundGravityStrength = options.gravityCompound;
    c.compoundGravityRangeFactor = options.gravityRangeCompound;
    c.coolingFactorIncremental = options.initialEnergyOnIncremental;
    c.quality = if (options.quality == CoseQuality.Draft) 0 else if (options.quality == CoseQuality.Proof) 2 else 1;
    c.nodeDimensionsIncludeLabels = options.nodeDimensionsIncludeLabels;
    c.defaultIncremental = !options.randomize;
    c.animate = options.animate;
    c.tile = options.tile;
    c.tilingPaddingVertical = options.tilingPaddingVertical;
    c.tilingPaddingHorizontal = options.tilingPaddingHorizontal;
    return c;
}

/// Cytoscape node descriptor passed into the CoSE-Bilkent layout runner.
pub struct CyNode {
    pub id: string = "";
    pub parentId: string = "";
    pub x: f64 = 0.0;
    pub y: f64 = 0.0;
    pub width: f64 = 30.0;
    pub height: f64 = 30.0;
    pub padding: f64 = 0.0;
    pub labelWidth: f64 = 0.0;
    pub labelHeight: f64 = 0.0;
    pub labelPos: string = "center";
    pub isParent: bool = false;
}

/// Cytoscape edge descriptor passed into the CoSE-Bilkent layout runner.
pub struct CyEdge {
    pub id: string = "";
    pub source: string = "";
    pub target: string = "";
}

/// Positioned node record in CoSE layout engine.
pub struct CoSENode {
    pub id: string = "";
    pub parentId: string = "";
    pub rect: RectangleD = RectangleD.init(0.0, 0.0, 30.0, 30.0);
    pub dispX: f64 = 0.0;
    pub dispY: f64 = 0.0;
    pub paddingLeft: f64 = 0.0;
    pub paddingTop: f64 = 0.0;
    pub paddingRight: f64 = 0.0;
    pub paddingBottom: f64 = 0.0;
    pub labelWidth: f64 = 0.0;
    pub labelHeight: f64 = 0.0;
    pub labelPos: string = "center";
    pub isCompound: bool = false;
    pub degree: usize = 0;
}

/// Positioned edge connecting two node indices.
pub struct CoSEEdge {
    pub id: string = "";
    pub sourceIdx: usize = 0;
    pub targetIdx: usize = 0;
    pub idealLength: f64 = 50.0;
}

/// Lifecycle events emitted during layout execution.
pub enum LayoutEventKind {
    LayoutStart = 0,
    LayoutReady = 1,
    LayoutStop = 2,
}

/// Result of running CoSE-Bilkent layout on a graph.
pub struct LayoutResult {
    pub iterations: i32 = 0;
    pub finished: bool = false;
    pub stopped: bool = false;
    pub fitTriggered: bool = false;
    pub eventsEmitted: usize = 0;
    pub totalEnergy: f64 = 0.0;
}

/// CoSE-Bilkent compound force-directed layout runner (`_CoSELayout`).
pub struct CoSEBilkentLayout {
    pub options: CoseBilkentOptions;
    pub constants: CoSEConstants;
    pub stopped: bool;
    pub ready: bool;
    pub finished: bool;
    pub currentIter: i32;
    pub coolingFactor: f64;
    pub nodes: std.ArrayListUnmanaged(CoSENode);
    pub edges: std.ArrayListUnmanaged(CoSEEdge);
    pub events: std.ArrayListUnmanaged(LayoutEventKind);

    pub static fn init(opts: CoseBilkentOptions): CoSEBilkentLayout {
        const c = applyUserOptions(opts);
        const cool = if (c.defaultIncremental) c.coolingFactorIncremental else 1.0;
        return CoSEBilkentLayout{
            options: opts,
            constants: c,
            stopped: false,
            ready: false,
            finished: false,
            currentIter: 0,
            coolingFactor: cool,
            nodes: .empty,
            edges: .empty,
            events: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.nodes.deinit(alloc);
        _.edges.deinit(alloc);
        _.events.deinit(alloc);
    }

    pub fn findNodeIndex(id: string): usize? {
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            if (std.mem.eql(u8, _.nodes.items[i].id, id)) return i;
            i += 1;
        }
        return null;
    }

    pub fn hasEdgeBetween(srcIdx: usize, tgtIdx: usize): bool {
        let i: usize = 0;
        while (i < _.edges.items.len) {
            const e = _.edges.items[i];
            if ((e.sourceIdx == srcIdx && e.targetIdx == tgtIdx) ||
                (e.sourceIdx == tgtIdx && e.targetIdx == srcIdx)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Filter out nodes whose ancestors also appear in the provided slice (`getTopMostNodes`).
    pub fn getTopMostNodes(alloc: std.mem.Allocator, input: []const CyNode): std.ArrayListUnmanaged(usize)! {
        let roots: std.ArrayListUnmanaged(usize) = .empty;
        let i: usize = 0;
        while (i < input.len) {
            let hasAncestor = false;
            const curParent = input[i].parentId;
            if (curParent.len > 0) {
                let j: usize = 0;
                while (j < input.len) {
                    if (std.mem.eql(u8, input[j].id, curParent)) {
                        hasAncestor = true;
                        break;
                    }
                    j += 1;
                }
            }
            if (!hasAncestor) try roots.append(alloc, i);
            i += 1;
        }
        return roots;
    }

    /// Populate internal CoSE nodes & edges from Cytoscape descriptors.
    pub fn loadGraph(*_, alloc: std.mem.Allocator, cyNodes: []const CyNode, cyEdges: []const CyEdge): void! {
        _.nodes.clearRetainingCapacity();
        _.edges.clearRetainingCapacity();

        let i: usize = 0;
        while (i < cyNodes.len) {
            const cn = cyNodes[i];
            let x = cn.x - cn.width / 2.0;
            let y = cn.y - cn.height / 2.0;
            if (std.math.isNan(x)) x = 0.0;
            if (std.math.isNan(y)) y = 0.0;
            if (_.options.randomize && !cn.isParent) {
                const seed: f64 = f64(i + 1);
                x = @sin(seed * 12.9898) * 100.0;
                y = @cos(seed * 78.233) * 100.0;
            }
            let node = CoSENode{
                id: cn.id,
                parentId: cn.parentId,
                rect: RectangleD.init(x, y, cn.width, cn.height),
                paddingLeft: cn.padding,
                paddingTop: cn.padding,
                paddingRight: cn.padding,
                paddingBottom: cn.padding,
                isCompound: cn.isParent,
            };
            if (_.options.nodeDimensionsIncludeLabels && cn.isParent) {
                node.labelWidth = cn.labelWidth;
                node.labelHeight = cn.labelHeight;
                node.labelPos = cn.labelPos;
            }
            try _.nodes.append(alloc, node);
            i += 1;
        }

        let ei: usize = 0;
        while (ei < cyEdges.len) {
            const ce = cyEdges[ei];
            if (srcIdx := _.findNodeIndex(ce.source)) {
                if (tgtIdx := _.findNodeIndex(ce.target)) {
                    if (srcIdx != tgtIdx && !_.hasEdgeBetween(srcIdx, tgtIdx)) {
                        const sameParent = std.mem.eql(u8, _.nodes.items[srcIdx].parentId, _.nodes.items[tgtIdx].parentId);
                        const idealLen = if (sameParent) _.constants.idealEdgeLength else _.constants.idealEdgeLength * (1.0 + _.constants.nestingFactor);
                        try _.edges.append(alloc, CoSEEdge{
                            id: ce.id,
                            sourceIdx: srcIdx,
                            targetIdx: tgtIdx,
                            idealLength: idealLen,
                        });
                        _.nodes.items[srcIdx].degree += 1;
                        _.nodes.items[tgtIdx].degree += 1;
                    }
                }
            }
            ei += 1;
        }
    }

    /// Perform one force-directed CoSE tick (spring + repulsion + gravity).
    pub fn tick(*_): bool {
        if (_.stopped || _.finished) return true;
        const n = _.nodes.items.len;
        if (n <= 1 || _.currentIter >= _.constants.maxIterations) {
            _.finished = true;
            return true;
        }

        let i: usize = 0;
        while (i < n) {
            _.nodes.items[i].dispX = 0.0;
            _.nodes.items[i].dispY = 0.0;
            i += 1;
        }

        i = 0;
        while (i < n) {
            let j = i + 1;
            while (j < n) {
                const dx = _.nodes.items[i].rect.getCenterX() - _.nodes.items[j].rect.getCenterX();
                const dy = _.nodes.items[i].rect.getCenterY() - _.nodes.items[j].rect.getCenterY();
                const distSq = dx * dx + dy * dy + 0.01;
                const dist = @sqrt(distSq);
                const force = _.constants.repulsionStrength / distSq;
                const fx = (dx / dist) * force;
                const fy = (dy / dist) * force;
                _.nodes.items[i].dispX += fx;
                _.nodes.items[i].dispY += fy;
                _.nodes.items[j].dispX -= fx;
                _.nodes.items[j].dispY -= fy;
                j += 1;
            }
            i += 1;
        }

        let ei: usize = 0;
        while (ei < _.edges.items.len) {
            const e = _.edges.items[ei];
            const dx = _.nodes.items[e.targetIdx].rect.getCenterX() - _.nodes.items[e.sourceIdx].rect.getCenterX();
            const dy = _.nodes.items[e.targetIdx].rect.getCenterY() - _.nodes.items[e.sourceIdx].rect.getCenterY();
            const dist = @sqrt(dx * dx + dy * dy + 0.0001);
            const springForce = _.constants.edgeElasticity * (dist - e.idealLength);
            const fx = (dx / dist) * springForce;
            const fy = (dy / dist) * springForce;
            _.nodes.items[e.sourceIdx].dispX += fx;
            _.nodes.items[e.sourceIdx].dispY += fy;
            _.nodes.items[e.targetIdx].dispX -= fx;
            _.nodes.items[e.targetIdx].dispY -= fy;
            ei += 1;
        }

        let totalMove: f64 = 0.0;
        const maxStep = 15.0 * _.coolingFactor;
        i = 0;
        while (i < n) {
            const cx = _.nodes.items[i].rect.getCenterX();
            const cy = _.nodes.items[i].rect.getCenterY();
            const grav = if (_.nodes.items[i].parentId.len > 0) _.constants.compoundGravityStrength else _.constants.gravityStrength;
            _.nodes.items[i].dispX -= cx * grav * 0.05;
            _.nodes.items[i].dispY -= cy * grav * 0.05;

            const mag = @sqrt(_.nodes.items[i].dispX * _.nodes.items[i].dispX + _.nodes.items[i].dispY * _.nodes.items[i].dispY);
            if (mag > 0.0001) {
                const step = if (mag > maxStep) maxStep else mag;
                _.nodes.items[i].rect.x += (_.nodes.items[i].dispX / mag) * step;
                _.nodes.items[i].rect.y += (_.nodes.items[i].dispY / mag) * step;
                totalMove += step;
            }
            i += 1;
        }

        const coolRate: f64 = if (_.constants.quality == 0) 0.95 else if (_.constants.quality == 2) 0.995 else 0.985;
        _.coolingFactor *= coolRate;
        _.currentIter += 1;
        if (totalMove < 0.05 || _.coolingFactor < 0.001 || _.currentIter >= _.constants.maxIterations) {
            _.finished = true;
            return true;
        }
        return false;
    }

    /// Tile zero-degree disconnected nodes with configured horizontal/vertical padding.
    pub fn applyTiling(*_) {
        if (!_.constants.tile) return;
        let cursorX: f64 = 0.0;
        let maxY: f64 = 0.0;
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            const bottom = _.nodes.items[i].rect.y + _.nodes.items[i].rect.height;
            if (_.nodes.items[i].degree > 0 && bottom > maxY) maxY = bottom;
            i += 1;
        }
        const tileY = maxY + _.constants.tilingPaddingVertical;
        i = 0;
        while (i < _.nodes.items.len) {
            if (_.nodes.items[i].degree == 0 && !_.nodes.items[i].isCompound) {
                _.nodes.items[i].rect.x = cursorX;
                _.nodes.items[i].rect.y = tileY;
                cursorX += _.nodes.items[i].rect.width + _.constants.tilingPaddingHorizontal;
            }
            i += 1;
        }
    }

    /// Execute the full CoSE-Bilkent layout lifecycle.
    pub fn run(*_, alloc: std.mem.Allocator): LayoutResult! {
        _.stopped = false;
        _.finished = false;
        _.ready = false;
        _.events.clearRetainingCapacity();
        try _.events.append(alloc, LayoutEventKind.LayoutStart);
        while (!_.stopped && !_.finished) {
            const done = _.tick();
            if (!_.ready) {
                _.ready = true;
                try _.events.append(alloc, LayoutEventKind.LayoutReady);
            }
            if (done) break;
        }
        _.applyTiling();
        _.finished = true;
        try _.events.append(alloc, LayoutEventKind.LayoutStop);
        return LayoutResult{
            iterations: _.currentIter,
            finished: _.finished,
            stopped: _.stopped,
            fitTriggered: _.options.fit,
            eventsEmitted: _.events.items.len,
            totalEnergy: _.coolingFactor,
        };
    }

    pub fn stop(*_) {
        _.stopped = true;
    }

    pub fn getPosition(id: string): PointD? {
        if (idx := _.findNodeIndex(id)) {
            const r = _.nodes.items[idx].rect;
            return PointD.init(r.getCenterX(), r.getCenterY());
        }
        return null;
    }
}

/// Extension registration descriptor for Cytoscape registry (`register(cytoscape)`).
pub struct LayoutExtension {
    pub kind: string = "layout";
    pub name: string = "cose-bilkent";
}

pub fn register(): LayoutExtension {
    return LayoutExtension{};
}
