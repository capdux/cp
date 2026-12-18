// Tests for gix-negotiate (crates.io/gix-negotiate@0.39.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { ObjectId, Kind as HashKind } from "gix-hash";
import { ObjectFinder } from "gix-revwalk";
import {
    Flags,
    Metadata,
    NegotiateCommit,
    Graph,
    Algorithm,
    Action,
    Negotiator,
    window_size,
} from "gix-negotiate";

fn makeId(tag: u8): ObjectId {
    let bytes: [20]u8 = undefined;
    for (i of 0..20) {
        bytes[i] = tag;
    }
    return ObjectId.from20Bytes(&bytes);
}

fn insertLinearCommit(
    graph: *Graph,
    alloc: std.mem.Allocator,
    id: ObjectId,
    parent: ObjectId?,
    commit_time: i64,
): !void {
    let parents: std.ArrayList(ObjectId) = .empty;
    if (p := parent) {
        try parents.append(alloc, p);
    }
    * = try graph.insert(alloc, id, NegotiateCommit {
        parents: parents,
        commit_time: commit_time,
        generation: null,
        corrected_commit_date: null,
        data: Metadata.defaultValue(),
    });
}

test("gix-negotiate: window_size, Algorithm display, Flags, and Noop negotiator", () => {
    // Initial window
    expect(window_size(false, null)).toBe(16);
    expect(window_size(true, null)).toBe(16);
    // Stateful: doubles below 32, then +32
    expect(window_size(false, 16)).toBe(32);
    expect(window_size(false, 32)).toBe(64);
    expect(window_size(false, 64)).toBe(96);
    // Stateless: doubles below 16384, then *11/10
    expect(window_size(true, 16)).toBe(32);
    expect(window_size(true, 8192)).toBe(16384);
    expect(window_size(true, 16384)).toBe(18022);

    expect(std.mem.eql(u8, Algorithm.Noop.display(), "noop")).toBe(true);
    expect(std.mem.eql(u8, Algorithm.Consecutive.display(), "consecutive")).toBe(true);
    expect(std.mem.eql(u8, Algorithm.Skipping.display(), "skipping")).toBe(true);

    const act = Action.Have;
    expect(act == Action.Have).toBe(true);

    let f = Flags.empty();
    f.insertBits(Flags.SEEN | Flags.COMMON);
    expect(f.containsBits(Flags.SEEN)).toBe(true);
    expect(f.containsBits(Flags.COMMON)).toBe(true);
    expect(f.containsBits(Flags.POPPED)).toBe(false);

    const alloc = std.testing.allocator;
    let graph = Graph.new(ObjectFinder.empty(), null);
    defer graph.deinit(alloc);
    let noop = Algorithm.Noop.intoNegotiator();
    defer noop.deinit(alloc);

    const c1 = makeId(1);
    try noop.addTip(alloc, c1, &graph);
    expect((try noop.nextHave(alloc, &graph)) == null).toBe(true);
    expect(try noop.inCommonWithRemote(alloc, c1, &graph)).toBe(false);
});

test("gix-negotiate: Consecutive walks commits in timestamp order and stops at common ancestor", () => {
    const alloc = std.testing.allocator;
    let graph = Graph.new(ObjectFinder.empty(), null);
    defer {
        let it = graph.map.valueIterator();
        while (v := it.next()) {
            v.deinit(alloc);
        }
        graph.deinit(alloc);
    }

    // Linear chain: c1 (t=100) <- c2 (t=200) <- c3 (t=300) <- c4 (t=400)
    const c1 = makeId(1);
    const c2 = makeId(2);
    const c3 = makeId(3);
    const c4 = makeId(4);
    try insertLinearCommit(&graph, alloc, c1, null, 100);
    try insertLinearCommit(&graph, alloc, c2, c1, 200);
    try insertLinearCommit(&graph, alloc, c3, c2, 300);
    try insertLinearCommit(&graph, alloc, c4, c3, 400);

    let neg = Algorithm.Consecutive.intoNegotiator();
    defer neg.deinit(alloc);

    try neg.addTip(alloc, c4, &graph);
    const h1 = (try neg.nextHave(alloc, &graph)).?;
    expect(h1.eql(c4)).toBe(true);
    const h2 = (try neg.nextHave(alloc, &graph)).?;
    expect(h2.eql(c3)).toBe(true);

    // Remote ACKs c3 as common -> should not need to send c2 or c1
    const was_common = try neg.inCommonWithRemote(alloc, c3, &graph);
    expect(was_common).toBe(false);
    expect((try neg.nextHave(alloc, &graph)) == null).toBe(true);
});

test("gix-negotiate: Skipping negotiator skips intermediate commits with exponential backoff", () => {
    const alloc = std.testing.allocator;
    let graph = Graph.new(ObjectFinder.empty(), null);
    defer {
        let it = graph.map.valueIterator();
        while (v := it.next()) {
            v.deinit(alloc);
        }
        graph.deinit(alloc);
    }

    // Chain of 8 commits: c1 (t=100) .. c8 (t=800)
    let prev: ObjectId? = null;
    for (i of 1..9) {
        const id = makeId(@intCast(i));
        try insertLinearCommit(&graph, alloc, id, prev, @as(i64, @intCast(i)) * 100);
        prev = id;
    }

    let neg = Algorithm.Skipping.intoNegotiator();
    defer neg.deinit(alloc);

    try neg.addTip(alloc, makeId(8), &graph);

    let emitted: usize = 0;
    let saw_tip = false;
    while (h := try neg.nextHave(alloc, &graph)) {
        if (h.eql(makeId(8))) saw_tip = true;
        emitted += 1;
    }
    expect(saw_tip).toBe(true);
    // Skipping must emit fewer commits than the full 8-commit chain
    expect(emitted < 8).toBe(true);
    expect(emitted >= 2).toBe(true);
});
