import {
    NapiEnv,
    LogCollector,
    PrebuildTarget,
    isNapiRuntime,
    prebuildExists,
} from "../../packages/napi-build-utils/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try std.testing.expect(isNapiRuntime("napi"));
    try std.testing.expect(!isNapiRuntime("node"));

    const pkg_vers: [4]u32 = [3, 6, 8, 6];
    const env = NapiEnv{
        node_version: "v20.11.0",
        process_napi_version: 9,
        package_napi_versions: &pkg_vers,
    };

    try std.testing.expectEqual(@as(u32, 9), env.getNapiVersion().?);
    try std.testing.expect(env.packageSupportsVersion(6));
    try std.testing.expect(!env.packageSupportsVersion(4));
    try std.testing.expect(env.isSupportedVersion(8));
    try std.testing.expectEqual(@as(u32, 8), env.getBestNapiBuildVersion().?);

    let dedup = try env.getNapiBuildVersions(alloc);
    defer dedup.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 3), dedup.items.len);

    // Fallback for Node 9.3 and Node 8
    const env9 = NapiEnv{ node_version: "v9.3.0", package_napi_versions: &pkg_vers };
    try std.testing.expectEqual(@as(u32, 2), env9.getNapiVersion().?);
    const env8 = NapiEnv{ node_version: "v8.12.0", package_napi_versions: &pkg_vers };
    try std.testing.expectEqual(@as(u32, 1), env8.getNapiVersion().?);

    // Warnings & prebuild checks
    let log = LogCollector.init();
    defer log.deinit(alloc);
    try env.logUnsupportedVersion(alloc, 10, &log);
    try std.testing.expectEqual(@as(usize, 1), log.warnings.items.len);

    const prebuilds: [1]PrebuildTarget = [PrebuildTarget{ runtime: "napi", target: "6" }];
    try std.testing.expect(prebuildExists(&prebuilds, "6"));
    const targets: [2][]const u8 = ["6", "8"];
    try env.logMissingNapiVersions(alloc, &targets, &prebuilds, &log);
    try std.testing.expectEqual(@as(usize, 2), log.warnings.items.len);
}
