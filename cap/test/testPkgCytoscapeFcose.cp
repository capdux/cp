import {
    VERSION,
    FcoseQuality,
    FcoseNodeInput,
    FcoseEdgeInput,
    FixedNodeConstraint,
    AlignmentGroup,
    AlignmentConstraint,
    RelativePlacementConstraint,
    FcoseOptions,
    FcoseLayout,
    runFcoseLayout,
    getTopMostNodes,
    findConnectedComponents,
} from "../../packages/cytoscape-fcose/src/index.cp";
const std = @import("std");

fn main()! {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const allocator = arena.allocator();

    try std.testing.expectEqualStrings("2.2.0", VERSION);

    // 1. Compound graph with 2 disconnected components + constraints
    const nodes: [7]FcoseNodeInput = [
        FcoseNodeInput{ id: "p1" },
        FcoseNodeInput{ id: "n1", parent_id: "p1" },
        FcoseNodeInput{ id: "n2", parent_id: "p1" },
        FcoseNodeInput{ id: "n3" },
        FcoseNodeInput{ id: "n4" },
        FcoseNodeInput{ id: "c1" },
        FcoseNodeInput{ id: "c2" },
    ];
    const edges: [4]FcoseEdgeInput = [
        FcoseEdgeInput{ id: "e1", source: "n1", target: "n2" },
        FcoseEdgeInput{ id: "e2", source: "n2", target: "n3" },
        FcoseEdgeInput{ id: "e3", source: "n3", target: "n4" },
        FcoseEdgeInput{ id: "e4", source: "c1", target: "c2" },
    ];

    // Check top-most nodes and components
    const roots = try getTopMostNodes(allocator, nodes[0..]);
    try std.testing.expectEqual(@as(usize, 5), roots.len); // p1, n3, n4, c1, c2
    const comps = try findConnectedComponents(allocator, nodes[0..], edges[0..]);
    try std.testing.expectEqual(@as(usize, 2), comps.len);

    // 2. Draft (spectral-only) layout
    const draft_res = try runFcoseLayout(allocator, nodes[0..], edges[0..], FcoseOptions{
        quality: FcoseQuality.Draft,
        randomize: true,
        pack_components: true,
    });
    try std.testing.expectEqual(@as(usize, 7), draft_res.positions.len);
    try std.testing.expectEqual(@as(usize, 0), draft_res.cose_iterations);
    try std.testing.expect(draft_res.spectral_iterations > 0);
    try std.testing.expect(draft_res.positions[0].is_compound);
    try std.testing.expect(draft_res.bounding_box.width > 0.0);

    // 3. Default layout with fixed, alignment, and relative placement constraints
    const fixed: [1]FixedNodeConstraint = [
        FixedNodeConstraint{ node_id: "n1", x: 100.0, y: 200.0 },
    ];
    const vert_ids: [2][]const u8 = ["n2", "n3"];
    const vert_groups: [1]AlignmentGroup = [AlignmentGroup{ node_ids: vert_ids[0..] }];
    const rels: [1]RelativePlacementConstraint = [
        RelativePlacementConstraint{ left: "n3", right: "n4", gap: 120.0 },
    ];
    const constrained_res = try FcoseLayout.init(FcoseOptions{
        quality: FcoseQuality.Default,
        randomize: true,
        fixed_node_constraints: fixed[0..],
        alignment_constraint: AlignmentConstraint{ vertical: vert_groups[0..] },
        relative_placement_constraints: rels[0..],
    }).run(allocator, nodes[0..], edges[0..]);

    try std.testing.expect(constrained_res.cose_iterations > 0);
    // Fixed node n1 at (100, 200)
    try std.testing.expectApproxEqAbs(@as(f64, 100.0), constrained_res.positions[1].x, 1e-6);
    try std.testing.expectApproxEqAbs(@as(f64, 200.0), constrained_res.positions[1].y, 1e-6);
    // Vertical alignment: n2.x == n3.x
    try std.testing.expectApproxEqAbs(constrained_res.positions[2].x, constrained_res.positions[3].x, 1e-6);
    // Relative placement: n4.x - n3.x >= 120
    try std.testing.expect(constrained_res.positions[4].x - constrained_res.positions[3].x >= 119.999);
    // Compound parent p1 encloses n1 & n2
    try std.testing.expect(constrained_res.positions[0].width >= 30.0);
    try std.testing.expect(constrained_res.positions[0].height >= 30.0);

    std.debug.print("testPkgCytoscapeFcose PASS\n", .{});
}
