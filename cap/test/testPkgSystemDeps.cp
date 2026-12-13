// cap/test/testPkgSystemDeps.cp — Comprehensive test suite for packages/system-deps (crates.io/system-deps@10.0.0)

const std = @import("std");
import {
    TargetInfo,
    parseCfgExpr,
    MetaData,
    validateVersionKey,
    compareVersions,
    versionSatisfies,
    Source,
    InternalLib,
    CargoMetadataAssertion,
    ScenarioHarness,
    BinaryCheckSummary,
    TargetMatrixCase,
    runTargetMatrix,
    ProbeDiagnosticReport,
    isCanonicalSystemDepsEnv,
} from "../../packages/system-deps/src/index.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{msg});
        std.process.exit(1);
    }
}

fn buildDummyZlib(alloc: std.mem.Allocator, lib_name: []const u8, version: []const u8): anyerror!InternalLib {
    * = version;
    let il = try InternalLib.new(alloc, lib_name, "1.3.1");
    errdefer il.deinit(alloc);
    try il.addLib(alloc, "z", true);
    try il.addIncludePath(alloc, "/internal/zlib/include");
    try il.addLinkPath(alloc, "/internal/zlib/lib");
    return il;
}

fn buildTooOldLib(alloc: std.mem.Allocator, lib_name: []const u8, version: []const u8): anyerror!InternalLib {
    * = version;
    let il = try InternalLib.new(alloc, lib_name, "0.9.0");
    errdefer il.deinit(alloc);
    try il.addLib(alloc, "oldlib", false);
    return il;
}

fn testMetadataParsing(alloc: std.mem.Allocator): !void {
    const toml =
        \\[package]
        \\name = "demo-sys"
        \\version = "0.1.0"
        \\
        \\[package.metadata.system-deps]
        \\zlib = "1.2"
        \\gstreamer = { name = "gstreamer-1.0", version = "1.18", fallback-names = ["gstreamer-1.0-alt", "gst1"] }
        \\
        \\[package.metadata.system-deps.gstreamer.v1_20]
        \\version = "1.20"
        \\
        \\[package.metadata.system-deps.optional_lib]
        \\version = "2.0"
        \\optional = true
        \\feature = "extra"
        \\
    ;

    let md = try MetaData.fromStr(alloc, toml);
    defer md.deinit(alloc);

    assertTrue(md.len() == 3, "metadata dep count == 3");
    const z = md.getByKey("zlib").?;
    assertTrue(std.mem.eql(u8, z.libName(), "zlib"), "zlib libName");
    assertTrue(std.mem.eql(u8, z.version.?, "1.2"), "zlib version");

    const gst = md.getByKey("gstreamer").?;
    assertTrue(std.mem.eql(u8, gst.libName(), "gstreamer-1.0"), "gst libName");
    assertTrue(gst.fallback_names.items.len == 2, "gst fallback names len");
    assertTrue(gst.version_overrides.items.len == 1, "gst version overrides len");
    assertTrue(std.mem.eql(u8, gst.version_overrides.items[0].version, "1.20"), "gst v1_20 version");

    assertTrue(validateVersionKey("v1_20"), "v1_20 valid");
    assertTrue(validateVersionKey("v2"), "v2 valid");
    assertTrue(!validateVersionKey("version"), "version not override key");
    assertTrue(compareVersions("1.20.1", "1.18.9") > 0, "version compare");
    assertTrue(versionSatisfies("1.20.3", ">= 1.20, < 2.0"), "version satisfies range");
    assertTrue(!versionSatisfies("2.0.0", ">= 1.20, < 2.0"), "version rejects upper bound");
}

