import { Outcome, Options, asCallback, asCallbackWithCtx, normalizeReason } from "../../packages/standard-as-callback/src/index.cp";
const std = @import("std");

let g_last_err: ([]const u8)? = null;
let g_last_val: i32? = null;

fn recordCb(err_msg: ([]const u8)?, val: i32?) {
    g_last_err = err_msg;
    g_last_val = val;
}

fn ctxCb(out: *i32, err_msg: ([]const u8)?, val: i32?): !void {
    if (err_msg != null) return error.CallbackSawError;
    if (v := val) out.* = v;
}

fn main(): !void {
    const O = Outcome(i32);
    const ok_res = asCallback(i32, O{ .ok = 42 }, recordCb, Options{});
    try std.testing.expectEqual(@as(i32, 42), ok_res.ok);
    try std.testing.expect(g_last_err == null);
    try std.testing.expectEqual(@as(i32, 42), g_last_val.?);

    const err_res = asCallback(i32, O{ .err = "" }, recordCb, Options{});
    try std.testing.expectEqualStrings("", err_res.err);
    try std.testing.expectEqualStrings("Error", g_last_err.?);
    try std.testing.expect(g_last_val == null);
    try std.testing.expectEqualStrings("boom", normalizeReason("boom"));

    let captured: i32 = 0;
    * = try asCallbackWithCtx(i32, *i32, O{ .ok = 99 }, &captured, ctxCb);
    try std.testing.expectEqual(@as(i32, 99), captured);
    try std.testing.expectError(error.CallbackSawError, asCallbackWithCtx(i32, *i32, O{ .err = "fail" }, &captured, ctxCb));
}
