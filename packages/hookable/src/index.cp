// Source: npm/hookable@6.1.2 (https://github.com/unjs/hookable, MIT) | Upstream LOC: 257 -> CP LOC: 888 (345.5%)

const std = @import("std");

/// Function pointer type for a registered hook callback.
pub type HookCallbackFn = *const fn ((*anyopaque)?, []const []const u8) void;

/// A hook callback binding a function pointer with an optional opaque context pointer.
pub struct HookCallback {
    pub func: HookCallbackFn,
    pub ctx: (*anyopaque)? = null,
    /// When `true`, the hook is automatically removed right before invocation (`hookOnce`).
    pub once: bool = false,

    pub fn call(args: []const []const u8) {
        _.func(_.ctx, args);
    }

    pub fn eql(other: HookCallback) -> bool {
        return _.func == other.func && _.ctx == other.ctx;
    }
}

/// Spy event passed to `beforeEach` and `afterEach` listeners.
/// Mirrors `InferSpyEvent` in npm `hookable@6.1.2`.
pub struct HookSpyEvent {
    pub name: []const u8,
    pub args: []const []const u8,
    pub id: usize = 0,
    pub context_tag: ([]const u8)? = null,
}

/// Function pointer type for `beforeEach` / `afterEach` spy callbacks.
pub type SpyCallbackFn = *const fn ((*anyopaque)?, *HookSpyEvent) void;

/// Spy listener binding a function pointer with an optional context pointer.
pub struct SpyCallback {
    pub func: SpyCallbackFn,
    pub ctx: (*anyopaque)? = null,

    pub fn call(event: *HookSpyEvent) {
        _.func(_.ctx, event);
    }

    pub fn eql(other: SpyCallback) -> bool {
        return _.func == other.func && _.ctx == other.ctx;
    }
}

/// Options accepted by `Hookable.hook`.
pub struct HookOptions {
    /// Suppress deprecation warning when registering on a deprecated hook name.
    pub allowDeprecated: bool = false,
}

/// Deprecation metadata for a hook name (mirrors `DeprecatedHook` in npm `hookable@6.1.2`).
pub struct DeprecatedHook {
    pub to: []const u8,
    pub message: ([]const u8)? = null,
}

/// Entry used with `deprecateHooks`.
pub struct DeprecatedHookEntry {
    pub name: []const u8,
    pub deprecated: DeprecatedHook,
}

/// Flat hook entry pairing a colon-delimited hook name with a callback.
pub struct HookEntry {
    pub name: []const u8,
    pub callback: HookCallback,
}

/// Node in a nested hooks configuration tree (`NestedHooks`).
pub union(enum) NestedHookNode {
    callback: HookCallback,
    group: []const NestedHookEntry,
}

/// Entry in a nested hooks configuration tree passed to `flatHooks` / `addHooks` / `removeHooks`.
pub struct NestedHookEntry {
    pub key: []const u8,
    pub node: NestedHookNode,
}

/// Merged hook group returned by `mergeHooks`.
pub struct MergedHookGroup {
    pub name: []const u8,
    pub callbacks: []HookCallback,
}

/// Custom caller function signature accepted by `Hookable.callHookWith`.
pub type HookCallerFn = *const fn ([]const HookCallback, []const []const u8, []const u8) void;

/// Optional predicate function for `CreateDebuggerOptions.filterFn`.
pub type DebuggerFilterFn = *const fn ([]const u8) bool;

/// Handle returned by `hook` / `hookOnce` allowing clean unregistration.
pub struct HookUnregister {
    pub name: []const u8,
    pub callback: HookCallback,
}

/// Task wrapper mirroring `createTask` in npm `hookable@6.1.2`.
pub struct HookTask {
    pub name: []const u8,

    pub fn run(callback: HookCallback, args: []const []const u8) {
        callback.call(args);
    }
}

/// Create a named task wrapper (mirrors `createTask(name)` in npm `hookable@6.1.2`).
pub fn createTask(name: []const u8) -> HookTask {
    return HookTask{ .name = name };
}

