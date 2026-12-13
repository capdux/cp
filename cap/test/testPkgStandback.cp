// Unit tests for packages/standback (crates.io/standback@0.4.4)
const std = @import("std");
import {
    ArrayIntoIterI64,
    ByteChunksExact,
    ByteWindows,
    ChainI64,
    ControlFlow,
    DebugListFmt,
    Duration,
    FloatOrdering,
    FmtBuf,
    PeekableBytes,
    RangeI64,
    RangeInclusiveI64,
    RustVersion,
    StepByI64,
    Utf8Chars,
    absDiffI64,
    availableParallelism,
    binarySearchI64,
    charEncodeUtf8,
    charToDigit,
    clampF64,
    clampI64,
    countRequiredBackports,
    dedupInPlaceI64,
    divEuclidI64,
    findStr,
    formatBytesIec,
    isAsciiHexdigit,
    isCharBoundary,
    isSortedI64,
    memchr,
    memrchr,
    needsBackport,
    optionXorI64,
    optionZipI64,
    partitionPointI64,
    pathExtension,
    pathFileStem,
    pathJoin,
    remEuclidI64,
    replaceAll,
    rotateLeftBytes,
    rsplitOnceStr,
    selectNthUnstableI64,
    sortUnstableI64,
    splitInclusive,
    splitOnceStr,
    stripPrefixStr,
    stripSuffixStr,
    totalCmpF64,
    u32CheckedIlog2,
    u32ToBeBytes,
    u32FromBeBytes,
    u64DivCeil,
    u64Isqrt,
    u64Midpoint,
    unsignedAbsI64,
    zipSlicesI64,
} from "../../packages/standback/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. memchr & pattern search
    try std.testing.expectEqual(@as(usize, 2), memchr('c', "abcdc").?);
    try std.testing.expectEqual(@as(usize, 4), memrchr('c', "abcdc").?);
    try std.testing.expectEqual(@as(usize, 6), findStr("hello world", "world").?);

    const rep = try replaceAll(allocator, "foo-bar-foo", "foo", "baz");
    defer allocator.free(rep);
    try std.testing.expectEqualStrings("baz-bar-baz", rep);

    const inc = try splitInclusive(allocator, "a\nb\nc", "\n");
    defer allocator.free(inc);
    try std.testing.expectEqual(@as(usize, 3), inc.len);
    try std.testing.expectEqualStrings("a\n", inc[0]);
    try std.testing.expectEqualStrings("c", inc[2]);

    // 2. sort & select_nth_unstable & partition_point
    let arr: [7]i64 = std.mem.zeroes([7]i64);
    arr[0] = 40;
    arr[1] = 10;
    arr[2] = 50;
    arr[3] = 20;
    arr[4] = 70;
    arr[5] = 30;
    arr[6] = 60;
    const sel = selectNthUnstableI64(&arr, 3);
    try std.testing.expectEqual(@as(i64, 40), sel.pivot);
    sortUnstableI64(&arr);
    try std.testing.expect(isSortedI64(&arr));
    try std.testing.expectEqual(@as(usize, 3), binarySearchI64(&arr, 40).?);
    try std.testing.expectEqual(@as(usize, 4), partitionPointI64(&arr, 45));

    // 3. int & float backports
    try std.testing.expectEqual(@as(i64, -2), divEuclidI64(-7, 4));
    try std.testing.expectEqual(@as(i64, 1), remEuclidI64(-7, 4));
    try std.testing.expectEqual(@as(u64, 9223372036854775808), unsignedAbsI64(std.math.minInt(i64)));
    try std.testing.expectEqual(@as(i64, 10), clampI64(25, 0, 10));
    try std.testing.expectEqual(@as(u64, 15), absDiffI64(-5, 10));
    try std.testing.expectEqual(@as(f64, 1.0), clampF64(2.5, 0.0, 1.0));
    try std.testing.expectEqual(FloatOrdering.Less, totalCmpF64(-0.0, 0.0));

    // 4. Duration backports
    const d1 = try Duration.tryFromSecsF64(1.5);
    const d2 = Duration.fromMillis(750);
    try std.testing.expectEqual(@as(u128, 2250), d1.saturatingAdd(d2).asMillis());
    try std.testing.expect(d2.saturatingSub(d1).isZero());
    try std.testing.expectEqual(@as(f64, 2.0), d1.divDurationF64(d2));

    // 5. slice & str backports
    let bytes: [5]u8 = std.mem.zeroes([5]u8);
    @memcpy(&bytes, "abcde");
    rotateLeftBytes(&bytes, 2);
    try std.testing.expectEqualStrings("cdeab", &bytes);
    try std.testing.expectEqualStrings("bar", stripPrefixStr("foobar", "foo").?);
    try std.testing.expectEqualStrings("foo", stripSuffixStr("foobar", "bar").?);
    const sp = splitOnceStr("k=v=2", "=").?;
    try std.testing.expectEqualStrings("k", sp.before);
    try std.testing.expectEqualStrings("v=2", sp.after);
    const rsp = rsplitOnceStr("k=v=2", "=").?;
    try std.testing.expectEqualStrings("k=v", rsp.before);
    try std.testing.expectEqualStrings("2", rsp.after);
    try std.testing.expect(isCharBoundary("hello", 3));

    let a_arr: [3]i64 = std.mem.zeroes([3]i64);
    a_arr[0] = 1;
    a_arr[1] = 2;
    a_arr[2] = 3;
    let b_arr: [2]i64 = std.mem.zeroes([2]i64);
    b_arr[0] = 10;
    b_arr[1] = 20;
    const zipped = try zipSlicesI64(allocator, &a_arr, &b_arr);
    defer allocator.free(zipped);
    try std.testing.expectEqual(@as(usize, 2), zipped.len);
    try std.testing.expectEqual(@as(i64, 20), zipped[1].second);

    // 6. Option, ControlFlow, availableParallelism & version catalog
    try std.testing.expectEqual(@as(i64, 7), optionXorI64(7, null).?);
    try std.testing.expect(optionXorI64(7, 8) == null);
    try std.testing.expectEqual(@as(i64, 8), optionZipI64(7, 8).?.second);
    const cf = ControlFlow(i32, i32).brk(99);
    try std.testing.expect(cf.isBreak());
    try std.testing.expectEqual(@as(i32, 99), cf.breakValue().?);
    try std.testing.expect(availableParallelism().get() >= 1);
    const rng = RangeInclusiveI64.init(5, 10);
    try std.testing.expect(!rng.isEmpty() and rng.contains(7));
    try std.testing.expect(needsBackport(RustVersion.init(1, 40, 0), "str::split_once"));
    try std.testing.expect(!needsBackport(RustVersion.init(1, 60, 0), "str::split_once"));
    try std.testing.expectEqual(@as(usize, 0), countRequiredBackports(RustVersion.init(1, 60, 0)));

    // 7. v1.43..v1.58 bounds, chunks, array, bits, char, format, iter & path backports
    const r43 = RangeI64.halfOpen(10, 20);
    try std.testing.expect(r43.contains(10) and !r43.contains(20));
    try std.testing.expectEqual(@as(u32, 0x12345678), u32FromBeBytes(u32ToBeBytes(0x12345678)));

    let ce = ByteChunksExact.init("abcdefg", 2);
    try std.testing.expectEqualStrings("ab", ce.next().?);
    try std.testing.expectEqualStrings("cd", ce.next().?);
    let bw = ByteWindows.init("abcd", 3);
    try std.testing.expectEqualStrings("abc", bw.next().?);
    try std.testing.expectEqualStrings("bcd", bw.next().?);

    let ai = ArrayIntoIterI64.init(&a_arr);
    try std.testing.expectEqual(@as(i64, 1), ai.next().?);
    try std.testing.expectEqual(@as(i64, 3), ai.nextBack().?);
    let pk = PeekableBytes.init("xyz");
    try std.testing.expectEqual(@as(u8, 'x'), pk.nextIfEq('x').?);

    try std.testing.expectEqual(@as(u32, 10), u32CheckedIlog2(1024).?);
    try std.testing.expectEqual(@as(u64, 4), u64DivCeil(10, 3).?);
    try std.testing.expectEqual(@as(u64, 12), u64Isqrt(144));
    try std.testing.expectEqual(@as(u64, 15), u64Midpoint(10, 20));

    try std.testing.expect(isAsciiHexdigit('f'));
    try std.testing.expectEqual(@as(u32, 15), charToDigit('F', 16).?);
    const enc = charEncodeUtf8(0x20AC);
    try std.testing.expectEqual(@as(usize, 3), enc.len);
    try std.testing.expectEqual(@as(usize, 5), Utf8Chars.countChars("hello"));

    let fb = FmtBuf.init();
    defer fb.deinit(allocator);
    try fb.writeHexLower(allocator, 255, true);
    try std.testing.expectEqualStrings("0xff", fb.asSlice());
    const iec = try formatBytesIec(allocator, 2048);
    defer allocator.free(iec);
    try std.testing.expectEqualStrings("2 KiB", iec);
    let dl = try DebugListFmt.init(allocator);
    try dl.entryI64(allocator, 1);
    try dl.entryI64(allocator, 2);
    const dl_str = try dl.finish(allocator);
    defer allocator.free(dl_str);
    try std.testing.expectEqualStrings("[1, 2]", dl_str);

    let st = StepByI64.init(&a_arr, 2);
    try std.testing.expectEqual(@as(i64, 1), st.next().?);
    try std.testing.expectEqual(@as(i64, 3), st.next().?);
    let ch = ChainI64.init(&a_arr, &b_arr);
    try std.testing.expectEqual(@as(usize, 5), ch.totalLen());
    let dup: [4]i64 = std.mem.zeroes([4]i64);
    dup[0] = 1;
    dup[1] = 1;
    dup[2] = 2;
    dup[3] = 2;
    try std.testing.expectEqual(@as(usize, 2), dedupInPlaceI64(&dup).len);

    try std.testing.expectEqualStrings("rs", pathExtension("/tmp/foo.rs").?);
    try std.testing.expectEqualStrings("foo", pathFileStem("/tmp/foo.rs").?);
    const joined = try pathJoin(allocator, "/usr/local", "bin/cap");
    defer allocator.free(joined);
    try std.testing.expectEqualStrings("/usr/local/bin/cap", joined);

    std.debug.print("testPkgStandback: PASS\n", .{});
}
