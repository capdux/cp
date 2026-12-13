// Type definitions for CP

export class Integer {
    fn clampToI32(val: f64): i32;
    fn maxI32(a: i32, b: i32): i32;
    fn minI32(a: i32, b: i32): i32;
}

export enum LayoutQuality {
    Draft = 0,
    Default = 1,
    Proof = 2
}

export class LayoutConstants {
}

export class FDLayoutConstants {
}

export class LayoutOptions {
    quality: i32,
    create_bends_as_needed: bool,
    incremental: bool,
    animation_on_layout: bool,
    animation_during_layout: bool,
    animation_period: usize,
    uniform_leaf_node_sizes: bool,
    node_dimensions_include_labels: bool,
    default_graph_margin: f64,
    animate_during: bool,
    fn defaults(): LayoutOptions;
}

export class FDLayoutOptions {
    base: LayoutOptions,
    max_iterations: usize,
    ideal_edge_length: f64,
    spring_strength: f64,
    repulsion_strength: f64,
    gravity_strength: f64,
    compound_gravity_strength: f64,
    gravity_range_factor: f64,
    compound_gravity_range_factor: f64,
    use_smart_ideal_edge_length: bool,
    use_fr_grid_variant: bool,
    cooling_factor_incremental: f64,
    fn defaults(): FDLayoutOptions;
}

export class DimensionD {
    width: f64,
    height: f64,
    fn init(width: f64, height: f64): DimensionD;
    fn zero(): DimensionD;
    fn getWidth(): f64;
    fn setWidth(_: auto, width: f64);
    fn getHeight(): f64;
    fn setHeight(_: auto, height: f64);
    fn getCopy(): DimensionD;
    fn area(): f64;
    fn equals(other: DimensionD): bool;
}

export class PointD {
    x: f64,
    y: f64,
    fn init(x: f64, y: f64): PointD;
    fn zero(): PointD;
    fn getX(): f64;
    fn getY(): f64;
    fn setX(_: auto, x: f64);
    fn setY(_: auto, y: f64);
    fn getDifference(pt: PointD): DimensionD;
    fn getCopy(): PointD;
    fn translate(_: auto, dim: DimensionD): PointD;
    fn translateXY(_: auto, dx: f64, dy: f64);
    fn distanceTo(other: PointD): f64;
    fn equals(other: PointD): bool;
}

