// Source: npm/avvio@10.0.0 (https://github.com/fastify/avvio, MIT) | Upstream LOC: 1446 -> CP LOC: 1232 (85.2%)
const std = @import("std");
import { ManagedVec } from "cap:col";

import { strEq } from "cap:ascii";
export {
    AvvioError,
    ErrorCode,
    ErrorDetail,
    errorCodeString,
    makeExposeAlreadyDefined,
    makeAttributeAlreadyDefined,
    makeCallbackNotFn,
    makePluginNotValid,
    makeRootPluginBooted,
    makeParentPluginLoaded,
    makeReadyTimeout,
    makePluginExecTimeout,
    makePluginFailed,
} from "./errors.cp";
export { TimeTree, TimeTreeNode } from "./time_tree.cp";
export {
    PromiseState,
    DeferredPromise,
    PluginValueKind,
    PluginDescriptor,
    isPromiseLike,
    isBundledOrTypescriptPlugin,
    validatePluginDescriptor,
    DebugLogger,
    validateExposeKeys,
    ThenifyGuard,
} from "./helpers.cp";
export {
    ContextPtr,
    PluginOption,
    PluginOpts,
    HookResult,
    PluginState,
    EntryKind,
    PluginRecord,
    resolvePluginName,
    isAnonymousPlugin,
} from "./plugin.cp";

import {
    ErrorCode,
    ErrorDetail,
    makeRootPluginBooted,
    makeParentPluginLoaded,
    makePluginFailed,
} from "./errors.cp";
import { TimeTree } from "./time_tree.cp";
import {
    ContextPtr,
    PluginOpts,
    HookResult,
    PluginRecord,
} from "./plugin.cp";

/// Custom exposed hook key names (mirrors `opts.expose` in Avvio).
pub struct ExposeOptions {
    use_key: []const u8 = "use",
    after_key: []const u8 = "after",
    ready_key: []const u8 = "ready",
    on_close_key: []const u8 = "onClose",
    close_key: []const u8 = "close",
}

/// Configuration for `Boot.init` / `avvio()`.
pub struct BootOptions {
    autostart: bool = true,
    timeout: u64 = 0,
    expose: ExposeOptions = .{},
    server: ContextPtr = null,
    /// Optional monotonic clock override (in ms) for deterministic TimeTree profiling.
    clock_fn: (*const fn () i64)? = null,
}

/// Lifecycle events emitted by `Boot`.
pub enum EventKind {
    Start,
    PreReady,
    Close,
    PluginStart,
    PluginLoaded,
}

struct ReadyEntry {
    cb: *const fn (err_msg: ([]const u8)?, ctx: ContextPtr) void,
}

struct CloseEntry {
    cb: *const fn (ctx: ContextPtr) HookResult,
}

struct ListenerEntry {
    event: EventKind,
    cb: *const fn (event: EventKind, ctx: ContextPtr) void,
    once: bool,
    fired: bool = false,
}

/// Core Avvio plugin orchestrator: manages plugin DAG, encapsulation, `after` barriers,
/// `ready` queue, LIFO `onClose` hooks, events, and `TimeTree` boot profiling.
pub struct Boot {
    alloc: std.mem.Allocator,
    opts: BootOptions,
    server: ContextPtr,
    started: bool = false,
    booted: bool = false,
    closed: bool = false,
    closing: bool = false,
    plugin_tree: TimeTree,
    root: *PluginRecord,
    /// Stack of currently active plugins (index 0 is root, top is currently executing plugin).
    active_stack: std.ArrayList(*PluginRecord),
    ready_queue: std.ArrayList(ReadyEntry),
    close_hooks: std.ArrayList(CloseEntry),
    listeners: std.ArrayList(ListenerEntry),
    override_fn: (*const fn (parent_ctx: ContextPtr, plugin_name: []const u8, opts: PluginOpts) ContextPtr)? = null,
    last_err: ErrorDetail? = null,
    last_err_msg: ([]u8)? = null,
    next_plugin_id: u64 = 1,
    logical_clock_ms: i64 = 0,
    total_plugins_registered: usize = 0,
    total_plugins_loaded: usize = 0,

