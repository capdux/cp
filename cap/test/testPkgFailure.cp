// Comprehensive tests for packages/failure (crates.io/failure@0.1.8)
const std = @import("std");
import { BufWriter } from "cap:fmt";
import * as failure from "../../packages/failure/src/index.cp";

fn assertEqStr(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERTION FAILED:\n--- actual ---\n{s}\n--- expected ---\n{s}\n--------------\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn assertEqUsize(actual: usize, expected: usize): !void {
    if (actual != expected) {
        std.debug.print("ASSERTION FAILED: actual={d}, expected={d}\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn assertTrue(cond: bool): !void {
    if (!cond) {
        return error.TestAssertionFailed;
    }
}

fn lookupYeaYea(k: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, k, failure.FAILURE_BACKTRACE)) return "1";
    if (std.mem.eql(u8, k, failure.GENERAL_BACKTRACE)) return "1";
    return null;
}

fn lookupYeaNone(k: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, k, failure.FAILURE_BACKTRACE)) return "1";
    return null;
}

fn lookupYeaNay(k: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, k, failure.FAILURE_BACKTRACE)) return "1";
    if (std.mem.eql(u8, k, failure.GENERAL_BACKTRACE)) return "0";
    return null;
}

fn lookupNayYea(k: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, k, failure.FAILURE_BACKTRACE)) return "0";
    if (std.mem.eql(u8, k, failure.GENERAL_BACKTRACE)) return "1";
    return null;
}

fn lookupNayNone(k: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, k, failure.FAILURE_BACKTRACE)) return "0";
    return null;
}

fn lookupNoneYea(k: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, k, failure.GENERAL_BACKTRACE)) return "1";
    return null;
}

fn lookupNoneNone(k: []const u8): ([]const u8)? {
    * = k;
    return null;
}

fn lookupNoneNay(k: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, k, failure.GENERAL_BACKTRACE)) return "0";
    return null;
}

fn testBacktracePolicyAndFormatting(alloc: std.mem.Allocator): !void {
    // Upstream backtrace/internal.rs 9-case policy matrix
    try assertTrue(failure.isBacktraceEnabledWith(lookupYeaYea));
    try assertTrue(failure.isBacktraceEnabledWith(lookupYeaNone));
    try assertTrue(failure.isBacktraceEnabledWith(lookupYeaNay));
    try assertTrue(!failure.isBacktraceEnabledWith(lookupNayYea));
    try assertTrue(!failure.isBacktraceEnabledWith(lookupNayNone));
    try assertTrue(failure.isBacktraceEnabledWith(lookupNoneYea));
    try assertTrue(!failure.isBacktraceEnabledWith(lookupNoneNone));
    try assertTrue(!failure.isBacktraceEnabledWith(lookupNoneNay));

    // Disabled / none backtrace
    let bt_none = failure.Backtrace.disabled();
    defer bt_none.deinit(alloc);
    try assertTrue(bt_none.isEmpty());
    try assertTrue(bt_none.isNone());
    try assertEqUsize(bt_none.len(), 0);
    const empty_str = try bt_none.toString(alloc);
    defer alloc.free(empty_str);
    try assertEqStr(empty_str, "");

    // Enabled backtrace via override
    failure.setBacktraceEnabledOverride(true);
    defer failure.setBacktraceEnabledOverride(null);
    let bt_on = try failure.Backtrace.new(alloc);
    defer bt_on.deinit(alloc);
    try assertTrue(!bt_on.isEmpty());
    try bt_on.resolve(alloc);

    // Explicit resolved & unresolved frames
    let f1 = try failure.BacktraceFrame.fromResolved(alloc, 0x1000, "app::run", "src/main.cp", 42, 7);
    let f2 = try failure.BacktraceFrame.unresolved(alloc, 0x2000);
    let bt_custom = failure.Backtrace.none();
    defer bt_custom.deinit(alloc);
    try bt_custom.pushFrame(alloc, f1);
    try bt_custom.pushFrame(alloc, f2);
    try assertEqUsize(bt_custom.len(), 2);
    try bt_custom.resolve(alloc);

    const rendered = try bt_custom.toString(alloc);
    defer alloc.free(rendered);
    try assertTrue(std.mem.indexOf(u8, rendered, "stack backtrace:") != null);
    try assertTrue(std.mem.indexOf(u8, rendered, "app::run") != null);
    try assertTrue(std.mem.indexOf(u8, rendered, "src/main.cp:42:7") != null);
    try assertTrue(std.mem.indexOf(u8, rendered, "0x2000") != null);

    // Zero-heap BufWriter formatting
    let stack_buf: [512]u8 = undefined;
    let bw = BufWriter.new(&stack_buf);
    bt_custom.formatToBuf(&bw);
    try assertTrue(std.mem.indexOf(u8, bw.asString(), "app::run") != null);
}

