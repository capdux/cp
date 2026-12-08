import {
    VERSION,
    FileMetaData,
    ChangeEventType,
    RawFileChange,
    isExcludedFromWorker,
    RootPathUtils,
    TreeFS,
    MatchFilesOptions,
    getLinkStats,
    hierarchicalLookup,
    getPlatformExtension,
    getMockName,
    extractDependencies,
    FileSystemChangeAggregator,
    WatchmanQueryPlanInput,
    planWatchmanQuery,
    WatchmanCapabilityRequirement,
    checkWatchmanCapabilities,
    WatchmanFileRecord,
    WatchmanSubscription,
    RecrawlWarning,
    ChangeStream,
    DependencyGraphIndex,
    ExtensionIndex,
    BasenameIndex,
    Sha1Index,
    computeDetailedHasteConflicts,
    collectFileMapDiagnostics,
    verifyCacheIntegrity,
    resolveModule,
    ResolveModuleOptions,
    resolveAssetVariants,
    FileMapOptions,
    FileMap,
} from "../../packages/metro-file-map/src/index.cp";
const std = @import("std");

fn writeTextFile(path: []const u8, content: []const u8)! {
    const io = std.Io.Threaded.global_single_threaded.io();
    const file = try std.Io.Dir.createFile(.cwd(), io, path, .{ .truncate = true });
    defer file.close(io);
    try file.writeStreamingAll(io, content);
}