fn flatHooksInto(
    allocator: std.mem.Allocator,
    entries: []const NestedHookEntry,
    out: *std.ArrayListUnmanaged(HookEntry),
    parent_name: ([]const u8)?,
) -> !void {
    let i: usize = 0;
    while (i < entries.len) {
        const entry = entries[i];
        let full_name: []u8 = undefined;
        if (p := parent_name) {
            full_name = try std.fmt.allocPrint(allocator, "{s}:{s}", .{ p, entry.key });
        } else {
            full_name = try allocator.dupe(u8, entry.key);
        }

        switch (entry.node) {
            .callback => |cb| {
                try out.append(allocator, HookEntry{
                    .name = full_name,
                    .callback = cb,
                });
            },
            .group => |children| {
                defer allocator.free(full_name);
                try flatHooksInto(allocator, children, out, full_name);
            },
        }
        i += 1;
    }
}

/// Flatten a nested hooks tree into colon-delimited `HookEntry` items
/// (e.g. `{ a: { b: fn } }` -> `"a:b"`).
/// Mirrors `flatHooks(configHooks, hooks, parentName)` in npm `hookable@6.1.2`.
pub fn flatHooks(allocator: std.mem.Allocator, configHooks: []const NestedHookEntry, parentName: ([]const u8)?) -> ![]HookEntry {
    let out: std.ArrayListUnmanaged(HookEntry) = .{};
    errdefer {
        let k: usize = 0;
        while (k < out.items.len) {
            allocator.free(out.items[k].name);
            k += 1;
        }
        out.deinit(allocator);
    }
    try flatHooksInto(allocator, configHooks, &out, parentName);
    return try out.toOwnedSlice(allocator);
}

/// Free a slice of `HookEntry` returned by `flatHooks`.
pub fn freeFlatHooks(allocator: std.mem.Allocator, entries: []HookEntry) {
    let i: usize = 0;
    while (i < entries.len) {
        allocator.free(entries[i].name);
        i += 1;
    }
    allocator.free(entries);
}

/// Merge multiple nested hook trees by flattening each and grouping callbacks
/// under the same hook name in registration order.
/// Mirrors `mergeHooks(...hooks)` in npm `hookable@6.1.2`.
pub fn mergeHooks(allocator: std.mem.Allocator, hookTrees: []const []const NestedHookEntry) -> ![]MergedHookGroup {
    let names: std.ArrayListUnmanaged([]u8) = .{};
    let lists: std.ArrayListUnmanaged(std.ArrayListUnmanaged(HookCallback)) = .{};
    errdefer {
        let k: usize = 0;
        while (k < names.items.len) {
            allocator.free(names.items[k]);
            lists.items[k].deinit(allocator);
            k += 1;
        }
        names.deinit(allocator);
        lists.deinit(allocator);
    }

    let t: usize = 0;
    while (t < hookTrees.len) {
        const flat = try flatHooks(allocator, hookTrees[t], null);
        defer freeFlatHooks(allocator, flat);

        let j: usize = 0;
        while (j < flat.len) {
            const item = flat[j];
            let found_idx: usize? = null;
            let m: usize = 0;
            while (m < names.items.len) {
                if (std.mem.eql(u8, names.items[m], item.name)) {
                    found_idx = m;
                    break;
                }
                m += 1;
            }
            if (idx := found_idx) {
                try lists.items[idx].append(allocator, item.callback);
            } else {
                const owned_name = try allocator.dupe(u8, item.name);
                errdefer allocator.free(owned_name);
                let cb_list: std.ArrayListUnmanaged(HookCallback) = .{};
                try cb_list.append(allocator, item.callback);
                try names.append(allocator, owned_name);
                try lists.append(allocator, cb_list);
            }
            j += 1;
        }
        t += 1;
    }

    let result: std.ArrayListUnmanaged(MergedHookGroup) = .{};
    errdefer {
        let k: usize = 0;
        while (k < result.items.len) {
            allocator.free(result.items[k].name);
            allocator.free(result.items[k].callbacks);
            k += 1;
        }
        result.deinit(allocator);
    }

    let i: usize = 0;
    while (i < names.items.len) {
        const cbs = try lists.items[i].toOwnedSlice(allocator);
        try result.append(allocator, MergedHookGroup{
            .name = names.items[i],
            .callbacks = cbs,
        });
        i += 1;
    }
    names.deinit(allocator);
    lists.deinit(allocator);

    return try result.toOwnedSlice(allocator);
}

