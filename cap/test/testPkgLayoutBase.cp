// Comprehensive test suite for packages/layout-base (npm/layout-base@2.0.1)
// Tests constants, geometry, collections, Matrix/SVD, NeedlemanWunsch, compound graph model,
// Layout engine, and FDLayout force-directed layout (exact & FR-grid).

const std = @import("std");
import {
    VERSION,
    Integer,
    LayoutConstants,
    FDLayoutConstants,
    FDLayoutOptions,
    DimensionD,
    PointD,
    Point,
    RectangleD,
    Transform,
    IMath,
    IGeometry,
    RandomSeed,
    SeededRandom,
    UniqueIDGeneretor,
    Emitter,
    LinkedList,
    LayoutHashMap,
    LayoutHashSet,
    Quicksort,
    Matrix2D,
    Matrix,
    SVD,
    NeedlemanWunsch,
    INVALID_ID,
    LGraphObject,
    LabelPosHorizontal,
    LabelPosVertical,
    LGraphManager,
    Layout,
    FDLayout,
} from "../../packages/layout-base/src/index.cp";

fn expectTrue(cond: bool, msg: string): void! {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{ msg });
        return error.TestExpectedEqual;
    }
}

fn expectApprox(actual: f64, expected: f64, eps: f64, msg: string): void! {
    if (@abs(actual - expected) > eps) {
        std.debug.print("FAIL {s}: expected {d}, actual {d}\n", .{ msg, expected, actual });
        return error.TestExpectedEqual;
    }
}

let g_emitter_hits: usize = 0;
let g_emitter_last: usize = 0;

fn onLayoutEvent(ctx: usize, data: usize) {
    g_emitter_hits += ctx;
    g_emitter_last = data;
}

