// cap/test/testPkgCxxbridgeCmd.cp — Comprehensive test suite for packages/cxxbridge-cmd (crates.io/cxxbridge-cmd@1.0.206)

const std = @import("std");
import {
    CXXBRIDGE_CMD_VERSION,
    EmitKind,
    parseCliArgs,
    runCxxbridgeCli,
    runDualEmit,
    isValidCfgFlagSpec,
    VirtualFs,
} from "../../packages/cxxbridge-cmd/src/index.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{msg});
        std.process.exit(1);
    }
}

const DEMO_BRIDGE: []const u8 =
    \\#[cxx::bridge(namespace = "demo::math")]
    \\mod ffi {
    \\    #[derive(PartialEq)]
    \\    struct Vec2 {
    \\        x: f64,
    \\        y: f64,
    \\    }
    \\
    \\    #[cfg(feature = "extra")]
    \\    struct ExtraMetrics {
    \\        count: u64,
    \\    }
    \\
    \\    extern "Rust" {
    \\        fn dot(a: Vec2, b: Vec2) -> f64;
    \\    }
    \\
    \\    unsafe extern "C++" {
    \\        include!("demo/math.h");
    \\        fn hypot_vec(v: Vec2) -> f64;
    \\    }
    \\}
;

fn testHelpVersionAndStandaloneHeader(alloc: std.mem.Allocator): !void {
    assertTrue(std.mem.eql(u8, CXXBRIDGE_CMD_VERSION, "1.0.206"), "cmd version 1.0.206");

    const ver_argv: [1][]const u8 = [ "--version" ];
    let r_ver = try runCxxbridgeCli(alloc, &ver_argv, null, null);
    defer r_ver.deinit(alloc);
    assertTrue(r_ver.isOk() && r_ver.emit_kind == EmitKind.ShowVersion, "version exit 0");
    assertTrue(std.mem.indexOf(u8, r_ver.stdout_text, "cxxbridge 1.0.206") != null, "version text");

    const help_argv: [1][]const u8 = [ "--help" ];
    let r_help = try runCxxbridgeCli(alloc, &help_argv, null, null);
    defer r_help.deinit(alloc);
    assertTrue(r_help.isOk() && r_help.emit_kind == EmitKind.ShowHelp, "help exit 0");
    assertTrue(std.mem.indexOf(u8, r_help.stdout_text, "--cxx-impl-annotations") != null, "help lists annotations");

    // `cxxbridge --header` with no input emits standalone `rust/cxx.h`
    const hdr_argv: [1][]const u8 = [ "--header" ];
    let r_cxx_h = try runCxxbridgeCli(alloc, &hdr_argv, null, null);
    defer r_cxx_h.deinit(alloc);
    assertTrue(r_cxx_h.isOk() && r_cxx_h.emit_kind == EmitKind.RuntimeCxxHeader, "standalone cxx.h emit");
    assertTrue(std.mem.indexOf(u8, r_cxx_h.stdout_text, "namespace rust {") != null, "cxx.h has namespace rust");
    assertTrue(std.mem.indexOf(u8, r_cxx_h.stdout_text, "class Slice final") != null, "cxx.h has Slice");
}

fn testCliCodegenCfgAndOutputs(alloc: std.mem.Allocator): !void {
    assertTrue(isValidCfgFlagSpec("feature=\"extra\""), "valid kv cfg");
    assertTrue(isValidCfgFlagSpec("unix"), "valid flag cfg");
    assertTrue(!isValidCfgFlagSpec(""), "empty cfg invalid");

    // Without --cfg feature="extra", ExtraMetrics is excluded
    let dual1 = try runDualEmit(alloc, "src/math.rs", DEMO_BRIDGE, "custom/extra.h", null);
    defer dual1.deinit(alloc);
    assertTrue(std.mem.indexOf(u8, dual1.header, "#include \"custom/extra.h\"") != null, "extra include present");
    assertTrue(std.mem.indexOf(u8, dual1.header, "struct Vec2 final") != null, "Vec2 emitted");
    assertTrue(std.mem.indexOf(u8, dual1.header, "ExtraMetrics") == null, "ExtraMetrics filtered out by cfg");
    assertTrue(std.mem.indexOf(u8, dual1.source, "cxxbridge1$demo$math$hypot_vec") != null, "cc has hypot_vec");

    // With --cfg feature="extra", ExtraMetrics is included
    let dual2 = try runDualEmit(alloc, "src/math.rs", DEMO_BRIDGE, null, "feature=\"extra\"");
    defer dual2.deinit(alloc);
    assertTrue(std.mem.indexOf(u8, dual2.header, "struct ExtraMetrics final") != null, "ExtraMetrics enabled by --cfg");

    // Output to VirtualFs file + annotations
    let vfs = VirtualFs.init();
    defer vfs.deinit(alloc);
    const out_argv: [6][]const u8 = [
        "--cxx-impl-annotations",
        "MY_API_EXPORT",
        "-o",
        "build/gen/math.rs.cc",
        "--cfg=feature=\"extra\"",
        "src/math.rs",
    ];
    let r_out = try runCxxbridgeCli(alloc, &out_argv, DEMO_BRIDGE, &vfs);
    defer r_out.deinit(alloc);
    assertTrue(r_out.isOk() && r_out.files_written == 1, "wrote 1 output file");
    const written_cc = vfs.readFile("build/gen/math.rs.cc").?;
    assertTrue(std.mem.indexOf(u8, written_cc, "MY_API_EXPORT") != null, "annotations present in cc");

    // Unknown flag yields exit_code 2
    const bad_argv: [1][]const u8 = [ "--no-such-flag" ];
    let r_bad = try runCxxbridgeCli(alloc, &bad_argv, null, null);
    defer r_bad.deinit(alloc);
    assertTrue(!r_bad.isOk() && r_bad.exit_code == 2, "unknown flag exit 2");
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testHelpVersionAndStandaloneHeader(alloc);
    try testCliCodegenCfgAndOutputs(alloc);
    std.debug.print("PASS: testPkgCxxbridgeCmd (2/2 test groups passed)\n", .{});
}
