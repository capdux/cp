// Comprehensive tests for packages/built (crates.io/built@0.9.0)
const std = @import("std");
import {
    CIPlatform,
    EnvPair,
    detectCiFromPairs,
    NameVersion,
    parseVersions,
    escapeDefaultAlloc,
    fmtOptionStr,
    Timestamp,
    strptime,
    EnvironmentMap,
    Dependencies,
    getRepoHead,
    BuiltOptions,
    writeBuiltToBuffer,
} from "../../packages/built/src/index.cp";

fn assertTrue(cond: bool): !void {
    if (!cond) return error.TestAssertionFailed;
}

fn assertEqStr(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT FAILED: actual='{s}' expected='{s}'\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn testCiDetection(): !void {
    const gh: [1]EnvPair = [ EnvPair { key: "GITHUB_ACTIONS", val: "true" } ];
    try assertTrue(detectCiFromPairs(&gh).? == CIPlatform.GitHubActions);
    try assertEqStr(detectCiFromPairs(&gh).?.displayName(), "GitHub Actions");

    const gl: [1]EnvPair = [ EnvPair { key: "GITLAB_CI", val: "1" } ];
    try assertTrue(detectCiFromPairs(&gl).? == CIPlatform.GitLab);

    const tc: [2]EnvPair = [ EnvPair { key: "TASK_ID", val: "a" }, EnvPair { key: "RUN_ID", val: "b" } ];
    try assertTrue(detectCiFromPairs(&tc).? == CIPlatform.TaskCluster);

    const cs: [1]EnvPair = [ EnvPair { key: "CI_NAME", val: "codeship" } ];
    try assertTrue(detectCiFromPairs(&cs).? == CIPlatform.Codeship);

    const gen: [1]EnvPair = [ EnvPair { key: "CI", val: "1" } ];
    try assertTrue(detectCiFromPairs(&gen).? == CIPlatform.Generic);

    const none: [1]EnvPair = [ EnvPair { key: "FOO", val: "bar" } ];
    try assertTrue(detectCiFromPairs(&none) == null);
}

fn testTimeAndSemver(alloc: std.mem.Allocator): !void {
    const ts = try strptime("Tue, 14 Feb 2017 05:21:41 GMT");
    const dt = ts.toUtcDateTime();
    try assertTrue(dt.year == 2017);
    try assertTrue(dt.month == 2);
    try assertTrue(dt.day == 14);
    try assertTrue(dt.hour == 5);
    try assertTrue(dt.minute == 21);
    try assertTrue(dt.second == 41);

    const rfc = try ts.toRfc2822Alloc(alloc);
    defer alloc.free(rfc);
    try assertEqStr(rfc, "Tue, 14 Feb 2017 05:21:41 +0000");

    const entries: [2]NameVersion = [
        NameVersion { name: "built", version: "0.9.0" },
        NameVersion { name: "semver", version: "1.0.23" },
    ];
    const parsed = try parseVersions(alloc, &entries);
    defer alloc.free(parsed);
    try assertTrue(parsed.len == 2);
    try assertEqStr(parsed[0].name, "built");
    try assertTrue(parsed[0].version.major == 0 && parsed[0].version.minor == 9);
}

fn testFullBuiltGeneration(alloc: std.mem.Allocator): !void {
    const pairs: [14]EnvPair = [
        EnvPair { key: "CARGO_PKG_NAME", val: "my-crate" },
        EnvPair { key: "CARGO_PKG_VERSION", val: "1.2.3" },
        EnvPair { key: "CARGO_PKG_VERSION_MAJOR", val: "1" },
        EnvPair { key: "CARGO_PKG_VERSION_MINOR", val: "2" },
        EnvPair { key: "CARGO_PKG_VERSION_PATCH", val: "3" },
        EnvPair { key: "CARGO_FEATURE_JSON", val: "1" },
        EnvPair { key: "CARGO_FEATURE_ASYNC", val: "1" },
        EnvPair { key: "TARGET", val: "x86_64-unknown-linux-gnu" },
        EnvPair { key: "PROFILE", val: "release" },
        EnvPair { key: "DEBUG", val: "false" },
        EnvPair { key: "GITHUB_ACTIONS", val: "true" },
        EnvPair { key: "SOURCE_DATE_EPOCH", val: "1700000000" },
        EnvPair { key: "BUILT_OVERRIDE_my_crate_OPT_LEVEL", val: "3" },
        EnvPair { key: "BUILT_OVERRIDE_my_crate_TYPO_VAR", val: "unused" },
    ];
    let envmap = try EnvironmentMap.fromPairs(alloc, &pairs);
    defer envmap.deinit(alloc);

    const sample_lock =
        \\version = 3
        \\
        \\[[package]]
        \\name = "my-crate"
        \\version = "1.2.3"
        \\dependencies = [
        \\ "serde 1.0.200",
        \\]
        \\
        \\[[package]]
        \\name = "serde"
        \\version = "1.0.200"
    ;

    let opts = BuiltOptions.default();
    opts.manifest_dir = "/data/dev/cp";
    opts.lockfile_content = sample_lock;

    const generated = try writeBuiltToBuffer(alloc, &envmap, opts);
    defer alloc.free(generated);

    try assertTrue(std.mem.indexOf(u8, generated, "pub static CI_PLATFORM: Option<&str> = Some(\"GitHub Actions\");") != null);
    try assertTrue(std.mem.indexOf(u8, generated, "pub static PKG_VERSION: &str = \"1.2.3\";") != null);
    try assertTrue(std.mem.indexOf(u8, generated, "pub static OPT_LEVEL: &str = \"3\";") != null);
    try assertTrue(std.mem.indexOf(u8, generated, "pub static FEATURES: [&str; 2] = [\"ASYNC\", \"JSON\"];") != null);
    try assertTrue(std.mem.indexOf(u8, generated, "pub static DIRECT_DEPENDENCIES: [(&str, &str); 1] = [(\"serde\", \"1.0.200\")];") != null);
    try assertTrue(std.mem.indexOf(u8, generated, "pub static OVERRIDE_VARIABLES_USED: [&str; 1] = [\"OPT_LEVEL\"];") != null);
    try assertTrue(std.mem.indexOf(u8, generated, "pub static BUILT_TIME_UTC: &str = \"Tue, 14 Nov 2023 22:13:20 +0000\";") != null);

    const unused = try envmap.unusedOverrideVars(alloc);
    defer alloc.free(unused);
    try assertTrue(unused.len == 1);
    try assertEqStr(unused[0], "BUILT_OVERRIDE_my_crate_TYPO_VAR");

    // Verify real git HEAD resolution on /data/dev/cp
    let git_info = try getRepoHead(alloc, "/data/dev/cp");
    defer git_info.deinit(alloc);
    try assertTrue(git_info.commit_hash != null);

    const esc = try escapeDefaultAlloc(alloc, "a\"b\nc");
    defer alloc.free(esc);
    try assertEqStr(esc, "a\\\"b\\nc");

    const opt_s = try fmtOptionStr(alloc, null);
    defer alloc.free(opt_s);
    try assertEqStr(opt_s, "None");
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testCiDetection();
    try testTimeAndSemver(alloc);
    try testFullBuiltGeneration(alloc);
    std.debug.print("PASS testPkgBuilt\n", .{});
}
