// Source: cp/cap/test/testCpcCallArgFixedArrayAndMemberGeneric.cp
// Regression test for:
// 1. Fixed-size array literal passed as function/static-method/instance-method/optional arg expecting [N]T
// 2. Generic angle brackets <T> on chained member access (cap.ds.SkipList<i64>.initWithSeed(...))
// 3. Normal comparisons (a.x < b.y, a.x < 10 && b.y > 0) remain unaffected

const std = @import("std");
import { test, expect_eq } from "cap:test";
import cap from "cap";

fn sum4(a: [4]u8): u32 {
    return @as(u32, a[0]) + @as(u32, a[1]) + @as(u32, a[2]) + @as(u32, a[3]);
}

fn optSum4(a: ([4]u8)?): u32 {
    if (arr := a) {
        return @as(u32, arr[0]) + @as(u32, arr[1]) + @as(u32, arr[2]) + @as(u32, arr[3]);
    }
    return 0;
}

struct Maker {
    acc: u32,

    static fn fromBytes(b: [5]u8): Maker {
        const total = @as(u32, b[0]) + @as(u32, b[1]) + @as(u32, b[2]) + @as(u32, b[3]) + @as(u32, b[4]);
        return Maker{ acc: total };
    }

    fn addBytes(*_, b: [3]u8): u32 {
        _.acc += @as(u32, b[0]) + @as(u32, b[1]) + @as(u32, b[2]);
        return _.acc;
    }
}

struct Pair {
    x: i32,
    y: i32,
}

fn runFixedArrayArgTest(): !void {
    expect_eq(sum4([10, 20, 30, 40]), 100);
    expect_eq(optSum4([1, 2, 3, 4]), 10);
    expect_eq(optSum4(null), 0);

    let m = Maker.fromBytes([1, 2, 3, 4, 5]);
    expect_eq(m.acc, 15);
    expect_eq(m.addBytes([10, 20, 30]), 75);
}

fn runChainedMemberGenericTest(): !void {
    const alloc = std.testing.allocator;
    let sl = cap.ds.SkipList<i64>.initWithSeed(alloc, 16, 42)?;
    defer sl.deinit();

    const inserted = sl.upsert("alpha", 123)?;
    expect_eq(inserted, true);
    expect_eq(sl.get("alpha").?, 123);
    expect_eq(sl.len(), 1);

    const a = Pair{ x: 3, y: 8 };
    const b = Pair{ x: 5, y: 7 };
    expect_eq(a.x < b.y, true);
    expect_eq(b.x < a.x, false);
    expect_eq(a.x < 10 && b.y > 0, true);
    expect_eq(a.x < 2 && b.y > 0, false);
}

test("1. fixed-size array literal as free function, static method, instance method, and optional call args", () => {
    runFixedArrayArgTest() catch unreachable;
});

test("2. chained member generic angle brackets and normal comparisons", () => {
    runChainedMemberGenericTest() catch unreachable;
});