fn testConstantsAndGeometry(alloc: std.mem.Allocator): void! {
    try expectTrue(std.mem.eql(u8, VERSION, "2.0.1"), "version is 2.0.1");
    try expectTrue(LayoutConstants.QUALITY == 1, "default quality");
    try expectTrue(LayoutConstants.SIMPLE_NODE_SIZE == 40.0, "simple node size");
    try expectTrue(LayoutConstants.SIMPLE_NODE_HALF_SIZE == 20.0, "simple node half size");
    try expectTrue(FDLayoutConstants.MAX_ITERATIONS == 2500, "fd max iterations");
    try expectTrue(FDLayoutConstants.DEFAULT_EDGE_LENGTH == 50.0, "fd edge length");
    try expectTrue(Integer.MAX_VALUE == 2147483647, "integer max");
    try expectTrue(Integer.MIN_VALUE == -2147483648, "integer min");

    // DimensionD & PointD
    let dim = DimensionD.init(30.0, 40.0);
    try expectApprox(dim.getWidth(), 30.0, 1e-9, "dim width");
    try expectApprox(dim.area(), 1200.0, 1e-9, "dim area");

    let p1 = PointD.init(10.0, 20.0);
    const p2 = PointD.init(4.0, 12.0);
    const diff = p1.getDifference(p2);
    try expectApprox(diff.width, 6.0, 1e-9, "point diff x");
    try expectApprox(diff.height, 8.0, 1e-9, "point diff y");
    try expectApprox(p1.distanceTo(p2), 10.0, 1e-9, "point distance");
    * = p1.translate(DimensionD.init(5.0, -5.0));
    try expectApprox(p1.x, 15.0, 1e-9, "point translate x");
    try expectApprox(p1.y, 15.0, 1e-9, "point translate y");

    // Point
    let pt = Point.init(1.0, 2.0);
    pt.setLocation(3.6, 4.2);
    try expectApprox(pt.getX(), 4.0, 1e-9, "point round x");
    try expectApprox(pt.getY(), 4.0, 1e-9, "point round y");
    const pt_str = try pt.toString(alloc);
    defer alloc.free(pt_str);
    try expectTrue(pt_str.len > 0, "point toString");

    // RectangleD
    const rA = RectangleD.init(0.0, 0.0, 20.0, 20.0);
    const rB = RectangleD.init(10.0, 10.0, 20.0, 20.0);
    const rC = RectangleD.init(100.0, 0.0, 20.0, 20.0);
    try expectTrue(rA.intersects(rB), "rect intersects true");
    try expectTrue(!rA.intersects(rC), "rect intersects false");
    try expectApprox(rA.getCenterX(), 10.0, 1e-9, "rect center x");
    try expectApprox(rA.getRight(), 20.0, 1e-9, "rect right");

    // Transform
    let tr = Transform.init();
    tr.setWorldOrgX(10.0);
    tr.setWorldOrgY(20.0);
    tr.setDeviceOrgX(100.0);
    tr.setDeviceOrgY(200.0);
    tr.setWorldExtX(2.0);
    tr.setDeviceExtX(4.0);
    const tx = tr.transformX(15.0);
    try expectApprox(tx, 110.0, 1e-9, "transformX");
    try expectApprox(tr.inverseTransformX(tx), 15.0, 1e-9, "inverseTransformX");

    // IMath
    try expectApprox(IMath.sign(-3.5), -1.0, 1e-9, "IMath.sign neg");
    try expectApprox(IMath.sign(0.0), 0.0, 1e-9, "IMath.sign zero");
    try expectApprox(IMath.sign(4.2), 1.0, 1e-9, "IMath.sign pos");
    try expectApprox(IMath.floor(-2.7), -2.0, 1e-9, "IMath.floor neg");
    try expectApprox(IMath.ceil(-2.7), -3.0, 1e-9, "IMath.ceil neg");

    // IGeometry
    let overlap: [2]f64 = [0.0, 0.0];
    try IGeometry.calcSeparationAmount(rA, rB, *overlap, 5.0);
    try expectTrue(overlap[0] > 0.0 && overlap[1] > 0.0, "calcSeparationAmount positive");

    let clips: [4]f64 = [0.0, 0.0, 0.0, 0.0];
    const overlapped = IGeometry.getIntersection2(rA, rC, *clips);
    try expectTrue(!overlapped, "non-overlapping clip");
    try expectApprox(clips[0], 20.0, 1e-9, "clipA x");
    try expectApprox(clips[2], 100.0, 1e-9, "clipB x");

    const inter = IGeometry.getIntersection(
        Point.init(0.0, 0.0),
        Point.init(10.0, 10.0),
        Point.init(0.0, 10.0),
        Point.init(10.0, 0.0),
    );
    try expectTrue(inter != null, "line intersection exists");
    try expectApprox(inter.?.x, 5.0, 1e-9, "line intersection x");
    try expectApprox(inter.?.y, 5.0, 1e-9, "line intersection y");

    try expectTrue(
        IGeometry.doIntersect(
            Point.init(0.0, 0.0),
            Point.init(10.0, 10.0),
            Point.init(0.0, 10.0),
            Point.init(10.0, 0.0),
        ),
        "segments intersect",
    );
    try expectApprox(IGeometry.angleOfVector(0.0, 0.0, 0.0, 10.0), IGeometry.HALF_PI, 1e-9, "angleOfVector 90deg");

    const t_hit = IGeometry.findCircleLineIntersections(0.0, 0.0, 10.0, 0.0, 5.0, 0.0, 2.0);
    try expectTrue(t_hit != null && t_hit.? >= 0.0 && t_hit.? <= 1.0, "circle-line intersection");
}