struct IoPayload {
    code: i32,
    retryable: bool,
}

fn testErrorDowncastAndCauses(alloc: std.mem.Allocator): !void {
    failure.setBacktraceEnabledOverride(false);
    defer failure.setBacktraceEnabledOverride(null);

    // Typed Error + downcastRef + downcastUpdate + downcast
    let err = try failure.FailureError.fromTyped(
        IoPayload,
        alloc,
        IoPayload { code: 404, retryable: false },
        "app::IoPayload",
        "not found",
        "IoPayload { code: 404 }",
    );
    try assertTrue(err.isType(IoPayload));
    if (nm := err.name()) {
        try assertEqStr(nm, "app::IoPayload");
    } else {
        return error.TestAssertionFailed;
    }

    if (p := err.downcastRef(IoPayload)) {
        try assertTrue(p.code == 404);
        try assertTrue(!p.retryable);
    } else {
        return error.TestAssertionFailed;
    }

    try assertTrue(err.downcastUpdate(IoPayload, IoPayload { code: 503, retryable: true }));
    if (p2 := err.downcastRef(IoPayload)) {
        try assertTrue(p2.code == 503);
        try assertTrue(p2.retryable);
    } else {
        return error.TestAssertionFailed;
    }

    // Wrong type downcast returns null
    try assertTrue(err.downcastRef(u64) == null);

    // By-value downcast frees err and returns payload
    if (extracted := err.downcast(IoPayload, alloc)) {
        try assertTrue(extracted.code == 503);
    } else {
        return error.TestAssertionFailed;
    }

    // Cause chain (3 levels): outer -> mid -> root
    let root = try failure.errMsg(alloc, "disk full");
    defer root.deinit(alloc);
    let mid = try root.withContext(alloc, "failed to write WAL segment");
    defer mid.deinit(alloc);
    let outer = try mid.withContext(alloc, "transaction commit aborted");
    defer outer.deinit(alloc);

    try assertEqStr(outer.display(), "transaction commit aborted");
    try assertEqStr(outer.findRootCause().display(), "disk full");

    let chain_it = outer.iterChain();
    try assertEqUsize(chain_it.count(), 3);
    chain_it.reset();
    if (first := chain_it.next()) {
        try assertEqStr(first.display(), "transaction commit aborted");
    } else {
        return error.TestAssertionFailed;
    }

    let causes_it = outer.iterCauses();
    try assertEqUsize(causes_it.count(), 2);

    const chain_txt = try outer.formatChain(alloc);
    defer alloc.free(chain_txt);
    try assertEqStr(
        chain_txt,
        "transaction commit aborted\nCaused by: failed to write WAL segment\nCaused by: disk full",
    );

    // AsFail view
    const af = outer.toAsFail();
    try assertEqStr(af.display(), "transaction commit aborted");
    try assertEqStr(af.findRootCause().display(), "disk full");

    // fromStd / BoxStd
    let std_err = try failure.FailureError.fromStd(alloc, "broken pipe", "std::io::Error");
    defer std_err.deinit(alloc);
    try assertEqStr(std_err.display(), "broken pipe");
    if (sn := std_err.name()) {
        try assertEqStr(sn, "std::io::Error");
    } else {
        return error.TestAssertionFailed;
    }
}

fn mapStrAppend(alloc: std.mem.Allocator, s: []const u8): anyerror![]u8 {
    return try std.fmt.allocPrint(alloc, "{s} with some more stuff", .{s});
}

fn doubleI32(x: i32): i32 {
    return x * 2;
}

