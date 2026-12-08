// Comprehensive unit tests for packages/metro (metro@0.88.1)
import {
    MetroError,
    KeyValue,
    BundleType,
    BundleOptions,
    SerializerOptions,
    MetroTransformOptions,
    MetroResolverOptions,
    GraphTraversalOptions,
    RequireContextMode,
    RequireContextParams,
    ReportEventType,
    ReportableEvent,
    MetroHttpRequest,
    InputStackFrame,
    RunBuildOptions,
    RunServerOptions,
    CountingSet,
    BatchProcessor,
    BatchProcessorOptions,
    BatchItem,
    DebounceAsyncQueue,
    countLines,
    getGraphId,
    getPreludeCode,
    PreludeOptions,
    splitBundleOptions,
    parseKeyValueParamArray,
    cleanPosixPath,
    relativePosixPath,
    percentEncode,
    percentDecode,
    formatBundlingError,
    formatBundlingErrorJson,
    parseBundleOptionsFromBundleRequestUrl,
    RootUrlMap,
    getContextModuleTemplate,
    ContextModuleEntry,
    ImageFormat,
    imageSize,
    JsonReporter,
    TerminalReporter,
    RAM_BUNDLE_MAGIC_NUMBER,
    RamBundleParser,
    parsePlatformFilePath,
    parseAssetPath,
    AssetVariant,
    getAssetData,
    pickBestAssetScale,
    generateImportNames,
    collectDependencies,
    CollectDependenciesOptions,
    wrapJsModule,
    WrapModuleOptions,
    visitDependencyUses,
    PackageCache,
    DependencyGraph,
    ResolutionKind,
    MetroTransformer,
    mergeDeltas,
    Graph,
    DeltaCalculator,
    baseJSBundle,
    plainJSBundle,
    sourceMapString,
    getAllFiles,
    getRamBundleInfo,
    Bundler,
    DeltaBundler,
    IncrementalBundler,
    MultipartResponse,
    symbolicateStack,
    PACKAGER_STATUS_RUNNING,
    MetroServer,
    HmrServer,
    createBundleMeta,
    encodeIndexedRamBundle,
    buildRamAssetsOutput,
    MetroCliCommand,
    parseMetroCliArgs,
    runMetro,
    runBuild,
    InlineRequiresConfig,
    calcTransformerOptions,
    computeWebSocketAcceptKey,
    encodeWebSocketFrame,
    decodeWebSocketFrame,
    WsOpcode,
    WorkerFarm,
    WorkerTransformJob,
    buildRamSourcemapWithMetadata,
    computeResponseETag,
    DevClientActionLog,
    dispatchMetroHttpRequest,
    diagnoseResolutionFailure,
    MetroActionLogger,
    PerfSpan,
    MetroBundleCache,
    toJscSafeUrl,
    toNormalUrl,
    extractSourceMappingUrl,
    analyzeBundleMetrics,
} from "../../packages/metro/src/index.cp";
import { JsTransformerConfig } from "../../packages/metro-transform-worker/src/index.cp";
import { ModuleIdFactory } from "../../packages/metro-config/src/index.cp";
const std = @import("std");

