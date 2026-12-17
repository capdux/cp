// Source: cp/cap/test/test_union_interval_production_deep.cp
const std = @import("std");
import { test, expect_eq } from "cap:test";
import cap from "cap";
import { RangeError, IntervalSet } from "../../lib/time/union_interval_.cp";

test("union_interval: addRange merges overlapping and adjacent intervals", () => {
    const alloc = std.testing.allocator;
    let set = IntervalSet(i64).init(alloc);
    defer set.deinit();

    set.addRange(10, 20) catch unreachable;
    set.addRange(25, 35) catch unreachable;
    set.addRange(20, 25) catch unreachable; // bridges [10, 20) and [25, 35) -> [10, 35)
    expect_eq(set.count(), 1);
    expect_eq(set.items()[0].start, 10);
    expect_eq(set.items()[0].end, 35);
    expect_eq(set.totalCovered(), 25);
});

test("union_interval: removeRange splits middle & trims ends", () => {
    const alloc = std.testing.allocator;
    let set = IntervalSet(i64).init(alloc);
    defer set.deinit();

    set.addRange(0, 100) catch unreachable;
    set.removeRange(20, 40) catch unreachable; // [0, 20), [40, 100)
    expect_eq(set.count(), 2);
    set.removeRange(80, 120) catch unreachable; // [0, 20), [40, 80)
    expect_eq(set.count(), 2);
    expect_eq(set.totalCovered(), 60);
    expect_eq(set.containsPoint(19), true);
    expect_eq(set.containsPoint(20), false);
    expect_eq(set.containsPoint(40), true);
    expect_eq(set.containsPoint(80), false);
});

test("union_interval: empty range no-op & InvalidRange guard", () => {
    const alloc = std.testing.allocator;
    let set = IntervalSet(i32).init(alloc);
    defer set.deinit();

    set.addRange(5, 5) catch unreachable;
    expect_eq(set.count(), 0);
    let add_err = false;
    set.addRange(10, 5) catch e => {
        if (e == RangeError.InvalidRange) { add_err = true; }
    };
    expect_eq(add_err, true);
    let rem_err = false;
    set.removeRange(10, 5) catch e => {
        if (e == RangeError.InvalidRange) { rem_err = true; }
    };
    expect_eq(rem_err, true);
});

test("union_interval: clear resets state cleanly", () => {
    const alloc = std.testing.allocator;
    let set = IntervalSet(u64).init(alloc);
    defer set.deinit();
    set.addRange(1, 50) catch unreachable;
    set.clear();
    expect_eq(set.count(), 0);
    expect_eq(set.totalCovered(), 0);
});

test("union_interval: cap.union_interval dynamic mount & zero leak", () => {
    const alloc = std.testing.allocator;
    let set = IntervalSet(i64).init(alloc);
    defer set.deinit();
    set.addRange(1, 5) catch unreachable;
    set.addRange(3, 10) catch unreachable;
    expect_eq(set.totalCovered(), 9);
});
