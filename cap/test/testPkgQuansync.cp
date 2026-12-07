// Tests for quansync (npm/quansync@1.0.0)
const std = @import("std");
import {
    GET_IS_ASYNC,
    QuansyncError,
    QuansyncValue,
    StepResult,
    QuansyncGenerator,
    isThenable,
    isQuansyncGenerator,
    unwrapYield,
    iterateSync,
    iterateAsync,
    fromObject,
    resolveValue,
    getIsAsync,
} from "../../packages/quansync/src/index.cp";

struct DualState {
    step: usize = 0,
    yield_promise: bool = false,
}

const I32Val = QuansyncValue(i32);

fn dualStep(ctx: *anyopaque, resume_val: I32Val?): StepResult(i32) {
    let st: *DualState = unsafe { @ptrCast(@alignCast(ctx)) };
    if (st.step == 0) {
        st.step = 1;
        return .{ .done = false, .value = QuansyncValue(i32).queryIsAsync() };
    }
    if (st.step == 1) {
        st.step = 2;
        const is_async = resume_val.?.bool_val;
        if (st.yield_promise) {
            return .{ .done = false, .value = QuansyncValue(i32).promise(if (is_async) 100 else 50) };
        }
        return .{ .done = false, .value = QuansyncValue(i32).of(if (is_async) 20 else 10) };
    }
    const v = resume_val.?.sync_val;
    return .{ .done = true, .value = QuansyncValue(i32).of(v + 5) };
}

fn addOneSync(x: i32): i32 { return x + 1; }
fn addTenAsync(x: i32): i32 { return x + 10; }

fn main(): !void {
    try std.testing.expectEqualStrings("quansync.getIsAsync", GET_IS_ASYNC);
    try std.testing.expect(!getIsAsync(false));
    try std.testing.expect(getIsAsync(true));

    // 1. isThenable & resolveValue
    const sync_v = QuansyncValue(i32).of(7);
    const prom_v = QuansyncValue(i32).promise(42);
    try std.testing.expect(!isThenable(i32, sync_v));
    try std.testing.expect(isThenable(i32, prom_v));
    try std.testing.expectEqual(@as(i32, 7), try resolveValue(i32, sync_v, false));
    try std.testing.expectEqual(@as(i32, 42), try resolveValue(i32, prom_v, true));
    try std.testing.expectError(QuansyncError.UnexpectedPromiseInSyncContext, resolveValue(i32, prom_v, false));

    // 2. iterateSync & iterateAsync with GET_IS_ASYNC
    let st_sync = DualState{ .yield_promise = false };
    let g_sync = QuansyncGenerator(i32){ .ctx = &st_sync, .step_fn = &dualStep };
    try std.testing.expect(isQuansyncGenerator(i32, g_sync));
    try std.testing.expectEqual(@as(i32, 15), try iterateSync(i32, &g_sync, null));

    let st_async = DualState{ .yield_promise = true };
    let g_async = QuansyncGenerator(i32){ .ctx = &st_async, .step_fn = &dualStep };
    try std.testing.expectEqual(@as(i32, 105), try iterateAsync(i32, &g_async, null));

    // 3. Yielding a promise in sync mode raises UnexpectedPromiseInSyncContext
    let st_bad = DualState{ .yield_promise = true };
    let g_bad = QuansyncGenerator(i32){ .ctx = &st_bad, .step_fn = &dualStep };
    try std.testing.expectError(QuansyncError.UnexpectedPromiseInSyncContext, iterateSync(i32, &g_bad, null));

    // 4. fromObject dual-mode pair
    const pair = fromObject(i32, i32, &addOneSync, &addTenAsync);
    try std.testing.expectEqual(@as(i32, 6), pair.sync(5));
    try std.testing.expectEqual(@as(i32, 15), pair.runAsync(5));

    // 5. Direct unwrapYield check
    const uq = try unwrapYield(i32, QuansyncValue(i32).queryIsAsync(), true);
    try std.testing.expect(uq.bool_val);
}
