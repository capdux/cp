// Comprehensive E2E test for zero-cost Rust-style iterator chaining in CP.
// Covers: iter(), iterMut(), enumerate(), filter(), map(), rev(), skip(), take(), zip(),
// fold(), any(), all(), find(), position(), count(), sum(), min(), max(), forEach(),
// empty slices, fixed arrays, ArrayListUnmanaged, arrow lambdas, local captures, and named functions.
import { print } from "cap:io";

fn isPositive(x: i32): bool {
    return x > 0;
}

fn assertTrue(cond: bool, msg: string)! {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        return error.AssertionFailed;
    }
}

fn main()! {
    const nums: [6]i32 = [1, 2, 3, 4, 5, 6];
    const s: []const i32 = nums[0..];

    // 1. enumerate + filter + map + fold + local capture
    const multiplier: i32 = 10;
    const total = s.iter()
        .enumerate()
        .filter(fn(pair: auto): bool { return pair.value % 2 == 1; })
        .map(fn(pair: auto): i32 { return pair.value * multiplier + @as(i32, @intCast(pair.index)); })
        .fold(@as(i32, 0), fn(acc: i32, x: i32): i32 { return acc + x; });
    try assertTrue(total == 96, "enumerate+filter+map+fold == 96");

    // 2. rev + skip + take + sum + count
    // rev: 6, 5, 4, 3, 2, 1 -> skip(1): 5, 4, 3, 2, 1 -> take(3): 5, 4, 3 -> sum = 12, count = 3
    const sub_sum = nums.iter().rev().skip(1).take(3).sum();
    const sub_cnt = nums.iter().rev().skip(1).take(3).count();
    try assertTrue(sub_sum == 12, "rev+skip+take+sum == 12");
    try assertTrue(sub_cnt == 3, "rev+skip+take+count == 3");

    // 3. zip + map + sum (dot product: 1*10 + 2*20 + 3*30 = 140)
    const weights: [3]i32 = [10, 20, 30];
    const dot = s.iter()
        .zip(weights.iter())
        .map((p) => p.first * p.second)
        .sum();
    try assertTrue(dot == 140, "zip+map+sum dot product == 140");

    // 4. any, all, find, position, min, max, named function
    try assertTrue(s.iter().any((x) => x == 4), "any == 4");
    try assertTrue(!s.iter().any((x) => x == 99), "!any == 99");
    try assertTrue(s.iter().all(isPositive), "all(isPositive)");
    try assertTrue(s.iter().rev().find((x) => x < 5).? == 4, "rev+find < 5 == 4");
    try assertTrue(s.iter().find((x) => x > 100) == null, "find missing == null");
    try assertTrue(s.iter().position((x) => x == 5).? == 4, "position(5) == 4");
    try assertTrue(s.iter().filter((x) => x % 2 == 0).min().? == 2, "filter even min == 2");
    try assertTrue(s.iter().filter((x) => x % 2 == 1).max().? == 5, "filter odd max == 5");

    // 5. Empty slice edge cases (sum=0, count=0, min=null, max=null, find=null, any=false, all=true)
    const empty: []const i32 = nums[0..0];
    try assertTrue(empty.iter().sum() == 0, "empty sum == 0");
    try assertTrue(empty.iter().count() == 0, "empty count == 0");
    try assertTrue(empty.iter().min() == null, "empty min == null");
    try assertTrue(empty.iter().max() == null, "empty max == null");
    try assertTrue(empty.iter().find((x) => x > 0) == null, "empty find == null");
    try assertTrue(!empty.iter().any((x) => x > 0), "empty any == false");
    try assertTrue(empty.iter().all((x) => x > 0), "empty all == true");

    // 6. iterMut() + forEach() in-place mutation
    let buf: [4]i32 = [1, 2, 3, 4];
    const mslice: []i32 = buf[0..];
    mslice.iterMut().forEach(fn(p: auto) { p.* = p.* * 3; });
    try assertTrue(buf[0] == 3 && buf[1] == 6 && buf[2] == 9 && buf[3] == 12, "iterMut+forEach in-place *3");

    // 7. ArrayListUnmanaged directly via .iter()
    let list: std.ArrayListUnmanaged(f32) = .empty;
    defer list.deinit(std.heap.page_allocator);
    try list.append(std.heap.page_allocator, 1.5);
    try list.append(std.heap.page_allocator, 2.5);
    try list.append(std.heap.page_allocator, 6.0);
    const fsum = list.iter().filter((v) => v > 1.0).sum();
    try assertTrue(fsum > 9.99 && fsum < 10.01, "ArrayListUnmanaged f32 sum == 10.0");

    print("testIterChainDeep: ALL 7 ITERATOR CHAIN SUITES PASSED");
}
