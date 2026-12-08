import {
    add,
    clamp,
    ClampLimitsF64,
    round,
    sum,
    mean,
    median,
    range,
    RemedaRng,
    randomInteger,
    toCamelCase,
    toKebabCase,
    toSnakeCase,
    toTitleCase,
    capitalize,
    truncate,
    TruncateOptions,
    stringToPath,
    joinStr,
    split,
    first,
    last,
    chunk,
    reverse,
    splice,
    splitAt,
    swapIndices,
    zip,
    flat,
    shuffle,
    filter,
    map,
    reduce,
    partition,
    unique,
    difference,
    intersection,
    groupBy,
    sort,
    sortedIndex,
    sortedLastIndex,
    firstBy,
    nthBy,
    rankBy,
    BinaryMinHeap,
    ScoredItem,
    SortDirection,
    RemedaValue,
    ObjectEntry,
    pick,
    omit,
    mergeDeep,
    pathOr,
    setPath,
    isDeepEqual,
    hasSubObject,
    invert,
    swapProps,
    FunnelController,
    DebounceTiming,
    OnceCell,
    pipe3,
    LazyPipelineI64,
    evolve,
    EvolveRule,
    intersperse,
    slidingWindow,
    frequencies,
} from "../../packages/remeda/src/index.cp";
const std = @import("std");