fn testContextAndErrorMessage(alloc: std.mem.Allocator): !void {
    failure.setBacktraceEnabledOverride(false);
    defer failure.setBacktraceEnabledOverride(null);

    // StringContext standalone + map
    let ctx = try failure.StringContext.new(alloc, "a string");
    let mapped = try ctx.map(alloc, mapStrAppend);
    defer mapped.deinit(alloc);
    try assertEqStr(mapped.getContext(), "a string with some more stuff");
    try assertTrue(!mapped.hasCause());

    // Generic Context(i32) + map
    let gctx = try failure.Context(i32).new(alloc, 21);
    let gctx2 = gctx.map(i32, doubleI32);
    defer gctx2.deinit(alloc);
    try assertTrue(gctx2.getContext().* == 42);

    // ErrorMessage / errMsg / formatErr / bail / ensure
    let em = try failure.formatErr(alloc, "Error code: {d}", .{101});
    defer em.deinit(alloc);
    try assertEqStr(em.display(), "Error code: 101");
    if (nm := em.name()) {
        try assertEqStr(nm, failure.ERROR_MESSAGE_TYPE_NAME);
    } else {
        return error.TestAssertionFailed;
    }

    const ok_ensure = try failure.ensure(alloc, true, "should not fail");
    try assertTrue(ok_ensure == null);

    if (e_opt := try failure.ensure(alloc, false, "precondition failed")) {
        let e = e_opt;
        defer e.deinit(alloc);
        try assertEqStr(e.display(), "precondition failed");
    } else {
        return error.TestAssertionFailed;
    }
}

fn lazyContextFn(alloc: std.mem.Allocator, e: *const failure.FailureError): anyerror![]u8 {
    return try std.fmt.allocPrint(alloc, "An error occurred: {s}", .{e.display()});
}

fn testResultExtCompatSmallAndSync(alloc: std.mem.Allocator): !void {
    failure.setBacktraceEnabledOverride(false);
    defer failure.setBacktraceEnabledOverride(null);

    // Fallible Ok + map
    const ok_res = failure.Fallible(i32).fromOk(10);
    const mapped_res = ok_res.map(i32, doubleI32);
    try assertTrue(mapped_res.isOk());
    try assertTrue((try mapped_res.unwrap()) == 20);

    // Fallible Err + withContext + intoFallible
    let fail_res = try failure.Fallible(i32).bail(alloc, "My custom error message");
    let ctx_res = try fail_res.withContext(alloc, lazyContextFn);
    try assertTrue(ctx_res.isErr());
    let back_to_fallible = try ctx_res.intoFallible(alloc);
    defer back_to_fallible.deinit(alloc);
    let final_err = try back_to_fallible.unwrapErr();
    try assertEqStr(final_err.display(), "An error occurred: My custom error message");
    try assertEqStr(final_err.findRootCause().display(), "My custom error message");

    // Compat(Error)
    let raw_e = try failure.errMsg(alloc, "compat error");
    let compat_e = raw_e.compat();
    defer compat_e.deinit(alloc);
    try assertEqStr(compat_e.description(), failure.COMPAT_DEFAULT_DESCRIPTION);
    const c_disp = try compat_e.formatDisplay(alloc);
    defer alloc.free(c_disp);
    try assertEqStr(c_disp, "compat error");

    // SmallError (single-word size guarantee + downcast)
    try assertTrue(failure.SmallError.isOneWord());
    let se = try failure.SmallError.fromTyped(
        IoPayload,
        alloc,
        IoPayload { code: 500, retryable: true },
        "app::SmallIo",
        "internal server error",
        "SmallIo(500)",
    );
    try assertEqStr(se.display(), "internal server error");
    if (sp := se.downcast(IoPayload, alloc)) {
        try assertTrue(sp.code == 500);
        try assertTrue(sp.retryable);
    } else {
        return error.TestAssertionFailed;
    }

    // SyncFailure / SyncError
    let inner_err = try failure.errMsg(alloc, "non-sync wrapped");
    let sync_err = failure.SyncError.new(inner_err);
    defer sync_err.deinit(alloc);
    const s_disp = try sync_err.formatDisplay(alloc);
    defer alloc.free(s_disp);
    try assertEqStr(s_disp, "non-sync wrapped");
    let snap = try sync_err.toError(alloc);
    defer snap.deinit(alloc);
    try assertEqStr(snap.display(), "non-sync wrapped");

    // ensureFallible
    let ef_ok = try failure.ensureFallible(alloc, true, "nope");
    try assertTrue(ef_ok.isOk());
    let ef_err = try failure.ensureFallible(alloc, false, "guard failed");
    defer ef_err.deinit(alloc);
    try assertTrue(ef_err.isErr());
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testBacktracePolicyAndFormatting(alloc);
    try testErrorDowncastAndCauses(alloc);
    try testContextAndErrorMessage(alloc);
    try testResultExtCompatSmallAndSync(alloc);
    std.debug.print("testPkgFailure: ALL TESTS PASSED\n", .{});
}