fn testCollections(alloc: std.mem.Allocator): void! {
    // RandomSeed & SeededRandom
    RandomSeed.reset(1.0);
    const r1 = RandomSeed.nextDouble();
    const r2 = RandomSeed.nextDouble();
    try expectTrue(r1 >= 0.0 && r1 < 1.0, "RandomSeed range 1");
    try expectTrue(r2 >= 0.0 && r2 < 1.0 && r1 != r2, "RandomSeed distinct");

    let sr = SeededRandom.init(1.0);
    try expectApprox(sr.nextDouble(), r1, 1e-12, "SeededRandom matches RandomSeed");

    // UniqueIDGeneretor
    UniqueIDGeneretor.reset();
    const uid0 = try UniqueIDGeneretor.createID(alloc, null);
    defer alloc.free(uid0);
    try expectTrue(std.mem.eql(u8, uid0, "Object#0"), "UniqueIDGeneretor Object#0");

    // Emitter
    g_emitter_hits = 0;
    g_emitter_last = 0;
    let emitter = Emitter.init();
    defer emitter.deinit(alloc);
    try emitter.addListener(alloc, "tick", onLayoutEvent, 2);
    emitter.emit("tick", 42);
    try expectTrue(g_emitter_hits == 2 && g_emitter_last == 42, "Emitter emit");
    emitter.removeListener("tick", onLayoutEvent);
    emitter.emit("tick", 99);
    try expectTrue(g_emitter_hits == 2, "Emitter removeListener");

    // LinkedList + Quicksort
    let list = try LinkedList.fromSlice(alloc, &.{ 5, 2, 9, 1, 7 });
    defer list.deinit(alloc);
    try expectTrue(list.size() == 5, "LinkedList size");
    try Quicksort.sortLinkedList(*list, null);
    try expectTrue((try list.getObjectAt(0)) == 1, "LinkedList sorted[0]");
    try expectTrue((try list.getObjectAt(4)) == 9, "LinkedList sorted[4]");
    try expectTrue((try list.shift(alloc)) == 1, "LinkedList shift");
    try expectTrue((try list.pop(alloc)) == 9, "LinkedList pop");

    let arr: [5]f64 = [ 3.5, -1.2, 8.0, 0.0, 2.1 ];
    Quicksort.sortF64(arr[0..], null);
    try expectApprox(arr[0], -1.2, 1e-9, "Quicksort f64[0]");
    try expectApprox(arr[4], 8.0, 1e-9, "Quicksort f64[4]");

    // LayoutHashMap & LayoutHashSet
    let hm = LayoutHashMap.init();
    defer hm.deinit(alloc);
    try hm.put(alloc, 10, 100);
    try hm.put(alloc, 20, 200);
    try expectTrue(hm.contains(10) && hm.get(10).? == 100, "LayoutHashMap get");
    try expectTrue(hm.keySet().len == 2, "LayoutHashMap keySet");

    let hs = LayoutHashSet.init();
    defer hs.deinit(alloc);
    try hs.addAll(alloc, &.{ 3, 1, 3, 2 });
    try expectTrue(hs.size() == 3 && hs.contains(2), "LayoutHashSet dedup");
    hs.remove(1);
    try expectTrue(hs.size() == 2 && !hs.contains(1), "LayoutHashSet remove");
}

fn testMatrixAndSVD(alloc: std.mem.Allocator): void! {
    let a = try Matrix2D.fromSlice(alloc, 2, 2, &.{ 1.0, 2.0, 3.0, 4.0 });
    defer a.deinit(alloc);
    let b = try Matrix2D.fromSlice(alloc, 2, 2, &.{ 5.0, 6.0, 7.0, 8.0 });
    defer b.deinit(alloc);

    let prod = try Matrix.multMat(alloc, a, b);
    defer prod.deinit(alloc);
    try expectApprox(prod.get(0, 0), 19.0, 1e-9, "multMat[0,0]");
    try expectApprox(prod.get(1, 1), 50.0, 1e-9, "multMat[1,1]");

    let tr = try Matrix.transpose(alloc, a);
    defer tr.deinit(alloc);
    try expectApprox(tr.get(0, 1), 3.0, 1e-9, "transpose[0,1]");

    const v1: [3]f64 = [ 3.0, 4.0, 0.0 ];
    try expectApprox(Matrix.mag(v1[0..]), 5.0, 1e-9, "Matrix.mag");
    const norm = try Matrix.normalize(alloc, v1[0..]);
    defer alloc.free(norm);
    try expectApprox(norm[0], 0.6, 1e-9, "Matrix.normalize[0]");
    const centered = try Matrix.multGamma(alloc, &.{ 2.0, 4.0, 6.0 });
    defer alloc.free(centered);
    try expectApprox(centered[0], -2.0, 1e-9, "Matrix.multGamma[0]");
    try expectApprox(centered[1], 0.0, 1e-9, "Matrix.multGamma[1]");

    // SVD on 3x2 matrix
    let mat = try Matrix2D.fromSlice(alloc, 3, 2, &.{
        1.0, 2.0,
        3.0, 4.0,
        5.0, 6.0,
    });
    defer mat.deinit(alloc);

    let res = try SVD.svd(alloc, mat);
    defer res.deinit(alloc);
    try expectTrue(res.s[0] > res.s[1] && res.s[1] > 0.0, "SVD singular values descending");
    try expectTrue(res.rank(1e-9) == 2, "SVD rank == 2");

    let recon = try res.reconstruct(alloc);
    defer recon.deinit(alloc);
    let i: usize = 0;
    while (i < 3) {
        let j: usize = 0;
        while (j < 2) {
            try expectApprox(recon.get(i, j), mat.get(i, j), 1e-9, "SVD reconstruction");
            j += 1;
        }
        i += 1;
    }
}

