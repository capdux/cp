import {
    Gen,
    NoShrink,
    emptyShrinkerU64,
    singleShrinkerU64,
    UnsignedShrinkerU64,
    SignedShrinkerI64,
    FloatShrinkerF64,
    BoolSliceShrinker,
    arbitraryU64,
    arbitraryI64,
    arbitraryChar,
    arbitraryString,
    arbitraryCString,
    arbitraryPath,
    Ipv4Addr,
    Ipv6Addr,
    IpAddr,
    SocketAddr,
    QcDuration,
    QcSystemTime,
    RangeI64,
    TestResult,
    QuickCheck,
    QuickCheckError,
    isValidUnicodeScalar,
} from "../../packages/quickcheck/src/index.cp";
const std = @import("std");

fn propAddCommutative(a: i64, b: i64): TestResult {
    return TestResult.fromBool((a +% b) == (b +% a));
}

fn propLessThanTwoTrues(xs: []const bool): TestResult {
    let count: usize = 0;
    for (v of xs) {
        if (v) {
            count += 1;
        }
    }
    return TestResult.fromBool(count < 2);
}

fn propAbsNonNeg(x: i64): TestResult {
    if (x == std.math.minInt(i64)) {
        return TestResult.discard();
    }
    const ax = if (x < 0) -x else x;
    return TestResult.fromBool(ax >= 0);
}

fn propAlwaysDiscard(_x: i64): TestResult {
    return TestResult.discard();
}

fn propFailAboveTen(x: u64): TestResult {
    return TestResult.fromBool(x <= 10);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Deterministic Gen from seed
    let g1 = Gen.fromSizeAndSeed(32, 123456789);
    let g2 = Gen.fromSizeAndSeed(32, 123456789);
    for (_i of 0..20) {
        try std.testing.expectEqual(g1.nextU64(), g2.nextU64());
    }
    try std.testing.expectEqual(@as(usize, 32), g1.size());

    // 2. Empty/single shrinkers & NoShrink
    let es = emptyShrinkerU64();
    try std.testing.expect(es.next() == null);
    let ss = singleShrinkerU64(77);
    try std.testing.expectEqual(@as(u64?, 77), ss.next());
    try std.testing.expect(ss.next() == null);
    const ns = NoShrink<u64>.init(99);
    try std.testing.expectEqual(@as(u64, 99), ns.intoInner());

    // 3. Unsigned / Signed / Float shrinkers
    let us = UnsignedShrinkerU64.init(100);
    try std.testing.expectEqual(@as(u64?, 0), us.next());
    try std.testing.expectEqual(@as(u64?, 50), us.next());

    let sg = SignedShrinkerI64.init(-20);
    try std.testing.expectEqual(@as(i64?, 0), sg.next());
    try std.testing.expectEqual(@as(i64?, 20), sg.next());

    let fs = FloatShrinkerF64.init(-12.5);
    try std.testing.expectEqual(@as(f64?, 0.0), fs.next());
    try std.testing.expectEqual(@as(f64?, 12.5), fs.next());

    // 4. Arbitrary generators
    let g = Gen.fromSizeAndSeed(16, 42);
    for (_i of 0..50) {
        const ch = arbitraryChar(&g);
        try std.testing.expect(isValidUnicodeScalar(@intCast(ch)));
    }
    const s = try arbitraryString(alloc, &g);
    defer alloc.free(s);
    try std.testing.expect(std.unicode.utf8ValidateSlice(s));

    const cs = try arbitraryCString(alloc, &g);
    defer alloc.free(cs);
    for (b of cs) {
        try std.testing.expect(b != 0);
    }

    const p = try arbitraryPath(alloc, &g);
    defer alloc.free(p);

    const ip4 = Ipv4Addr.arbitrary(&g);
    try std.testing.expect(ip4.eql(ip4));
    const ip6 = Ipv6Addr.arbitrary(&g);
    try std.testing.expect(ip6.eql(ip6));
    * = IpAddr.arbitrary(&g);
    * = SocketAddr.arbitrary(&g);
    const dur = QcDuration.arbitrary(&g);
    try std.testing.expect(dur.nanos < 1_000_000_000);
    const st = QcSystemTime.arbitrary(&g);
    try std.testing.expect(st.nanos < 1_000_000_000);
    * = RangeI64.arbitrary(&g);

    // 5. Passing property: addition commutativity
    let qc = QuickCheck.init().withRng(Gen.fromSizeAndSeed(20, 7)).withTests(200);
    let out1 = try qc.quicktestPairI64(alloc, propAddCommutative);
    defer out1.deinit(alloc);
    try std.testing.expect(out1.isOk());
    try std.testing.expectEqual(@as(u64, 200), out1.passed);

    // 6. Passing property with discards
    let out2 = try qc.quicktestI64(alloc, propAbsNonNeg);
    defer out2.deinit(alloc);
    try std.testing.expect(out2.isOk());

    // 7. Failing property shrinks to minimal counterexample: u64 <= 10 fails at 11!
    let qc3 = QuickCheck.init().withRng(Gen.fromSizeAndSeed(20, 11)).withTests(50);
    let out3 = try qc3.quicktestU64(alloc, propFailAboveTen);
    defer out3.deinit(alloc);
    try std.testing.expect(!out3.isOk());
    if (f := out3.failure) {
        try std.testing.expect(std.mem.eql(u8, f.arguments orelse "", "11"));
        const msg = try f.failedMsg(alloc);
        defer alloc.free(msg);
        try std.testing.expect(std.mem.indexOf(u8, msg, "TEST FAILED") != null);
    }

    // 8. Upstream regression issue #126: Vec<bool> with < 2 trues shrinks to "[true, true]"
    let qc4 = QuickCheck.init().withRng(Gen.fromSizeAndSeed(20, 99)).withTests(50);
    let out4 = try qc4.quicktestVecBool(alloc, propLessThanTwoTrues);
    defer out4.deinit(alloc);
    try std.testing.expect(!out4.isOk());
    if (f := out4.failure) {
        try std.testing.expect(std.mem.eql(u8, f.arguments orelse "", "[true, true]"));
    }

    // 9. Min tests passed failure when all discarded
    let qc5 = QuickCheck.init().withMaxTests(20).withMinTestsPassed(5);
    let out5 = try qc5.quicktestI64(alloc, propAlwaysDiscard);
    defer out5.deinit(alloc);
    try std.testing.expectError(QuickCheckError.InsufficientTests, qc5.checkOutcome(out5));
}
