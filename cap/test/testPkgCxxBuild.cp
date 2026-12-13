// cap/test/testPkgCxxBuild.cp — Comprehensive test suite for packages/cxx-build (crates.io/cxx-build@1.0.206)

const std = @import("std");
import {
    CXX_BRIDGE_VERSION,
    Atom,
    Namespace,
    parseBridgeSource,
    TypesIndex,
    typecheckBridge,
    CodegenOpt,
    generateFromSource,
    AbiManifest,
    expandRustBridgeAlloc,
    auditBridgeAbi,
    BridgeMetrics,
    VirtualFs,
    BuildCfg,
    DependencyHeaders,
    BridgeSourceInput,
    buildBridges,
    bridge,
    OutLayout,
    planHeaderExports,
    materializeBuildPlanToVfs,
    StaticLibArchivePlan,
    CcBuilder,
    CxxBridgeFlagSet,
    BuildSummary,
    checkIncrementalRebuild,
    verifyBuildPlanIntegrity,
    emitFullCxxHeaderAlloc,
    FullHeaderOptions,
    emitFullCxxRuntimeCcAlloc,
    RuntimeCcOptions,
    formatBridgeAstAlloc,
    evalDiscriminantExpr,
    inferMinimalEnumRepr,
    CxxBuildError,
    CxxBuildErrorKind,
    isSupportedCxxStd,
    defaultCppStdlibForTriple,
} from "../../packages/cxx-build/src/index.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{msg});
        std.process.exit(1);
    }
}

const SAMPLE_BRIDGE: []const u8 =
    \\#[cxx::bridge(namespace = "org::blobstore")]
    \\mod ffi {
    \\    /// Metadata describing a stored blob object.
    \\    #[derive(Debug, Clone, PartialEq, PartialOrd, Hash)]
    \\    struct BlobMetadata {
    \\        size: usize,
    \\        tags: Vec<String>,
    \\    }
    \\
    \\    #[repr(u8)]
    \\    enum StoreStatus {
    \\        Ok = 0,
    \\        NotFound = 1,
    \\        IoError = 2,
    \\    }
    \\
    \\    extern "Rust" {
    \\        type MultiBuf;
    \\        fn next_chunk(buf: &mut MultiBuf) -> &[u8];
    \\    }
    \\
    \\    unsafe extern "C++" {
    \\        include!("blobstore/include/blobstore.h");
    \\
    \\        type BlobstoreClient;
    \\
    \\        fn new_blobstore_client() -> UniquePtr<BlobstoreClient>;
    \\        fn put(self: &BlobstoreClient, parts: &mut MultiBuf) -> u64;
    \\        fn tag(self: &BlobstoreClient, blobid: u64, tag: &str);
    \\        fn metadata(self: &BlobstoreClient, blobid: u64) -> BlobMetadata;
    \\    }
    \\}
;

