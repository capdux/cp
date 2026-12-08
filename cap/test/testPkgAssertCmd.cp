// Comprehensive tests for packages/assert-cmd (crates.io/assert_cmd@2.2.2)
const std = @import("std");
import {
    ColorChoice,
    Palette,
    stripFormatting,
    ExitStatus,
    Output,
    OutputError,
    OutputCauseKind,
    checkOutputOk,
    formatDebugBytes,
    formatUtf8Lossy,
    Command,
    CargoErrorKind,
    cargoBin,
    cargoBinChecked,
    joinPath2,
    parentDir,
    fileName,
    findManifestDir,
    CodePredicate,
    EqCodePredicate,
    InCodePredicate,
    OutputPredicate,
    BytesContentOutputPredicate,
    StrContentOutputPredicate,
    AssertReason,
    Assert,
    assertOutput,
    assertCommand,
    globMatch,
    BinFixtureConfig,
    commandWithArgs,
} from "../../packages/assert-cmd/src/index.cp";

fn assertTrue(cond: bool): !void {
    if (!cond) {
        return error.TestAssertionFailed;
    }
}

fn assertEqStr(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT FAILED: actual='{s}' expected='{s}'\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn mockSuccessRunner(alloc: std.mem.Allocator, cmd: *const Command): !Output {
    let buf = std.ArrayListUnmanaged(u8).empty;
    errdefer buf.deinit(alloc);
    try buf.appendSlice(alloc, "prog=");
    try buf.appendSlice(alloc, cmd.getProgram());
    if (arg0 := cmd.getArg(0)) {
        try buf.appendSlice(alloc, " arg0=");
        try buf.appendSlice(alloc, arg0);
    }
    if (inp := cmd.getStdinBytes()) {
        try buf.appendSlice(alloc, " stdin=");
        try buf.appendSlice(alloc, inp);
    }
    const out_s = try buf.toOwnedSlice(alloc);
    errdefer alloc.free(out_s);
    const err_s = try alloc.dupe(u8, "");
    return Output.fromOwnedBuffers(ExitStatus.fromCode(0), out_s, err_s);
}

fn mockFailureRunner(alloc: std.mem.Allocator, cmd: *const Command): !Output {
    * = cmd;
    return try Output.initOwned(alloc, ExitStatus.fromCode(42), "partial out\n", "fatal: bad input\n");
}

fn customEvenCode(code: i32): bool {
    return @mod(code, 2) == 0;
}

fn testColorAndOutput(alloc: std.mem.Allocator): !void {
    const pal_on = Palette.colored();
    try assertTrue(pal_on.isEnabled());
    let styled = std.ArrayListUnmanaged(u8).empty;
    defer styled.deinit(alloc);
    try pal_on.writeError(alloc, &styled, "ERR");
    try assertTrue(std.mem.indexOf(u8, styled.items, "\x1b[") != null);
    const stripped = try stripFormatting(alloc, styled.items);
    defer alloc.free(stripped);
    try assertEqStr(stripped, "ERR");

    const pal_off = Palette.fromChoice(ColorChoice.never);
    try assertTrue(!pal_off.isEnabled());

    const st0 = ExitStatus.fromCode(0);
    try assertTrue(st0.success());
    try assertTrue(st0.code().? == 0);
    try assertTrue(!st0.isInterrupted());

    const st_sig = ExitStatus.fromSignal(9);
    try assertTrue(!st_sig.success());
    try assertTrue(st_sig.code() == null);
    try assertTrue(st_sig.signal().? == 9);
    try assertTrue(st_sig.isInterrupted());

    const dbg = try formatDebugBytes(alloc, "hi\t\"there\"\x01");
    defer alloc.free(dbg);
    try assertEqStr(dbg, "\"hi\\t\\\"there\\\"\\x01\"");

    const lossy = try formatUtf8Lossy(alloc, "ok");
    defer alloc.free(lossy);
    try assertEqStr(lossy, "ok");

    const o_fail = try Output.initOwned(alloc, ExitStatus.fromCode(2), "out", "err");
    let res = try checkOutputOk(alloc, "mycmd --bad", o_fail);
    defer res.deinit(alloc);
    try assertTrue(res.isErr());
    const fmt_err = try res.err_output.?.formatAlloc(alloc);
    defer alloc.free(fmt_err);
    try assertTrue(std.mem.indexOf(u8, fmt_err, "code=2") != null);
    try assertTrue(std.mem.indexOf(u8, fmt_err, "mycmd --bad") != null);
}

fn testCommandAndMockAssert(alloc: std.mem.Allocator): !void {
    let cmd = try Command.init(alloc, "demo-cli");
    defer cmd.deinit(alloc);
    * = try cmd.arg(alloc, "--hello");
    * = try cmd.env(alloc, "FOO", "BAR");
    * = try cmd.writeStdin(alloc, "payload");
    * = cmd.timeout(5000);
    * = cmd.setMockRunner(mockSuccessRunner);

    try assertEqStr(cmd.getProgram(), "demo-cli");
    try assertTrue(cmd.argCount() == 1);
    try assertEqStr(cmd.getEnvOverride("FOO").?, "BAR");
    try assertTrue(cmd.getTimeoutMs().? == 5000);

    let a1 = try assertCommand(alloc, &cmd);
    defer a1.deinit(alloc);
    * = try a1.success(alloc);
    * = try a1.codeEq(alloc, 0);
    * = try a1.stdout(alloc, OutputPredicate.strContains("prog=demo-cli"));
    * = try a1.stdout(alloc, OutputPredicate.strContains("arg0=--hello"));
    * = try a1.stdout(alloc, OutputPredicate.strEndsWith("stdin=payload"));
    * = try a1.stderr(alloc, OutputPredicate.isEmpty());

    // Failure path + predicates
    let cmd2 = try Command.init(alloc, "fail-cli");
    defer cmd2.deinit(alloc);
    * = cmd2.setMockRunner(mockFailureRunner);

    let a2 = try assertCommand(alloc, &cmd2);
    defer a2.deinit(alloc);
    * = try a2.appendContext(alloc, "case", "bad_input");
    try assertTrue(a2.contextCount() == 1);
    * = try a2.failure(alloc);
    * = try a2.code(alloc, CodePredicate.eq(42));
    * = try a2.code(alloc, CodePredicate.inRange(40, 50));
    * = try a2.code(alloc, CodePredicate.fromFn("even", customEvenCode));
    * = try a2.stderr(alloc, OutputPredicate.strStartsWith("fatal:"));
    * = try a2.stderr(alloc, OutputPredicate.strGlob("*bad input*"));
    * = try a2.stdout(alloc, OutputPredicate.lineCount(1));

    // Fallible trySuccess returns AssertError with diagnostic details
    let bad_res = try a2.trySuccess(alloc);
    defer bad_res.deinit(alloc);
    try assertTrue(bad_res.isErr());
    try assertTrue(bad_res.err.?.getReason() == AssertReason.unexpected_failure);
    const err_txt = try bad_res.err.?.formatAlloc(alloc);
    defer alloc.free(err_txt);
    try assertTrue(std.mem.indexOf(u8, err_txt, "Unexpected failure.") != null);
}

fn testRealProcessExecution(alloc: std.mem.Allocator): !void {
    const args_echo: [1][]const u8 = [ "hello-assert-cmd" ];
    let cmd = try commandWithArgs(alloc, "/bin/echo", &args_echo);
    defer cmd.deinit(alloc);

    let a = try Assert.fromCommand(alloc, &cmd);
    defer a.deinit(alloc);
    * = try a.success(alloc);
    * = try a.stdout(alloc, OutputPredicate.strEq("hello-assert-cmd\n"));
    * = try a.stdout(alloc, OutputPredicate.strEq("HELLO-ASSERT-CMD").trim().ignoreCase());
    * = try a.stderr(alloc, OutputPredicate.isEmpty());
}

fn testPredicatesAndCargoHelpers(alloc: std.mem.Allocator): !void {
    const eqp = EqCodePredicate.init(7);
    try assertTrue(eqp.eval(7));
    try assertTrue(!eqp.eval(8));

    const allowed: [3]i32 = [ 1, 3, 5 ];
    const inp = InCodePredicate.init(&allowed);
    try assertTrue(inp.eval(3));
    try assertTrue(!inp.eval(2));

    const bp = BytesContentOutputPredicate.init("abc");
    try assertTrue(bp.eval("abc"));
    const sp = StrContentOutputPredicate.init("xyz");
    try assertTrue(sp.eval("xyz"));
    try assertTrue(globMatch("foo*bar?baz", "foo123barXbaz"));
    try assertTrue(!globMatch("foo*bar?baz", "foo123barbaz"));

    // BinFixtureConfig
    const fx = BinFixtureConfig {
        stdout_text: "out:",
        stderr_text: "warn",
        exit_code: 0,
        echo_stdin: true,
    };
    const fx_out = try fx.run(alloc, "42");
    let fx_a = try assertOutput(alloc, fx_out);
    defer fx_a.deinit(alloc);
    * = try fx_a.success(alloc);
    * = try fx_a.stdoutEq(alloc, "out:42");
    * = try fx_a.stderrEq(alloc, "warn");

    // Cargo path helpers
    const joined = try joinPath2(alloc, "/tmp/a", "b");
    defer alloc.free(joined);
    try assertEqStr(joined, "/tmp/a/b");
    try assertEqStr(parentDir("/tmp/a/b").?, "/tmp/a");
    try assertEqStr(fileName("/tmp/a/b"), "b");

    const bin_p = try cargoBin(alloc, "nonexistent_test_bin_xyz");
    defer alloc.free(bin_p);
    try assertTrue(std.mem.indexOf(u8, bin_p, "nonexistent_test_bin_xyz") != null);

    let chk = try cargoBinChecked(alloc, "nonexistent_test_bin_xyz");
    defer chk.deinit(alloc);
    try assertTrue(chk.isErr());
    try assertTrue(chk.err.?.errorKind() == CargoErrorKind.binary_not_found);

    if (mdir := try findManifestDir(alloc, "/data/dev/cp/packages/assert-cmd")) {
        defer alloc.free(mdir);
        try assertTrue(mdir.len > 0);
    } else {
        return error.TestAssertionFailed;
    }
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testColorAndOutput(alloc);
    try testCommandAndMockAssert(alloc);
    try testRealProcessExecution(alloc);
    try testPredicatesAndCargoHelpers(alloc);
    std.debug.print("testPkgAssertCmd: ALL PASSED\n", .{});
}