fn testCfgEvaluation(alloc: std.mem.Allocator): !void {
    const linux = TargetInfo.fromTriple("x86_64-unknown-linux-gnu");
    const win = TargetInfo.fromTriple("x86_64-pc-windows-msvc");
    const mac = TargetInfo.fromTriple("aarch64-apple-darwin");

    let e1 = try parseCfgExpr(alloc, "cfg(all(unix, not(target_os = \"macos\")))");
    defer e1.deinit(alloc);
    assertTrue(try e1.eval(linux), "linux matches unix & not macos");
    assertTrue(!(try e1.eval(mac)), "mac does not match not macos");
    assertTrue(!(try e1.eval(win)), "win does not match unix");

    let e2 = try parseCfgExpr(alloc, "cfg(any(target_os = \"windows\", target_arch = \"aarch64\"))");
    defer e2.deinit(alloc);
    assertTrue(!(try e2.eval(linux)), "linux x86_64 false");
    assertTrue(try e2.eval(mac), "mac aarch64 true");
    assertTrue(try e2.eval(win), "win true");
}

fn testPkgConfigAndFallbacks(alloc: std.mem.Allocator): !void {
    const toml =
        \\[package]
        \\name = "media-sys"
        \\
        \\[package.metadata.system-deps]
        \\media = { name = "libmedia-2.0", version = "2.0", fallback-names = ["libmedia-compat"] }
        \\
        \\[package.metadata.system-deps.media.v2_2]
        \\version = "2.2"
        \\
        \\[package.metadata.system-deps."cfg(target_os = \"windows\")"]
        \\winonly = "1.0"
        \\
    ;

    let h = try ScenarioHarness.init(alloc, "x86_64-unknown-linux-gnu");
    defer h.deinit();
    try h.withCargoToml(toml);
    try h.withStaticPc("libmedia-compat", "2.3.0", "-lmedia2", "-lm", "-DMEDIA_API=2");
    try h.cfg.enableFeature(alloc, "v2_2");

    let res = try h.runProbe();
    defer res.deinit(alloc);

    const summary = BinaryCheckSummary.fromProbeResult(res);
    assertTrue(summary.probed_ok == 1, "probed_ok == 1");
    assertTrue(summary.skipped_cfg == 1, "skipped_cfg == 1");
    assertTrue(summary.from_pkg_config == 1, "from_pkg_config == 1");

    const lib = res.deps.getByName("media").?;
    assertTrue(lib.source == Source.PkgConfig, "source PkgConfig");
    assertTrue(std.mem.eql(u8, lib.version, "2.3.0"), "version 2.3.0");
    assertTrue(lib.hasLib("media2"), "hasLib media2");

    const assert_meta = CargoMetadataAssertion.init(res.deps.cargo_metadata);
    assertTrue(assert_meta.hasLinkLib("media2"), "cargo link-lib media2");
    assertTrue(assert_meta.hasCfg("system_deps_have_media"), "cargo cfg");
    assertTrue(assert_meta.hasCheckCfg("system_deps_have_media"), "cargo check-cfg");
    assertTrue(assert_meta.hasRerunEnv("SYSTEM_DEPS_MEDIA_NO_PKG_CONFIG"), "cargo rerun env");

    let diag = try ProbeDiagnosticReport.fromDependencies(alloc, res.deps);
    defer diag.deinit(alloc);
    const report_str = try diag.formatSummaryAlloc(alloc);
    defer alloc.free(report_str);
    assertTrue(std.mem.indexOf(u8, report_str, "libmedia-compat") != null, "diag report contains libmedia-compat");
    assertTrue(isCanonicalSystemDepsEnv("SYSTEM_DEPS_MEDIA_NO_PKG_CONFIG"), "canonical env");
}