fn testNeedlemanWunsch(alloc: std.mem.Allocator): void! {
    let nw = try NeedlemanWunsch.initDefault(alloc, "GCATGCU", "GATTACA");
    defer nw.deinit(alloc);
    try expectTrue(nw.getScore() == 0, "NW score GCATGCU vs GATTACA == 0");

    const aligns = try nw.alignmentTraceback(alloc);
    try expectTrue(aligns.len >= 1, "NW produced alignments");
    try expectTrue(aligns[0].sequence1.len == aligns[0].sequence2.len, "NW aligned lengths equal");

    let nw_exact = try NeedlemanWunsch.initDefault(alloc, "ABCD", "ABCD");
    defer nw_exact.deinit(alloc);
    try expectTrue(nw_exact.getScore() == 4, "NW identical score == 4");
}

fn testCompoundGraphAndLayout(alloc: std.mem.Allocator): void! {
    let layout = Layout.init(false);
    defer layout.deinit(alloc);

    let n0: usize = 0;
    let n2: usize = 0;
    {
        const gm = layout.getGraphManager();
        const root = try gm.addRoot(alloc);

        // Create compound node c1 with child graph g1, and leaf node n0 in root
        n0 = try gm.addNewNode(alloc, root, PointD.init(0.0, 0.0), DimensionD.init(40.0, 40.0), LGraphObject.init(1, "n0"));
        const c1 = try gm.addNewNode(alloc, root, PointD.init(100.0, 0.0), DimensionD.init(40.0, 40.0), LGraphObject.init(2, "c1"));
        const g1_raw = try gm.createGraph(alloc, LGraphObject.init(10, "g1"));
        const g1 = try gm.addGraph(alloc, g1_raw, c1);

        const n1 = try gm.addNewNode(alloc, g1, PointD.init(10.0, 10.0), DimensionD.init(40.0, 40.0), LGraphObject.init(3, "n1"));
        n2 = try gm.addNewNode(alloc, g1, PointD.init(80.0, 10.0), DimensionD.init(40.0, 40.0), LGraphObject.init(4, "n2"));

        // Intra-graph edge in g1 and inter-graph edge n0 -> n1
        const e_intra = try gm.addNewEdge(alloc, n1, n2, LGraphObject.init(100, "e_intra"));
        const e_inter = try gm.addNewEdge(alloc, n0, n1, LGraphObject.init(101, "e_inter"));

        try expectTrue(!gm.edges_arena.items[e_intra].isInterGraph, "intra-graph flag");
        try expectTrue(gm.edges_arena.items[e_inter].isInterGraph, "inter-graph flag");
        try expectTrue(try gm.isOneAncestorOfOther(n1, c1), "c1 is ancestor of n1");
        try expectTrue(!(try gm.isOneAncestorOfOther(n0, n1)), "n0 not ancestor of n1");

        gm.calcInclusionTreeDepths();
        try expectTrue((try gm.nodes_arena.items[n0].getInclusionTreeDepth()) == 1, "n0 depth 1");
        try expectTrue((try gm.nodes_arena.items[n1].getInclusionTreeDepth()) == 2, "n1 depth 2");

        try gm.calcLowestCommonAncestors(alloc);
        try expectTrue(gm.edges_arena.items[e_inter].getLca() == root, "inter-graph LCA is root");
        try expectTrue(gm.edges_arena.items[e_intra].getLca() == g1, "intra-graph LCA is g1");

        try gm.updateBounds();
        try expectTrue(gm.nodes_arena.items[c1].getWidth() >= 110.0, "compound c1 bounds updated");

        const connected = try gm.updateGraphConnected(alloc, root);
        try expectTrue(connected, "root graph connected via inter-graph edge");
    }

    // Simple paths
    const paths = try layout.findAllSimplePaths(alloc, n0, n2, 5);
    defer {
        let p: usize = 0;
        while (p < paths.len) {
            alloc.free(paths[p]);
            p += 1;
        }
        alloc.free(paths);
    }
    try expectTrue(paths.len == 1 && paths[0].len == 3, "simple path n0->n1->n2");

    // Flat forest & tree center on a flat tree layout
    let tree_layout = Layout.init(false);
    defer tree_layout.deinit(alloc);
    const tgm = tree_layout.getGraphManager();
    const troot = try tgm.addRoot(alloc);
    const t0 = try tgm.addNewNode(alloc, troot, null, null, LGraphObject.empty());
    const t1 = try tgm.addNewNode(alloc, troot, null, null, LGraphObject.empty());
    const t2 = try tgm.addNewNode(alloc, troot, null, null, LGraphObject.empty());
    * = try tgm.addNewEdge(alloc, t0, t1, LGraphObject.empty());
    * = try tgm.addNewEdge(alloc, t1, t2, LGraphObject.empty());

    const forest = try tree_layout.getFlatForest(alloc);
    defer {
        let f: usize = 0;
        while (f < forest.len) {
            forest[f].deinit(alloc);
            f += 1;
        }
        alloc.free(forest);
    }
    try expectTrue(forest.len == 1 && forest[0].nodes.len == 3, "flat forest has 1 tree of 3 nodes");
    const center = try tree_layout.findCenterOfTree(alloc, forest[0].nodes);
    try expectTrue(center != null && center.? == t1, "center of path t0-t1-t2 is t1");

    try expectApprox(Layout.transformSlider(50.0, 100.0), 100.0, 1e-9, "transformSlider midpoint");
}