fn testParseTypecheckAndCodegen(alloc: std.mem.Allocator): !void {
    assertTrue(std.mem.eql(u8, CXX_BRIDGE_VERSION, "1.0.206"), "cxx-build version 1.0.206");

    let parsed = try parseBridgeSource(alloc, SAMPLE_BRIDGE);
    defer parsed.deinit(alloc);

    assertTrue(std.mem.eql(u8, parsed.module_name, "ffi"), "module name ffi");
    assertTrue(parsed.namespace.len() == 2, "namespace org::blobstore");

    let types = try TypesIndex.collect(alloc, parsed);
    defer types.deinit(alloc);

    let diag = try typecheckBridge(alloc, parsed, types);
    defer diag.deinit(alloc);
    assertTrue(!diag.hasErrors(), "zero typecheck errors");

    const metrics = BridgeMetrics.compute(parsed);
    assertTrue(metrics.struct_count == 1, "struct_count == 1");
    assertTrue(metrics.enum_count == 1, "enum_count == 1");
    assertTrue(metrics.cxx_fn_count == 4, "cxx_fn_count == 4");
    assertTrue(metrics.rust_fn_count == 1, "rust_fn_count == 1");

    let opt = CodegenOpt.default();
    defer opt.deinit(alloc);
    opt.doxygen = true;

    let gen = try generateFromSource(alloc, SAMPLE_BRIDGE, opt);
    defer gen.deinit(alloc);

    assertTrue(std.mem.indexOf(u8, gen.header, "#pragma once") != null, "header has pragma once");
    assertTrue(std.mem.indexOf(u8, gen.header, "namespace org {") != null, "header has namespace org");
    assertTrue(std.mem.indexOf(u8, gen.header, "struct BlobMetadata final {") != null, "header has BlobMetadata");
    assertTrue(std.mem.indexOf(u8, gen.header, "operator==(") != null, "header has derived operator==");
    assertTrue(std.mem.indexOf(u8, gen.header, "enum class StoreStatus : ::std::uint8_t {") != null, "header has StoreStatus");
    assertTrue(std.mem.indexOf(u8, gen.implementation, "cxxbridge1$org$blobstore$new_blobstore_client") != null, "cc has mangled symbol");
    assertTrue(std.mem.indexOf(u8, gen.implementation, "cxxbridge1$unique_ptr$BlobstoreClient$drop") != null, "cc has unique_ptr drop glue");

    // Rust expansion & ABI manifest & audit
    let manifest = try AbiManifest.collect(alloc, parsed, types);
    defer manifest.deinit(alloc);
    assertTrue(manifest.len() >= 5, "manifest has >= 5 symbols");

    const rust_exp = try expandRustBridgeAlloc(alloc, parsed, types);
    defer alloc.free(rust_exp);
    assertTrue(std.mem.indexOf(u8, rust_exp, "#[repr(C)]") != null, "rust expansion has repr(C)");

    let audit = try auditBridgeAbi(alloc, parsed, types);
    defer audit.deinit(alloc);
    assertTrue(audit.errorCount() == 0, "abi audit zero errors");

    const pretty = try formatBridgeAstAlloc(alloc, parsed);
    defer alloc.free(pretty);
    assertTrue(std.mem.indexOf(u8, pretty, "#[cxx::bridge(namespace = \"org::blobstore\")]") != null, "AST pretty print");
}

