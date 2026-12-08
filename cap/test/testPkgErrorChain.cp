// Comprehensive tests for packages/error-chain (crates.io/error-chain@0.12.4)
const std = @import("std");
import {
    Backtrace,
    setBacktraceEnabledOverride,
    isBacktraceEnabled,
    ErrorKindTag,
    ErrorKind,
    ChainError,
    ChainResult,
    bailErr,
    ensure,
    ErrorChainDef,
    ExitCode,
    runQuickMainWithBuf,
    CodegenOptions,
    ErrorChainCodegen,
    buildInnerExampleDef,
    buildOuterExampleDef,
    MockError,
} from "../../packages/error-chain/src/index.cp";

fn assertTrue(cond: bool): !void {
    if (!cond) return error.TestAssertionFailed;
}

fn assertEqStr(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT FAILED: actual='{s}' expected='{s}'\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn testChainAndDisplay(alloc: std.mem.Allocator): !void {
    setBacktraceEnabledOverride(false);
    defer setBacktraceEnabledOverride(null);
    try assertTrue(!isBacktraceEnabled());

    let err = try MockError.chainedPipeline(alloc);
    defer err.deinit(alloc);

    try assertTrue(err.chainLen() == 3);
    try assertEqStr(err.displayText(), "service startup aborted");
    try assertEqStr(err.rootCause().displayText(), "entity not found: /etc/app.conf");
    try assertTrue(err.containsMessage("configuration file"));
    try assertTrue(err.hasKindTag(ErrorKindTag.Foreign));
    try assertTrue(err.hasKindTag(ErrorKindTag.Msg));

    const formatted = try err.formatChainAlloc(alloc);
    defer alloc.free(formatted);
    try assertEqStr(
        formatted,
        "Error: service startup aborted\nCaused by: failed to load configuration file\nCaused by: entity not found: /etc/app.conf\n",
    );
}

fn testBacktraceCapture(alloc: std.mem.Allocator): !void {
    setBacktraceEnabledOverride(true);
    defer setBacktraceEnabledOverride(null);

    let err = try ChainError.fromMsg(alloc, "boom with backtrace");
    defer err.deinit(alloc);

    let custom_bt = Backtrace.empty();
    try custom_bt.pushFrame(alloc, "app::load_config", "src/config.cp", 42, 8);
    err.attachBacktrace(alloc, custom_bt);

    const formatted = try err.formatChainAlloc(alloc);
    defer alloc.free(formatted);
    try assertTrue(std.mem.indexOf(u8, formatted, "Error: boom with backtrace") != null);
    try assertTrue(std.mem.indexOf(u8, formatted, "stack backtrace:") != null);
    try assertTrue(std.mem.indexOf(u8, formatted, "app::load_config") != null);
    try assertTrue(std.mem.indexOf(u8, formatted, "src/config.cp:42:8") != null);
}

fn testResultBailEnsureAndQuickMain(alloc: std.mem.Allocator): !void {
    setBacktraceEnabledOverride(false);
    defer setBacktraceEnabledOverride(null);

    const ok_ensure = try ensure(alloc, 2 + 2 == 4, "math broken");
    try assertTrue(ok_ensure == null);

    let bad_ensure = try ensure(alloc, false, "precondition failed");
    try assertTrue(bad_ensure != null);
    defer bad_ensure.?.deinit(alloc);
    try assertEqStr(bad_ensure.?.displayText(), "precondition failed");

    let bailed = try ChainResult<i32>.bail(alloc, "early exit");
    defer bailed.deinit(alloc);
    try assertTrue(bailed.isErr());
    try assertTrue(bailed.unwrapOr(99) == 99);
    try bailed.chainMsg(alloc, "outer context");
    try assertTrue(bailed.err_val.?.chainLen() == 2);

    let berr = try bailErr(alloc, "direct bail");
    defer berr.deinit(alloc);
    try assertEqStr(berr.displayText(), "direct bail");

    let ok_res = ChainResult<ExitCode>.ok(ExitCode.fromInt(0));
    defer ok_res.deinit(alloc);
    let ok_out = try runQuickMainWithBuf(alloc, &ok_res);
    defer ok_out.deinit(alloc);
    try assertTrue(ok_out.exit_code == 0);
    try assertTrue(ok_out.stderr_output.len == 0);

    let fail_res = ChainResult<ExitCode>.err(try ChainError.fromMsg(alloc, "fatal cli error"));
    defer fail_res.deinit(alloc);
    let fail_out = try runQuickMainWithBuf(alloc, &fail_res);
    defer fail_out.deinit(alloc);
    try assertTrue(fail_out.exit_code == 1);
    try assertTrue(std.mem.indexOf(u8, fail_out.stderr_output, "Error: fatal cli error") != null);
}

fn testSchemaAndCodegen(alloc: std.mem.Allocator): !void {
    setBacktraceEnabledOverride(false);
    defer setBacktraceEnabledOverride(null);

    let inner_def = try buildInnerExampleDef(alloc);
    defer inner_def.deinit(alloc);
    let outer_def = try buildOuterExampleDef(alloc);
    defer outer_def.deinit(alloc);

    try assertTrue(outer_def.variantCount() == 6);

    let inner_err = try inner_def.makeCustom(alloc, "InnerFailure", "disk full");
    let wrapped = try outer_def.wrapLinked(alloc, "Inner", inner_err);
    defer wrapped.deinit(alloc);
    try assertTrue(wrapped.chainLen() == 2);
    try assertEqStr(wrapped.kind().variantName(), "Inner");

    let tc_err = try outer_def.makeCustom(alloc, "InvalidToolchainName", "bad-tc");
    defer tc_err.deinit(alloc);
    try assertEqStr(tc_err.displayText(), "invalid toolchain name: 'bad-tc'");

    const gen = ErrorChainCodegen.init(CodegenOptions.default());
    const emitted = try gen.emitModule(alloc, &outer_def);
    defer alloc.free(emitted);
    try assertTrue(std.mem.indexOf(u8, emitted, "pub struct Error(pub ErrorKind, pub error_chain::State);") != null);
    try assertTrue(std.mem.indexOf(u8, emitted, "InvalidToolchainName,") != null);
    try assertTrue(std.mem.indexOf(u8, emitted, "impl From<::std::io::Error> for Error") != null);
    try assertTrue(std.mem.indexOf(u8, emitted, "pub trait ResultExt<T>") != null);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testChainAndDisplay(alloc);
    try testBacktraceCapture(alloc);
    try testResultBailEnsureAndQuickMain(alloc);
    try testSchemaAndCodegen(alloc);
    std.debug.print("PASS testPkgErrorChain\n", .{});
}