fn main()! {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const allocator = arena.allocator();

    // 1. CountingSet, BatchProcessor, DebounceAsyncQueue
    let cs = CountingSet.init();
    defer cs.deinit(allocator);
    try cs.add(allocator, "a.js");
    try cs.add(allocator, "a.js");
    try cs.add(allocator, "b.js");
    try std.testing.expectEqual(@as(usize, 2), cs.countOf("a.js"));
    try std.testing.expectEqual(@as(usize, 2), cs.size());
    try std.testing.expect(cs.delete("a.js"));
    try std.testing.expectEqual(@as(usize, 1), cs.countOf("a.js"));
    try std.testing.expect(cs.delete("a.js"));
    try std.testing.expect(!cs.has("a.js"));

    let bp = BatchProcessor.init(BatchProcessorOptions{ maximum_items: 2 });
    defer bp.deinit(allocator);
    try bp.enqueue(allocator, BatchItem{ key: "1", payload: "p1" });
    try bp.enqueue(allocator, BatchItem{ key: "2", payload: "p2" });
    try bp.enqueue(allocator, BatchItem{ key: "3", payload: "p3" });
    let b1 = try bp.drainNextBatch(allocator);
    defer b1.deinit(allocator);
    try std.testing.expectEqual(@as(usize, 2), b1.items.len);
    try std.testing.expectEqual(@as(usize, 1), bp.pendingCount());

    let dq = DebounceAsyncQueue.init(50);
    dq.schedule();
    dq.schedule();
    try std.testing.expect(dq.flush());
    try std.testing.expect(!dq.flush());
    try std.testing.expectEqual(@as(usize, 1), dq.executed_runs);

    // 2. Prelude, GraphId, URL parsing, RootUrlMap, ContextModule
    const prelude = try getPreludeCode(allocator, PreludeOptions{ is_dev: true, global_prefix: "MY_" });
    try std.testing.expect(std.mem.indexOf(u8, prelude, "__DEV__=true") != null);
    try std.testing.expect(std.mem.indexOf(u8, prelude, "__METRO_GLOBAL_PREFIX__=\"MY_\"") != null);

    const platforms: [3][]const u8 = .{ "ios", "android", "web" };
    const parsed_opts = try parseBundleOptionsFromBundleRequestUrl(
        allocator,
        "/src/App.ios.bundle?dev=false&minify=true&transform.experimental=1&resolver.env=prod",
        &platforms,
    );
    try std.testing.expectEqual(BundleType.Bundle, parsed_opts.bundle_type);
    try std.testing.expectEqualStrings("src/App.ios", parsed_opts.entry_file);
    try std.testing.expectEqualStrings("ios", parsed_opts.platform.?);
    try std.testing.expect(!parsed_opts.dev);
    try std.testing.expect(parsed_opts.minify);
    try std.testing.expectEqual(@as(usize, 1), parsed_opts.custom_transform_options.len);
    try std.testing.expectEqualStrings("experimental", parsed_opts.custom_transform_options[0].key);
    try std.testing.expectEqual(@as(usize, 1), parsed_opts.custom_resolver_options.len);
    try std.testing.expectEqualStrings("env", parsed_opts.custom_resolver_options[0].key);

    let root_map = RootUrlMap.init("/workspace/app", "/workspace/app");
    defer root_map.deinit(allocator);
    try root_map.addDynamicRoot(allocator, "/workspace/shared");
    const url_p = try root_map.urlPathnameOfFilePath(allocator, "/workspace/app/src/index.js");
    try std.testing.expectEqualStrings("/src/index.js", url_p);
    const dyn_url = try root_map.urlPathnameOfFilePath(allocator, "/workspace/shared/util.js");
    try std.testing.expect(std.mem.startsWith(u8, dyn_url, "/__metro_root__/0/util.js"));
    const restored = try root_map.filePathOfUrlDecodedPathname(allocator, dyn_url);
    try std.testing.expectEqualStrings("/workspace/shared/util.js", restored.?);

    const ctx_entries: [1]ContextModuleEntry = .{
        ContextModuleEntry{ key: "./a.js", target_path: "/app/a.js" },
    };
    const ctx_code = try getContextModuleTemplate(allocator, RequireContextMode.Sync, "/app", &ctx_entries);
    try std.testing.expect(std.mem.indexOf(u8, ctx_code, "metroContext.keys") != null);

    // 3. Binary imageSize (PNG, GIF, SVG) + Assets
    const fake_png: []const u8 = "\x89PNG\r\n\x1a\n\x00\x00\x00\x0dIHDR\x00\x00\x00\x40\x00\x00\x00\x20";
    const png_dims = try imageSize(fake_png);
    try std.testing.expectEqual(ImageFormat.Png, png_dims.format);
    try std.testing.expectEqual(@as(u32, 64), png_dims.width);
    try std.testing.expectEqual(@as(u32, 32), png_dims.height);

    const fake_gif: []const u8 = "GIF89a\x64\x00\x32\x00";
    const gif_dims = try imageSize(fake_gif);
    try std.testing.expectEqual(ImageFormat.Gif, gif_dims.format);
    try std.testing.expectEqual(@as(u32, 100), gif_dims.width);
    try std.testing.expectEqual(@as(u32, 50), gif_dims.height);

    const svg_dims = try imageSize("<svg width=\"120px\" height=\"80px\"></svg>");
    try std.testing.expectEqual(ImageFormat.Svg, svg_dims.format);
    try std.testing.expectEqual(@as(u32, 120), svg_dims.width);
    try std.testing.expectEqual(@as(u32, 80), svg_dims.height);

    const asset_parsed = try parseAssetPath(allocator, "/app/img/logo@2x.ios.png", &platforms);
    try std.testing.expectEqualStrings("logo", asset_parsed.name);
    try std.testing.expectEqualStrings("ios", asset_parsed.platform.?);
    try std.testing.expectEqual(@as(f64, 2.0), asset_parsed.resolution);

    const variants: [2]AssetVariant = .{
        AssetVariant{ file_path: "/app/img/logo.png", resolution: 1.0, platform: null, content: fake_png },
        AssetVariant{ file_path: "/app/img/logo@2x.png", resolution: 2.0, platform: null, content: fake_png },
    };
    let asset_data = try getAssetData(allocator, "/app/img/logo.png", "/app", "/assets", &platforms, "ios", &variants);
    defer asset_data.deinit(allocator);
    try std.testing.expectEqual(@as(u32, 64), asset_data.width.?);
    try std.testing.expectEqual(@as(u32, 32), asset_data.height.?);
    try std.testing.expectEqual(@as(usize, 2), asset_data.scales.items.len);
    try std.testing.expectEqual(@as(usize, 32), asset_data.hash.len);

    // 4. ModuleGraph/worker: collectDependencies, generateImportNames, wrapJsModule, visitDependencyUses
    const imp_names = try generateImportNames(allocator, "const $$_IMPORT_DEFAULT = 1;");
    try std.testing.expectEqualStrings("$$_IMPORT_DEFAULT_1", imp_names.import_default);

    const sample_js = "const util = require('./util');\nconst lazy = import('./lazy');\nconsole.log(util.add(1, 2));";
    let collected = try collectDependencies(allocator, sample_js, CollectDependenciesOptions{});
    defer collected.deinit(allocator);
    try std.testing.expect(collected.dependencies.items.len >= 2);
    try std.testing.expect(std.mem.indexOf(u8, collected.code, "_dependencyMap[0]") != null);

    let usages = try visitDependencyUses(allocator, sample_js);
    defer usages.deinit(allocator);
    try std.testing.expectEqual(@as(usize, 1), usages.items.len);
    try std.testing.expectEqualStrings("util", usages.items[0].local_binding);
    try std.testing.expectEqualStrings("add", usages.items[0].property_accesses.items[0]);

    // 5. End-to-end Bundler + IncrementalBundler + MetroServer + HMR + RAM Bundle + SourceMap
    const srv = try runMetro(allocator, "/app", JsTransformerConfig{}, RunServerOptions{ port: 8081 });
    defer {
        srv.incremental_bundler.deinit(allocator);
        srv.deinit(allocator);
    }

    let dg = srv.incremental_bundler.bundler.getDependencyGraph();
    try dg.addFile(allocator, "/app/index.js", "const math = require('./math');\nmodule.exports = math.double(21);");
    try dg.addFile(allocator, "/app/math.js", "exports.double = function(x) { return x * 2; };");
    try dg.addFile(allocator, "/app/math.ios.js", "exports.double = function(x) { return x * 2 + 1; };");

    // HTTP /status
    let status_res = try srv.processRequest(allocator, MetroHttpRequest{ method: "GET", url: "/status" });
    defer status_res.deinit(allocator);
    try std.testing.expectEqual(@as(u16, 200), status_res.status_code);
    try std.testing.expectEqualStrings(PACKAGER_STATUS_RUNNING, status_res.body.items);

    // HTTP /index.bundle?platform=ios&dev=true
    let bundle_res = try srv.processRequest(allocator, MetroHttpRequest{
        method: "GET",
        url: "/index.bundle?platform=ios&dev=true",
    });
    defer bundle_res.deinit(allocator);
    try std.testing.expectEqual(@as(u16, 200), bundle_res.status_code);
    try std.testing.expect(std.mem.indexOf(u8, bundle_res.body.items, "__d(") != null);
    try std.testing.expect(std.mem.indexOf(u8, bundle_res.body.items, "math.ios.js") != null);
    try std.testing.expect(std.mem.indexOf(u8, bundle_res.body.items, "sourceMappingURL=/index.map") != null);

    const metrics = analyzeBundleMetrics(bundle_res.body.items);
    try std.testing.expect(metrics.module_count >= 2);
    try std.testing.expect(metrics.has_external_source_map);

    // HTTP /index.map?platform=ios&dev=true
    let map_res = try srv.processRequest(allocator, MetroHttpRequest{
        method: "GET",
        url: "/index.map?platform=ios&dev=true",
    });
    defer map_res.deinit(allocator);
    try std.testing.expectEqual(@as(u16, 200), map_res.status_code);
    try std.testing.expect(std.mem.indexOf(u8, map_res.body.items, "\"version\":3") != null);

    // Programmatic runBuild
    let build_out = try runBuild(allocator, srv, RunBuildOptions{
        entry: "index",
        platform: "android",
        dev: false,
        minify: true,
        source_map: true,
    });
    defer build_out.deinit(allocator);
    try std.testing.expect(build_out.code.len > 0);
    try std.testing.expect(build_out.map != null);

    // RAM Bundle encode -> RamBundleParser round-trip
    let ram_info = try srv.getRamBundleInfo(allocator, BundleOptions{
        entry_file: "index",
        platform: "ios",
        dev: true,
    }, &.{}, &.{});
    defer ram_info.deinit(allocator);
    const ram_bytes = try encodeIndexedRamBundle(allocator, ram_info);
    const ram_parser = try RamBundleParser.init(ram_bytes);
    try std.testing.expect(ram_parser.getStartupCode().len > 0);
    try std.testing.expect(ram_parser.num_modules >= 1);

    let ram_sm = try buildRamSourcemapWithMetadata(allocator, ram_info, true);
    defer ram_sm.deinit(allocator);
    try std.testing.expect(std.mem.indexOf(u8, ram_sm.json, "x_facebook_offsets") != null);

    // HMR Server incremental update
    let hmr = HmrServer.init("/app", srv.incremental_bundler, &srv.id_factory);
    defer hmr.deinit(allocator);
    const cid = try hmr.onClientConnect(allocator);
    * = try hmr.registerEntryPoint(allocator, cid, "/index.bundle?platform=ios&dev=true");
    try dg.addFile(allocator, "/app/math.ios.js", "exports.double = function(x) { return x * 3; };");
    const notified = try hmr.onFileChange(allocator, "/app/math.ios.js");
    try std.testing.expectEqual(@as(usize, 1), notified);
    const outbox = try hmr.getClientOutbox(cid);
    try std.testing.expect(outbox.len >= 4); // bundle-registered + update-start + update + update-done

    // 6. Reporters, CLI parser, WebSocket codec, Cache, JSC URL, Diagnostics
    let jrep = JsonReporter.init();
    defer jrep.deinit(allocator);
    try jrep.update(allocator, ReportableEvent{ event_type: ReportEventType.InitializeStarted, port: 8081 });
    try std.testing.expectEqual(@as(usize, 1), jrep.count());
    try std.testing.expect(std.mem.indexOf(u8, jrep.records.items[0], "initialize_started") != null);

    const cli_argv: [6][]const u8 = .{ "build", "index.js", "--platform", "android", "--out", "dist/main.jsbundle" };
    const parsed_cli = try parseMetroCliArgs(&cli_argv);
    try std.testing.expectEqual(MetroCliCommand.Build, parsed_cli.command);
    try std.testing.expectEqualStrings("index.js", parsed_cli.build_opts.entry);
    try std.testing.expectEqualStrings("android", parsed_cli.build_opts.platform);
    try std.testing.expectEqualStrings("dist/main.jsbundle", parsed_cli.build_opts.out.?);

    // RFC 6455 known test vector for Sec-WebSocket-Accept
    const ws_accept = try computeWebSocketAcceptKey(allocator, "dGhlIHNhbXBsZSBub25jZQ==");
    try std.testing.expectEqualStrings("s3pPLMBiTxaQ9kYGzzhZRbK+xOo=", ws_accept);
    const ws_frame_bytes = try encodeWebSocketFrame(allocator, WsOpcode.Text, "hello metro");
    let decoded_ws = try decodeWebSocketFrame(allocator, ws_frame_bytes);
    defer decoded_ws.deinit(allocator);
    try std.testing.expectEqualStrings("hello metro", decoded_ws.payload);

    // BundleCache & JSC URL & Diagnostics
    let bcache = MetroBundleCache.init(16);
    defer bcache.deinit(allocator);
    const ckey = try bcache.computeKey(allocator, "bundle", "index.ios");
    try bcache.set(allocator, ckey, "cached-js");
    try std.testing.expectEqualStrings("cached-js", bcache.get(ckey).?);

    const jsc_u = try toJscSafeUrl(allocator, "http://localhost:8081/index.bundle?dev=true");
    try std.testing.expect(std.mem.indexOf(u8, jsc_u, "//&") != null);
    const norm_u = try toNormalUrl(allocator, jsc_u);
    try std.testing.expectEqualStrings("http://localhost:8081/index.bundle?dev=true", norm_u);

    let diag = try diagnoseResolutionFailure(allocator, dg.*, "/app/index.js", "./missing", "ios");
    defer diag.deinit(allocator);
    const diag_msg = try diag.formatMessage(allocator);
    try std.testing.expect(std.mem.indexOf(u8, diag_msg, "Unable to resolve module ./missing") != null);

    // Extended HTTP dispatcher (ETag 304 + /reload + /json/version)
    let dev_log = DevClientActionLog.init();
    defer dev_log.deinit(allocator);
    let ver_res = try dispatchMetroHttpRequest(allocator, srv, MetroHttpRequest{ method: "GET", url: "/json/version" }, &dev_log);
    defer ver_res.deinit(allocator);
    try std.testing.expectEqual(@as(u16, 200), ver_res.status_code);
    let rel_res = try dispatchMetroHttpRequest(allocator, srv, MetroHttpRequest{ method: "GET", url: "/reload" }, &dev_log);
    defer rel_res.deinit(allocator);
    try std.testing.expectEqual(@as(usize, 1), dev_log.reload_count);

    std.debug.print("testPkgMetro PASS\n", .{});
}