fn main()! {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const allocator = arena.allocator();

    try std.testing.expectEqualStrings("0.88.1", VERSION);
    try std.testing.expect(isExcludedFromWorker("assets/icon.png"));
    try std.testing.expect(!isExcludedFromWorker("src/app.js"));

    // 1. RootPathUtils
    let rpu = try RootPathUtils.init(allocator, "/workspace/app");
    defer rpu.deinit(allocator);
    const norm = try rpu.absoluteToNormal(allocator, "/workspace/app/src/index.js");
    try std.testing.expectEqualStrings("src/index.js", norm);
    const abs = try rpu.normalToAbsolute(allocator, "src/index.js");
    try std.testing.expectEqualStrings("/workspace/app/src/index.js", abs);
    const outside = try rpu.absoluteToNormal(allocator, "/workspace/shared/util.js");
    try std.testing.expectEqualStrings("../shared/util.js", outside);
    try std.testing.expect(!rpu.isUnderRoot(outside));

    // 2. Platform extension & Mock name & Dependency extraction
    const plats: [2][]const u8 = ["ios", "android"];
    const pext = getPlatformExtension("src/Button.ios.js", plats[0..]);
    try std.testing.expect(pext != null);
    try std.testing.expectEqualStrings("ios", pext.?);

    const mock_name = try getMockName(allocator, "src/__mocks__/@scope/net.ts");
    try std.testing.expect(mock_name != null);
    try std.testing.expectEqualStrings("@scope/net", mock_name.?);

    const deps = try extractDependencies(allocator, "const a = require('./a');\nimport b from './b';\nconst c = import('./c');");
    try std.testing.expectEqual(@as(usize, 3), deps.len);
    try std.testing.expectEqualStrings("./a", deps[0]);
    try std.testing.expectEqualStrings("./b", deps[1]);
    try std.testing.expectEqualStrings("./c", deps[2]);

    // 3. FileSystemChangeAggregator (add+delete -> noop, delete+add -> change)
    let agg = FileSystemChangeAggregator.init(allocator);
    defer agg.deinit();
    try agg.addEvent(RawFileChange{ event: ChangeEventType.Add, relative_path: "tmp.js" });
    try agg.addEvent(RawFileChange{ event: ChangeEventType.Delete, relative_path: "tmp.js" });
    try agg.addEvent(RawFileChange{ event: ChangeEventType.Delete, relative_path: "recreated.js" });
    try agg.addEvent(RawFileChange{ event: ChangeEventType.Add, relative_path: "recreated.js" });
    const coalesced = try agg.flush(allocator);
    try std.testing.expectEqual(@as(usize, 1), coalesced.len);
    try std.testing.expectEqual(ChangeEventType.Change, coalesced[0].event);

    // 4. Watchman query planning, capabilities, subscription defer_states, RecrawlWarning
    const req_caps: [2][]const u8 = ["cmd-clock", "glob_generator"];
    const srv_caps: [3][]const u8 = ["cmd-clock", "glob_generator", "field-content.sha1hex"];
    const cap_rep = try checkWatchmanCapabilities(allocator, "2024.01.01", srv_caps[0..], WatchmanCapabilityRequirement{
        required: req_caps[0..],
    });
    try std.testing.expect(cap_rep.all_required_supported);
    try std.testing.expect(cap_rep.supports_sha1_field);

    const exts: [2][]const u8 = ["js", "json"];
    const plan = try planWatchmanQuery(allocator, WatchmanQueryPlanInput{
        since: "c:123:45",
        extensions: exts[0..],
        include_sha1: true,
    });
    try std.testing.expect(plan.uses_since_clock);
    try std.testing.expect(std.mem.indexOf(u8, plan.query_json, "content.sha1hex") != null);

    const rw = RecrawlWarning.findByRoot("Recrawled this watch 4 times, most recently because: cookie");
    try std.testing.expect(rw != null);
    try std.testing.expectEqual(@as(usize, 4), rw.?.count);

    let sub = try WatchmanSubscription.init(allocator, "metro-sub", "/repo", "c:1:1", true, &.{});
    defer sub.deinit();
    try sub.onStateEnter("hg.update");
    const recs: [1]WatchmanFileRecord = [WatchmanFileRecord{ name: "src/a.js", exists: true, mtime_ms: 100, size: 50 }];
    * = try sub.onSubscriptionPayload("c:1:2", false, null, recs[0..]);
    const deferred_flush = try sub.flushIfReady(allocator);
    try std.testing.expectEqual(@as(usize, 0), deferred_flush.len);
    sub.onStateLeave("hg.update");
    const ready_flush = try sub.flushIfReady(allocator);
    try std.testing.expectEqual(@as(usize, 1), ready_flush.len);

    // 5. Real disk workspace build + cache hit + TreeFS + Haste + Mock + Deps + Resolver + Diagnostics
    const tmp_root = "/tmp/cp_test_metro_file_map_ws";
    const tmp_cache = "/tmp/cp_test_metro_file_map_cache";
    const io = std.Io.Threaded.global_single_threaded.io();
    std.Io.Dir.deleteTree(.cwd(), io, tmp_root) catch {};
    std.Io.Dir.deleteTree(.cwd(), io, tmp_cache) catch {};
    try std.Io.Dir.createDirPath(.cwd(), io, "/tmp/cp_test_metro_file_map_ws/src/__mocks__");
    try std.Io.Dir.createDirPath(.cwd(), io, "/tmp/cp_test_metro_file_map_ws/assets");
    try std.Io.Dir.createDirPath(.cwd(), io, tmp_cache);
    defer {
        std.Io.Dir.deleteTree(.cwd(), io, tmp_root) catch {};
        std.Io.Dir.deleteTree(.cwd(), io, tmp_cache) catch {};
    }

    try writeTextFile("/tmp/cp_test_metro_file_map_ws/package.json", "{\"name\":\"my-app\",\"version\":\"1.0.0\"}");
    try writeTextFile("/tmp/cp_test_metro_file_map_ws/src/Button.js", "/** @providesModule Button */\nconst util = require('./util');\nmodule.exports = util;");
    try writeTextFile("/tmp/cp_test_metro_file_map_ws/src/Button.ios.js", "/** @providesModule Button */\nmodule.exports = 'ios';");
    try writeTextFile("/tmp/cp_test_metro_file_map_ws/src/util.js", "module.exports = 42;");
    try writeTextFile("/tmp/cp_test_metro_file_map_ws/src/__mocks__/fs.js", "module.exports = {};");
    try writeTextFile("/tmp/cp_test_metro_file_map_ws/assets/logo.png", "png1");
    try writeTextFile("/tmp/cp_test_metro_file_map_ws/assets/logo@2x.png", "png2");

    const build_exts: [3][]const u8 = ["js", "json", "png"];
    let fm = try FileMap.create(allocator, FileMapOptions{
        root_dir: tmp_root,
        extensions: build_exts[0..],
        platforms: plats[0..],
        compute_sha1: true,
        compute_dependencies: true,
        enable_haste_packages: true,
        cache_directory: tmp_cache,
        watch: true,
    });
    defer fm.deinit();

    const stats1 = try fm.build();
    try std.testing.expect(!stats1.cache_hit);
    try std.testing.expectEqual(@as(usize, 7), stats1.tree_stats.file_count);
    try std.testing.expect(stats1.haste_modules >= 2); // my-app + Button
    try std.testing.expectEqual(@as(usize, 1), stats1.mock_modules);

    // Haste platform resolution
    const btn_ios = try fm.haste_plugin.getModule("Button", "ios", true, null);
    try std.testing.expect(btn_ios != null);
    try std.testing.expectEqualStrings("src/Button.ios.js", btn_ios.?);
    const btn_web = try fm.haste_plugin.getModule("Button", "web", false, null);
    try std.testing.expect(btn_web != null);
    try std.testing.expectEqualStrings("src/Button.js", btn_web.?);

    // Mock resolution
    const fs_mock = fm.mock_plugin.getMockModule("fs");
    try std.testing.expect(fs_mock != null);
    try std.testing.expectEqualStrings("src/__mocks__/fs.js", fs_mock.?);

    // Resolver bridge (Haste + relative + asset variants)
    const res_haste = try resolveModule(allocator, &fm.tree_fs, &fm.haste_plugin, "src/util.js", "Button", ResolveModuleOptions{ platform: "ios" });
    try std.testing.expect(res_haste.found && res_haste.via_haste);
    try std.testing.expectEqualStrings("src/Button.ios.js", res_haste.normal_path.?);

    const res_rel = try resolveModule(allocator, &fm.tree_fs, &fm.haste_plugin, "src/Button.js", "./util", ResolveModuleOptions{});
    try std.testing.expect(res_rel.found && !res_rel.via_haste);
    try std.testing.expectEqualStrings("src/util.js", res_rel.normal_path.?);

    const assets = try resolveAssetVariants(allocator, &fm.tree_fs, "assets/logo.png", "ios");
    try std.testing.expectEqual(@as(usize, 2), assets.variants.len);

    // Hierarchical lookup from src/__mocks__ up to package.json
    const cands: [1][]const u8 = ["package.json"];
    const hl = try hierarchicalLookup(allocator, &fm.tree_fs, "src/__mocks__", "", cands[0..]);
    try std.testing.expect(hl.found);
    try std.testing.expectEqual(@as(usize, 2), hl.levels_climbed);

    // Secondary indices & Diagnostics & Cache integrity
    let ext_idx = ExtensionIndex.init(allocator);
    defer ext_idx.deinit();
    try ext_idx.rebuildFromTreeFS(&fm.tree_fs);
    const js_files = try ext_idx.getFiles(allocator, "js");
    try std.testing.expectEqual(@as(usize, 4), js_files.len);

    let sha_idx = Sha1Index.init(allocator);
    defer sha_idx.deinit();
    try sha_idx.rebuildFromTreeFS(&fm.tree_fs);
    try std.testing.expect(sha_idx.uniqueHashCount() >= 6);

    const integ = try verifyCacheIntegrity(allocator, &fm.tree_fs);
    try std.testing.expect(integ.isClean());

    const val_rep = try computeDetailedHasteConflicts(allocator, &fm.haste_plugin, true, true);
    try std.testing.expect(val_rep.isValid());

    const diag = collectFileMapDiagnostics(&fm.tree_fs, &fm.haste_plugin, &fm.mock_plugin, &fm.dep_plugin);
    try std.testing.expectEqual(@as(usize, 7), diag.total_files);

    // DependencyGraphIndex
    const dgi = DependencyGraphIndex.init(&fm.dep_plugin);
    const chg_arr: [1][]const u8 = ["./util"];
    const affected = try dgi.computeAffectedFiles(allocator, chg_arr[0..]);
    try std.testing.expectEqual(@as(usize, 2), affected.len);

    // ChangeStream
    let cs = ChangeStream.init(allocator, 8);
    defer cs.deinit();
    const pub_evts: [1]RawFileChange = [RawFileChange{ event: ChangeEventType.Add, relative_path: "src/new.js" }];
    const seq = try cs.publish(pub_evts[0..], 1000);
    try std.testing.expectEqual(@as(u64, 1), seq);

    // Second FileMap build hits disk cache!
    let fm2 = try FileMap.create(allocator, FileMapOptions{
        root_dir: tmp_root,
        extensions: build_exts[0..],
        platforms: plats[0..],
        compute_sha1: true,
        compute_dependencies: true,
        enable_haste_packages: true,
        cache_directory: tmp_cache,
    });
    defer fm2.deinit();
    const stats2 = try fm2.build();
    try std.testing.expect(stats2.cache_hit);
    try std.testing.expectEqual(@as(usize, 7), stats2.tree_stats.file_count);

    fm.end();
    std.debug.print("testPkgMetroFileMap PASS\n", .{});
}
