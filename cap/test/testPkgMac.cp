const std = @import("std");
import * as mac from "../../packages/mac/src/index.cp";

struct LoopState {
    pub i: i32,
    pub sum: i32,
}

fn stepLoop(st: *LoopState) {
    st.sum += st.i;
    st.i += 1;
}

fn condLoop(st: *const LoopState): bool {
    return st.i < 5;
}

fn isPositive(v: i32): bool {
    return v > 0;
}

struct Foo {
    pub x: i32,
    pub y: i32,
}

struct Bar {
    pub x: u32,
    pub y: u32,
}

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. unwrapOr & doWhile
    const a: i32? = 42;
    const b: i32? = null;
    try mac.testEq(i32, mac.unwrapOr(i32, a, 0), 42);
    try mac.testEq(i32, mac.unwrapOr(i32, b, 99), 99);

    let st = LoopState{ .i = 0, .sum = 0 };
    const iters = mac.doWhile(LoopState, &st, &stepLoop, &condLoop);
    try mac.testEq(usize, iters, 5);
    try mac.testEq(i32, st.sum, 10);

    // 2. matchesAny / matchesRange / matchesSome
    const cands: [3]i32 = .{ 1, 2, 3 };
    if (!mac.matchesAny(i32, 2, &cands)) return error.BadMatchesAny;
    if (!mac.matchesRange(u8, 'x', 'a', 'z')) return error.BadMatchesRange;
    if (!mac.matchesSome(i32, a, &isPositive)) return error.BadMatchesSome;
    if (!mac.matchesNone(i32, b)) return error.BadMatchesNone;

    // 3. formatIf (owned vs borrowed)
    let f_owned = try mac.formatIf(allocator, true, "fallback", "code={d}", .{3});
    defer f_owned.deinit(allocator);
    if (!f_owned.isOwned()) return error.ExpectedOwned;
    try mac.testEqSlices(f_owned.slice(), "code=3");

    let f_borr = try mac.formatIf(allocator, false, "fallback", "code={d}", .{3});
    defer f_borr.deinit(allocator);
    if (!f_borr.isBorrowed()) return error.ExpectedBorrowed;
    try mac.testEqSlices(f_borr.slice(), "fallback");

    // 4. inspectTap
    let sink: std.ArrayListUnmanaged(u8) = .empty;
    defer sink.deinit(allocator);
    const tapped = try mac.inspectTap(i32, allocator, &sink, "val = ", 12);
    try mac.testEq(i32, tapped, 12);
    if (std.mem.indexOf(u8, sink.items, "val = 12") == null) return error.BadInspect;

    // 5. addrsOfPair & layoutsMatchField
    const foo = Foo{ .x = 3, .y = 4 };
    const addrs = mac.addrsOfPair(&foo.x, &foo.y);
    if (addrs[1] <= addrs[0]) return error.BadAddrs;
    if (!mac.layoutsMatchField(Foo, Bar, "y", "y")) return error.BadLayout;

    // 6. TargetCfg & matchOsCfg
    const host = mac.TargetCfg.host();
    if (host.os_name.len == 0) return error.BadHost;
    const mascot = mac.matchOsCfg([]const u8, "penguin", "darwin", "win", "other");
    if (mascot.len == 0) return error.BadMascot;

    // 7. ExtCtxt & extExpect
    let cx = mac.ExtCtxt.init();
    defer cx.deinit(allocator);
    const got = try mac.extExpect(i32, allocator, &cx, mac.Span.init(0, 4), a, "missing");
    try mac.testEq(i32, got, 42);
    if (cx.hasErrors()) return error.UnexpectedExtErr;
}
