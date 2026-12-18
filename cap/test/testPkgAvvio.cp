// Tests for avvio (npm/avvio@10.0.0)
const std = @import("std");
import {
    avvio,
    Boot,
    BootOptions,
    PluginOpts,
    PluginOption,
    HookResult,
    ContextPtr,
    EventKind,
    ErrorCode,
    resolvePluginName,
    TimeTree,
} from "../../packages/avvio/src/index.cp";

struct AppState {
    boot: (*Boot)? = null,
    order: [16]u8 = undefined,
    order_len: usize = 0,
    pre_ready_fired: bool = false,
    start_fired: bool = false,
    close_fired: bool = false,
    ready_fired: bool = false,
    override_calls: usize = 0,
    recovered_error: bool = false,

    pub fn push(*_, tag: u8) {
        if (_.order_len < _.order.len) {
            _.order[_.order_len] = tag;
            _.order_len += 1;
        }
    }

    pub fn slice(): []const u8 {
        return _.order[0.._.order_len];
    }
}

fn stateFromCtx(ctx: ContextPtr): *AppState {
    unsafe {
        return @ptrCast(@alignCast(ctx.?));
    }
}

fn pluginA(ctx: ContextPtr, opts: PluginOpts): HookResult {
    let st = stateFromCtx(ctx);
    st.push('A');
    if (opts.get("register_child") != null) {
        * = st.boot.?.use("pluginA_child", pluginAChild, PluginOpts{}) catch return HookResult.fail("nested use failed");
    }
    return HookResult.success();
}

fn pluginAChild(ctx: ContextPtr, opts: PluginOpts): HookResult {
    * = opts;
    stateFromCtx(ctx).push('a');
    return HookResult.success();
}

fn pluginB(ctx: ContextPtr, opts: PluginOpts): HookResult {
    * = opts;
    stateFromCtx(ctx).push('B');
    return HookResult.success();
}

fn failingPlugin(ctx: ContextPtr, opts: PluginOpts): HookResult {
    * = ctx;
    * = opts;
    return HookResult.fail("boom");
}

fn recoverAfter(err_msg: ([]const u8)?, ctx: ContextPtr): HookResult {
    let st = stateFromCtx(ctx);
    if (err_msg != null) {
        st.recovered_error = true;
    }
    st.push('R');
    return HookResult.success();
}

fn closeFirst(ctx: ContextPtr): HookResult {
    stateFromCtx(ctx).push('1');
    return HookResult.success();
}

fn closeSecond(ctx: ContextPtr): HookResult {
    stateFromCtx(ctx).push('2');
    return HookResult.success();
}

fn onEvent(ev: EventKind, ctx: ContextPtr) {
    let st = stateFromCtx(ctx);
    switch (ev) {
        .PreReady => { st.pre_ready_fired = true; },
        .Start => { st.start_fired = true; },
        .Close => { st.close_fired = true; },
        else => {},
    }
}

fn onReady(err_msg: ([]const u8)?, ctx: ContextPtr) {
    * = err_msg;
    let st = stateFromCtx(ctx);
    st.ready_fired = true;
    st.push('!');
}

fn customOverride(parent_ctx: ContextPtr, plugin_name: []const u8, opts: PluginOpts): ContextPtr {
    * = plugin_name;
    * = opts;
    stateFromCtx(parent_ctx).override_calls += 1;
    return parent_ctx;
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Plugin naming rules
    try std.testing.expectEqualStrings("custom-meta", resolvePluginName("fnName", PluginOpts{ meta_name: "custom-meta" }));
    try std.testing.expectEqualStrings("fnName", resolvePluginName("fnName", PluginOpts{}));
    try std.testing.expectEqualStrings("anonymous", resolvePluginName("", PluginOpts{}));

    // 2. Full lifecycle: nested use, override encapsulation, after barrier, error recovery, ready, LIFO onClose
    let st = AppState{};
    let app = try avvio(alloc, BootOptions{ autostart: false, server: &st });
    defer app.deinit();
    let app_ref = &app.*;
    st.boot = app_ref;

    app.setOverride(customOverride);
    try app.on(.PreReady, onEvent);
    try app.on(.Start, onEvent);
    try app.on(.Close, onEvent);

    const opt_entries: [1]PluginOption = [ PluginOption{ key: "register_child", value: "1" } ];
    * = try app.use("pluginA", pluginA, PluginOpts{ entries: &opt_entries });
    * = try app.use("failing", failingPlugin, PluginOpts{});
    * = try app.after(recoverAfter);
    * = try app.use("pluginB", pluginB, PluginOpts{ skip_override: true });
    * = try app.onClose(closeFirst);
    * = try app.onClose(closeSecond);
    try app.ready(onReady);

    try app.start();
    try std.testing.expect(app.booted);
    try std.testing.expect(st.pre_ready_fired);
    try std.testing.expect(st.start_fired);
    try std.testing.expect(st.ready_fired);
    try std.testing.expect(st.recovered_error);
    try std.testing.expectEqual(@as(usize, 3), st.override_calls); // pluginA, pluginA_child, failing (pluginB skipped)

    // Close hooks execute in LIFO order (2 then 1)
    try app.close(null);
    try std.testing.expect(app.closed);
    try std.testing.expect(st.close_fired);
    try std.testing.expectEqualStrings("AaRB!21", st.slice());

    // 3. Using after boot returns AVV_ERR_ROOT_PLG_BOOTED
    const after_boot = app.use("late", pluginB, PluginOpts{});
    try std.testing.expectError(error.RootPluginBooted, after_boot);
    try std.testing.expect(app.lastErrorCode().? == ErrorCode.AVV_ERR_ROOT_PLG_BOOTED);

    // 4. TimeTree prettyPrint and toJson
    const tree_str = try app.prettyPrint(alloc);
    defer alloc.free(tree_str);
    try std.testing.expect(std.mem.indexOf(u8, tree_str, "root ") != null);
    try std.testing.expect(std.mem.indexOf(u8, tree_str, "pluginA ") != null);
    try std.testing.expect(std.mem.indexOf(u8, tree_str, "pluginA_child ") != null);
    try std.testing.expect(std.mem.indexOf(u8, tree_str, "pluginB ") != null);

    const tree_json = try app.toJson(alloc);
    defer alloc.free(tree_json);
    try std.testing.expect(std.mem.indexOf(u8, tree_json, "\"label\":\"root\"") != null);

    // 5. Standalone TimeTree unit check
    let tt = TimeTree.init(alloc);
    defer tt.deinit();
    const r_id = try tt.start(null, "root", 100);
    const c_id = try tt.start("root", "db", 110);
    tt.stop(c_id, 135);
    tt.stop(r_id, 150);
    try std.testing.expectEqual(@as(usize, 2), tt.nodeCount());
    const pp = try tt.prettyPrint(alloc);
    defer alloc.free(pp);
    try std.testing.expect(std.mem.indexOf(u8, pp, "root 50 ms") != null);
    try std.testing.expect(std.mem.indexOf(u8, pp, "└── db 25 ms") != null);
}
