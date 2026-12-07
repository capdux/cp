// Tests for run-async (npm/run-async@4.0.6)
import { test, expect } from "cap:test";
import {
    OutcomeKind,
    WarningKind,
    Deferred,
    TaskAnswer,
    RunContext,
    DoneHandle,
    isPromise,
    runAsync,
    runAsyncCb,
} from "run-async";

fn syncTask(ctx: *RunContext, args: []const ([]const u8)): TaskAnswer {
    * = ctx;
    if (args.len > 0) return TaskAnswer.sync(args[0]);
    return TaskAnswer.sync("sync-ok");
}

fn asyncCbTask(ctx: *RunContext, args: []const ([]const u8)): TaskAnswer {
    let done = ctx.asyncCb();
    if (args.len > 0) {
        done.call(null, args[0]);
    } else {
        done.call(null, "cb-ok");
    }
    return TaskAnswer.empty();
}

fn asyncRejectTask(ctx: *RunContext, args: []const ([]const u8)): TaskAnswer {
    * = args;
    let done = ctx.asyncCb();
    done.call("boom", null);
    return TaskAnswer.empty();
}

fn deferredTask(ctx: *RunContext, args: []const ([]const u8)): TaskAnswer {
    * = ctx;
    * = args;
    return TaskAnswer.fromDeferred(Deferred.resolved("promise-ok"));
}

fn cbArityTask(ctx: *RunContext, args: []const ([]const u8), done: *DoneHandle): TaskAnswer {
    * = ctx;
    if (args.len == 1) {
        done.call(null, args[0]);
    }
    return TaskAnswer.empty();
}

test("run-async: executes sync function and resolves", () => {
    const args: [1]([]const u8) = ["hello"];
    const ctx = runAsync(syncTask, args[0..], null, "async");
    expect(ctx.result.kind == OutcomeKind.Resolved).toBe(true);
    expect(ctx.result.value.?).toBe("hello");
    expect(ctx.context_ended).toBe(true);
});

test("run-async: executes callback-based async task and rejection", () => {
    const empty: [0]([]const u8) = [];
    const ok_ctx = runAsync(asyncCbTask, empty[0..], null, "async");
    expect(ok_ctx.result.kind == OutcomeKind.Resolved).toBe(true);
    expect(ok_ctx.result.value.?).toBe("cb-ok");

    const err_ctx = runAsync(asyncRejectTask, empty[0..], null, "async");
    expect(err_ctx.result.kind == OutcomeKind.Rejected).toBe(true);
    expect(err_ctx.result.err_msg.?).toBe("boom");
});

test("run-async: handles Deferred/thenable and runAsyncCb arity", () => {
    expect(isPromise(Deferred.pending())).toBe(true);
    expect(isPromise(null)).toBe(false);

    const empty: [0]([]const u8) = [];
    const p_ctx = runAsync(deferredTask, empty[0..], null, "async");
    expect(p_ctx.result.kind == OutcomeKind.Resolved).toBe(true);
    expect(p_ctx.result.value.?).toBe("promise-ok");

    const args: [1]([]const u8) = ["arity-val"];
    const cb_ctx = runAsyncCb(cbArityTask, args[0..], 2, null);
    expect(cb_ctx.result.kind == OutcomeKind.Resolved).toBe(true);
    expect(cb_ctx.result.value.?).toBe("arity-val");
});

test("run-async: warns when asyncCb is called outside context", () => {
    const empty: [0]([]const u8) = [];
    let ctx = runAsync(syncTask, empty[0..], null, "async");
    let late = ctx.asyncCb();
    expect(late.active).toBe(false);
    expect(ctx.result.warning_count).toBe(1);
    expect(ctx.result.warnings[0] == WarningKind.OutsideContext).toBe(true);
});