fn testEnvOverride(alloc: std.mem.Allocator): !void {
    const toml =
        \\[package]
        \\name = "crypto-sys"
        \\
        \\[package.metadata.system-deps]
        \\openssl = "3.0"
        \\
    ;

    let h = try ScenarioHarness.init(alloc, "x86_64-unknown-linux-gnu");
    defer h.deinit();
    try h.withCargoToml(toml);
    try h.cfg.setEnv(alloc, "SYSTEM_DEPS_OPENSSL_NO_PKG_CONFIG", "1");
    try h.cfg.setEnv(alloc, "SYSTEM_DEPS_OPENSSL_LINK", "static");
    try h.cfg.setEnv(alloc, "SYSTEM_DEPS_OPENSSL_LIB", "ssl crypto");
    try h.cfg.setEnv(alloc, "SYSTEM_DEPS_OPENSSL_SEARCH_NATIVE", "/opt/ssl/lib");
    try h.cfg.setEnv(alloc, "SYSTEM_DEPS_OPENSSL_INCLUDE", "/opt/ssl/include");

    let res = try h.runProbe();
    defer res.deinit(alloc);

    const lib = res.deps.getByName("openssl").?;
    assertTrue(lib.source == Source.EnvVariables, "source EnvVariables");
    assertTrue(lib.statik, "static link");
    assertTrue(lib.hasLib("ssl"), "has ssl");
    assertTrue(lib.hasLib("crypto"), "has crypto");
    assertTrue(lib.hasIncludePath("/opt/ssl/include"), "include path");

    const assert_meta = CargoMetadataAssertion.init(res.deps.cargo_metadata);
    assertTrue(assert_meta.hasStaticLinkLib("ssl"), "static ssl");
    assertTrue(assert_meta.hasStaticLinkLib("crypto"), "static crypto");
    assertTrue(assert_meta.hasSearchNative("/opt/ssl/lib"), "search native");
    assertTrue(assert_meta.hasInclude("/opt/ssl/include"), "cargo include");
}

fn testBuildInternalAndMatrix(alloc: std.mem.Allocator): !void {
    const toml =
        \\[package]
        \\name = "zlib-sys"
        \\
        \\[package.metadata.system-deps]
        \\zlib = { version = "1.2.11", build-internal = "auto" }
        \\
    ;

    let h = try ScenarioHarness.init(alloc, "x86_64-unknown-linux-gnu");
    defer h.deinit();
    try h.withCargoToml(toml);
    try h.cfg.addBuildInternal(alloc, "zlib", buildDummyZlib);

    let res = try h.runProbe();
    defer res.deinit(alloc);

    const lib = res.deps.getByName("zlib").?;
    assertTrue(lib.source == Source.Internal, "source Internal");
    assertTrue(std.mem.eql(u8, lib.version, "1.3.1"), "internal version 1.3.1");
    assertTrue(lib.hasLib("z"), "internal lib z");

    let h2 = try ScenarioHarness.init(alloc, "x86_64-unknown-linux-gnu");
    defer h2.deinit();
    try h2.withCargoToml(toml);
    try h2.cfg.addBuildInternal(alloc, "zlib", buildTooOldLib);

    let failed_wrong_ver = false;
    let r2 = h2.runProbe() catch (e) {
        if (std.mem.eql(u8, @errorName(e), "BuildInternalWrongVersion")) {
            failed_wrong_ver = true;
        }
        assertTrue(failed_wrong_ver, "wrong version error");
        return;
    };
    r2.deinit(alloc);
    assertTrue(false, "expected BuildInternalWrongVersion");
}

fn testCrossTargetMatrix(alloc: std.mem.Allocator): !void {
    const toml =
        \\[package]
        \\name = "matrix-sys"
        \\
        \\[package.metadata.system-deps]
        \\common = "1.0"
        \\
        \\[package.metadata.system-deps."cfg(unix)"]
        \\unixlib = "1.0"
        \\
        \\[package.metadata.system-deps."cfg(windows)"]
        \\winlib = "1.0"
        \\
    ;
    const names: [3][]const u8 = [ "common", "unixlib", "winlib" ];
    const vers: [3][]const u8 = [ "1.2", "1.5", "1.1" ];
    const cases: [2]TargetMatrixCase = [
        TargetMatrixCase{ .triple = "x86_64-unknown-linux-gnu", .expect_count = 2, .expect_skipped_cfg = 1 },
        TargetMatrixCase{ .triple = "x86_64-pc-windows-msvc", .expect_count = 2, .expect_skipped_cfg = 1 },
    ];
    const report = try runTargetMatrix(alloc, toml, &names, &vers, &cases);
    assertTrue(report.allPassed(), "cross-target matrix allPassed");
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testMetadataParsing(alloc);
    try testCfgEvaluation(alloc);
    try testPkgConfigAndFallbacks(alloc);
    try testEnvOverride(alloc);
    try testBuildInternalAndMatrix(alloc);
    try testCrossTargetMatrix(alloc);
    std.debug.print("PASS: testPkgSystemDeps (6/6 test groups passed)\n", .{});
}