fn isEven(x: i64): bool { return @mod(x, 2) == 0; }
fn doubleI64(x: i64): i64 { return x * 2; }
fn addOneI64(x: i64): i64 { return x + 1; }
fn sumAcc(acc: i64, x: i64): i64 { return acc + x; }
fn cmpI64(a: i64, b: i64): i32 { return if (a < b) -1 else if (a > b) 1 else 0; }
fn scoreI64(x: i64): f64 { return @floatFromInt(x); }
fn parityKey(x: i64): []const u8 { return if (@mod(x, 2) == 0) "even" else "odd"; }
fn incValue(v: RemedaValue): RemedaValue { return RemedaValue.fromInt(v.int_v + 10); }

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;

    // 1. Math & statistics
    try std.testing.expectEqual(@as(f64, 5.5), add(2.0, 3.5));
    try std.testing.expectEqual(@as(f64, 10.0), clamp(15.0, ClampLimitsF64{ min: 0.0, max: 10.0 }));
    try std.testing.expectEqual(@as(f64, 3.14), round(3.14159, 2));
    const nums_f: [4]f64 = [ 10.0, 2.0, 8.0, 4.0 ];
    try std.testing.expectEqual(@as(f64, 24.0), sum(&nums_f));
    try std.testing.expectEqual(@as(f64, 6.0), mean(&nums_f).?);
    try std.testing.expectEqual(@as(f64, 6.0), (try median(alloc, &nums_f)).?);
    const rng_arr = try range(alloc, 1, 5);
    try std.testing.expectEqual(@as(usize, 4), rng_arr.len);
    try std.testing.expectEqual(@as(i64, 4), rng_arr[3]);

    // 2. String utilities
    try std.testing.expectEqualStrings("helloWorld", try toCamelCase(alloc, "hello_world"));
    try std.testing.expectEqualStrings("http-server-url", try toKebabCase(alloc, "HTTPServerURL"));
    try std.testing.expectEqualStrings("foo_bar_baz", try toSnakeCase(alloc, "fooBarBaz"));
    try std.testing.expectEqualStrings("Hello World", try toTitleCase(alloc, "hello-world"));
    try std.testing.expectEqualStrings("Hello", try capitalize(alloc, "hello"));
    try std.testing.expectEqualStrings("hello...", try truncate(alloc, "hello world from cp", 8, TruncateOptions{}));
    const path_segs = try stringToPath(alloc, "a.b[0].c");
    try std.testing.expectEqual(@as(usize, 4), path_segs.len);
    try std.testing.expectEqualStrings("0", path_segs[2]);
    const joined = try joinStr(alloc, path_segs, "/");
    try std.testing.expectEqualStrings("a/b/0/c", joined);
    const parts = try split(alloc, "x,y,z", ",", null);
    try std.testing.expectEqual(@as(usize, 3), parts.len);

    // 3. Array basic & query
    const ints: [6]i64 = [ 1, 2, 3, 4, 5, 6 ];
    try std.testing.expectEqual(@as(i64, 1), first(i64, &ints).?);
    try std.testing.expectEqual(@as(i64, 6), last(i64, &ints).?);
    const chunks: [][]const i64 = try chunk(alloc, i64, &ints, 2);
    try std.testing.expectEqual(@as(usize, 3), chunks.len);
    const evens: []i64 = try filter(alloc, i64, &ints, isEven);
    try std.testing.expectEqual(@as(usize, 3), evens.len);
    const doubled: []i64 = try map(alloc, i64, i64, evens, doubleI64);
    try std.testing.expectEqual(@as(i64, 24), reduce(i64, i64, doubled, sumAcc, 0));
    const part = try partition(alloc, i64, &ints, isEven);
    try std.testing.expectEqual(@as(usize, 3), part.matched.len);
    try std.testing.expectEqual(@as(usize, 3), part.rest.len);

    const dup_arr: [6]i64 = [ 3, 1, 2, 1, 3, 4 ];
    const uniq: []i64 = try unique(alloc, i64, &dup_arr);
    try std.testing.expectEqual(@as(usize, 4), uniq.len);
    const other_arr: [2]i64 = [ 2, 4 ];
    const diff: []i64 = try difference(alloc, i64, uniq, &other_arr);
    try std.testing.expectEqual(@as(usize, 2), diff.len);
    const inter: []i64 = try intersection(alloc, i64, uniq, &other_arr);
    try std.testing.expectEqual(@as(usize, 2), inter.len);
    const groups = try groupBy(alloc, i64, &ints, parityKey);
    try std.testing.expectEqual(@as(usize, 2), groups.len);

    // 4. Sort, binary search, heap
    const unsorted: [5]i64 = [ 50, 10, 40, 20, 30 ];
    const sorted: []i64 = try sort(alloc, i64, &unsorted, cmpI64);
    try std.testing.expectEqual(@as(i64, 10), sorted[0]);
    try std.testing.expectEqual(@as(i64, 50), sorted[4]);
    try std.testing.expectEqual(@as(usize, 2), sortedIndex(i64, sorted, 25));
    try std.testing.expectEqual(@as(usize, 3), sortedLastIndex(i64, sorted, 30));
    try std.testing.expectEqual(@as(i64, 50), firstBy(i64, &unsorted, scoreI64, .desc).?);
    try std.testing.expectEqual(@as(i64, 30), (try nthBy(alloc, i64, &unsorted, 2, scoreI64, .asc)).?);
    try std.testing.expectEqual(@as(usize, 2), rankBy(i64, &unsorted, 30, scoreI64, .asc));

    let heap = BinaryMinHeap.init(alloc);
    try heap.push(ScoredItem{ index: 0, score: 30.0 });
    try heap.push(ScoredItem{ index: 1, score: 10.0 });
    try heap.push(ScoredItem{ index: 2, score: 20.0 });
    try std.testing.expectEqual(@as(f64, 10.0), heap.pop().?.score);
    try std.testing.expectEqual(@as(f64, 20.0), heap.pop().?.score);

    // 5. Objects, deep merge, pathOr, evolve, deepEqual
    const sub1: [1]ObjectEntry = [ ObjectEntry{ key: "x", value: RemedaValue.fromInt(1) } ];
    const sub2: [1]ObjectEntry = [ ObjectEntry{ key: "y", value: RemedaValue.fromInt(2) } ];
    const obj1: [2]ObjectEntry = [
        ObjectEntry{ key: "a", value: RemedaValue.fromInt(5) },
        ObjectEntry{ key: "nested", value: RemedaValue.fromObj(&sub1) },
    ];
    const obj2: [1]ObjectEntry = [
        ObjectEntry{ key: "nested", value: RemedaValue.fromObj(&sub2) },
    ];
    const merged = try mergeDeep(alloc, &obj1, &obj2);
    const val_y = try pathOr(alloc, RemedaValue.fromObj(merged), "nested.y", RemedaValue.fromInt(-1));
    try std.testing.expectEqual(@as(i64, 2), val_y.int_v);

    const rules: [1]EvolveRule = [ EvolveRule{ key: "a", transform: incValue } ];
    const evolved = try evolve(alloc, &obj1, &rules);
    try std.testing.expectEqual(@as(i64, 15), evolved[0].value.int_v);
    try std.testing.expect(isDeepEqual(RemedaValue.fromObj(merged), RemedaValue.fromObj(merged)));
    try std.testing.expect(hasSubObject(&obj1, obj1[0..1]));

    // 6. Pipe, LazyPipelineI64, FunnelController
    try std.testing.expectEqual(@as(i64, 14), pipe3(i64, i64, i64, i64, 3, doubleI64, addOneI64, doubleI64));
    let lp = LazyPipelineI64.init(alloc);
    try lp.filter(isEven);
    try lp.map(doubleI64);
    try lp.take(2);
    const lp_res = try lp.run(&ints);
    try std.testing.expectEqual(@as(usize, 2), lp_res.len);
    try std.testing.expectEqual(@as(i64, 4), lp_res[0]);
    try std.testing.expectEqual(@as(i64, 8), lp_res[1]);

    let fc = FunnelController.init(DebounceTiming{ wait_ms: 100, leading: false, trailing: true });
    try std.testing.expect(!fc.call(10));
    try std.testing.expect(!fc.tick(50));
    try std.testing.expect(fc.tick(120));
    try std.testing.expectEqual(@as(u64, 1), fc.invoke_count);

    // 7. Collections extras: intersperse, slidingWindow, frequencies, rng
    const sep_res: []i64 = try intersperse(alloc, i64, ints[0..3], 0);
    try std.testing.expectEqual(@as(usize, 5), sep_res.len);
    try std.testing.expectEqual(@as(i64, 0), sep_res[1]);
    const wins: [][]const i64 = try slidingWindow(alloc, i64, &ints, 3);
    try std.testing.expectEqual(@as(usize, 4), wins.len);
    const words_arr: [4][]const u8 = [ "a", "b", "a", "c" ];
    const freqs = try frequencies(alloc, &words_arr);
    try std.testing.expectEqual(@as(usize, 3), freqs.len);
    try std.testing.expectEqual(@as(usize, 2), freqs[0].count);
    let rng = RemedaRng.init(42);
    const rint = randomInteger(&rng, 1, 100);
    try std.testing.expect(rint >= 1 && rint <= 100);
}
