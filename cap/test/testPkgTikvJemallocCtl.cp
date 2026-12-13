// Unit tests for packages/tikv-jemalloc-ctl (crates.io/tikv-jemalloc-ctl@0.8.0)
const std = @import("std");
import {
    ArenaManager,
    ConfigSnapshot,
    JemallocError,
    MallctlEngine,
    OptSnapshot,
    ProfController,
    StatsDelta,
    StatsPrintOptions,
    StatsSnapshot,
    ThreadRegistry,
    formatStatsPrint,
    readBackgroundThread,
    readNarenas,
    readVersion,
    writeBackgroundThread,
} from "../../packages/tikv-jemalloc-ctl/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. MallctlEngine init + version + MIB lookup + epoch advance
    let eng = try MallctlEngine.init(allocator);
    defer eng.deinit(allocator);

    const ver = try readVersion(allocator, &eng);
    defer allocator.free(ver);
    try std.testing.expect(std.mem.startsWith(u8, ver, "5.3.0"));

    const mib_alloc = try eng.nameToMib("stats.allocated");
    const v_mib = try eng.readMib(allocator, mib_alloc);
    try std.testing.expectEqual(@as(usize, 1048576), try v_mib.asUsize());

    // Read-only key rejects writes
    try std.testing.expectError(JemallocError.PermissionDenied, eng.write(allocator, "stats.allocated", .{ .usize_val = 0 }));
    try std.testing.expectError(JemallocError.NoSuchKey, eng.read(allocator, "stats.nonexistent"));

    // 2. config.* & opt.* & background_thread
    const cfg = try ConfigSnapshot.read(allocator, &eng);
    try std.testing.expect(cfg.stats and cfg.prof);

    let opts = try OptSnapshot.read(allocator, &eng);
    defer opts.deinit(allocator);
    try std.testing.expectEqual(@as(u32, 8), opts.narenas);
    try std.testing.expectEqual(@as(usize, 32768), opts.tcacheMaxBytes());

    try std.testing.expect(!(try readBackgroundThread(allocator, &eng)));
    try writeBackgroundThread(allocator, &eng, true);
    try std.testing.expect(try readBackgroundThread(allocator, &eng));

    // 3. StatsSnapshot + epoch advance + StatsDelta + stats_print (text & JSON)
    const before = try StatsSnapshot.readFresh(allocator, &eng);
    try eng.setInternalStat("stats.allocated", 2097152);
    const after = try StatsSnapshot.readFresh(allocator, &eng);
    const delta = StatsDelta.compute(before, after);
    try std.testing.expectEqual(@as(i64, 1048576), delta.allocated_delta);
    try std.testing.expect(delta.hasMemoryGrowth());

    const json_out = try formatStatsPrint(allocator, &eng, StatsPrintOptions.jsonOnly());
    defer allocator.free(json_out);
    try std.testing.expect(std.mem.indexOf(u8, json_out, "\"allocated\":2097152") != null);

    // 4. ArenaManager + readNarenas
    try std.testing.expectEqual(@as(u32, 8), try readNarenas(allocator, &eng));
    let arenas = try ArenaManager.init(allocator, 4);
    defer arenas.deinit(allocator);
    const new_arena = try arenas.createArena(allocator);
    try std.testing.expectEqual(@as(u32, 4), new_arena);
    arenas.arenas.items[new_arena].stats.pdirty = 10;
    const purged = try arenas.purgeArena(new_arena);
    try std.testing.expectEqual(@as(usize, 40960), purged);
    try arenas.destroyArena(new_arena);
    try std.testing.expectEqual(@as(usize, 4), arenas.activeArenaCount());

    // 5. ProfController
    let prof = ProfController.init();
    defer prof.deinit(allocator);
    try prof.activate(allocator, &eng);
    try std.testing.expect(try prof.isActive(allocator, &eng));
    prof.recordSample();
    prof.recordSample();
    try prof.dump(allocator, &eng, "/tmp/jeprof.001.heap");
    try std.testing.expectEqual(@as(usize, 1), prof.dumpCount());

    // 6. ThreadRegistry
    let treg = ThreadRegistry.init();
    defer treg.deinit(allocator);
    try treg.registerThread(allocator, 101, 0);
    let t1 = treg.getMut(101).?;
    t1.recordAlloc(8192);
    t1.recordDealloc(2048);
    try std.testing.expectEqual(@as(i64, 6144), t1.netAllocated());
    try t1.setProfName(allocator, "worker-0");
    t1.flushTcache();
    try std.testing.expectEqual(@as(u64, 1), t1.tcache_flush_count);

    std.debug.print("testPkgTikvJemallocCtl: PASS\n", .{});
}