    pub static fn init(alloc: std.mem.Allocator, opts: BootOptions): !*Boot {
        let b = try unsafe { alloc.create(Boot) };
        errdefer { unsafe { alloc.destroy(b); } }

        let root_rec = try unsafe { alloc.create(PluginRecord) };
        errdefer { unsafe { alloc.destroy(root_rec); } }
        root_rec.* = PluginRecord{
            id: 0,
            kind: .Plugin,
            name: try unsafe { alloc.dupe(u8, "root") },
            parent_name: null,
            opts: PluginOpts{},
            is_after: false,
            timeout_ms: opts.timeout,
            children: std.ArrayList(*PluginRecord).empty,
        };

        let stack = ManagedVec<*PluginRecord>.init(alloc);
        try stack.push(root_rec);

        b.* = Boot{
            alloc: alloc,
            opts: opts,
            server: opts.server,
            plugin_tree: TimeTree.init(alloc),
            root: root_rec,
            active_stack: stack,
            ready_queue: std.ArrayList(ReadyEntry).empty,
            close_hooks: std.ArrayList(CloseEntry).empty,
            listeners: std.ArrayList(ListenerEntry).empty,
        };
        return b;
    }

    pub fn deinit(*_) {
        const alloc = _.alloc;
        _.clearLastError();
        _.active_stack.deinit(alloc);
        _.ready_queue.deinit(alloc);
        _.close_hooks.deinit(alloc);
        _.listeners.deinit(alloc);
        _.plugin_tree.deinit();
        _.root.deinit(alloc);
        unsafe { alloc.destroy(_.root); }
        unsafe { alloc.destroy(_); }
    }

    fn nowMs(*_): i64 {
        if (cfn := _.opts.clock_fn) {
            return cfn();
        }
        _.logical_clock_ms += 1;
        return _.logical_clock_ms;
    }

    fn clearLastError(*_) {
        if (_.last_err != null) {
            _.last_err.?.deinit(_.alloc);
            _.last_err = null;
        }
        if (msg := _.last_err_msg) {
            unsafe { _.alloc.free(msg); }
            _.last_err_msg = null;
        }
    }

    fn setLastError(*_, detail: ErrorDetail): !void {
        _.clearLastError();
        _.last_err_msg = try unsafe { _.alloc.dupe(u8, detail.detail) };
        _.last_err = detail;
    }

    /// Return the current error message string if any plugin or hook failed.
    pub fn lastError(): ([]const u8)? {
        return _.last_err_msg;
    }

    /// Return the current structured error code if any.
    pub fn lastErrorCode(): ErrorCode? {
        if (ed := _.last_err) return ed.code;
        return null;
    }

    /// Register a custom encapsulation override hook (e.g. Fastify child-instance cloning).
    pub fn setOverride(*_, fn_ptr: *const fn (parent_ctx: ContextPtr, plugin_name: []const u8, opts: PluginOpts) ContextPtr) {
        _.override_fn = fn_ptr;
    }

    /// Register a persistent event listener.
    pub fn on(*_, event: EventKind, cb: *const fn (event: EventKind, ctx: ContextPtr) void): !void {
        try _.listeners.append(_.alloc, ListenerEntry{
            event: event,
            cb: cb,
            once: false,
        });
    }

    /// Register a one-shot event listener.
    pub fn once(*_, event: EventKind, cb: *const fn (event: EventKind, ctx: ContextPtr) void): !void {
        try _.listeners.append(_.alloc, ListenerEntry{
            event: event,
            cb: cb,
            once: true,
        });
    }

    fn emit(*_, event: EventKind) {
        for (i of 0.._.listeners.items.len) {
            let entry = &_.listeners.items[i];
            if (entry.event == event and !entry.fired) {
                if (entry.once) entry.fired = true;
                entry.cb(event, _.server);
            }
        }
    }

    fn currentPlugin(): *PluginRecord {
        return _.active_stack.items[_.active_stack.items.len - 1];
    }

    /// Compute inherited child timeout budget (matches Avvio's `parent.timeout - (delta + 3)`).
    fn computeChildTimeout(*_, parent_loaded: bool, parent_timeout: u64, parent_start: i64): u64 {
        let timeout = _.opts.timeout;
        if (!parent_loaded and parent_timeout > 0) {
            const delta = _.nowMs() - parent_start;
            const spent: u64 = if (delta > 0) @intCast(delta + 3) else 3;
            timeout = if (parent_timeout > spent) parent_timeout - spent else 1;
        }
        return timeout;
    }