/// Free a slice of `MergedHookGroup` returned by `mergeHooks`.
pub fn freeMergedHooks(allocator: std.mem.Allocator, groups: []MergedHookGroup) {
    let i: usize = 0;
    while (i < groups.len) {
        allocator.free(groups[i].name);
        allocator.free(groups[i].callbacks);
        i += 1;
    }
    allocator.free(groups);
}

/// Execute `tasks` sequentially using `func` (mirrors `serial(tasks, fn)` in npm `hookable@6.1.2`).
pub fn serial(tasks: []const []const u8, ctx: (*anyopaque)?, func: *const fn ((*anyopaque)?, []const u8) void) {
    let i: usize = 0;
    while (i < tasks.len) {
        func(ctx, tasks[i]);
        i += 1;
    }
}

/// Invoke a slice of hooks sequentially with `args` (mirrors `serialCaller`).
pub fn serialCaller(hooks: []const HookCallback, args: []const []const u8) {
    let i: usize = 0;
    while (i < hooks.len) {
        hooks[i].call(args);
        i += 1;
    }
}

/// Invoke a slice of hooks in parallel/batch order with `args` (mirrors `parallelCaller`).
pub fn parallelCaller(hooks: []const HookCallback, args: []const []const u8) {
    let i: usize = 0;
    while (i < hooks.len) {
        hooks[i].call(args);
        i += 1;
    }
}

/// Task-wrapped sequential hook caller (mirrors `serialTaskCaller`).
pub fn serialTaskCaller(hooks: []const HookCallback, args: []const []const u8, name: []const u8) {
    if (hooks.len == 0) {
        return;
    }
    const task = createTask(name);
    let i: usize = 0;
    while (i < hooks.len) {
        task.run(hooks[i], args);
        i += 1;
    }
}

/// Task-wrapped parallel hook caller (mirrors `parallelTaskCaller`).
pub fn parallelTaskCaller(hooks: []const HookCallback, args: []const []const u8, name: []const u8) {
    if (hooks.len == 0) {
        return;
    }
    const task = createTask(name);
    let i: usize = 0;
    while (i < hooks.len) {
        task.run(hooks[i], args);
        i += 1;
    }
}

/// Invoke every spy callback in `callbacks` with `event` (mirrors `callEachWith`).
pub fn callEachWith(callbacks: []const SpyCallback, event: *HookSpyEvent) {
    let i: usize = 0;
    while (i < callbacks.len) {
        callbacks[i].call(event);
        i += 1;
    }
}

struct HookBucket {
    name: []u8,
    callbacks: std.ArrayListUnmanaged(HookCallback),
}

struct DeprecatedRecord {
    name: []u8,
    to: []u8,
    message: ([]u8)?,
}

/// Full-featured hook registry supporting deprecation redirection, `hookOnce`,
/// nested `addHooks`/`removeHooks`, `beforeEach`/`afterEach` spies, and custom callers.
/// Mirrors `Hookable` class in npm `hookable@6.1.2`.
pub struct Hookable {
    allocator: std.mem.Allocator,
    buckets: std.ArrayListUnmanaged(HookBucket),
    before_spies: std.ArrayListUnmanaged(SpyCallback),
    after_spies: std.ArrayListUnmanaged(SpyCallback),
    deprecated_hooks: std.ArrayListUnmanaged(DeprecatedRecord),
    deprecated_messages: std.ArrayListUnmanaged([]u8),

