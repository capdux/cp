// Tests for hookable (npm hookable@6.1.2 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    HookCallback,
    SpyCallback,
    HookSpyEvent,
    HookOptions,
    DeprecatedHook,
    NestedHookEntry,
    NestedHookNode,
    Hookable,
    HookableCore,
    CreateDebuggerOptions,
    createHooks,
    createDebugger,
    flatHooks,
    freeFlatHooks,
    mergeHooks,
    freeMergedHooks,
    serial,
    serialCaller,
    parallelCaller,
} from "../../packages/hookable/src/index.cp";

struct CounterCtx {
    pub count: usize = 0,
    pub spy_before: usize = 0,
    pub spy_after: usize = 0,
}

fn incHook(ctx: (*anyopaque)?, args: []const []const u8) {
    if (c := ctx) {
        let state: *CounterCtx = unsafe { @ptrCast(@alignCast(c)) };
        state.count += 1 + args.len;
    }
}

fn incByTen(ctx: (*anyopaque)?, args: []const []const u8) {
    * = args;
    if (c := ctx) {
        let state: *CounterCtx = unsafe { @ptrCast(@alignCast(c)) };
        state.count += 10;
    }
}

fn onBefore(ctx: (*anyopaque)?, event: *HookSpyEvent) {
    * = event;
    if (c := ctx) {
        let state: *CounterCtx = unsafe { @ptrCast(@alignCast(c)) };
        state.spy_before += 1;
    }
}

fn onAfter(ctx: (*anyopaque)?, event: *HookSpyEvent) {
    * = event;
    if (c := ctx) {
        let state: *CounterCtx = unsafe { @ptrCast(@alignCast(c)) };
        state.spy_after += 1;
    }
}

fn serialStep(ctx: (*anyopaque)?, item: []const u8) {
    if (c := ctx) {
        let state: *CounterCtx = unsafe { @ptrCast(@alignCast(c)) };
        state.count += item.len;
    }
}

test("1. hookable — hook, hookOnce, callHook, spies, and unregister", () => {
    const alloc = std.testing.allocator;
    let hooks = createHooks(alloc);
    defer hooks.deinit();

    let state = CounterCtx{};
    try hooks.beforeEach(SpyCallback{ .func = onBefore, .ctx = &state });
    try hooks.afterEach(SpyCallback{ .func = onAfter, .ctx = &state });

    const h1 = try hooks.hook("app:init", HookCallback{ .func = incHook, .ctx = &state }, HookOptions{});
    * = try hooks.hookOnce("app:init", HookCallback{ .func = incByTen, .ctx = &state });

    const args1: [1][]const u8 = ["arg"];
    try hooks.callHook("app:init", &args1);
    expect(state.count).toBe(12);
    expect(state.spy_before).toBe(1);
    expect(state.spy_after).toBe(1);

    // Second call: hookOnce was already removed
    try hooks.callHook("app:init", &args1);
    expect(state.count).toBe(14);

    hooks.unregister(h1);
    expect(hooks.hookCount("app:init")).toBe(0);
});

test("2. hookable — deprecateHook, flatHooks, mergeHooks, serial, debugger", () => {
    const alloc = std.testing.allocator;
    let hooks = Hookable.init(alloc);
    defer hooks.deinit();

    let state = CounterCtx{};
    try hooks.deprecateHook("old:hook", DeprecatedHook{ .to = "new:hook" });
    * = try hooks.hook("old:hook", HookCallback{ .func = incByTen, .ctx = &state }, HookOptions{});
    expect(hooks.deprecationWarningCount()).toBe(1);
    expect(hooks.hookCount("new:hook")).toBe(1);

    const dbg = try createDebugger(alloc, &hooks, CreateDebuggerOptions{ .filterPrefix = "new:" });
    defer dbg.destroy();

    const empty_args: [0][]const u8 = [];
    try hooks.callHook("new:hook", &empty_args);
    expect(state.count).toBe(10);
    expect(dbg.before_count).toBe(1);
    expect(dbg.after_count).toBe(1);

    const child: [1]NestedHookEntry = [
        NestedHookEntry{ .key = "done", .node = NestedHookNode{ .callback = HookCallback{ .func = incByTen, .ctx = &state } } },
    ];
    const root: [1]NestedHookEntry = [
        NestedHookEntry{ .key = "build", .node = NestedHookNode{ .group = &child } },
    ];
    const flat = try flatHooks(alloc, &root, null);
    defer freeFlatHooks(alloc, flat);
    expect(flat.len).toBe(1);
    expect(std.mem.eql(u8, flat[0].name, "build:done")).toBe(true);

    const trees: [2][]const NestedHookEntry = [ &root, &root ];
    const merged = try mergeHooks(alloc, &trees);
    defer freeMergedHooks(alloc, merged);
    expect(merged.len).toBe(1);
    expect(merged[0].callbacks.len).toBe(2);

    const tasks: [2][]const u8 = [ "ab", "cde" ];
    serial(&tasks, &state, serialStep);
    expect(state.count).toBe(15);
});

test("3. hookable — HookableCore, serialCaller, parallelCaller", () => {
    const alloc = std.testing.allocator;
    let core = HookableCore.init(alloc);
    defer core.deinit();

    let state = CounterCtx{};
    const cb = HookCallback{ .func = incByTen, .ctx = &state };
    * = try core.hook("ping", cb);
    const empty_args: [0][]const u8 = [];
    try core.callHook("ping", &empty_args);
    expect(state.count).toBe(10);

    const cbs: [2]HookCallback = [ cb, cb ];
    serialCaller(&cbs, &empty_args);
    parallelCaller(&cbs, &empty_args);
    expect(state.count).toBe(50);

    core.removeHook("ping", cb);
    try core.callHook("ping", &empty_args);
    expect(state.count).toBe(50);
});
