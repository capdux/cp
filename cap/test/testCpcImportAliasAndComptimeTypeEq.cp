// Regression test for:
// 1. Named import alias collision (`import { csrTarjanScc as tarjanScc } from "cap:graph"`)
// 2. Comptime `type == type` / `ptr.child == u8` / `T == u8` / `T == U` branch pruning

import std from "std";
import { test, expect_eq } from "cap:test";
import { csrTarjanScc as tarjanScc, CsrGraph, TarjanWorkspace } from "cap:graph";

fn requireU8Type(comptime T: type, x: T): u8 {
    if (T == u8) {
        return x;
    } else {
        @compileError("not u8");
    }
}

fn requireNotU8Type(comptime T: type, x: T): i32 {
    if (T != u8) {
        return x as i32;
    } else {
        @compileError("unexpected u8");
    }
}

fn requireU8Slice(comptime S: type, s: S): usize {
    const ti = @typeInfo(S);
    if (ti == .pointer) {
        const ptr = ti.pointer;
        if (ptr.child == u8) {
            return s.len;
        } else {
            @compileError("not u8 slice");
        }
    } else {
        @compileError("expected pointer");
    }
}

fn requireSameType(comptime T: type, comptime U: type, a: T, b: U): bool {
    if (T == U) {
        return a == b;
    } else {
        @compileError("type mismatch");
    }
}

fn requireTypeOfU8(x: anytype): u8 {
    if (@TypeOf(x) == u8) {
        return x;
    } else {
        @compileError("expected u8 value");
    }
}

test("1. Named import alias csrTarjanScc as tarjanScc does not collide with dagAlgorithms.tarjanScc", () => {
    // 4-node graph: 0 <-> 1, 1 -> 2, 2 <-> 3 => 2 SCCs: {0, 1}, {2, 3}
    const row_ptr: [5]usize = [0, 1, 3, 4, 5];
    const col_idx: [5]usize = [1, 0, 2, 3, 2];
    const g: CsrGraph = CsrGraph {
        num_nodes: 4,
        row_ptr: row_ptr[0..],
        col_idx: col_idx[0..],
    };

    let disc: [4]i32 = std.mem.zeroes([4]i32);
    let low: [4]i32 = std.mem.zeroes([4]i32);
    let on_st: [4]u8 = std.mem.zeroes([4]u8);
    let tst: [4]usize = std.mem.zeroes([4]usize);
    let cn: [4]usize = std.mem.zeroes([4]usize);
    let ce: [4]usize = std.mem.zeroes([4]usize);
    let ws: TarjanWorkspace = TarjanWorkspace {
        disc: disc[0..],
        low: low[0..],
        on_stack: on_st[0..],
        tarjan_stack: tst[0..],
        call_node: cn[0..],
        call_edge: ce[0..],
    };

    let comp_buf: [4]usize = std.mem.zeroes([4]usize);
    let comp: []usize = comp_buf[0..];
    const num_sccs: usize = tarjanScc(g, comp, *ws) ?? unreachable;
    expect_eq(num_sccs, 2 as usize);
    expect_eq(comp[0], comp[1]);
    expect_eq(comp[2], comp[3]);
    expect_eq(comp[0] != comp[2], true);
});

test("2. Comptime type equality prunes @compileError for T == u8, ptr.child == u8, T == U, and @TypeOf", () => {
    const b: u8 = 42;
    expect_eq(requireU8Type(u8, b), 42 as u8);
    expect_eq(requireNotU8Type(i32, 99), 99);

    const bytes: []const u8 = "hello";
    expect_eq(requireU8Slice([]const u8, bytes), 5 as usize);

    const same1: bool = requireSameType(i32, i32, 7, 7);
    const same2: bool = requireSameType(i32, i32, 7, 8);
    expect_eq(same1, true);
    expect_eq(same2, false);

    expect_eq(requireTypeOfU8(b), 42 as u8);
});