    /// Register a plugin to be loaded under the currently active parent plugin.
    pub fn use(*_, name: []const u8, plugin_fn: *const fn (ctx: ContextPtr, opts: PluginOpts) HookResult, opts: PluginOpts): !*Boot {
        if (_.booted) {
            const det = try makeRootPluginBooted(_.alloc);
            try _.setLastError(det);
            return error.RootPluginBooted;
        }
        const parent_idx = _.active_stack.items.len - 1;
        const parent_loaded = _.active_stack.items[parent_idx].loaded;
        const parent_timeout = _.active_stack.items[parent_idx].timeout_ms;
        const parent_start = _.active_stack.items[parent_idx].start_time_ms;
        if (parent_loaded) {
            const det = try makeParentPluginLoaded(_.alloc, name, _.active_stack.items[parent_idx].name);
            try _.setLastError(det);
            return error.ParentPluginLoaded;
        }

        const id = _.next_plugin_id;
        _.next_plugin_id += 1;
        const timeout = if (opts.timeout_ms > 0) opts.timeout_ms else _.computeChildTimeout(parent_loaded, parent_timeout, parent_start);
        const child = try PluginRecord.initPlugin(
            _.alloc,
            id,
            name,
            _.active_stack.items[parent_idx].name,
            plugin_fn,
            opts,
            timeout,
        );
        try _.active_stack.items[parent_idx].enqueue(_.alloc, child);
        _.total_plugins_registered += 1;
        return _;
    }

    /// Register an `after` barrier callback that runs after all previously registered
    /// sibling plugins complete, receiving any accumulated error and able to recover it.
    pub fn after(*_, after_fn: *const fn (err_msg: ([]const u8)?, ctx: ContextPtr) HookResult): !*Boot {
        if (_.booted) {
            const det = try makeRootPluginBooted(_.alloc);
            try _.setLastError(det);
            return error.RootPluginBooted;
        }
        const parent_idx = _.active_stack.items.len - 1;
        const parent_loaded = _.active_stack.items[parent_idx].loaded;
        const parent_timeout = _.active_stack.items[parent_idx].timeout_ms;
        const parent_start = _.active_stack.items[parent_idx].start_time_ms;
        if (parent_loaded) {
            const det = try makeParentPluginLoaded(_.alloc, "bound _after", _.active_stack.items[parent_idx].name);
            try _.setLastError(det);
            return error.ParentPluginLoaded;
        }

        const id = _.next_plugin_id;
        _.next_plugin_id += 1;
        const timeout = _.computeChildTimeout(parent_loaded, parent_timeout, parent_start);
        const rec = try PluginRecord.initAfter(_.alloc, id, _.active_stack.items[parent_idx].name, after_fn, timeout);
        try _.active_stack.items[parent_idx].enqueue(_.alloc, rec);
        return _;
    }

    /// Register a `ready` hook. If `autostart` is enabled and not yet started, triggers `start()`.
    /// If already booted, invokes the callback immediately with the boot error (or null).
    pub fn ready(*_, cb: *const fn (err_msg: ([]const u8)?, ctx: ContextPtr) void): !void {
        if (_.booted or (_.started and _.last_err != null)) {
            cb(_.last_err_msg, _.server);
            return;
        }
        try _.ready_queue.append(_.alloc, ReadyEntry{ cb: cb });
        if (_.opts.autostart and !_.started) {
            try _.start();
        }
    }

    /// Register an `onClose` hook. Hooks execute in LIFO (reverse registration) order on `close()`.
    pub fn onClose(*_, hook: *const fn (ctx: ContextPtr) HookResult): !*Boot {
        try _.close_hooks.append(_.alloc, CloseEntry{ cb: hook });
        return _;
    }

    /// Execute all `onClose` hooks in LIFO order and emit the `Close` event.
    pub fn close(*_, done_cb: (*const fn (err_msg: ([]const u8)?, ctx: ContextPtr) void)?): !void {
        if (_.closed) {
            if (cb := done_cb) cb(null, _.server);
            return;
        }
        if (!_.started) {
            try _.start();
        }
        _.closing = true;
        let close_err: ([]const u8)? = null;

        let i: usize = _.close_hooks.items.len;
        while (i > 0) {
            i -= 1;
            const res = _.close_hooks.items[i].cb(_.server);
            if (!res.ok and close_err == null) {
                close_err = res.err_msg ?? "onClose hook failed";
            }
        }

        _.closing = false;
        _.closed = true;
        _.emit(.Close);
        if (cb := done_cb) cb(close_err, _.server);
        if (close_err != null) return error.CloseFailed;
    }

