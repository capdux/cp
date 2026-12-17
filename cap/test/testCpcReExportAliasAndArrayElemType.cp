// Regression test for two cpc codegen/sema bugs:
// 1. Re-export alias sema/modular shadowing (`export { foo as bar } from "./sub.cp"`)
// 2. Untyped array literal element type fallback to `@TypeOf(elem0)` instead of `i32`
const std = @import("std");
import { test, expect_eq } from "cap:test";
import * as proto from "cap:mcp";
import {
    DirectedGraph,
    CsrGraph,
    TarjanWorkspace,
    tarjanScc,
    csrTarjanScc,
    dijkstra,
    csrDijkstra,
    reconstructPath,
} from "cap:graph";

@value
struct LocalBox {
    val: i64;

    pub static fn make(v: i64): LocalBox {
        return LocalBox{ .val = v };
    }

    pub static fn makeCounted(counter: *i32, v: i64): LocalBox {
        counter.* += 1;
        return LocalBox{ .val = v };
    }
}

test("1. Untyped array literal infers @TypeOf(elem0) for namespace-qualified and local calls without double eval", () => {
    const items = [
        proto.McpContent.makeText("hello"),
        proto.McpContent.makeText("world"),
    ];
    expect_eq(items.len, 2);
    expect_eq(std.mem.eql(u8, items[0].text, "hello"), true);
    expect_eq(std.mem.eql(u8, items[1].text, "world"), true);

    const boxes = [LocalBox.make(10), LocalBox.make(20)];
    expect_eq(boxes.len, 2);
    expect_eq(boxes[0].val, 10);
    expect_eq(boxes[1].val, 20);

    // Ensure @TypeOf(elem0) is strictly compile-time and never evaluates elem0 twice
    let eval_count: i32 = 0;
    const counted = [
        LocalBox.makeCounted(&eval_count, 100),
        LocalBox.makeCounted(&eval_count, 200),
    ];
    expect_eq(counted.len, 2);
    expect_eq(eval_count, 2);
    expect_eq(counted[0].val, 100);
    expect_eq(counted[1].val, 200);

    // Integer literals (including negated) still default to i32 without comptime_int error
    const ints = [1, 2, 3];
    expect_eq(ints.len, 3);
    expect_eq(ints[0] + ints[2], 4);

    const negs = [-1, -2];
    expect_eq(negs.len, 2);
    expect_eq(negs[0] + negs[1], -3);
});

test("2. Re-export aliases in cap:graph do not shadow tarjanScc or dijkstra signatures", () => {
    const alloc = std.testing.allocator;

    // 3-node cycle 0 -> 1 -> 2 -> 0 plus tail 2 -> 3
    let g = DirectedGraph.init(alloc, 4) catch unreachable;
    defer g.deinit();
    g.addEdge(0, 1, 1.0) catch unreachable;
    g.addEdge(1, 2, 2.0) catch unreachable;
    g.addEdge(2, 0, 3.0) catch unreachable;
    g.addEdge(2, 3, 4.0) catch unreachable;

    // tarjanScc from dagAlgorithms.cp returns TarjanSccResult ! GraphError
    let scc_res = tarjanScc(alloc, g) catch unreachable;
    defer scc_res.deinit();
    expect_eq(scc_res.count(), 2);

    // dijkstra & reconstructPath from dagAlgorithms.cp (must not be shadowed by csrDijkstra)
    let path_res = dijkstra(alloc, g, 0) catch unreachable;
    defer path_res.deinit();
    const path = reconstructPath(alloc, path_res.prev, 0, 3) catch unreachable;
    defer alloc.free(path);
    expect_eq(path.len, 4);
    expect_eq(path[0], 0);
    expect_eq(path[3], 3);

    // Verify aliased re-exports are bound under their aliases without shadowing tarjanScc/dijkstra
    const _csr_t = @TypeOf(csrTarjanScc);
    const _csr_d = @TypeOf(csrDijkstra);
    expect_eq(_csr_t != _csr_d, true);
    const zero_off: [1]usize = [0];
    const _csr_type = CsrGraph{
        .num_nodes = 0,
        .row_ptr = &zero_off,
        .col_idx = zero_off[0..0],
    };
    expect_eq(_csr_type.num_nodes, 0);
});
