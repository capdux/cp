// Comprehensive unit test suite for packages/cytoscape (pure CP port of npm/cytoscape@3.35.0)
const std = @import("std");
import {
    VERSION,
    Value,
    Point,
    BoundingBox,
    convexHull,
    intersectLineEllipse,
    qbezierPtAt,
    parseColor,
    RgbColor,
    RgbaColor,
    lerpColor,
    contrastRatio,
    fnv1a32,
    IndexedMinHeap,
    CyEventEmitter,
    CytoscapeEvent,
    parseEasing,
    EasingSpec,
    AnimationOptions,
    parseSelector,
    StyleSheet,
    styleSheetToJson,
    validateStyleSheet,
    PaletteKind,
    sampleColorRamp,
    autoContrastTextColor,
    Cytoscape,
    CytoscapeOptions,
    Collection,
    openNeighborhood,
    incomers,
    outgoers,
    predecessors,
    successors,
    roots,
    leaves,
    components,
    parents,
    children,
    descendants,
    siblings,
    commonAncestors,
    breadthFirstSearch,
    depthFirstSearch,
    SearchOptions,
    topologicalSort,
    checkBipartite,
    dijkstra,
    DijkstraOptions,
    aStar,
    AStarOptions,
    bellmanFord,
    BellmanFordOptions,
    floydWarshall,
    FloydWarshallOptions,
    kruskal,
    prim,
    MstOptions,
    tarjanStronglyConnected,
    kosarajuStronglyConnected,
    hopcroftTarjanBiconnected,
    kargerStein,
    degreeCentrality,
    DegreeCentralityOptions,
    closenessCentrality,
    ClosenessOptions,
    betweennessCentrality,
    BetweennessOptions,
    pageRank,
    PageRankOptions,
    hits,
    markovClustering,
    MarkovClusteringOptions,
    kMeans,
    KMeansOptions,
    hierarchicalClustering,
    HierarchicalOptions,
    louvainCommunities,
    edmondsKarpMaxFlow,
    clusteringCoefficients,
    kCoreDecomposition,
    bronKerboschCliques,
    dsaturGraphColoring,
    isProperColoring,
    findBridges,
    directedTriadCensus,
    weisfeilerLehmanHash,
    hungarianMinCost,
    bidirectionalDijkstra,
    yenKShortestPaths,
    graphGirth,
    PresetPositionEntry,
    PresetLayoutOptions,
    RandomLayoutOptions,
    GridLayoutOptions,
    CircleLayoutOptions,
    ConcentricLayoutOptions,
    BreadthfirstLayoutOptions,
    CoseLayoutOptions,
    runSugiyamaLayout,
    SugiyamaLayoutOptions,
    runTidyTreeLayout,
    TidyTreeOptions,
    runForceAtlas2Layout,
    ForceAtlas2Options,
    runSpectralLayout,
    LayoutBounds,
    importCytoscapeJson,
    importDot,
    exportGexf,
    exportMermaid,
    encodeGraphBinary,
    decodeGraphBinary,
    GraphStore,
    Viewport,
    NodeShapeKind,
    parseNodeShapeKind,
    checkPointInNodeShape,
    intersectLineNodeShape,
    ArrowShapeKind,
    arrowSvgPath,
    computeEdgeGeometry,
    rasterizeGraph,
    SpatialBvh,
    ElementTextureCache,
    TextureAtlasManager,
    SvgDocument,
    Path2D,
    generateCompleteGraph,
    generateCycleGraph,
    summarizeGraph,
    evaluateLayoutQuality,
    searchElements,
    ConstraintSystem,
    ConstraintAxis,
    TemporalGraph,
    TemporalEdge,
    HyperGraph,
} from "cytoscape";

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Version & Foundation (Math, Colors, Hash, Heap)
    if (!std.mem.eql(u8, VERSION, "3.35.0")) return error.BadVersion;

    const ptMid = qbezierPtAt(Point.init(0.0, 0.0), Point.init(50.0, 100.0), Point.init(100.0, 0.0), 0.5);
    if (@abs(ptMid.x - 50.0) > 1e-6 || @abs(ptMid.y - 50.0) > 1e-6) return error.BadBezier;

    const ellHit = intersectLineEllipse(100.0, 0.0, 0.0, 0.0, 40.0, 20.0, 0.0);
    if (@abs(ellHit.x - 20.0) > 1e-6 || @abs(ellHit.y) > 1e-6) return error.BadEllipseIntersect;

    const hullInput: [5]Point = .{
        Point.init(0.0, 0.0),
        Point.init(10.0, 0.0),
        Point.init(5.0, 5.0),
        Point.init(10.0, 10.0),
        Point.init(0.0, 10.0),
    };
    const hull = try convexHull(alloc, &hullInput);
    defer alloc.free(hull);
    if (hull.len != 4) return error.BadConvexHull;

    const redCol = parseColor(alloc, "#ff0000") orelse return error.ColorParseFailed;
    if (redCol.r != 255 || redCol.g != 0 || redCol.b != 0) return error.BadHexColor;
    const namedCol = parseColor(alloc, "cornflowerblue") orelse return error.NamedColorFailed;
    if (namedCol.r != 100 || namedCol.g != 149 || namedCol.b != 237) return error.BadNamedColor;
    const midCol = lerpColor(RgbaColor.init(0, 0, 0, 1.0), RgbaColor.init(200, 100, 50, 1.0), 0.5);
    if (midCol.r != 100 || midCol.g != 50 || midCol.b != 25) return error.BadLerpColor;
    const viridisMid = sampleColorRamp(PaletteKind.Viridis, 0.5);
    if (viridisMid.a < 0.99) return error.BadRamp;
    const contrast = contrastRatio(RgbColor.init(0, 0, 0), RgbColor.init(255, 255, 255));
    if (contrast < 20.5) return error.BadContrast;
    const txtOnDark = autoContrastTextColor(RgbColor.init(10, 10, 10));
    if (txtOnDark.r != 255) return error.BadAutoContrast;

    if (fnv1a32("cytoscape") == 0) return error.BadHash;

    let pq = try IndexedMinHeap.init(alloc, 10);
    defer pq.deinit(alloc);
    pq.pushOrUpdate(3, 5.0);
    pq.pushOrUpdate(1, 10.0);
    pq.decreaseKey(1, 2.0);
    const firstPop = pq.pop() orelse return error.HeapEmpty;
    if (firstPop.id != 1 || @abs(firstPop.priority - 2.0) > 1e-6) return error.BadHeapOrder;

    // 2. Events, Emitter & Easings
    let emitter = CyEventEmitter.init();
    defer emitter.deinit(alloc);
    emitter.recordEvents = true;
    * = try emitter.on(alloc, "tap.ui", "", null, 0);
    * = try emitter.one(alloc, "select", "", null, 0);
    if (emitter.listenerCount("tap.ui") != 1) return error.BadListenerCount;
    const firedSel1 = try emitter.emitSimple(alloc, "select");
    const firedSel2 = try emitter.emitSimple(alloc, "select");
    if (firedSel1 != 1 || firedSel2 != 0) return error.BadOnceListener;
    * = try emitter.off(alloc, ".ui", "");
    if (emitter.listenerCount("tap") != 0) return error.BadOffNamespace;

    const easeSpec = parseEasing(alloc, "ease-in-out-cubic");
    if (@abs(easeSpec.eval(0.0)) > 1e-6 || @abs(easeSpec.eval(1.0) - 1.0) > 1e-6) return error.BadEasing;
    const springSpec = parseEasing(alloc, "spring(500, 20)");
    if (@abs(springSpec.eval(1.0) - 1.0) > 1e-6) return error.BadSpringEasing;

    // 3. Core Graph, Compound Hierarchy, Selectors & Stylesheets
    let cy = try Cytoscape.init(alloc, CytoscapeOptions{
        width: 800.0,
        height: 600.0,
        styleCss: "node { width: 40px; height: 40px; shape: round-rectangle; background-color: #3498db; label: data(id); }" ++
            " node.important { background-color: #e74c3c; border-width: 2px; }" ++
            " edge { width: 2px; curve-style: bezier; target-arrow-shape: triangle; }",
    });
    defer cy.deinit();

    const pIdx = try cy.addNode("group1", Point.init(100.0, 100.0));
    const aIdx = try cy.addChildNode("a", "group1", Point.init(50.0, 50.0), "important");
    const bIdx = try cy.addChildNode("b", "group1", Point.init(150.0, 50.0), "normal");
    const cIdx = try cy.addNode("c", Point.init(250.0, 100.0));
    const dIdx = try cy.addNode("d", Point.init(350.0, 100.0));
    const eIdx = try cy.addNode("e", Point.init(250.0, 200.0));

    try cy.store.elements.items[aIdx].data.setFloat(alloc, "score", 90.0);
    try cy.store.elements.items[bIdx].data.setFloat(alloc, "score", 40.0);
    try cy.store.elements.items[cIdx].data.setFloat(alloc, "score", 70.0);

    const eAB = try cy.addEdge("e_ab", "a", "b");
    const eBC = try cy.addEdge("e_bc", "b", "c");
    const eCD = try cy.addEdge("e_cd", "c", "d");
    const eAC = try cy.addEdge("e_ac", "a", "c");
    const eCE = try cy.addEdge("e_ce", "c", "e");
    const eED = try cy.addEdge("e_ed", "e", "d");
    try cy.store.elements.items[eAB].data.setFloat(alloc, "weight", 1.0);
    try cy.store.elements.items[eBC].data.setFloat(alloc, "weight", 2.0);
    try cy.store.elements.items[eCD].data.setFloat(alloc, "weight", 5.0);
    try cy.store.elements.items[eAC].data.setFloat(alloc, "weight", 10.0);
    try cy.store.elements.items[eCE].data.setFloat(alloc, "weight", 1.0);
    try cy.store.elements.items[eED].data.setFloat(alloc, "weight", 1.0);

    try cy.updateStyle();
    if (cy.store.elements.items[aIdx].style.backgroundColor.r != 231) return error.BadStyleCascade;
    if (!std.mem.eql(u8, cy.store.elements.items[aIdx].style.label, "a")) return error.BadDataMapper;

    let styleReport = try validateStyleSheet(alloc, &cy.stylesheet);
    defer styleReport.deinit(alloc);
    if (!styleReport.isValid()) return error.StyleValidationFailed;
    const styleJson = try styleSheetToJson(alloc, &cy.stylesheet);
    defer alloc.free(styleJson);
    if (std.mem.indexOf(u8, styleJson, "round-rectangle") == null) return error.BadStyleJson;

    // Selector matching: class, data filter, compound combinator
    let impNodes = try cy.filter("node.important");
    defer impNodes.deinit(alloc);
    if (impNodes.len() != 1 || !impNodes.contains(aIdx)) return error.BadClassSelector;

    let highScore = try cy.filter("node[score > 50]");
    defer highScore.deinit(alloc);
    if (highScore.len() != 2 || !highScore.contains(aIdx) || !highScore.contains(cIdx)) return error.BadDataSelector;

    let groupChildren = try cy.filter("#group1 > node");
    defer groupChildren.deinit(alloc);
    if (groupChildren.len() != 2) return error.BadCompoundSelector;

    // Compound traversal
    let aCol = try Collection.single(alloc, aIdx);
    defer aCol.deinit(alloc);
    let aSibs = try siblings(alloc, &cy.store, &aCol);
    defer aSibs.deinit(alloc);
    if (aSibs.len() != 1 || !aSibs.contains(bIdx)) return error.BadSiblings;

    let pCol = try Collection.single(alloc, pIdx);
    defer pCol.deinit(alloc);
    let pDesc = try descendants(alloc, &cy.store, &pCol);
    defer pDesc.deinit(alloc);
    if (pDesc.len() != 2) return error.BadDescendants;

    // Remove & restore
    if (!cy.removeById("e")) return error.RemoveFailed;
    if (cy.getElementById("e") != null) return error.StillPresentAfterRemove;
    if (!(try cy.restoreByIdx(eIdx))) return error.RestoreFailed;
    * = try cy.restoreByIdx(eCE);
    * = try cy.restoreByIdx(eED);
    if (cy.getElementById("e") == null) return error.RestoreMissing;

    // 4. Graph Algorithms (BFS, DFS, Dijkstra, A*, Bellman-Ford, Floyd-Warshall, Yen K-Shortest, Kruskal, Prim, Tarjan, Centrality, Clustering)
    let all = try cy.elements();
    defer all.deinit(alloc);

    let bfsRes = try breadthFirstSearch(alloc, &cy.store, &all, &aCol, SearchOptions{ directed: true });
    defer bfsRes.deinit(alloc);
    if (bfsRes.depths.items[dIdx] != 2) return error.BadBfsDepth;

    let dfsRes = try depthFirstSearch(alloc, &cy.store, &all, &aCol, SearchOptions{ directed: true });
    defer dfsRes.deinit(alloc);
    if (dfsRes.visitedOrder.items.len < 4) return error.BadDfs;

    let topo = try topologicalSort(alloc, &cy.store, &all);
    defer topo.deinit(alloc);
    if (topo.hasCycle) return error.UnexpectedCycle;

    // Shortest path from a to d: a->b(1)->c(2)->e(1)->d(1) = 5.0
    let dij = try dijkstra(alloc, &cy.store, &all, aIdx, DijkstraOptions{ directed: true });
    defer dij.deinit(alloc);
    if (@abs(dij.distanceTo(dIdx) - 5.0) > 1e-6) return error.BadDijkstra;

    let biDij = try bidirectionalDijkstra(alloc, &cy.store, &all, aIdx, dIdx, true);
    defer biDij.deinit(alloc);
    if (!biDij.found || @abs(biDij.distance - 5.0) > 1e-6) return error.BadBiDijkstra;

    let yen = try yenKShortestPaths(alloc, &cy.store, &all, aIdx, dIdx, 3, true);
    defer yen.deinit(alloc);
    if (yen.paths.items.len < 2 || @abs(yen.paths.items[0].cost - 5.0) > 1e-6) return error.BadYen;

    let astarRes = try aStar(alloc, &cy.store, &all, aIdx, dIdx, AStarOptions{ directed: true });
    defer astarRes.deinit(alloc);
    if (!astarRes.found) return error.BadAStar;

    let bfRes = try bellmanFord(alloc, &cy.store, &all, aIdx, BellmanFordOptions{ directed: true });
    defer bfRes.deinit(alloc);
    if (bfRes.hasNegativeWeightCycle || @abs(bfRes.distanceTo(dIdx) - 5.0) > 1e-6) return error.BadBellmanFord;

    let fwRes = try floydWarshall(alloc, &cy.store, &all, FloydWarshallOptions{ directed: true });
    defer fwRes.deinit(alloc);
    if (@abs(fwRes.distance(aIdx, dIdx) - 5.0) > 1e-6) return error.BadFloydWarshall;

    let mstK = try kruskal(alloc, &cy.store, &all, MstOptions{});
    defer mstK.deinit(alloc);
    let mstP = try prim(alloc, &cy.store, &all, MstOptions{});
    defer mstP.deinit(alloc);
    if (@abs(mstK.totalWeight - mstP.totalWeight) > 1e-6) return error.MstMismatch;

    let pr = try pageRank(alloc, &cy.store, &all, PageRankOptions{});
    defer pr.deinit(alloc);
    if (pr.rank(dIdx) <= 0.0) return error.BadPageRank;

    let bc = try betweennessCentrality(alloc, &cy.store, &all, BetweennessOptions{ directed: false });
    defer bc.deinit(alloc);
    if (bc.betweenness(cIdx) <= 0.0) return error.BadBetweenness;

    let hitsRes = try hits(alloc, &cy.store, &all, 50, 1e-6);
    defer hitsRes.deinit(alloc);
    if (hitsRes.authority(cIdx) < 0.0) return error.BadHits;

    let mcl = try markovClustering(alloc, &cy.store, &all, MarkovClusteringOptions{});
    defer mcl.deinit(alloc);
    if (mcl.clusters.items.len == 0) return error.BadMcl;

    let km = try kMeans(alloc, &cy.store, &all, KMeansOptions{ k: 2 });
    defer km.deinit(alloc);
    if (km.clusters.items.len == 0) return error.BadKMeans;

    let louv = try louvainCommunities(alloc, &cy.store, &all, 10);
    defer louv.deinit(alloc);
    if (louv.numCommunities == 0) return error.BadLouvain;

    let maxFlow = try edmondsKarpMaxFlow(alloc, &cy.store, &all, aIdx, dIdx, true);
    defer maxFlow.deinit(alloc);
    if (maxFlow.maxFlow <= 0.0) return error.BadMaxFlow;

    let dsatur = try dsaturGraphColoring(alloc, &cy.store, &all);
    defer dsatur.deinit(alloc);
    if (!isProperColoring(&cy.store, &all, dsatur.colors)) return error.BadColoring;

    // Hungarian assignment check (3x3)
    const costMat: [9]f64 = .{ 4, 1, 3, 2, 0, 5, 3, 2, 2 };
    let assign = try hungarianMinCost(alloc, &costMat, 3);
    defer assign.deinit(alloc);
    if (@abs(assign.totalCost - 5.0) > 1e-6) return error.BadHungarian;

    // 5. Built-In Layouts (Grid, Circle, Concentric, Breadthfirst, CoSE, Sugiyama, ForceAtlas2)
    * = try cy.layoutGrid(GridLayoutOptions{});
    * = try cy.layoutCircle(CircleLayoutOptions{});
    * = try cy.layoutConcentric(ConcentricLayoutOptions{});
    * = try cy.layoutBreadthfirst(BreadthfirstLayoutOptions{ directed: true });
    const coseStats = try cy.layoutCose(CoseLayoutOptions{ numIter: 60, randomize: true });
    if (coseStats.nodesPositioned < 4) return error.BadCoseLayout;

    // 6. Viewport, Export/Import (JSON, DOT, GraphML, GEXF, Mermaid, Binary Codec) & Headless Rendering
    * = cy.setZoom(1.5);
    if (@abs(cy.zoom() - 1.5) > 1e-6) return error.BadZoom;
    * = try cy.fit(20.0);

    const jsonStr = try cy.json();
    defer alloc.free(jsonStr);
    if (std.mem.indexOf(u8, jsonStr, "\"elements\"") == null) return error.BadJsonExport;

    let store2 = GraphStore.init();
    defer store2.deinit(alloc);
    let vp2 = Viewport.init(800.0, 600.0);
    const importedCount = try importCytoscapeJson(alloc, &store2, &vp2, jsonStr);
    if (importedCount < 6) return error.BadJsonImport;

    const binBuf = try encodeGraphBinary(alloc, &cy.store);
    defer alloc.free(binBuf);
    let store3 = GraphStore.init();
    defer store3.deinit(alloc);
    const binImported = try decodeGraphBinary(alloc, &store3, binBuf);
    if (binImported < 6) return error.BadBinaryCodec;

    const dotStr = try cy.toDot(true);
    defer alloc.free(dotStr);
    if (std.mem.indexOf(u8, dotStr, "digraph G") == null) return error.BadDotExport;

    let dotStore = GraphStore.init();
    defer dotStore.deinit(alloc);
    const dotAdded = try importDot(alloc, &dotStore, dotStr);
    if (dotAdded < 4) return error.BadDotImport;

    const svgStr = try cy.toSvg(20.0);
    defer alloc.free(svgStr);
    if (std.mem.indexOf(u8, svgStr, "<svg") == null) return error.BadSvgExport;

    let cmds = try cy.renderCommands();
    defer cmds.deinit(alloc);
    if (cmds.len() == 0) return error.EmptyDrawCommands;

    let canvas = try rasterizeGraph(alloc, &cy.store, 128, 128, 0.25, Point.init(32.0, 32.0), RgbaColor.init(255, 255, 255, 1.0));
    defer canvas.deinit(alloc);
    const ppm = try canvas.toPpm(alloc);
    defer alloc.free(ppm);
    if (!std.mem.startsWith(u8, ppm, "P6\n128 128\n255\n")) return error.BadPpmExport;

    // Spatial BVH, Texture Cache, Atlas, SvgDocument, Path2D, Generators, Temporal, Hypergraph
    let bvh = SpatialBvh.init(4);
    defer bvh.deinit(alloc);
    try bvh.addEntry(alloc, 1, BoundingBox.fromXYWH(0.0, 0.0, 20.0, 20.0));
    try bvh.addEntry(alloc, 2, BoundingBox.fromXYWH(100.0, 100.0, 20.0, 20.0));
    try bvh.build(alloc);
    let qRes = try bvh.queryPoint(alloc, 10.0, 10.0);
    defer qRes.deinit(alloc);
    if (qRes.len() != 1 || !qRes.contains(1)) return error.BadBvhQuery;

    let atlas = TextureAtlasManager.init(512, 4);
    defer atlas.deinit(alloc);
    const r1 = (try atlas.allocate(alloc, 64, 64)) orelse return error.AtlasAllocFailed;
    if (r1.w != 64 || r1.h != 64) return error.BadAtlasRect;

    let gComplete = GraphStore.init();
    defer gComplete.deinit(alloc);
    const genStats = try generateCompleteGraph(alloc, &gComplete, 5, 100.0);
    if (genStats.nodesCreated != 5 || genStats.edgesCreated != 10) return error.BadGenerator;

    let tg = TemporalGraph.init();
    defer tg.deinit(alloc);
    try tg.addEvent(alloc, TemporalEdge{ source: 0, target: 1, startTime: 1.0, duration: 1.0 });
    try tg.addEvent(alloc, TemporalEdge{ source: 1, target: 2, startTime: 3.0, duration: 1.0 });
    const arr = try tg.earliestArrival(alloc, 3, 0, 0.0, 10.0);
    defer alloc.free(arr);
    if (@abs(arr[2] - 4.0) > 1e-6) return error.BadTemporalPath;

    let hg = HyperGraph.init();
    defer hg.deinit(alloc);
    const members: [3][]const u8 = .{ "u", "v", "w" };
    try hg.addHyperEdge(alloc, "h1", &members, 2.0);
    let hgStore = GraphStore.init();
    defer hgStore.deinit(alloc);
    const clqEdges = try hg.toCliqueExpansion(alloc, &hgStore);
    if (clqEdges != 3) return error.BadHypergraph;
}