    /// Boot the root plugin and all nested plugins in deterministic depth-first registration order.
    pub fn start(*_): !void {
        if (_.started) return;
        _.started = true;

        const root_start = _.nowMs();
        _.root.started = true;
        _.root.start_time_ms = root_start;
        _.root.state = .Executing;
        const root_node_id = try _.plugin_tree.start(null, _.root.name, root_start);
        _.root.time_node_id = try unsafe { _.alloc.dupe(u8, root_node_id) };

        try _.drainChildren(_.root, _.server);

        const root_stop = _.nowMs();
        _.root.stop_time_ms = root_stop;
        _.root.loaded = true;
        _.root.state = if (_.last_err == null) .Loaded else .Failed;
        if (nid := _.root.time_node_id) {
            _.plugin_tree.stop(nid, root_stop);
        }

        _.emit(.PreReady);

        if (_.last_err == null) {
            _.booted = true;
        }

        // Flush all queued ready callbacks
        for (i of 0.._.ready_queue.items.len) {
            _.ready_queue.items[i].cb(_.last_err_msg, _.server);
        }
        _.ready_queue.clearRetainingCapacity();

        _.emit(.Start);
    }

    fn drainChildren(*_, parent: *PluginRecord, parent_ctx: ContextPtr): !void {
        let idx: usize = 0;
        while (idx < parent.children.items.len) {
            let child = parent.children.items[idx];
            idx += 1;

            if (child.kind == .After) {
                const current_err = _.last_err_msg;
                if (afn := child.after_fn) {
                    // Clear error before invoking after() — if after() succeeds, error is recovered!
                    let saved_err: ([]u8)? = null;
                    if (ce := current_err) {
                        saved_err = try unsafe { _.alloc.dupe(u8, ce) };
                    }
                    defer if (se := saved_err) unsafe { _.alloc.free(se); }

                    const res = afn(saved_err, parent_ctx);
                    if (res.ok) {
                        _.clearLastError();
                    } else {
                        const msg = res.err_msg ?? "after hook failed";
                        const det = try makePluginFailed(_.alloc, child.name, msg);
                        try _.setLastError(det);
                    }
                }
                child.loaded = true;
                child.state = .Loaded;
                continue;
            }

            // Skip remaining non-after plugins if an unhandled error occurred
            if (_.last_err != null) {
                child.state = .Failed;
                continue;
            }

            try _.executePlugin(child, parent_ctx);
        }
    }

    fn executePlugin(*_, plugin: *PluginRecord, parent_ctx: ContextPtr): !void {
        const start_ms = _.nowMs();
        plugin.started = true;
        plugin.start_time_ms = start_ms;
        plugin.state = .Executing;

        const node_id = try _.plugin_tree.start(plugin.parent_name, plugin.name, start_ms);
        plugin.time_node_id = try unsafe { _.alloc.dupe(u8, node_id) };
        _.emit(.PluginStart);

        // Apply encapsulation override unless skip_override is set
        let plugin_ctx = parent_ctx;
        if (!plugin.opts.skip_override) {
            if (ov := _.override_fn) {
                plugin_ctx = ov(parent_ctx, plugin.name, plugin.opts);
            }
        }
        plugin.encapsulated_ctx = plugin_ctx;

        // Push onto active stack so nested `use()` / `after()` calls attach to this plugin
        try _.active_stack.append(_.alloc, plugin);
        let res = HookResult.success();
        if (efn := plugin.exec_fn) {
            res = efn(plugin_ctx, plugin.opts);
        }

        if (!res.ok) {
            const msg = res.err_msg ?? "plugin execution failed";
            const det = try makePluginFailed(_.alloc, plugin.name, msg);
            try _.setLastError(det);
            plugin.state = .Failed;
        } else {
            plugin.state = .LoadingChildren;
            try _.drainChildren(plugin, plugin_ctx);
        }

        // Pop active stack
        if (_.active_stack.items.len > 1) {
            * = _.active_stack.pop();
        }

        const stop_ms = _.nowMs();
        plugin.stop_time_ms = stop_ms;
        plugin.loaded = true;
        if (_.last_err == null) {
            plugin.state = .Loaded;
            _.total_plugins_loaded += 1;
        }
        if (nid := plugin.time_node_id) {
            _.plugin_tree.stop(nid, stop_ms);
        }
        _.emit(.PluginLoaded);
    }

    /// Pretty-print the hierarchical plugin boot timing tree.
    pub fn prettyPrint(alloc: std.mem.Allocator): ![]u8 {
        return _.plugin_tree.prettyPrint(alloc);
    }

    /// Serialize the plugin boot timing tree to JSON.
    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        return _.plugin_tree.toJson(alloc);
    }

    /// Total plugins registered via `use()`.
    pub fn pluginCount(): usize {
        return _.total_plugins_registered;
    }

    /// Total plugins that completed loading successfully.
    pub fn loadedCount(): usize {
        return _.total_plugins_loaded;
    }
}

/// Convenience factory matching `const app = avvio(server, opts)`.
pub fn avvio(alloc: std.mem.Allocator, opts: BootOptions): !*Boot {
    return Boot.init(alloc, opts);
}
