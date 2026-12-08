import {
    ConfigError,
    TlsConfig,
    MetroConfig,
    MetroConfigOverrides,
    ServerOverrides,
    TransformerOverrides,
    ResolverOverrides,
    ArgvInput,
    ASSET_EXTS,
    SOURCE_EXTS,
    DEFAULT_METRO_MINIFIER_PATH,
    defaultCreateModuleIdFactory,
    getMaxWorkers,
    exclusionList,
    isExcludedPath,
    getRunModuleStatement,
    isThirdPartyModule,
    noopPerfLoggerFactory,
    getDefaultConfig,
    validConfig,
    hasAssetExt,
    hasSourceExt,
    concatUnique,
    mergeConfig,
    validateConfig,
    loadConfigFile,
    loadConfig,
} from "../../packages/metro-config/src/index.cp";
const std = @import("std");
import { mkdir, writeFileSync, remove } from "cap:fs";

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Default values and extension tables
    const def = getDefaultConfig("/app/proj");
    try std.testing.expectEqual(@as(u16, 8081), def.server.port);
    try std.testing.expectEqualStrings("/app/proj", def.project_root);
    try std.testing.expectEqualStrings(DEFAULT_METRO_MINIFIER_PATH, def.transformer.minifier_path);
    try std.testing.expectEqual(@as(usize, 28), ASSET_EXTS.len);
    try std.testing.expectEqual(@as(usize, 5), SOURCE_EXTS.len);
    try std.testing.expect(hasAssetExt("png"));
    try std.testing.expect(!hasAssetExt("rs"));
    try std.testing.expect(hasSourceExt("tsx"));

    // 2. ModuleIdFactory deterministic sequential IDs
    let id_factory = defaultCreateModuleIdFactory(allocator);
    defer id_factory.deinit();
    try std.testing.expectEqual(@as(u32, 0), try id_factory.getId("src/index.js"));
    try std.testing.expectEqual(@as(u32, 1), try id_factory.getId("src/util.js"));
    try std.testing.expectEqual(@as(u32, 0), try id_factory.getId("src/index.js"));
    try std.testing.expectEqual(@as(usize, 2), id_factory.count());

    // 3. getMaxWorkers exact Metro curve
    try std.testing.expectEqual(@as(u32, 1), getMaxWorkers(null, 1));
    try std.testing.expectEqual(@as(u32, 6), getMaxWorkers(null, 8));
    try std.testing.expectEqual(@as(u32, 3), getMaxWorkers(3, 8));
    try std.testing.expectEqual(@as(u32, 8), getMaxWorkers(32, 8));

    // 4. exclusionList, isThirdPartyModule, getRunModuleStatement, noopPerfLogger
    const extras: [1][]const u8 = .{"/build/output"};
    const pat = try exclusionList(allocator, &extras);
    defer allocator.free(pat);
    try std.testing.expect(std.mem.indexOf(u8, pat, "__tests__") != null);
    try std.testing.expect(isExcludedPath("/proj/src/__tests__/foo.js", &extras));
    try std.testing.expect(isExcludedPath("/proj/build/output/a.js", &extras));
    try std.testing.expect(!isExcludedPath("/proj/src/app.js", &extras));
    try std.testing.expect(isThirdPartyModule("/proj/node_modules/react/index.js"));
    try std.testing.expect(!isThirdPartyModule("/proj/src/app.js"));

    const stmt = try getRunModuleStatement(allocator, 42, "global.");
    defer allocator.free(stmt);
    try std.testing.expectEqualStrings("global.__r(42);", stmt);

    let logger = noopPerfLoggerFactory();
    logger.start("bundle");
    try std.testing.expectEqual(@as(usize, 1), logger.active_spans);
    logger.end("bundle");
    try std.testing.expectEqual(@as(usize, 0), logger.active_spans);

    // 5. mergeConfig (middleware dedup + priority order + TLS merge)
    const mw1: [1][]const u8 = .{"cors"};
    const mw2: [2][]const u8 = .{ "cors", "compress" };
    const pmw1: [1][]const u8 = .{"auth"};
    const pmw2: [1][]const u8 = .{"health"};
    const ovs: [2]MetroConfigOverrides = .{
        MetroConfigOverrides{
            server: ServerOverrides{
                port: 9000,
                unstable_middleware: &mw1,
                unstable_priority_middleware: &pmw1,
                tls: TlsConfig{ enabled: true, cert: "cert.pem" },
            },
            transformer: TransformerOverrides{ hermes_parser: true },
        },
        MetroConfigOverrides{
            server: ServerOverrides{
                unstable_middleware: &mw2,
                unstable_priority_middleware: &pmw2,
                tls: TlsConfig{ enabled: true, key: "key.pem" },
            },
            resolver: ResolverOverrides{ use_watchman: false },
        },
    };
    const merged = try mergeConfig(allocator, def, &ovs);
    try std.testing.expectEqual(@as(u16, 9000), merged.server.port);
    try std.testing.expectEqual(@as(usize, 2), merged.server.unstable_middleware.len);
    try std.testing.expectEqualStrings("health", merged.server.unstable_priority_middleware[0]);
    try std.testing.expectEqualStrings("auth", merged.server.unstable_priority_middleware[1]);
    try std.testing.expect(merged.server.tls.enabled);
    try std.testing.expectEqualStrings("cert.pem", merged.server.tls.cert.?);
    try std.testing.expectEqualStrings("key.pem", merged.server.tls.key.?);
    try std.testing.expect(merged.transformer.hermes_parser);
    try std.testing.expect(!merged.resolver.use_watchman);

    // 6. loadConfig from disk JSON + CLI overrides + watchFolders prepend + YAML rejection
    const tmp_dir = "/tmp/cp_test_metro_config_dir";
    mkdir(tmp_dir);
    const cfg_path = "/tmp/cp_test_metro_config_dir/metro.config.json";
    writeFileSync(cfg_path, "{\"cacheVersion\":\"2.5\",\"maxWorkers\":4,\"server\":{\"port\":8090},\"transformer\":{\"globalPrefix\":\"app_\"}}");
    defer remove(cfg_path);

    const loaded = try loadConfig(allocator, ArgvInput{
        cwd: tmp_dir,
        reset_cache: true,
    }, MetroConfigOverrides{});
    try std.testing.expectEqualStrings("2.5", loaded.cache_version);
    try std.testing.expectEqual(@as(u32, 4), loaded.max_workers);
    try std.testing.expectEqual(@as(u16, 8090), loaded.server.port);
    try std.testing.expectEqualStrings("app_", loaded.transformer.global_prefix);
    try std.testing.expect(loaded.reset_cache);
    try std.testing.expect(loaded.watch_folders.len >= 1);
    try std.testing.expectEqualStrings(tmp_dir, loaded.watch_folders[0]);

    try std.testing.expectError(ConfigError.YamlNotSupported, loadConfigFile(allocator, "/tmp/metro.config.yaml"));
    try std.testing.expectError(ConfigError.UnsupportedExtension, loadConfigFile(allocator, "/tmp/metro.config.toml"));

    const vc = validConfig();
    const vres = validateConfig(vc);
    try std.testing.expect(vres.valid);
    const cu = try concatUnique(allocator, &mw1, &mw2);
    try std.testing.expectEqual(@as(usize, 2), cu.len);
}
