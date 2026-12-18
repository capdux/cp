// cap/test/testPkgCytoscapeCoseBilkent.cp — Tests for cytoscape-cose-bilkent@4.1.0
import { test, expect_eq } from "cap:test";
import {
    VERSION,
    CoseQuality,
    CoseAnimateMode,
    CoseBilkentOptions,
    defaultOptions,
    applyUserOptions,
    CyNode,
    CyEdge,
    CoSEBilkentLayout,
    LayoutEventKind,
    register,
} from "../../packages/cytoscape-cose-bilkent/src/index.cp";

test("cytoscape-cose-bilkent defaults and applyUserOptions", () => {
    expect_eq(VERSION, "4.1.0");
    let opts = defaultOptions();
    expect_eq(opts.idealEdgeLength, 50.0);
    expect_eq(opts.nodeRepulsion, 4500.0);
    expect_eq(opts.numIter, 2500);

    opts.quality = CoseQuality.Draft;
    opts.randomize = false;
    opts.nodeDimensionsIncludeLabels = true;
    opts.tilingPaddingHorizontal = 24.0;
    const c = applyUserOptions(opts);
    expect_eq(c.quality, 0);
    expect_eq(c.defaultIncremental, true);
    expect_eq(c.nodeDimensionsIncludeLabels, true);
    expect_eq(c.tilingPaddingHorizontal, 24.0);

    const ext = register();
    expect_eq(ext.kind, "layout");
    expect_eq(ext.name, "cose-bilkent");
});

test("cytoscape-cose-bilkent getTopMostNodes and compound layout run", () => {
    const alloc = std.heap.page_allocator;
    let opts = defaultOptions();
    opts.quality = CoseQuality.Draft;
    opts.numIter = 120;
    opts.tile = true;

    let layout = CoSEBilkentLayout.init(opts);
    defer layout.deinit(alloc);

    let cyNodes: std.ArrayListUnmanaged(CyNode) = .empty;
    defer cyNodes.deinit(alloc);
    try cyNodes.append(alloc, CyNode{ id: "p1", parentId: "", x: 0.0, y: 0.0, width: 100.0, height: 100.0, isParent: true });
    try cyNodes.append(alloc, CyNode{ id: "n1", parentId: "p1", x: 10.0, y: 10.0, width: 30.0, height: 30.0 });
    try cyNodes.append(alloc, CyNode{ id: "n2", parentId: "p1", x: 60.0, y: 10.0, width: 30.0, height: 30.0 });
    try cyNodes.append(alloc, CyNode{ id: "n3", parentId: "", x: 20.0, y: 80.0, width: 30.0, height: 30.0 });
    try cyNodes.append(alloc, CyNode{ id: "isolated", parentId: "", x: 0.0, y: 0.0, width: 25.0, height: 25.0 });

    let cyEdges: std.ArrayListUnmanaged(CyEdge) = .empty;
    defer cyEdges.deinit(alloc);
    try cyEdges.append(alloc, CyEdge{ id: "e1", source: "n1", target: "n2" });
    try cyEdges.append(alloc, CyEdge{ id: "e2", source: "n2", target: "n3" });
    try cyEdges.append(alloc, CyEdge{ id: "e2_dup", source: "n2", target: "n3" });

    let roots = try layout.getTopMostNodes(alloc, cyNodes.items);
    defer roots.deinit(alloc);
    expect_eq(roots.items.len, 3);

    try layout.loadGraph(alloc, cyNodes.items, cyEdges.items);
    expect_eq(layout.nodes.items.len, 5);
    expect_eq(layout.edges.items.len, 2);

    const res = try layout.run(alloc);
    expect_eq(res.finished, true);
    expect_eq(res.stopped, false);
    expect_eq(res.eventsEmitted >= 3, true);
    expect_eq(layout.events.items[0] == LayoutEventKind.LayoutStart, true);

    const p1 = layout.getPosition("n1");
    const p2 = layout.getPosition("n2");
    expect_eq(p1 != null, true);
    expect_eq(p2 != null, true);
});

test("cytoscape-cose-bilkent stop interrupts layout", () => {
    const alloc = std.heap.page_allocator;
    let layout = CoSEBilkentLayout.init(defaultOptions());
    defer layout.deinit(alloc);
    layout.stop();
    expect_eq(layout.stopped, true);
    expect_eq(layout.tick(), true);
});