    pub static fn init(allocator: std.mem.Allocator) -> Hookable {
        return Hookable{
            .allocator = allocator,
            .buckets = .{},
            .before_spies = .{},
            .after_spies = .{},
            .deprecated_hooks = .{},
            .deprecated_messages = .{},
        };
    }

    pub fn deinit(*_) {
        _.removeAllHooks();
        _.buckets.deinit(_.allocator);
        _.before_spies.deinit(_.allocator);
        _.after_spies.deinit(_.allocator);
        let i: usize = 0;
        while (i < _.deprecated_hooks.items.len) {
            _.allocator.free(_.deprecated_hooks.items[i].name);
            _.allocator.free(_.deprecated_hooks.items[i].to);
            if (m := _.deprecated_hooks.items[i].message) {
                _.allocator.free(m);
            }
            i += 1;
        }
        _.deprecated_hooks.deinit(_.allocator);
        let j: usize = 0;
        while (j < _.deprecated_messages.items.len) {
            _.allocator.free(_.deprecated_messages.items[j]);
            j += 1;
        }
        _.deprecated_messages.deinit(_.allocator);
    }

    fn findBucketIndex(name: []const u8) -> usize? {
        let i: usize = 0;
        while (i < _.buckets.items.len) {
            if (std.mem.eql(u8, _.buckets.items[i].name, name)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn findDeprecatedIndex(name: []const u8) -> usize? {
        let i: usize = 0;
        while (i < _.deprecated_hooks.items.len) {
            if (std.mem.eql(u8, _.deprecated_hooks.items[i].name, name)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn recordDeprecationMessage(*_, msg: []const u8) -> !void {
        let i: usize = 0;
        while (i < _.deprecated_messages.items.len) {
            if (std.mem.eql(u8, _.deprecated_messages.items[i], msg)) {
                return;
            }
            i += 1;
        }
        try _.deprecated_messages.append(_.allocator, try _.allocator.dupe(u8, msg));
    }

    /// Register `callback` under `name` (following deprecation chains).
    /// Mirrors `Hookable.prototype.hook(name, fn, options)`.
    pub fn hook(*_, name: []const u8, callback: HookCallback, options: HookOptions) -> !HookUnregister {
        if (name.len == 0) {
            return HookUnregister{ .name = name, .callback = callback };
        }
        const original_name = name;
        let target_name = name;
        let dep_idx: usize? = null;
        let hop: usize = 0;
        while (hop < 32) {
            if (d := _.findDeprecatedIndex(target_name)) {
                dep_idx = d;
                target_name = _.deprecated_hooks.items[d].to;
                hop += 1;
            } else {
                break;
            }
        }

        if (d := dep_idx) {
            if (!options.allowDeprecated) {
                const dep = _.deprecated_hooks.items[d];
                if (m := dep.message) {
                    try _.recordDeprecationMessage(m);
                } else {
                    const msg = try std.fmt.allocPrint(
                        _.allocator,
                        "{s} hook has been deprecated, please use {s}",
                        .{ original_name, dep.to },
                    );
                    defer _.allocator.free(msg);
                    try _.recordDeprecationMessage(msg);
                }
            }
        }

        if (b_idx := _.findBucketIndex(target_name)) {
            try _.buckets.items[b_idx].callbacks.append(_.allocator, callback);
            return HookUnregister{ .name = _.buckets.items[b_idx].name, .callback = callback };
        }

        const owned_name = try _.allocator.dupe(u8, target_name);
        errdefer _.allocator.free(owned_name);
        let cbs: std.ArrayListUnmanaged(HookCallback) = .{};
        try cbs.append(_.allocator, callback);
        try _.buckets.append(_.allocator, HookBucket{
            .name = owned_name,
            .callbacks = cbs,
        });
        return HookUnregister{ .name = owned_name, .callback = callback };
    }

    /// Register a callback that fires at most once and then unregisters itself.
    /// Mirrors `Hookable.prototype.hookOnce(name, fn)`.
    pub fn hookOnce(*_, name: []const u8, callback: HookCallback) -> !HookUnregister {
        const once_cb = HookCallback{
            .func = callback.func,
            .ctx = callback.ctx,
            .once = true,
        };
        return _.hook(name, once_cb, HookOptions{});
    }

    /// Remove a specific callback from `name` (mirrors `Hookable.prototype.removeHook`).
    pub fn removeHook(*_, name: []const u8, callback: HookCallback) {
        const b_idx = _.findBucketIndex(name);
        if (b_idx == null) {
            return;
        }
        const idx = b_idx.?;
        let i: usize = 0;
        while (i < _.buckets.items[idx].callbacks.items.len) {
            if (_.buckets.items[idx].callbacks.items[i].eql(callback)) {
                * = _.buckets.items[idx].callbacks.orderedRemove(i);
                break;
            }
            i += 1;
        }
        if (_.buckets.items[idx].callbacks.items.len == 0) {
            _.allocator.free(_.buckets.items[idx].name);
            _.buckets.items[idx].callbacks.deinit(_.allocator);
            * = _.buckets.orderedRemove(idx);
        }
    }

    /// Remove a hook using the handle returned by `hook` / `hookOnce`.
    pub fn unregister(*_, handle: HookUnregister) {
        _.removeHook(handle.name, handle.callback);
    }

    /// Remove all callbacks registered under `name` (mirrors `Hookable.prototype.clearHook`).
    pub fn clearHook(*_, name: []const u8) {
        if (b_idx := _.findBucketIndex(name)) {
            _.allocator.free(_.buckets.items[b_idx].name);
            _.buckets.items[b_idx].callbacks.deinit(_.allocator);
            * = _.buckets.orderedRemove(b_idx);
        }
    }

    /// Mark `name` as deprecated, redirecting existing and future listeners to `deprecated.to`.
    /// Mirrors `Hookable.prototype.deprecateHook(name, deprecated)`.
    pub fn deprecateHook(*_, name: []const u8, deprecated: DeprecatedHook) -> !void {
        const owned_to = try _.allocator.dupe(u8, deprecated.to);
        errdefer _.allocator.free(owned_to);
        let owned_msg: ([]u8)? = null;
        if (m := deprecated.message) {
            owned_msg = try _.allocator.dupe(u8, m);
        }
        errdefer {
            if (m := owned_msg) {
                _.allocator.free(m);
            }
        }

        if (idx := _.findDeprecatedIndex(name)) {
            _.allocator.free(_.deprecated_hooks.items[idx].to);
            if (old_m := _.deprecated_hooks.items[idx].message) {
                _.allocator.free(old_m);
            }
            _.deprecated_hooks.items[idx].to = owned_to;
            _.deprecated_hooks.items[idx].message = owned_msg;
        } else {
            const owned_name = try _.allocator.dupe(u8, name);
            errdefer _.allocator.free(owned_name);
            try _.deprecated_hooks.append(_.allocator, DeprecatedRecord{
                .name = owned_name,
                .to = owned_to,
                .message = owned_msg,
            });
        }

        // Re-register any existing callbacks under the new target name
        if (b_idx := _.findBucketIndex(name)) {
            const existing = try _.allocator.dupe(HookCallback, _.buckets.items[b_idx].callbacks.items);
            defer _.allocator.free(existing);
            _.clearHook(name);
            let i: usize = 0;
            while (i < existing.len) {
                * = try _.hook(name, existing[i], HookOptions{});
                i += 1;
            }
        }
    }

    /// Deprecate multiple hooks at once (mirrors `Hookable.prototype.deprecateHooks`).
    pub fn deprecateHooks(*_, entries: []const DeprecatedHookEntry) -> !void {
        let i: usize = 0;
        while (i < entries.len) {
            try _.deprecateHook(entries[i].name, entries[i].deprecated);
            i += 1;
        }
    }

    /// Flatten and register a nested hook tree (mirrors `Hookable.prototype.addHooks`).
    pub fn addHooks(*_, configHooks: []const NestedHookEntry) -> ![]HookUnregister {
        const flat = try flatHooks(_.allocator, configHooks, null);
        defer freeFlatHooks(_.allocator, flat);

        let handles: std.ArrayListUnmanaged(HookUnregister) = .{};
        errdefer handles.deinit(_.allocator);

        let i: usize = 0;
        while (i < flat.len) {
            const h = try _.hook(flat[i].name, flat[i].callback, HookOptions{});
            try handles.append(_.allocator, h);
            i += 1;
        }
        return try handles.toOwnedSlice(_.allocator);
    }

    /// Flatten and remove all callbacks in a nested hook tree (mirrors `Hookable.prototype.removeHooks`).
    pub fn removeHooks(*_, configHooks: []const NestedHookEntry) -> !void {
        const flat = try flatHooks(_.allocator, configHooks, null);
        defer freeFlatHooks(_.allocator, flat);

        let i: usize = 0;
        while (i < flat.len) {
            _.removeHook(flat[i].name, flat[i].callback);
            i += 1;
        }
    }

    /// Remove all registered hooks across every hook name (mirrors `Hookable.prototype.removeAllHooks`).
    pub fn removeAllHooks(*_) {
        let i: usize = 0;
        while (i < _.buckets.items.len) {
            _.allocator.free(_.buckets.items[i].name);
            _.buckets.items[i].callbacks.deinit(_.allocator);
            i += 1;
        }
        _.buckets.clearRetainingCapacity();
    }

    /// Invoke all hooks for `name` sequentially (mirrors `Hookable.prototype.callHook`).
    pub fn callHook(*_, name: []const u8, args: []const []const u8) -> !void {
        try _.callHookWith(serialTaskCaller, name, args);
    }

    /// Invoke all hooks for `name` using `parallelTaskCaller` (mirrors `Hookable.prototype.callHookParallel`).
    pub fn callHookParallel(*_, name: []const u8, args: []const []const u8) -> !void {
        try _.callHookWith(parallelTaskCaller, name, args);
    }

    /// Invoke hooks for `name` using a custom `caller` function, firing `beforeEach` and `afterEach` spies.
    /// Mirrors `Hookable.prototype.callHookWith(caller, name, args)`.
    pub fn callHookWith(*_, caller: HookCallerFn, name: []const u8, args: []const []const u8) -> !void {
        let event = HookSpyEvent{
            .name = name,
            .args = args,
            .id = 0,
            .context_tag = null,
        };
        if (_.before_spies.items.len > 0) {
            const before_snap = try _.allocator.dupe(SpyCallback, _.before_spies.items);
            defer _.allocator.free(before_snap);
            callEachWith(before_snap, &event);
        }

        let snapshot: ([]HookCallback)? = null;
        if (b_idx := _.findBucketIndex(name)) {
            snapshot = try _.allocator.dupe(HookCallback, _.buckets.items[b_idx].callbacks.items);
            // Remove any `once` hooks before invoking them (matching `hookOnce` semantics)
            let k: usize = 0;
            while (k < _.buckets.items[b_idx].callbacks.items.len) {
                if (_.buckets.items[b_idx].callbacks.items[k].once) {
                    * = _.buckets.items[b_idx].callbacks.orderedRemove(k);
                } else {
                    k += 1;
                }
            }
            if (_.buckets.items[b_idx].callbacks.items.len == 0) {
                _.allocator.free(_.buckets.items[b_idx].name);
                _.buckets.items[b_idx].callbacks.deinit(_.allocator);
                * = _.buckets.orderedRemove(b_idx);
            }
        }
        defer {
            if (snap := snapshot) {
                _.allocator.free(snap);
            }
        }

        if (snap := snapshot) {
            caller(snap, args, name);
        } else {
            const empty_hooks: [0]HookCallback = [];
            caller(&empty_hooks, args, name);
        }

        if (_.after_spies.items.len > 0) {
            const after_snap = try _.allocator.dupe(SpyCallback, _.after_spies.items);
            defer _.allocator.free(after_snap);
            callEachWith(after_snap, &event);
        }
    }

    /// Register a spy invoked before every hook call (mirrors `Hookable.prototype.beforeEach`).
    pub fn beforeEach(*_, spy: SpyCallback) -> !void {
        try _.before_spies.append(_.allocator, spy);
    }

    /// Unregister a previously added `beforeEach` spy.
    pub fn removeBeforeEach(*_, spy: SpyCallback) {
        let i: usize = 0;
        while (i < _.before_spies.items.len) {
            if (_.before_spies.items[i].eql(spy)) {
                * = _.before_spies.orderedRemove(i);
                return;
            }
            i += 1;
        }
    }

    /// Register a spy invoked after every hook call (mirrors `Hookable.prototype.afterEach`).
    pub fn afterEach(*_, spy: SpyCallback) -> !void {
        try _.after_spies.append(_.allocator, spy);
    }

    /// Unregister a previously added `afterEach` spy.
    pub fn removeAfterEach(*_, spy: SpyCallback) {
        let i: usize = 0;
        while (i < _.after_spies.items.len) {
            if (_.after_spies.items[i].eql(spy)) {
                * = _.after_spies.orderedRemove(i);
                return;
            }
            i += 1;
        }
    }

    /// Return the number of callbacks currently registered for `name`.
    pub fn hookCount(name: []const u8) -> usize {
        if (b_idx := _.findBucketIndex(name)) {
            return _.buckets.items[b_idx].callbacks.items.len;
        }
        return 0;
    }

    /// Return the number of unique deprecation warnings recorded so far.
    pub fn deprecationWarningCount() -> usize {
        return _.deprecated_messages.items.len;
    }
}

/// Factory function creating a new `Hookable` instance (mirrors `createHooks()` in npm `hookable@6.1.2`).
pub fn createHooks(allocator: std.mem.Allocator) -> Hookable {
    return Hookable.init(allocator);
}

/// Minimal lightweight hook registry without spies or deprecation tracking.
/// Mirrors `HookableCore` class in npm `hookable@6.1.2`.
pub struct HookableCore {
    allocator: std.mem.Allocator,
    buckets: std.ArrayListUnmanaged(HookBucket),

    pub static fn init(allocator: std.mem.Allocator) -> HookableCore {
        return HookableCore{
            .allocator = allocator,
            .buckets = .{},
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.buckets.items.len) {
            _.allocator.free(_.buckets.items[i].name);
            _.buckets.items[i].callbacks.deinit(_.allocator);
            i += 1;
        }
        _.buckets.deinit(_.allocator);
    }

    fn findBucketIndex(name: []const u8) -> usize? {
        let i: usize = 0;
        while (i < _.buckets.items.len) {
            if (std.mem.eql(u8, _.buckets.items[i].name, name)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn hook(*_, name: []const u8, callback: HookCallback) -> !HookUnregister {
        if (name.len == 0) {
            return HookUnregister{ .name = name, .callback = callback };
        }
        if (b_idx := _.findBucketIndex(name)) {
            try _.buckets.items[b_idx].callbacks.append(_.allocator, callback);
            return HookUnregister{ .name = _.buckets.items[b_idx].name, .callback = callback };
        }
        const owned_name = try _.allocator.dupe(u8, name);
        errdefer _.allocator.free(owned_name);
        let cbs: std.ArrayListUnmanaged(HookCallback) = .{};
        try cbs.append(_.allocator, callback);
        try _.buckets.append(_.allocator, HookBucket{
            .name = owned_name,
            .callbacks = cbs,
        });
        return HookUnregister{ .name = owned_name, .callback = callback };
    }

    pub fn removeHook(*_, name: []const u8, callback: HookCallback) {
        const b_idx = _.findBucketIndex(name);
        if (b_idx == null) {
            return;
        }
        const idx = b_idx.?;
        let i: usize = 0;
        while (i < _.buckets.items[idx].callbacks.items.len) {
            if (_.buckets.items[idx].callbacks.items[i].eql(callback)) {
                * = _.buckets.items[idx].callbacks.orderedRemove(i);
                break;
            }
            i += 1;
        }
        if (_.buckets.items[idx].callbacks.items.len == 0) {
            _.allocator.free(_.buckets.items[idx].name);
            _.buckets.items[idx].callbacks.deinit(_.allocator);
            * = _.buckets.orderedRemove(idx);
        }
    }

    pub fn callHook(name: []const u8, args: []const []const u8) -> !void {
        const b_idx = _.findBucketIndex(name);
        if (b_idx == null) {
            return;
        }
        const snapshot = try _.allocator.dupe(HookCallback, _.buckets.items[b_idx.?].callbacks.items);
        defer _.allocator.free(snapshot);
        serialCaller(snapshot, args);
    }
}

/// Options for `createDebugger` (mirrors `CreateDebuggerOptions` in npm `hookable@6.1.2`).
pub struct CreateDebuggerOptions {
    pub tag: ([]const u8)? = null,
    pub inspect: bool = false,
    pub group: bool = false,
    pub filterPrefix: ([]const u8)? = null,
    pub filterFn: DebuggerFilterFn? = null,
}

/// Active debugger attached to a `Hookable` instance.
pub struct HookDebugger {
    allocator: std.mem.Allocator,
    hooks: *Hookable,
    options: CreateDebuggerOptions,
    pub before_count: usize = 0,
    pub after_count: usize = 0,
    pub closed: bool = false,

    fn matchesFilter(name: []const u8) -> bool {
        if (prefix := _.options.filterPrefix) {
            return std.mem.startsWith(u8, name, prefix);
        }
        if (f := _.options.filterFn) {
            return f(name);
        }
        return true;
    }

    /// Stop debugging and detach listeners from `hooks`.
    pub fn close(*_) {
        if (_.closed) {
            return;
        }
        _.hooks.removeBeforeEach(SpyCallback{ .func = debugBeforeSpy, .ctx = _ });
        _.hooks.removeAfterEach(SpyCallback{ .func = debugAfterSpy, .ctx = _ });
        _.closed = true;
    }

    pub fn destroy(*_) {
        _.close();
        _.allocator.destroy(_);
    }
}

fn debugBeforeSpy(ctx: (*anyopaque)?, event: *HookSpyEvent) {
    if (ctx == null) {
        return;
    }
    let dbg: *HookDebugger = unsafe { @ptrCast(@alignCast(ctx.?)) };
    if (!dbg.matchesFilter(event.name)) {
        return;
    }
    event.id = dbg.before_count;
    dbg.before_count += 1;
}

fn debugAfterSpy(ctx: (*anyopaque)?, event: *HookSpyEvent) {
    if (ctx == null) {
        return;
    }
    let dbg: *HookDebugger = unsafe { @ptrCast(@alignCast(ctx.?)) };
    if (!dbg.matchesFilter(event.name)) {
        return;
    }
    dbg.after_count += 1;
}

/// Attach a hook timing/tracing debugger to `hooks` (mirrors `createDebugger(hooks, options)`).
pub fn createDebugger(allocator: std.mem.Allocator, hooks: *Hookable, options: CreateDebuggerOptions) -> !*HookDebugger {
    let dbg = try allocator.create(HookDebugger);
    dbg.* = HookDebugger{
        .allocator = allocator,
        .hooks = hooks,
        .options = options,
    };
    errdefer allocator.destroy(dbg);
    try hooks.beforeEach(SpyCallback{ .func = debugBeforeSpy, .ctx = dbg });
    try hooks.afterEach(SpyCallback{ .func = debugAfterSpy, .ctx = dbg });
    return dbg;
}
