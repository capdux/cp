// Regression test for:
// 1. Mutable slice parameter indexed field mutation (`nodes[idx].cost = v` on `nodes: []Node`)
// 2. Qualified namespace tagged-union variant constructor (`cap.finance.FactValue.Str("prod")`, `cap.finance.FactValue.Int(42)`)

import { test, expect_eq } from "cap:test";
import cap from "cap";

struct Node {
    cost: f64 = 0.0;
    parent: i32 = -1;
}

struct SliceWrapper {
    nodes: []Node;
}

fn setCost(nodes: []Node, idx: usize, v: f64) {
    nodes[idx].cost = v;
    nodes[idx].parent = 7;
}

fn setNestedCost(wrapper: SliceWrapper, idx: usize, v: f64) {
    wrapper.nodes[idx].cost = v;
}

test("cpc: mutable slice param indexed field mutation", () => {
    let arr: [3]Node = [
        Node{ cost: 1.0, parent: 0 },
        Node{ cost: 2.0, parent: 1 },
        Node{ cost: 3.0, parent: 2 },
    ];
    setCost(arr[0..3], 1, 5.5);
    expect_eq(arr[1].cost, 5.5);
    expect_eq(arr[1].parent, 7);
    expect_eq(arr[0].cost, 1.0);

    const w = SliceWrapper{ nodes: arr[0..3] };
    setNestedCost(w, 2, 9.25);
    expect_eq(arr[2].cost, 9.25);
});

test("cpc: qualified tagged-union variant constructor via cap.finance", () => {
    const s = cap.finance.FactValue.Str("prod");
    const n = cap.finance.FactValue.Int(42);
    const f = cap.finance.FactValue.float(3.5);

    let s_ok = false;
    match (s) {
        .Str v => {
            s_ok = v == "prod";
        }
        _ => {}
    }
    expect_eq(s_ok, true);

    let n_val: i64 = 0;
    match (n) {
        .Int v => {
            n_val = v;
        }
        _ => {}
    }
    expect_eq(n_val, 42);

    let f_val: f64 = 0.0;
    match (f) {
        .Float v => {
            f_val = v;
        }
        _ => {}
    }
    expect_eq(f_val, 3.5);
});
