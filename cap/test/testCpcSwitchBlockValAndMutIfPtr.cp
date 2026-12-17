// Regression test for Batch 62a:
// 1. `switch` expression arms with multi-statement block `{ ...; tail_expr }` yield the tail
//    expression via labeled block `blk_sw_arm_N: { ... break :blk_sw_arm_N <tail>; }` instead
//    of discarding it with `_ = <tail>;`, while void statement blocks and diverging arms remain intact.
// 2. `if (*p := opt)` mutable pointer capture passes `p` directly (without extra `.*`) when used
//    in pointer-typed struct fields, `*T` function/method parameters, `*T` variable initializers,
//    `*T` assignments, and `*T`/`(*T)?` returns, while keeping `p.field`, `p = new_val`, and
//    `if (*pp := opt_ptr)` dereferencing semantics intact.

import { test, expect_eq } from "cap:test";

enum Kind {
    a,
    b,
    c,
}

struct Node {
    val: i32,
}

struct Pair {
    recv: *Node,
    tag: i32,
}

fn switchBoolBlock(x: Kind): bool {
    return switch (x) {
        .a => {
            const ok = x == .a;
            ok
        },
        .b => {
            let flag = false;
            flag = true;
            flag
        },
        else => false,
    };
}

fn switchIntBlock(k: i32): i32 {
    const v: i32 = switch (k) {
        1 => {
            const t = 10;
            t + 5
        },
        2 => {
            let acc = 20;
            acc = acc + 3;
            acc
        },
        3 => {
            const inner = switch (k) {
                3 => {
                    const base = 30;
                    base + 7
                },
                else => 0,
            };
            inner
        },
        else => 0,
    };
    return v;
}

fn switchWithEarlyReturnArm(k: i32): i32 {
    const v: i32 = switch (k) {
        1 => {
            const t = 11;
            t * 2
        },
        2 => {
            const early = 99;
            return early;
        },
        else => 5,
    };
    return v + 1;
}

fn switchStmtVoidBlock(k: i32): i32 {
    let out: i32 = 0;
    switch (k) {
        1 => {
            const d = 4;
            out = out + d;
        },
        else => {
            out = 100;
        },
    }
    return out;
}

fn takePtr(p: *Node): i32 {
    p.val = p.val + 1;
    return p.val;
}

fn retNodePtr(opt_box: *(Node?)): (*Node)? {
    if (*tv := opt_box.*) {
        return tv;
    }
    return null;
}

fn takePtrFromOptPtr(opt_p: (*Node)?): i32 {
    if (*pp := opt_p) {
        return takePtr(pp);
    }
    return -1;
}

test("switch expression block arm yields tail bool and int values", () => {
    expect_eq(switchBoolBlock(.a), true);
    expect_eq(switchBoolBlock(.b), true);
    expect_eq(switchBoolBlock(.c), false);

    expect_eq(switchIntBlock(1), 15);
    expect_eq(switchIntBlock(2), 23);
    expect_eq(switchIntBlock(3), 37);
    expect_eq(switchIntBlock(9), 0);

    expect_eq(switchWithEarlyReturnArm(1), 23);
    expect_eq(switchWithEarlyReturnArm(2), 99);
    expect_eq(switchWithEarlyReturnArm(0), 6);

    expect_eq(switchStmtVoidBlock(1), 4);
    expect_eq(switchStmtVoidBlock(9), 100);
});

test("if (*tv := opt) passes pointer to struct field, param, var, assign, and return", () => {
    let opt_val: Node? = Node{ val: 40 };
    let total: i32 = 0;
    if (*tv := opt_val) {
        // Original field mutation semantics
        tv.val = 50;

        // Struct field initialization expecting *Node
        const pair = Pair{ recv: tv, tag: 7 };
        expect_eq(pair.recv.val, 50);
        expect_eq(pair.tag, 7);

        // Function argument expecting *Node (mutates in place to 51)
        const after_call = takePtr(tv);
        expect_eq(after_call, 51);
        expect_eq(pair.recv.val, 51);

        // Explicit *Node variable initializer and pointer reassignment
        const p1: *Node = tv;
        let p2: (*Node)? = null;
        p2 = tv;
        expect_eq(p1.val, 51);
        if (q := p2) {
            expect_eq(q.val, 51);
        } else {
            expect_eq(true, false);
        }

        // Whole-value reassignment through mutable capture
        tv = Node{ val: 88 };
        total = pair.recv.val;
    }
    expect_eq(total, 88);
    if (v := opt_val) {
        expect_eq(v.val, 88);
    } else {
        expect_eq(true, false);
    }
});

test("if (*tv := opt) return pointer and nested opt-pointer deref", () => {
    let opt_val: Node? = Node{ val: 12 };
    if (p := retNodePtr(*opt_val)) {
        p.val = 25;
        expect_eq(p.val, 25);
    } else {
        expect_eq(true, false);
    }
    if (v := opt_val) {
        expect_eq(v.val, 25);
    } else {
        expect_eq(true, false);
    }

    let n = Node{ val: 70 };
    let opt_p: (*Node)? = *n;
    expect_eq(takePtrFromOptPtr(opt_p), 71);
    expect_eq(n.val, 71);
});