export class Point {
    x: f64,
    y: f64,
    fn init(x: f64, y: f64): Point;
    fn zero(): Point;
    fn fromPoint(p: Point): Point;
    fn getX(): f64;
    fn getY(): f64;
    fn getLocation(): Point;
    fn setLocation(_: auto, x: f64, y: f64);
    fn setLocationFromPoint(_: auto, p: Point);
    fn move(_: auto, x: f64, y: f64);
    fn translate(_: auto, dx: f64, dy: f64);
    fn equals(other: Point): bool;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export class RectangleD {
    x: f64,
    y: f64,
    width: f64,
    height: f64,
    fn init(x: f64, y: f64, width: f64, height: f64): RectangleD;
    fn zero(): RectangleD;
    fn getX(): f64;
    fn setX(_: auto, x: f64);
    fn getY(): f64;
    fn setY(_: auto, y: f64);
    fn getWidth(): f64;
    fn setWidth(_: auto, width: f64);
    fn getHeight(): f64;
    fn setHeight(_: auto, height: f64);
    fn getRight(): f64;
    fn getBottom(): f64;
    fn intersects(a: RectangleD): bool;
    fn getCenterX(): f64;
    fn getMinX(): f64;
    fn getMaxX(): f64;
    fn getCenterY(): f64;
    fn getMinY(): f64;
    fn getMaxY(): f64;
    fn getWidthHalf(): f64;
    fn getHeightHalf(): f64;
    fn getCenter(): PointD;
    fn containsPoint(px: f64, py: f64): bool;
    fn getCopy(): RectangleD;
}

export class Transform {
    lworldOrgX: f64,
    lworldOrgY: f64,
    ldeviceOrgX: f64,
    ldeviceOrgY: f64,
    lworldExtX: f64,
    lworldExtY: f64,
    ldeviceExtX: f64,
    ldeviceExtY: f64,
    fn init(): Transform;
    fn getWorldOrgX(): f64;
    fn setWorldOrgX(_: auto, wox: f64);
    fn getWorldOrgY(): f64;
    fn setWorldOrgY(_: auto, woy: f64);
    fn getWorldExtX(): f64;
    fn setWorldExtX(_: auto, wex: f64);
    fn getWorldExtY(): f64;
    fn setWorldExtY(_: auto, wey: f64);
    fn getDeviceOrgX(): f64;
    fn setDeviceOrgX(_: auto, dox: f64);
    fn getDeviceOrgY(): f64;
    fn setDeviceOrgY(_: auto, doy: f64);
    fn getDeviceExtX(): f64;
    fn setDeviceExtX(_: auto, dex: f64);
    fn getDeviceExtY(): f64;
    fn setDeviceExtY(_: auto, dey: f64);
    fn transformX(x: f64): f64;
    fn transformY(y: f64): f64;
    fn inverseTransformX(x: f64): f64;
    fn inverseTransformY(y: f64): f64;
    fn transformPoint(inPoint: PointD): PointD;
    fn inverseTransformPoint(inPoint: PointD): PointD;
}

export class IMath {
    fn sign(value: f64): f64;
    fn floor(value: f64): f64;
    fn ceil(value: f64): f64;
    fn clamp(value: f64, min_val: f64, max_val: f64): f64;
    fn approxEq(a: f64, b: f64, eps: f64): bool;
}

export class IGeometry {
    fn decideDirectionsForOverlappingNodes(rectA: RectangleD, rectB: RectangleD, directions: &mut [2]f64);
    fn calcSeparationAmount(rectA: RectangleD, rectB: RectangleD, overlapAmount: &mut [2]f64, separationBuffer: f64): !void;
    fn getCardinalDirection(slope: f64, slopePrime: f64, line: i32): i32;
    fn getIntersection2(rectA: RectangleD, rectB: RectangleD, result: &mut [4]f64): bool;
    fn getIntersection(s1: Point, s2: Point, f1: Point, f2: Point): Point?;
    fn angleOfVector(cx: f64, cy: f64, nx: f64, ny: f64): f64;
    fn doIntersect(p1: Point, p2: Point, p3: Point, p4: Point): bool;
    fn findCircleLineIntersections(ex: f64, ey: f64, lx: f64, ly: f64, cx: f64, cy: f64, r: f64): f64?;
}

export class RandomSeed {
    fn nextDouble(): f64;
    fn reset(seed_val: f64);
    fn getSeed(): f64;
    fn setSeed(seed_val: f64);
}

export class SeededRandom {
    seed: f64,
    x: f64,
    fn init(seed_val: f64): SeededRandom;
    fn nextDouble(_: auto): f64;
    fn nextRange(_: auto, min_val: f64, max_val: f64): f64;
    fn reset(_: auto, seed_val: f64);
}

export class UniqueIDGeneretor {
    fn nextId(): usize;
    fn getLastID(): usize;
    fn reset();
    fn getString(alloc: std.mem.Allocator, id_opt: usize?): ![]u8;
    fn createID(alloc: std.mem.Allocator, existing_id: string?): ![]u8;
}

export class EventListener {
    event: string,
    callback: EventCallback,
    context: usize,
}

export class Emitter {
    listeners: std.ArrayListUnmanaged(EventListener),
    fn init(): Emitter;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addListener(_: auto, alloc: std.mem.Allocator, event: string, callback: EventCallback, context: usize): !void;
    fn removeListener(_: auto, event: string, callback: EventCallback);
    fn emit(event: string, data: usize);
    fn listenerCount(event: string): usize;
    fn clear(_: auto);
}

export class LLNode {
    value: usize,
    prev: usize,
    next: usize,
    active: bool,
}

export class LinkedList {
    nodes: std.ArrayListUnmanaged(LLNode),
    free_list: std.ArrayListUnmanaged(usize),
    head: usize,
    tail: usize,
    length: usize,
    fn init(): LinkedList;
    fn fromSlice(alloc: std.mem.Allocator, vals: &[]usize): !LinkedList;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn size(): usize;
    fn isEmpty(): bool;
    fn allocNode(_: auto, alloc: std.mem.Allocator, val: usize): !usize;
    fn linkBetween(_: auto, prev_id: usize, node_id: usize, next_id: usize): usize;
    fn insertBefore(_: auto, alloc: std.mem.Allocator, val: usize, other_node: usize): !usize;
    fn insertAfter(_: auto, alloc: std.mem.Allocator, val: usize, other_node: usize): !usize;
    fn push(_: auto, alloc: std.mem.Allocator, val: usize): !usize;
    fn unshift(_: auto, alloc: std.mem.Allocator, val: usize): !usize;
    fn removeNode(_: auto, alloc: std.mem.Allocator, node_id: usize): !usize;
    fn pop(_: auto, alloc: std.mem.Allocator): !usize;
    fn shift(_: auto, alloc: std.mem.Allocator): !usize;
    fn getObjectAt(index: usize): !usize;
    fn setObjectAt(_: auto, index: usize, value: usize): !void;
    fn toArray(alloc: std.mem.Allocator): ![]usize;
    fn clear(_: auto);
}

export class LLNodeF64 {
    value: f64,
    prev: usize,
    next: usize,
    active: bool,
}

export class LinkedListF64 {
    nodes: std.ArrayListUnmanaged(LLNodeF64),
    head: usize,
    tail: usize,
    length: usize,
    fn init(): LinkedListF64;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn size(): usize;
    fn push(_: auto, alloc: std.mem.Allocator, val: f64): !usize;
    fn getObjectAt(index: usize): !f64;
    fn setObjectAt(_: auto, index: usize, value: f64): !void;
}

export class LayoutHashMap {
    map: std.AutoHashMapUnmanaged(usize, usize),
    keys: std.ArrayListUnmanaged(usize),
    fn init(): LayoutHashMap;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn put(_: auto, alloc: std.mem.Allocator, key: usize, value: usize): !void;
    fn set(_: auto, alloc: std.mem.Allocator, key: usize, value: usize): !void;
    fn contains(key: usize): bool;
    fn get(key: usize): usize?;
    fn keySet(): &[]usize;
    fn size(): usize;
    fn clear(_: auto);
}

export class LayoutHashSet {
    set: std.AutoHashMapUnmanaged(usize, u8),
    order: std.ArrayListUnmanaged(usize),
    fn init(): LayoutHashSet;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn add(_: auto, alloc: std.mem.Allocator, obj: usize): !void;
    fn remove(_: auto, obj: usize);
    fn clear(_: auto);
    fn contains(obj: usize): bool;
    fn isEmpty(): bool;
    fn size(): usize;
    fn addAllTo(alloc: std.mem.Allocator, list: &mut std.ArrayListUnmanaged(usize)): !void;
    fn addAll(_: auto, alloc: std.mem.Allocator, list: &[]usize): !void;
    fn items(): &[]usize;
}

export class Quicksort {
    fn defaultCompareF64(a: f64, b: f64): bool;
    fn defaultCompareUsize(a: usize, b: usize): bool;
    fn sortF64(arr: []f64, cmp_opt: CompareF64?);
    fn quicksortF64(arr: []f64, p: usize, r: usize, cmp: CompareF64);
    fn partitionF64(arr: []f64, p: usize, r: usize, cmp: CompareF64): usize;
    fn sortUsize(arr: []usize, cmp_opt: CompareUsize?);
    fn quicksortUsize(arr: []usize, p: usize, r: usize, cmp: CompareUsize);
    fn partitionUsize(arr: []usize, p: usize, r: usize, cmp: CompareUsize): usize;
    fn sortLinkedList(list: &mut LinkedList, cmp_opt: CompareUsize?): !void;
    fn quicksortLL(list: &mut LinkedList, p: usize, r: usize, cmp: CompareUsize): !void;
    fn partitionLL(list: &mut LinkedList, p: usize, r: usize, cmp: CompareUsize): !usize;
}

export class Matrix2D {
    rows: usize,
    cols: usize,
    data: []f64,
    fn zeros(alloc: std.mem.Allocator, rows: usize, cols: usize): !Matrix2D;
    fn fromSlice(alloc: std.mem.Allocator, rows: usize, cols: usize, vals: &[]f64): !Matrix2D;
    fn identity(alloc: std.mem.Allocator, n: usize): !Matrix2D;
    fn clone(alloc: std.mem.Allocator): !Matrix2D;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn get(r: usize, c: usize): f64;
    fn set(_: auto, r: usize, c: usize, val: f64);
    fn addAt(_: auto, r: usize, c: usize, delta: f64);
    fn scaleAt(_: auto, r: usize, c: usize, factor: f64);
}

export class Matrix {
    fn multMat(alloc: std.mem.Allocator, a: Matrix2D, b: Matrix2D): !Matrix2D;
    fn transpose(alloc: std.mem.Allocator, a: Matrix2D): !Matrix2D;
    fn multCons(alloc: std.mem.Allocator, array: &[]f64, constant: f64): ![]f64;
    fn minusOp(alloc: std.mem.Allocator, array1: &[]f64, array2: &[]f64): ![]f64;
    fn dotProduct(array1: &[]f64, array2: &[]f64): f64;
    fn mag(array: &[]f64): f64;
    fn normalize(alloc: std.mem.Allocator, array: &[]f64): ![]f64;
    fn multGamma(alloc: std.mem.Allocator, array: &[]f64): ![]f64;
    fn multL(alloc: std.mem.Allocator, array: &[]f64, c_mat: Matrix2D, inv_mat: Matrix2D): ![]f64;
}

export class SVDResult {
    u: Matrix2D,
    v: Matrix2D,
    s: []f64,
    m: usize,
    n: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn reconstruct(alloc: std.mem.Allocator): !Matrix2D;
    fn rank(tol: f64): usize;
}

export class SVD {
    fn hypot(a: f64, b: f64): f64;
    fn svd(alloc: std.mem.Allocator, inputA: Matrix2D): !SVDResult;
}

export class TracebackCell {
    diag: bool,
    up: bool,
    left: bool,
}

export class AlignmentPair {
    sequence1: []u8,
    sequence2: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class NeedlemanWunsch {
    sequence1: string,
    sequence2: string,
    match_score: i32,
    mismatch_penalty: i32,
    gap_penalty: i32,
    iMax: usize,
    jMax: usize,
    grid: []i32,
    tracebackGrid: []TracebackCell,
    alignments: std.ArrayListUnmanaged(AlignmentPair),
    score: i32,
    fn init(alloc: std.mem.Allocator, sequence1: string, sequence2: string, match_score: i32, mismatch_penalty: i32, gap_penalty: i32): !NeedlemanWunsch;
    fn initDefault(alloc: std.mem.Allocator, sequence1: string, sequence2: string): !NeedlemanWunsch;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getScore(): i32;
    fn getAlignments(): &[]AlignmentPair;
    fn getGridCell(i: usize, j: usize): i32;
    fn setGridCell(_: auto, i: usize, j: usize, val: i32);
    fn getTracebackCell(i: usize, j: usize): TracebackCell;
    fn setTracebackCell(_: auto, i: usize, j: usize, cell: TracebackCell);
    fn computeGrids(_: auto);
    fn alignmentTraceback(_: auto, alloc: std.mem.Allocator): !&[]AlignmentPair;
    fn getAllIndexes(alloc: std.mem.Allocator, arr: &[]i32, val: i32): ![]usize;
    fn arrayAllMaxIndexes(alloc: std.mem.Allocator, arr: &[]i32): ![]usize;
}

export enum LabelPosHorizontal {
    None,
    Left,
    Center,
    Right
}

export enum LabelPosVertical {
    None,
    Top,
    Center,
    Bottom
}

export class LGraphObject {
    tag: usize,
    label: string,
    has_v_object: bool,
    fn init(tag: usize, label: string): LGraphObject;
    fn empty(): LGraphObject;
    fn isNull(): bool;
}

export class LNode {
    id: NodeId,
    vGraphObject: LGraphObject,
    rect: RectangleD,
    edges: std.ArrayListUnmanaged(EdgeId),
    owner: GraphId,
    child: GraphId,
    estimatedSize: f64,
    inclusionTreeDepth: i32,
    noOfChildren: usize,
    paddingLeft: f64?,
    labelWidth: f64,
    labelHeight: f64,
    labelPosHorizontal: LabelPosHorizontal,
    labelPosVertical: LabelPosVertical,
    active: bool,
    nodeRepulsion: f64,
    springForceX: f64,
    springForceY: f64,
    repulsionForceX: f64,
    repulsionForceY: f64,
    gravitationForceX: f64,
    gravitationForceY: f64,
    displacementX: f64,
    displacementY: f64,
    startX: isize,
    finishX: isize,
    startY: isize,
    finishY: isize,
    surrounding: std.ArrayListUnmanaged(NodeId),
    fn init(id: NodeId, loc: PointD?, size: DimensionD?, vNode: LGraphObject): LNode;
    fn initSimple(id: NodeId, vNode: LGraphObject): LNode;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getEdges(): &[]EdgeId;
    fn getChild(): GraphId;
    fn hasChild(): bool;
    fn getOwner(): GraphId;
    fn getWidth(): f64;
    fn setWidth(_: auto, width: f64);
    fn getHeight(): f64;
    fn setHeight(_: auto, height: f64);
    fn getCenterX(): f64;
    fn getCenterY(): f64;
    fn getCenter(): PointD;
    fn getLocation(): PointD;
    fn getRect(): RectangleD;
    fn getDiagonal(): f64;
    fn getHalfTheDiagonal(): f64;
    fn setRect(_: auto, upperLeft: PointD, dimension: DimensionD);
    fn setCenter(_: auto, cx: f64, cy: f64);
    fn setLocation(_: auto, x: f64, y: f64);
    fn moveBy(_: auto, dx: f64, dy: f64);
    fn getLeft(): f64;
    fn getRight(): f64;
    fn getTop(): f64;
    fn getBottom(): f64;
    fn getEstimatedSize(): !f64;
    fn getInclusionTreeDepth(): !i32;
    fn scatter(_: auto);
    fn transform(_: auto, trans: Transform);
    fn setGridCoordinates(_: auto, startX: isize, finishX: isize, startY: isize, finishY: isize);
    fn resetForces(_: auto);
    fn moveWithCooling(_: auto, coolingFactor: f64, maxNodeDisplacement: f64): f64;
    fn hasEdge(edge_id: EdgeId): bool;
    fn removeEdgeId(_: auto, edge_id: EdgeId): bool;
}

export class LEdge {
    id: EdgeId,
    vGraphObject: LGraphObject,
    source: NodeId,
    target: NodeId,
    isInterGraph: bool,
    isOverlapingSourceAndTarget: bool,
    length: f64,
    lengthX: f64,
    lengthY: f64,
    bendpoints: std.ArrayListUnmanaged(PointD),
    lca: GraphId,
    sourceInLca: NodeId,
    targetInLca: NodeId,
    active: bool,
    idealLength: f64,
    edgeElasticity: f64,
    fn init(id: EdgeId, source: NodeId, target: NodeId, vEdge: LGraphObject): LEdge;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getSource(): NodeId;
    fn getTarget(): NodeId;
    fn getIsInterGraph(): bool;
    fn getLength(): f64;
    fn getIsOverlapingSourceAndTarget(): bool;
    fn getBendpoints(): &[]PointD;
    fn addBendpoint(_: auto, alloc: std.mem.Allocator, pt: PointD): !void;
    fn getLca(): GraphId;
    fn getSourceInLca(): NodeId;
    fn getTargetInLca(): NodeId;
    fn getOtherEnd(node_id: NodeId): !NodeId;
    fn updateLength(_: auto, sourceRect: RectangleD, targetRect: RectangleD);
    fn updateLengthSimple(_: auto, sourceRect: RectangleD, targetRect: RectangleD);
}

export class LGraph {
    id: GraphId,
    vGraphObject: LGraphObject,
    parent: NodeId,
    nodes: std.ArrayListUnmanaged(NodeId),
    edges: std.ArrayListUnmanaged(EdgeId),
    margin: f64,
    estimatedSize: f64,
    left: f64,
    right: f64,
    top: f64,
    bottom: f64,
    isConnectedFlag: bool,
    active: bool,
    fn init(id: GraphId, parent: NodeId, vGraph: LGraphObject): LGraph;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getNodes(): &[]NodeId;
    fn getEdges(): &[]EdgeId;
    fn getParent(): NodeId;
    fn getLeft(): f64;
    fn getRight(): f64;
    fn getTop(): f64;
    fn getBottom(): f64;
    fn getWidth(): f64;
    fn getHeight(): f64;
    fn isConnected(): bool;
    fn getEstimatedSize(): !f64;
    fn containsNode(node_id: NodeId): bool;
    fn indexOfNode(node_id: NodeId): usize?;
    fn containsEdge(edge_id: EdgeId): bool;
    fn indexOfEdge(edge_id: EdgeId): usize?;
    fn addNodeId(_: auto, alloc: std.mem.Allocator, node_id: NodeId): !void;
    fn removeNodeId(_: auto, node_id: NodeId): !void;
    fn addEdgeId(_: auto, alloc: std.mem.Allocator, edge_id: EdgeId): !void;
    fn removeEdgeId(_: auto, edge_id: EdgeId): !void;
    fn calculateBounds(nodes: &[]LNode): RectangleD;
    fn calculateBoundsByIds(all_nodes: &[]LNode, node_ids: &[]NodeId): RectangleD;
    fn updateLeftTop(_: auto, all_nodes: &[]LNode): Point?;
}

export class LGraphManager {
    graphs_arena: std.ArrayListUnmanaged(LGraph),
    nodes_arena: std.ArrayListUnmanaged(LNode),
    edges_arena: std.ArrayListUnmanaged(LEdge),
    graphs: std.ArrayListUnmanaged(GraphId),
    edges: std.ArrayListUnmanaged(EdgeId),
    rootGraph: GraphId,
    allNodes: std.ArrayListUnmanaged(NodeId),
    allNodesValid: bool,
    allEdges: std.ArrayListUnmanaged(EdgeId),
    allEdgesValid: bool,
    allNodesToApplyGravitation: std.ArrayListUnmanaged(NodeId),
    hasGravitationNodes: bool,
    nodeDimensionsIncludeLabels: bool,
    fn init(): LGraphManager;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn createGraph(_: auto, alloc: std.mem.Allocator, vGraph: LGraphObject): !GraphId;
    fn createNode(_: auto, alloc: std.mem.Allocator, loc: PointD?, size: DimensionD?, vNode: LGraphObject): !NodeId;
    fn createEdge(_: auto, alloc: std.mem.Allocator, vEdge: LGraphObject): !EdgeId;
    fn getGraph(graph_id: GraphId): !LGraph;
    fn getGraphPtr(_: auto, graph_id: GraphId): *LGraph!;
    fn getNode(node_id: NodeId): !LNode;
    fn getNodePtr(_: auto, node_id: NodeId): *LNode!;
    fn getEdge(edge_id: EdgeId): !LEdge;
    fn getEdgePtr(_: auto, edge_id: EdgeId): *LEdge!;
    fn containsGraph(graph_id: GraphId): bool;
    fn indexOfGraph(graph_id: GraphId): usize?;
    fn indexOfInterGraphEdge(edge_id: EdgeId): usize?;
    fn addRoot(_: auto, alloc: std.mem.Allocator): !GraphId;
    fn getRoot(): GraphId;
    fn setRootGraph(_: auto, alloc: std.mem.Allocator, graph_id: GraphId): !void;
    fn addGraph(_: auto, alloc: std.mem.Allocator, newGraph: GraphId, parentNode: NodeId): !GraphId;
    fn addNodeToGraph(_: auto, alloc: std.mem.Allocator, graph_id: GraphId, node_id: NodeId): !NodeId;
    fn addNewNode(_: auto, alloc: std.mem.Allocator, graph_id: GraphId, loc: PointD?, size: DimensionD?, vNode: LGraphObject): !NodeId;
    fn addEdge(_: auto, alloc: std.mem.Allocator, newEdge: EdgeId, sourceNode: NodeId, targetNode: NodeId): !EdgeId;
    fn addNewEdge(_: auto, alloc: std.mem.Allocator, sourceNode: NodeId, targetNode: NodeId, vEdge: LGraphObject): !EdgeId;
    fn removeEdge(_: auto, edge_id: EdgeId): !void;
    fn removeNode(_: auto, alloc: std.mem.Allocator, node_id: NodeId): !void;
    fn removeGraph(_: auto, alloc: std.mem.Allocator, graph_id: GraphId): !void;
    fn getGraphs(): &[]GraphId;
    fn getInterGraphEdges(): &[]EdgeId;
    fn getAllNodes(_: auto, alloc: std.mem.Allocator): !&[]NodeId;
    fn resetAllNodes(_: auto);
    fn getAllEdges(_: auto, alloc: std.mem.Allocator): !&[]EdgeId;
    fn resetAllEdges(_: auto);
    fn resetAllNodesToApplyGravitation(_: auto);
    fn getAllNodesToApplyGravitation(): &[]NodeId;
    fn setAllNodesToApplyGravitation(_: auto, alloc: std.mem.Allocator, nodeList: &[]NodeId): !void;
    fn getNodeParent(node_id: NodeId): NodeId;
    fn isOneAncestorOfOther(firstNode: NodeId, secondNode: NodeId): !bool;
    fn calcLowestCommonAncestors(_: auto, alloc: std.mem.Allocator): !void;
    fn calcLowestCommonAncestor(firstNode: NodeId, secondNode: NodeId): GraphId;
    fn calcInclusionTreeDepths(_: auto);
    fn calcInclusionTreeDepthsFrom(_: auto, graph_id: GraphId, depth: i32);
    fn getGraphInclusionTreeDepth(graph_id: GraphId): !i32;
    fn includesInvalidEdge(_: auto, alloc: std.mem.Allocator): !bool;
    fn getOtherEndInGraph(edge_id: EdgeId, node_id: NodeId, graph_id: GraphId): !NodeId?;
    fn getEdgeListToNode(alloc: std.mem.Allocator, from_node: NodeId, to_node: NodeId): ![]EdgeId;
    fn getEdgesBetween(alloc: std.mem.Allocator, node_a: NodeId, node_b: NodeId): ![]EdgeId;
    fn getNeighborsList(alloc: std.mem.Allocator, node_id: NodeId): !LayoutHashSet;
    fn withChildren(alloc: std.mem.Allocator, node_id: NodeId): !LayoutHashSet;
    fn collectWithChildren(alloc: std.mem.Allocator, node_id: NodeId, out: &mut LayoutHashSet): !void;
    fn getNoOfChildren(node_id: NodeId): usize;
    fn calcNodeEstimatedSize(_: auto, node_id: NodeId): f64;
    fn calcGraphEstimatedSize(_: auto, graph_id: GraphId): f64;
    fn updateNodeBounds(_: auto, node_id: NodeId): !void;
    fn updateGraphBounds(_: auto, graph_id: GraphId, recursive: bool): !void;
    fn updateBounds(_: auto): !void;
    fn updateGraphConnected(_: auto, alloc: std.mem.Allocator, graph_id: GraphId): !bool;
}

export class FlatTree {
    nodes: []NodeId,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DummyNodePath {
    edge_id: EdgeId,
    dummy_nodes: std.ArrayListUnmanaged(NodeId),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Layout {
    emitter: Emitter,
    graphManager: LGraphManager,
    layoutQuality: i32,
    createBendsAsNeeded: bool,
    incremental: bool,
    animationOnLayout: bool,
    animationDuringLayout: bool,
    animationPeriod: usize,
    uniformLeafNodeSizes: bool,
    animateDuring: bool,
    edgeToDummyNodes: std.ArrayListUnmanaged(DummyNodePath),
    isLayoutFinished: bool,
    isSubLayout: bool,
    isRemoteUse: bool,
    updateCount: usize,
    fn init(isRemoteUse: bool): Layout;
    fn initWithOptions(opts: LayoutOptions, isRemoteUse: bool): Layout;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addListener(_: auto, alloc: std.mem.Allocator, event: string, cb: EventCallback, ctx: usize): !void;
    fn removeListener(_: auto, event: string, cb: EventCallback);
    fn emit(event: string, data: usize);
    fn getGraphManager(_: auto): &mut LGraphManager;
    fn setGraphManager(_: auto, alloc: std.mem.Allocator, gm: LGraphManager);
    fn getAllNodes(_: auto, alloc: std.mem.Allocator): !&[]NodeId;
    fn getAllEdges(_: auto, alloc: std.mem.Allocator): !&[]EdgeId;
    fn getAllNodesToApplyGravitation(): &[]NodeId;
    fn newGraph(_: auto, alloc: std.mem.Allocator, vGraph: LGraphObject): !GraphId;
    fn newNode(_: auto, alloc: std.mem.Allocator, vNode: LGraphObject): !NodeId;
    fn newEdge(_: auto, alloc: std.mem.Allocator, vEdge: LGraphObject): !EdgeId;
    fn checkLayoutSuccess(_: auto, alloc: std.mem.Allocator): !bool;
    fn initParameters(_: auto);
    fn runLayout(_: auto, alloc: std.mem.Allocator): !bool;
    fn doPostLayout(_: auto, alloc: std.mem.Allocator): !void;
    fn update(_: auto, alloc: std.mem.Allocator): !void;
    fn transform(_: auto, alloc: std.mem.Allocator): !void;
    fn transformTo(_: auto, alloc: std.mem.Allocator, newLeftTop: PointD): !void;
    fn positionNodesRandomly(_: auto): !void;
    fn positionNodesRandomlyInGraph(_: auto, graph_id: GraphId): !void;
    fn getFlatForest(_: auto, alloc: std.mem.Allocator): ![]FlatTree;
    fn createDummyNodesForBendpoints(_: auto, alloc: std.mem.Allocator, edge_id: EdgeId): !&[]NodeId;
    fn createBendpointsFromDummyNodes(_: auto, alloc: std.mem.Allocator): !void;
    fn transformSlider(sliderValue: f64, defaultValue: f64): f64;
    fn transformSliderRange(sliderValue: f64, defaultValue: f64, minDiv: f64, maxMul: f64): f64;
    fn findCenterOfTree(alloc: std.mem.Allocator, tree_nodes: &[]NodeId): !NodeId?;
    fn calcLowestCommonAncestors(_: auto, alloc: std.mem.Allocator): !void;
    fn findAllSimplePaths(alloc: std.mem.Allocator, source: NodeId, target: NodeId, max_depth: usize): ![][]NodeId;
    fn dfsSimplePaths(alloc: std.mem.Allocator, current: NodeId, target: NodeId, max_depth: usize, path: &mut std.ArrayListUnmanaged(NodeId), visited: &mut LayoutHashSet, results: &mut std.ArrayListUnmanaged([]NodeId)): !void;
}

export class FDGrid {
    sizeX: usize,
    sizeY: usize,
    cells: []std.ArrayListUnmanaged(NodeId),
    fn init(alloc: std.mem.Allocator, sizeX: usize, sizeY: usize): !FDGrid;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn cellPtr(_: auto, x: usize, y: usize): &mut std.ArrayListUnmanaged(NodeId);
    fn cellItems(x: usize, y: usize): &[]NodeId;
}

export class FDLayout {
    base: Layout,
    useSmartIdealEdgeLengthCalculation: bool,
    gravityConstant: f64,
    compoundGravityConstant: f64,
    gravityRangeFactor: f64,
    compoundGravityRangeFactor: f64,
    displacementThresholdPerNode: f64,
    totalDisplacementThreshold: f64,
    coolingFactor: f64,
    initialCoolingFactor: f64,
    totalDisplacement: f64,
    oldTotalDisplacement: f64,
    maxIterations: usize,
    totalIterations: usize,
    notAnimatedIterations: usize,
    maxNodeDisplacement: f64,
    repulsionRange: f64,
    useFRGridVariant: bool,
    idealEdgeLength: f64,
    grid: FDGrid,
    fn init(): FDLayout;
    fn initWithOptions(opts: FDLayoutOptions): FDLayout;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getGraphManager(_: auto): &mut LGraphManager;
    fn getAllNodes(_: auto, alloc: std.mem.Allocator): !&[]NodeId;
    fn getAllEdges(_: auto, alloc: std.mem.Allocator): !&[]EdgeId;
    fn getAllNodesToApplyGravitation(): &[]NodeId;
    fn initParameters(_: auto, alloc: std.mem.Allocator);
    fn calcIdealEdgeLengths(_: auto, alloc: std.mem.Allocator): !void;
    fn initSpringEmbedder(_: auto, alloc: std.mem.Allocator): !void;
    fn calcSpringForces(_: auto, alloc: std.mem.Allocator): !void;
    fn calcSpringForce(_: auto, edge_id: EdgeId, idealLength: f64);
    fn calcRepulsionForces(_: auto, alloc: std.mem.Allocator, gridUpdateAllowed: bool, forceToNodeSurroundingUpdate: bool): !void;
    fn calcRepulsionForce(_: auto, nodeA: NodeId, nodeB: NodeId): !void;
    fn calcGravitationalForces(_: auto): !void;
    fn calcGravitationalForce(_: auto, node_id: NodeId): !void;
    fn moveNodes(_: auto, alloc: std.mem.Allocator): !void;
    fn isConverged(_: auto): bool;
    fn animate(_: auto, alloc: std.mem.Allocator): !void;
    fn calcNoOfChildrenForAllNodes(_: auto, alloc: std.mem.Allocator): !void;
    fn calcRepulsionRange(): f64;
    fn calcGrid(alloc: std.mem.Allocator, graph_id: GraphId): !FDGrid;
    fn addNodeToGrid(_: auto, alloc: std.mem.Allocator, node_id: NodeId, left: f64, top: f64): !void;
    fn updateGrid(_: auto, alloc: std.mem.Allocator): !void;
    fn calculateRepulsionForceOfANode(_: auto, alloc: std.mem.Allocator, nodeA: NodeId, processedNodeSet: &mut LayoutHashSet, gridUpdateAllowed: bool, forceToNodeSurroundingUpdate: bool): !void;
    fn prepareLayout(_: auto, alloc: std.mem.Allocator): !void;
    fn step(_: auto, alloc: std.mem.Allocator): !bool;
    fn runLayout(_: auto, alloc: std.mem.Allocator): !bool;
}

