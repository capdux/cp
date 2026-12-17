const std = @import("std");
import { test, expect_eq } from "cap:test";
import { fuzzyScore, FuzzyError } from "cap:ds";

fn Node(comptime V: type): type {
    return struct {
        val: V,
    };
}

fn LpmNode(comptime V: type): type {
    return struct {
        children: [2]usize,
        val: V?,
    };
}

fn foo(x: i32): bool {
    return x > 0;
}

error ScoreErr {
    Bad,
}

struct Score {
    v: i32,
}

fn maybeScore(flag: bool): (Score?) ! ScoreErr {
    if (flag) {
        return Score{ v: 10 };
    }
    return null;
}

fn maybeScoreMode(mode: i32): (Score?) ! ScoreErr {
    if (mode < 0) return ScoreErr.Bad;
    if (mode == 0) return null;
    return Score{ v: 10 };
}

fn evalMaybeScore(flag: bool): i32 ! ScoreErr {
    if (m := maybeScore(flag)?) {
        return m.v;
    }
    return -1;
}

fn evalMaybeScoreMode(mode: i32): i32 ! ScoreErr {
    if (m := maybeScoreMode(mode)?) {
        return m.v + 5;
    }
    return 0;
}

fn evalFuzzyIfCapture(alloc: std.mem.Allocator, query: []const u8, target: []const u8): i64 ! FuzzyError {
    if (m := fuzzyScore(alloc, query, target, false)?) {
        let mut_m = m;
        defer mut_m.deinit(alloc);
        return mut_m.score;
    }
    return -999;
}

test("generic struct literal Type(Args){ ... } inside call argument list", () => {
    const alloc = std.testing.allocator;

    let list: std.ArrayList(Node(i32)) = .empty;
    defer list.deinit(alloc);
    list.append(alloc, Node(i32){ val: 42 }) catch unreachable;
    list.append(alloc, Node(i32){ val: 99 }) catch unreachable;
    expect_eq(list.items.len, 2);
    expect_eq(list.items[0].val, 42);
    expect_eq(list.items[1].val, 99);

    let trie: std.ArrayList(LpmNode(i32)) = .empty;
    defer trie.deinit(alloc);
    const z: [2]usize = [0, 0];
    trie.append(alloc, LpmNode(i32){ children: z, val: null }) catch unreachable;
    trie.append(alloc, LpmNode(i32){ children: z, val: 7 }) catch unreachable;
    expect_eq(trie.items.len, 2);
    expect_eq(trie.items[0].val == null, true);
    expect_eq(trie.items[1].val.?, 7);

    // Lowercase function calls in control flow must remain unaffected
    let hits: i32 = 0;
    if (foo(1)) {
        hits += 1;
    }
    if (foo(0)) {
        hits += 100;
    }
    let cnt: i32 = 2;
    while (foo(cnt)) {
        hits += 1;
        cnt -= 1;
    }
    expect_eq(hits, 3);
});

test("if (m := fallibleOptFn()?) preserves ?T for Some, null, and error", () => {
    const alloc = std.testing.allocator;

    const some_val = evalMaybeScore(true) catch unreachable;
    expect_eq(some_val, 10);

    const null_val = evalMaybeScore(false) catch unreachable;
    expect_eq(null_val, -1);

    const mode_some = evalMaybeScoreMode(1) catch unreachable;
    expect_eq(mode_some, 15);

    const mode_null = evalMaybeScoreMode(0) catch unreachable;
    expect_eq(mode_null, 0);

    const mode_err_hit = evalMaybeScoreMode(-1) catch |e| blk: {
        expect_eq(e == ScoreErr.Bad, true);
        break :blk -77;
    };
    expect_eq(mode_err_hit, -77);

    const fuzzy_hit = evalFuzzyIfCapture(alloc, "fb", "foo_bar") catch unreachable;
    expect_eq(fuzzy_hit > 0, true);

    const fuzzy_miss = evalFuzzyIfCapture(alloc, "xyz", "foo_bar") catch unreachable;
    expect_eq(fuzzy_miss, -999);
});
