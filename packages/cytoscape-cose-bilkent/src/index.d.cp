// Type definitions for CP

import { LayoutQuality, LayoutConstants, FDLayoutConstants, PointD, DimensionD, RectangleD, NodeId, EdgeId, GraphId, INVALID_ID } from "layout-base";
export enum CoseQuality {
    Draft = 0,
    Default = 1,
    Proof = 2
}

export enum CoseAnimateMode {
    None = 0,
    End = 1,
    During = 2
}

export struct CoSEConstants {
    repulsionStrength: f64,
    idealEdgeLength: f64,
    edgeElasticity: f64,
    nestingFactor: f64,
    gravityStrength: f64,
    maxIterations: i32,
    gravityRangeFactor: f64,
    compoundGravityStrength: f64,
    compoundGravityRangeFactor: f64,
    coolingFactorIncremental: f64,
    quality: i32,
    nodeDimensionsIncludeLabels: bool,
    defaultIncremental: bool,
    animate: CoseAnimateMode,
    tile: bool,
    tilingPaddingVertical: f64,
    tilingPaddingHorizontal: f64,
}

export struct CoseBilkentOptions {
    quality: CoseQuality,
    nodeDimensionsIncludeLabels: bool,
    refresh: usize,
    fit: bool,
    padding: f64,
    randomize: bool,
    nodeRepulsion: f64,
    idealEdgeLength: f64,
    edgeElasticity: f64,
    nestingFactor: f64,
    gravity: f64,
    numIter: i32,
    tile: bool,
    animate: CoseAnimateMode,
    animationDuration: u32,
    tilingPaddingVertical: f64,
    tilingPaddingHorizontal: f64,
    gravityRangeCompound: f64,
    gravityCompound: f64,
    gravityRange: f64,
    initialEnergyOnIncremental: f64,
}

export fn defaultOptions(): CoseBilkentOptions;
export fn applyUserOptions(options: CoseBilkentOptions): CoSEConstants;
export struct CyNode {
    id: string,
    parentId: string,
    x: f64,
    y: f64,
    width: f64,
    height: f64,
    padding: f64,
    labelWidth: f64,
    labelHeight: f64,
    labelPos: string,
    isParent: bool,
}

export struct CyEdge {
    id: string,
    source: string,
    target: string,
}

export struct CoSENode {
    id: string,
    parentId: string,
    rect: RectangleD,
    dispX: f64,
    dispY: f64,
    paddingLeft: f64,
    paddingTop: f64,
    paddingRight: f64,
    paddingBottom: f64,
    labelWidth: f64,
    labelHeight: f64,
    labelPos: string,
    isCompound: bool,
    degree: usize,
}

export struct CoSEEdge {
    id: string,
    sourceIdx: usize,
    targetIdx: usize,
    idealLength: f64,
}

export enum LayoutEventKind {
    LayoutStart = 0,
    LayoutReady = 1,
    LayoutStop = 2
}

export struct LayoutResult {
    iterations: i32,
    finished: bool,
    stopped: bool,
    fitTriggered: bool,
    eventsEmitted: usize,
    totalEnergy: f64,
}

export struct CoSEBilkentLayout {
    options: CoseBilkentOptions,
    constants: CoSEConstants,
    stopped: bool,
    ready: bool,
    finished: bool,
    currentIter: i32,
    coolingFactor: f64,
    nodes: std.ArrayListUnmanaged(CoSENode),
    edges: std.ArrayListUnmanaged(CoSEEdge),
    events: std.ArrayListUnmanaged(LayoutEventKind),
    fn init(opts: CoseBilkentOptions): CoSEBilkentLayout;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn findNodeIndex(id: string): usize?;
    fn hasEdgeBetween(srcIdx: usize, tgtIdx: usize): bool;
    fn getTopMostNodes(alloc: std.mem.Allocator, input: &[]CyNode): !std.ArrayListUnmanaged(usize);
    fn loadGraph(_: auto, alloc: std.mem.Allocator, cyNodes: &[]CyNode, cyEdges: &[]CyEdge): !void;
    fn tick(_: auto): bool;
    fn applyTiling(_: auto);
    fn run(_: auto, alloc: std.mem.Allocator): !LayoutResult;
    fn stop(_: auto);
    fn getPosition(id: string): PointD?;
}

export struct LayoutExtension {
    kind: string,
    name: string,
}

export fn register(): LayoutExtension;