fn testBuildPlanVfsAndCcDriver(alloc: std.mem.Allocator): !void {
    let cfg = try BuildCfg.init(alloc);
    defer cfg.deinit(alloc);
    try cfg.setIncludePrefix(alloc, "blobstore");
    try cfg.setCxxStd(alloc, "c++17");
    try cfg.addExportedHeaderPrefix(alloc, "blobstore");
    try cfg.addExportedHeaderDir(alloc, "include", "blobstore/include");

    let deps = DependencyHeaders.init();
    defer deps.deinit(alloc);
    * = try deps.addFromEnvPair(alloc, "DEP_FOO_CXXBRIDGE_DIR", "/target/foo/include");
    assertTrue(deps.len() == 1, "dep header parsed");

    const inputs: [1]BridgeSourceInput = [
        BridgeSourceInput{ .rel_path = "src/main.rs", .rust_source = SAMPLE_BRIDGE },
    ];

    let plan = try buildBridges(
        alloc,
        "/tmp/target/out",
        "blobstore",
        "x86_64-unknown-linux-gnu",
        cfg,
        deps,
        &inputs,
    );
    defer plan.deinit(alloc);

    assertTrue(plan.artifacts.items.len == 3, "3 artifacts: cxx.h + bridge.h + bridge.cc");
    assertTrue(plan.findArtifact("rust/cxx.h") != null, "contains rust/cxx.h");
    assertTrue(plan.findArtifact("src/main.rs.h") != null, "contains main.rs.h");
    assertTrue(plan.findArtifact("src/main.rs.cc") != null, "contains main.rs.cc");

    let layout = try OutLayout.fromOutDir(alloc, "/tmp/target/out", "blobstore");
    defer layout.deinit(alloc);
    let exp_plan = try planHeaderExports(alloc, layout, cfg, deps);
    defer exp_plan.deinit(alloc);

    let vfs = VirtualFs.init();
    defer vfs.deinit(alloc);
    const stats1 = try materializeBuildPlanToVfs(alloc, plan, exp_plan, "/tmp/target/out", &vfs);
    assertTrue(stats1.files_written == 5, "first materialize writes 5 files");
    assertTrue(verifyBuildPlanIntegrity(plan, stats1), "plan integrity ok");

    // Second materialize must be 100% idempotent (0 rewritten files)
    const stats2 = try materializeBuildPlanToVfs(alloc, plan, exp_plan, "/tmp/target/out", &vfs);
    assertTrue(stats2.files_written == 0 && stats2.files_unchanged == 5, "second materialize idempotent");

    let summary = try BuildSummary.fromBuildPlan(alloc, plan);
    defer summary.deinit(alloc);
    const inc_same = try checkIncrementalRebuild(summary.fingerprint, plan, alloc);
    assertTrue(!inc_same.needs_rebuild, "same fingerprint needs no rebuild");

    let archive = try StaticLibArchivePlan.fromBuildPlan(alloc, "blobstore_cxx", plan);
    defer archive.deinit(alloc);
    assertTrue(archive.objectCount() == 1, "archive has 1 object");

    // CcBuilder & CXXBRIDGE_FLAGS
    let cc = try CcBuilder.init(alloc, "x86_64-unknown-linux-gnu", "clang++");
    defer cc.deinit(alloc);
    try cc.file(alloc, "src/blobstore.cc");
    try cc.include(alloc, "/tmp/target/out/cxxbridge/include");
    try cc.define(alloc, "BLOBSTORE_V1", "1");
    let args = try cc.buildArgsAlloc(alloc, "blobstore");
    defer {
        for (a of args.items) alloc.free(a);
        args.deinit(alloc);
    }
    assertTrue(args.items.len >= 5, "cc args populated");

    let flags = try CxxBridgeFlagSet.parseEnv(alloc, "-Wno-unused-parameter -fexceptions");
    defer flags.deinit(alloc);
    assertTrue(flags.len() == 2 && flags.contains("-fexceptions"), "CXXBRIDGE_FLAGS parsed");

    // Runtime header & cc emitters + helpers
    const full_h = try emitFullCxxHeaderAlloc(alloc, FullHeaderOptions.default());
    defer alloc.free(full_h);
    assertTrue(std.mem.indexOf(u8, full_h, "class String final") != null, "full cxx.h has String");

    const full_cc = try emitFullCxxRuntimeCcAlloc(alloc, RuntimeCcOptions.default());
    defer alloc.free(full_cc);
    assertTrue(std.mem.indexOf(u8, full_cc, "cxxbridge1$string$from_utf8") != null, "full cxx.cc has string$from_utf8");

    assertTrue((try evalDiscriminantExpr("1 << 4")) == 16, "evalDiscriminantExpr shift");
    assertTrue(inferMinimalEnumRepr(-10, 100) == Atom.I8, "inferMinimalEnumRepr i8");
    assertTrue(isSupportedCxxStd("c++20"), "c++20 supported");
    assertTrue(std.mem.eql(u8, defaultCppStdlibForTriple("aarch64-apple-darwin").?, "c++"), "apple uses libc++");

    let err_obj = try CxxBuildError.create(alloc, CxxBuildErrorKind.ParseFailure, "src/lib.rs", "unexpected token");
    defer err_obj.deinit(alloc);
    const err_s = try err_obj.formatAlloc(alloc);
    defer alloc.free(err_s);
    assertTrue(std.mem.indexOf(u8, err_s, "CXXBUILD_PARSE") != null, "error formatted");
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testParseTypecheckAndCodegen(alloc);
    try testBuildPlanVfsAndCcDriver(alloc);
    std.debug.print("PASS: testPkgCxxBuild (2/2 test groups passed)\n", .{});
}