fn testFDLayout(alloc: std.mem.Allocator): void! {
    RandomSeed.reset(1.0);

    let opts = FDLayoutOptions.defaults();
    opts.max_iterations = 200;
    opts.use_fr_grid_variant = true;

    let fd = FDLayout.initWithOptions(opts);
    defer fd.deinit(alloc);

    let a: usize = 0;
    let c: usize = 0;
    {
        const gm = fd.getGraphManager();
        const root = try gm.addRoot(alloc);

        // Build a 4-node square + diagonal graph
        a = try gm.addNewNode(alloc, root, PointD.init(0.0, 0.0), DimensionD.init(40.0, 40.0), LGraphObject.init(1, "A"));
        const b = try gm.addNewNode(alloc, root, PointD.init(10.0, 0.0), DimensionD.init(40.0, 40.0), LGraphObject.init(2, "B"));
        c = try gm.addNewNode(alloc, root, PointD.init(10.0, 10.0), DimensionD.init(40.0, 40.0), LGraphObject.init(3, "C"));
        const d = try gm.addNewNode(alloc, root, PointD.init(0.0, 10.0), DimensionD.init(40.0, 40.0), LGraphObject.init(4, "D"));

        * = try gm.addNewEdge(alloc, a, b, LGraphObject.empty());
        * = try gm.addNewEdge(alloc, b, c, LGraphObject.empty());
        * = try gm.addNewEdge(alloc, c, d, LGraphObject.empty());
        * = try gm.addNewEdge(alloc, d, a, LGraphObject.empty());
        * = try gm.addNewEdge(alloc, a, c, LGraphObject.empty());
    }

    const ok = try fd.runLayout(alloc);
    try expectTrue(ok, "FDLayout runLayout succeeded");
    try expectTrue(fd.base.isLayoutFinished, "FDLayout finished flag");
    try expectTrue(fd.totalIterations > 0 && fd.totalIterations <= 200, "FDLayout iterations ran");

    // Verify all node coordinates are finite and nodes separated
    const nodes = try fd.getAllNodes(alloc);
    let i: usize = 0;
    while (i < nodes.len) {
        const n = fd.base.graphManager.nodes_arena.items[nodes[i]];
        try expectTrue(std.math.isFinite(n.rect.x) && std.math.isFinite(n.rect.y), "FDLayout finite coords");
        i += 1;
    }

    const posA = fd.base.graphManager.nodes_arena.items[a].getCenter();
    const posC = fd.base.graphManager.nodes_arena.items[c].getCenter();
    try expectTrue(posA.distanceTo(posC) > 10.0, "FDLayout separated nodes A and C");
}

pub fn main(): void! {
    const alloc = std.heap.page_allocator;

    try testConstantsAndGeometry(alloc);
    try testCollections(alloc);
    try testMatrixAndSVD(alloc);
    try testNeedlemanWunsch(alloc);
    try testCompoundGraphAndLayout(alloc);
    try testFDLayout(alloc);

    std.debug.print("PASS: testPkgLayoutBase (all layout-base@2.0.1 suites passed)\n", .{});
}
