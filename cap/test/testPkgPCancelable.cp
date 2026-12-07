// Tests for p-cancelable (npm/p-cancelable@5.0.0)
import { test, expect } from "cap:test";
import { strEq } from "cap:ascii";
import { PCancelable, CancelError, CancelHandler, PromiseState } from "p-cancelable";

let g_cleanup_calls: u32 = 0;

fn bumpCleanup(_: (*anyopaque)?): ([]const u8)? {
    g_cleanup_calls += 1;
    return null;
}

fn failingCleanup(_: (*anyopaque)?): ([]const u8)? {
    g_cleanup_calls += 1;
    return "cleanup failed";
}

test("p-cancelable: resolve and state transitions", () => {
    let p = PCancelable(i32).init();
    expect(p.isPending()).toBe(true);
    expect(p.isCanceled()).toBe(false);
    expect(strEq(p.state.description(), "pending")).toBe(true);

    p.resolve(42);
    expect(p.isResolved()).toBe(true);
    expect(p.value().?).toBe(42);
    expect(p.isCanceled()).toBe(false);

    // Cancel after resolve is a no-op
    p.cancel("too late");
    expect(p.isResolved()).toBe(true);
    expect(p.isCanceled()).toBe(false);
});

test("p-cancelable: cancel runs all handlers and rejects with CancelError", () => {
    g_cleanup_calls = 0;
    let p = PCancelable(i32).init();
    try p.onCancel(CancelHandler.from(null, bumpCleanup));
    try p.onCancel(CancelHandler.from(null, bumpCleanup));

    p.cancel("user aborted");
    expect(p.isCanceled()).toBe(true);
    expect(g_cleanup_calls).toBe(2);
    expect(p.cancel_err != null).toBe(true);
    expect(p.cancel_err.?.isCanceled()).toBe(true);
    expect(strEq(p.cancel_err.?.message(), "user aborted")).toBe(true);
    expect(strEq(p.errorMessage().?, "user aborted")).toBe(true);

    // Subsequent resolve is ignored when shouldReject is true
    p.resolve(99);
    expect(p.value() == null).toBe(true);

    // Attaching onCancel after settlement returns AlreadySettled
    let attach_failed = false;
    p.onCancel(CancelHandler.from(null, bumpCleanup)) catch {
        attach_failed = true;
    };
    expect(attach_failed).toBe(true);
});

test("p-cancelable: shouldReject=false allows resolve after cancel and handler error", () => {
    g_cleanup_calls = 0;
    let p = PCancelable(i32).init();
    p.setShouldReject(false);
    expect(p.shouldReject()).toBe(false);
    try p.onCancel(CancelHandler.from(null, bumpCleanup));

    p.cancel(null);
    expect(p.isCanceled()).toBe(true);
    expect(p.cancel_err == null).toBe(true);
    expect(g_cleanup_calls).toBe(1);

    p.resolve(77);
    expect(p.value().?).toBe(77);

    // Handler error still executes remaining handlers
    g_cleanup_calls = 0;
    let p2 = PCancelable(i32).init();
    try p2.onCancel(CancelHandler.from(null, failingCleanup));
    try p2.onCancel(CancelHandler.from(null, bumpCleanup));
    p2.cancel(null);
    expect(g_cleanup_calls).toBe(2);
    expect(strEq(p2.errorMessage().?, "cleanup failed")).toBe(true);
});

test("p-cancelable: adoption keeps promise cancelable until settled", () => {
    let p = PCancelable(i32).init();
    p.beginAdopt();
    p.resolve(1); // ignored while adopting
    expect(p.isPending()).toBe(true);
    p.finishAdoptValue(123);
    expect(p.isResolved()).toBe(true);
    expect(p.value().?).toBe(123);

    const def_err = CancelError.init(null);
    expect(strEq(def_err.message(), "Promise was canceled")).toBe(true);
    expect(strEq(PromiseState.rejected.description(), "rejected")).toBe(true);
});
