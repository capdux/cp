// cap/test/testPkgPprof.cp — Comprehensive unit tests for pprof CPU profiler package
import { test, expect } from "cap:test";
import {
    Symbol,
    RawFrame,
    UnresolvedFrames,
    Frames,
    MemoryRange,
    AddressValidator,
    validateAddr,
    PerfMap,
    HashCounter,
    Collector,
    Timer,
    Timeval,
    SymbolResolver,
    FramePointerUnwinder,
    UnwindConfig,
    Report,
    ReportBuilder,
    FlamegraphOptions,
    ProfilerGuardBuilder,
    ProfilerGuard,
    CriterionOutput,
    PProfProfiler,
    SharedObjectMap,
    mergeReports,
    filterReportByThread,
    filterReportByFunction,
    diffReportsAlloc,
} from "pprof";
import { Profile } from "pprof-format";

const std = @import("std");

test("pprof: HashCounter, Collector eviction/spilling, and Timer frequency", () => {
    const alloc = std.testing.allocator;

    // Timer validation
    let timer = try Timer.init(100);
    expect(timer.interval.itInterval.totalUsec()).toBe(@as(i64, 10000));
    expect(Timer.init(0) == error.InvalidFrequency).toBe(true);
    timer.start(1000000);
    timer.stop(6000000);
    expect(timer.elapsedNanos(6000000)).toBe(@as(i64, 5000000));

    // Collector aggregation & lossless spilling with small bucket count
    let collector = try Collector.initWithBuckets(alloc, 16);
    defer collector.deinit();

    let i: usize = 0;
    while (i < 100) : (i += 1) {
        let uf = UnresolvedFrames.init("worker-1", 1);
        * = uf.pushIp(0x400000 + (i % 10) * 16);
        * = uf.pushIp(0x401000);
        try collector.add(uf, 1);
    }
    expect(collector.totalSamples()).toBe(@as(isize, 100));
    const merged = try collector.mergeAll(alloc);
    defer alloc.free(merged);
    expect(merged.len).toBe(@as(usize, 10));
});

test("pprof: PerfMap parsing, SymbolResolver, AddressValidator, and /proc/self/maps", () => {
    const alloc = std.testing.allocator;
    const perfContent =
        "00007f001000 100 jit_compile_loop\n" ++
        "00007f002000 250 jit_hash_lookup\n" ++
        "# comment line\n" ++
        "0x7f003000 0x80 jit_parse_json\n";
    let pm = try PerfMap.parse(alloc, perfContent);
    defer pm.deinit();
    expect(pm.entryCount()).toBe(@as(usize, 3));

    const sym1 = pm.resolve(0x7f002040).?;
    expect(std.mem.eql(u8, sym1.name, "jit_hash_lookup")).toBe(true);
    expect(pm.resolve(0x7f009999) == null).toBe(true);

    let resolver = SymbolResolver.init(alloc);
    defer resolver.deinit();
    try resolver.registerSymbol(0x401000, 0x200, "main_loop", "src/main.cp", 42);
    resolver.attachPerfMap(&pm);
    expect(std.mem.eql(u8, resolver.resolveIp(0x401080).name, "main_loop")).toBe(true);
    expect(std.mem.eql(u8, resolver.resolveIp(0x7f001010).name, "jit_compile_loop")).toBe(true);

    // AddressValidator
    let av = AddressValidator.init(alloc);
    defer av.deinit();
    try av.addRange(MemoryRange.init(0x400000, 0x500000, true, true));
    expect(av.validate(0x401000)).toBe(true);
    expect(av.validate(0x100)).toBe(false);
    expect(validateAddr(0x7fff0000)).toBe(true);

    // SharedObjectMap /proc/self/maps parser
    const mapsTxt =
        "00400000-00450000 r-xp 00000000 08:01 12345 /usr/bin/app\n" ++
        "00650000-00660000 rw-p 00050000 08:01 12345 /usr/bin/app\n" ++
        "7f000000-7f020000 r-xp 00000000 08:01 67890 /lib/libcore.so\n";
    let som = try SharedObjectMap.parseProcMaps(alloc, mapsTxt, true);
    defer som.deinit();
    expect(som.count()).toBe(@as(usize, 2));
    const m = som.findMapping(0x401234).?;
    expect(std.mem.eql(u8, m.path, "/usr/bin/app")).toBe(true);
});

test("pprof: ProfilerGuard -> Report -> Google pprof Protobuf, Flamegraph SVG/Folded, and TopFunctions", () => {
    const alloc = std.testing.allocator;

    let resolver = SymbolResolver.init(alloc);
    defer resolver.deinit();
    try resolver.registerSymbol(0x401000, 0x100, "hot_leaf", "hot.cp", 10);
    try resolver.registerSymbol(0x402000, 0x100, "middle_fn", "mid.cp", 25);
    try resolver.registerSymbol(0x403000, 0x100, "root_main", "main.cp", 1);

    let guard = try ProfilerGuard.start(alloc, 100, 1000000000);
    defer guard.deinit();

    const stackA: [3]usize = [0x401020, 0x402010, 0x403008];
    const stackB: [2]usize = [0x402050, 0x403008];
    try guard.recordIps(&stackA, "main", 1, null, 7);
    try guard.recordIps(&stackB, "worker", 2, null, 3);
    guard.stop(2000000000);

    let report = try guard.report(2000000000, &resolver);
    defer report.deinit();
    expect(report.totalSamples()).toBe(@as(isize, 10));
    expect(report.uniqueStacks()).toBe(@as(usize, 2));

    // Export to Google pprof protobuf via packages/pprof-format and decode back!
    const pbBytes = try report.encodeProtobufAlloc(alloc);
    defer alloc.free(pbBytes);
    expect(pbBytes.len > 20).toBe(true);
    let decoded = try Profile.decode(alloc, pbBytes);
    defer decoded.deinit();
    expect(decoded.sample.items.len).toBe(@as(usize, 2));
    expect(decoded.function.items.len).toBe(@as(usize, 3));
    expect(decoded.duration_nanos).toBe(@as(i64, 1000000000));

    // Folded stack & SVG flamegraph
    const folded = try report.flamegraphFoldedAlloc(alloc, true);
    defer alloc.free(folded);
    expect(std.mem.indexOf(u8, folded, "main;root_main;middle_fn;hot_leaf 7") != null).toBe(true);

    const svg = try report.flamegraphSvgAlloc(alloc, FlamegraphOptions.default());
    defer alloc.free(svg);
    expect(std.mem.indexOf(u8, svg, "<svg") != null).toBe(true);
    expect(std.mem.indexOf(u8, svg, "hot_leaf") != null).toBe(true);

    // Top functions & filtering
    const top = try report.topFunctionsAlloc(alloc);
    defer alloc.free(top);
    expect(top.len).toBe(@as(usize, 3));
    expect(std.mem.eql(u8, top[0].name, "hot_leaf")).toBe(true);
    expect(top[0].selfSamples).toBe(@as(isize, 7));

    let mainOnly = try filterReportByThread(alloc, &report, "main");
    defer mainOnly.deinit();
    expect(mainOnly.totalSamples()).toBe(@as(isize, 7));

    let merged = try mergeReports(alloc, &report, &mainOnly);
    defer merged.deinit();
    expect(merged.totalSamples()).toBe(@as(isize, 17));

    const diffs = try diffReportsAlloc(alloc, &report, &merged);
    defer {
        let k: usize = 0;
        while (k < diffs.len) : (k += 1) {
            alloc.free(diffs[k].stackName);
        }
        alloc.free(diffs);
    }
    expect(diffs.len).toBe(@as(usize, 2));
});
