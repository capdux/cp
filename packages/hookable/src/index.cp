// Source: npm/hookable@6.1.2 (https://github.com/unjs/hookable, MIT) | Upstream LOC: 257 -> CP LOC: 273 (106.2%)
const std = @import("std");
import { ManagedVec } from "cap:col";

pub type HookCallbackFn = *const fn ((*anyopaque)?, []const []const u8) void;
pub type SpyCallbackFn = *const fn ((*anyopaque)?, *HookSpyEvent) void;
pub type HookCallerFn = *const fn ([]const HookCallback, []const []const u8, []const u8) void;
pub type DebuggerFilterFn = *const fn ([]const u8) bool;
pub struct HookCallback {
    pub func: HookCallbackFn, pub ctx: (*anyopaque)? = null, pub once: bool = false,
    pub fn call(args: []const []const u8) { _.func(_.ctx, args); }
    pub fn eql(other: HookCallback) -> bool { return _.func == other.func && _.ctx == other.ctx; }
}
pub struct HookSpyEvent { pub name: []const u8, pub args: []const []const u8, pub id: usize = 0, pub context_tag: ([]const u8)? = null }
pub struct SpyCallback {
    pub func: SpyCallbackFn, pub ctx: (*anyopaque)? = null,
    pub fn call(event: *HookSpyEvent) { _.func(_.ctx, event); }
    pub fn eql(other: SpyCallback) -> bool { return _.func == other.func && _.ctx == other.ctx; }
}
pub struct HookOptions { pub allowDeprecated: bool = false }
pub struct DeprecatedHook { pub to: []const u8, pub message: ([]const u8)? = null }
pub struct DeprecatedHookEntry { pub name: []const u8, pub deprecated: DeprecatedHook }
pub struct HookEntry { pub name: []const u8, pub callback: HookCallback }
pub union(enum) NestedHookNode { callback: HookCallback, group: []const NestedHookEntry }
pub struct NestedHookEntry { pub key: []const u8, pub node: NestedHookNode }
pub struct MergedHookGroup { pub name: []const u8, pub callbacks: []HookCallback }
pub struct HookUnregister { pub name: []const u8, pub callback: HookCallback }
pub struct HookTask {
    pub name: []const u8,
    pub fn run(callback: HookCallback, args: []const []const u8) { callback.call(args); }
}
pub fn createTask(name: []const u8) -> HookTask { return HookTask{ .name = name }; }
fn flatHooksInto(alloc: std.mem.Allocator, entries: []const NestedHookEntry, out: *std.ArrayListUnmanaged(HookEntry), parent: ([]const u8)?) -> !void {
    for (entry of entries) {
        const full = if (p := parent) try std.fmt.allocPrint(alloc, "{s}:{s}", .{ p, entry.key }) else try unsafe { alloc.dupe(u8, entry.key) };
        switch (entry.node) {
            .callback => |cb| try out.append(alloc, HookEntry{ .name = full, .callback = cb }),
            .group => |children| { defer unsafe { alloc.free(full); } try flatHooksInto(alloc, children, out, full); },
        }
    }
}
pub fn flatHooks(allocator: std.mem.Allocator, configHooks: []const NestedHookEntry, parentName: ([]const u8)?) -> ![]HookEntry {
    let out: std.ArrayListUnmanaged(HookEntry) = .empty;
    errdefer { for (e of out.items) unsafe { allocator.free(e.name); } out.deinit(allocator); }
    try flatHooksInto(allocator, configHooks, &out, parentName);
    return out.toOwnedSlice(allocator);
}
pub fn freeFlatHooks(allocator: std.mem.Allocator, entries: []HookEntry) {
    for (e of entries) unsafe { allocator.free(e.name); }
    unsafe { allocator.free(entries); }
}
pub fn mergeHooks(allocator: std.mem.Allocator, hookTrees: []const []const NestedHookEntry) -> ![]MergedHookGroup {
    let buckets = ManagedVec<HookBucket>.init(allocator);
    errdefer { for (i of 0..buckets.items.len) { unsafe { allocator.free(buckets.items[i].name); } buckets.items[i].callbacks.deinit(allocator); } buckets.deinit(); }
    for (tree of hookTrees) {
        const flat = try flatHooks(allocator, tree, null);
        defer freeFlatHooks(allocator, flat);
        for (item of flat) {
            let found: usize? = null;
            for (m of 0..buckets.items.len) if (std.mem.eql(u8, buckets.items[m].name, item.name)) { found = m; break; }
            if (idx := found) { try buckets.items[idx].callbacks.append(allocator, item.callback); } else {
                const name = try unsafe { allocator.dupe(u8, item.name) };
                errdefer { unsafe { allocator.free(name); } }
                let cbs = ManagedVec<HookCallback>.init(allocator);
                try cbs.push(item.callback);
                try buckets.push(HookBucket{ .name = name, .callbacks = cbs });
            }
        }
    }
    let result: std.ArrayListUnmanaged(MergedHookGroup) = .empty;
    errdefer { for (g of result.items) { unsafe { allocator.free(g.name); } unsafe { allocator.free(g.callbacks); } } result.deinit(allocator); }
    for (i of 0..buckets.items.len) try result.append(allocator, MergedHookGroup{ .name = buckets.items[i].name, .callbacks = try buckets.items[i].callbacks.toOwnedSlice(allocator) });
    buckets.deinit();
    return result.toOwnedSlice(allocator);
}
pub fn freeMergedHooks(allocator: std.mem.Allocator, groups: []MergedHookGroup) {
    for (g of groups) { unsafe { allocator.free(g.name); } unsafe { allocator.free(g.callbacks); } }
    unsafe { allocator.free(groups); }
}
pub fn serial(tasks: []const []const u8, ctx: (*anyopaque)?, func: *const fn ((*anyopaque)?, []const u8) void) { for (t of tasks) func(ctx, t); }
pub fn serialCaller(hooks: []const HookCallback, args: []const []const u8) { for (h of hooks) h.call(args); }
pub fn parallelCaller(hooks: []const HookCallback, args: []const []const u8) { for (h of hooks) h.call(args); }
pub fn serialTaskCaller(hooks: []const HookCallback, args: []const []const u8, name: []const u8) {
    if (hooks.len == 0) return;
    const task = createTask(name);
    for (h of hooks) task.run(h, args);
}
pub fn parallelTaskCaller(hooks: []const HookCallback, args: []const []const u8, name: []const u8) { serialTaskCaller(hooks, args, name); }
pub fn callEachWith(callbacks: []const SpyCallback, event: *HookSpyEvent) { for (cb of callbacks) cb.call(event); }
struct HookBucket { name: []u8, callbacks: std.ArrayListUnmanaged(HookCallback) }
struct DeprecatedRecord { name: []u8, to: []u8, message: ([]u8)? }
pub struct Hookable {
    allocator: std.mem.Allocator,
    buckets: std.ArrayListUnmanaged(HookBucket),
    before_spies: std.ArrayListUnmanaged(SpyCallback),
    after_spies: std.ArrayListUnmanaged(SpyCallback),
    deprecated_hooks: std.ArrayListUnmanaged(DeprecatedRecord),
    deprecated_messages: std.ArrayListUnmanaged([]u8),
    pub static fn init(allocator: std.mem.Allocator) -> Hookable {
        return Hookable{ .allocator = allocator, .buckets = .empty, .before_spies = .empty, .after_spies = .empty, .deprecated_hooks = .empty, .deprecated_messages = .empty };
    }
    pub fn deinit(*_) {
        _.removeAllHooks();
        _.buckets.deinit(_.allocator);
        _.before_spies.deinit(_.allocator);
        _.after_spies.deinit(_.allocator);
        for (d of _.deprecated_hooks.items) { unsafe { _.allocator.free(d.name); } unsafe { _.allocator.free(d.to); } if (m := d.message) unsafe { _.allocator.free(m); } }
        _.deprecated_hooks.deinit(_.allocator);
        for (m of _.deprecated_messages.items) unsafe { _.allocator.free(m); }
        _.deprecated_messages.deinit(_.allocator);
    }
    fn findBucketIndex(name: []const u8) -> usize? {
        for (i of 0.._.buckets.items.len) if (std.mem.eql(u8, _.buckets.items[i].name, name)) return i;
        return null;
    }
    fn findDeprecatedIndex(name: []const u8) -> usize? {
        for (i of 0.._.deprecated_hooks.items.len) if (std.mem.eql(u8, _.deprecated_hooks.items[i].name, name)) return i;
        return null;
    }
    fn recordDeprecationMessage(*_, msg: []const u8) -> !void {
        for (m of _.deprecated_messages.items) if (std.mem.eql(u8, m, msg)) return;
        try _.deprecated_messages.append(_.allocator, try unsafe { _.allocator.dupe(u8, msg) });
    }
    pub fn hook(*_, name: []const u8, callback: HookCallback, options: HookOptions) -> !HookUnregister {
        if (name.len == 0) return HookUnregister{ .name = name, .callback = callback };
        let target = name;
        let dep_idx: usize? = null;
        for (_hop of 0..32) { if (d := _.findDeprecatedIndex(target)) { dep_idx = d; target = _.deprecated_hooks.items[d].to; } else break; }
        if (d := dep_idx) {
            if (!options.allowDeprecated) {
                const dep = _.deprecated_hooks.items[d];
                if (m := dep.message) { try _.recordDeprecationMessage(m); } else {
                    const msg = try std.fmt.allocPrint(_.allocator, "{s} hook has been deprecated, please use {s}", .{ name, dep.to });
                    defer { unsafe { _.allocator.free(msg); } }
                    try _.recordDeprecationMessage(msg);
                }
            }
        }
        if (b_idx := _.findBucketIndex(target)) {
            try _.buckets.items[b_idx].callbacks.append(_.allocator, callback);
            return HookUnregister{ .name = _.buckets.items[b_idx].name, .callback = callback };
        }
        const owned = try unsafe { _.allocator.dupe(u8, target) };
        errdefer { unsafe { _.allocator.free(owned); } }
        let cbs = ManagedVec<HookCallback>.init(_.allocator);
        try cbs.push(callback);
        try _.buckets.append(_.allocator, HookBucket{ .name = owned, .callbacks = cbs });
        return HookUnregister{ .name = owned, .callback = callback };
    }
    pub fn hookOnce(*_, name: []const u8, callback: HookCallback) -> !HookUnregister {
        return _.hook(name, HookCallback{ .func = callback.func, .ctx = callback.ctx, .once = true }, HookOptions{});
    }
    pub fn removeHook(*_, name: []const u8, callback: HookCallback) {
        const idx = _.findBucketIndex(name) orelse return;
        for (i of 0.._.buckets.items[idx].callbacks.items.len) {
            if (_.buckets.items[idx].callbacks.items[i].eql(callback)) { * = _.buckets.items[idx].callbacks.orderedRemove(i); break; }
        }
        if (_.buckets.items[idx].callbacks.items.len == 0) _.clearBucketAt(idx);
    }
    fn clearBucketAt(*_, idx: usize) {
        unsafe { _.allocator.free(_.buckets.items[idx].name); }
        _.buckets.items[idx].callbacks.deinit(_.allocator);
        * = _.buckets.orderedRemove(idx);
    }
    pub fn unregister(*_, handle: HookUnregister) { _.removeHook(handle.name, handle.callback); }
    pub fn clearHook(*_, name: []const u8) { if (idx := _.findBucketIndex(name)) _.clearBucketAt(idx); }
    pub fn deprecateHook(*_, name: []const u8, deprecated: DeprecatedHook) -> !void {
        const owned_to = try unsafe { _.allocator.dupe(u8, deprecated.to) };
        errdefer { unsafe { _.allocator.free(owned_to); } }
        const owned_msg: ([]u8)? = if (m := deprecated.message) try unsafe { _.allocator.dupe(u8, m) } else null;
        errdefer if (m := owned_msg) unsafe { _.allocator.free(m); }
        if (idx := _.findDeprecatedIndex(name)) {
            unsafe { _.allocator.free(_.deprecated_hooks.items[idx].to); }
            if (old_m := _.deprecated_hooks.items[idx].message) unsafe { _.allocator.free(old_m); }
            _.deprecated_hooks.items[idx].to = owned_to;
            _.deprecated_hooks.items[idx].message = owned_msg;
        } else {
            const owned_name = try unsafe { _.allocator.dupe(u8, name) };
            errdefer { unsafe { _.allocator.free(owned_name); } }
            try _.deprecated_hooks.append(_.allocator, DeprecatedRecord{ .name = owned_name, .to = owned_to, .message = owned_msg });
        }
        if (b_idx := _.findBucketIndex(name)) {
            const existing = try unsafe { _.allocator.dupe(HookCallback, _.buckets.items[b_idx].callbacks.items) };
            defer { unsafe { _.allocator.free(existing); } }
            _.clearBucketAt(b_idx);
            for (cb of existing) * = try _.hook(name, cb, HookOptions{});
        }
    }
    pub fn deprecateHooks(*_, entries: []const DeprecatedHookEntry) -> !void { for (e of entries) try _.deprecateHook(e.name, e.deprecated); }
    pub fn addHooks(*_, configHooks: []const NestedHookEntry) -> ![]HookUnregister {
        const flat = try flatHooks(_.allocator, configHooks, null);
        defer freeFlatHooks(_.allocator, flat);
        let handles: std.ArrayListUnmanaged(HookUnregister) = .empty;
        errdefer handles.deinit(_.allocator);
        for (item of flat) try handles.append(_.allocator, try _.hook(item.name, item.callback, HookOptions{}));
        return handles.toOwnedSlice(_.allocator);
    }
    pub fn removeHooks(*_, configHooks: []const NestedHookEntry) -> !void {
        const flat = try flatHooks(_.allocator, configHooks, null);
        defer freeFlatHooks(_.allocator, flat);
        for (item of flat) _.removeHook(item.name, item.callback);
    }
    pub fn removeAllHooks(*_) {
        for (i of 0.._.buckets.items.len) { unsafe { _.allocator.free(_.buckets.items[i].name); } _.buckets.items[i].callbacks.deinit(_.allocator); }
        _.buckets.clearRetainingCapacity();
    }
    pub fn callHook(*_, name: []const u8, args: []const []const u8) -> !void { try _.callHookWith(serialTaskCaller, name, args); }
    pub fn callHookParallel(*_, name: []const u8, args: []const []const u8) -> !void { try _.callHookWith(parallelTaskCaller, name, args); }
    pub fn callHookWith(*_, caller: HookCallerFn, name: []const u8, args: []const []const u8) -> !void {
        let event = HookSpyEvent{ .name = name, .args = args };
        if (_.before_spies.items.len > 0) { const snap = try unsafe { _.allocator.dupe(SpyCallback, _.before_spies.items) }; defer unsafe { _.allocator.free(snap); } callEachWith(snap, &event); }
        let snapshot: ([]HookCallback)? = null;
        if (b_idx := _.findBucketIndex(name)) {
            snapshot = try unsafe { _.allocator.dupe(HookCallback, _.buckets.items[b_idx].callbacks.items) };
            let k: usize = 0;
            while (k < _.buckets.items[b_idx].callbacks.items.len) {
                if (_.buckets.items[b_idx].callbacks.items[k].once) * = _.buckets.items[b_idx].callbacks.orderedRemove(k) else k += 1;
            }
            if (_.buckets.items[b_idx].callbacks.items.len == 0) _.clearBucketAt(b_idx);
        }
        defer if (snap := snapshot) unsafe { _.allocator.free(snap); }
        if (snap := snapshot) caller(snap, args, name) else { const empty: [0]HookCallback = []; caller(&empty, args, name); }
        if (_.after_spies.items.len > 0) { const snap = try unsafe { _.allocator.dupe(SpyCallback, _.after_spies.items) }; defer unsafe { _.allocator.free(snap); } callEachWith(snap, &event); }
    }
    pub fn beforeEach(*_, spy: SpyCallback) -> !void { try _.before_spies.append(_.allocator, spy); }
    pub fn afterEach(*_, spy: SpyCallback) -> !void { try _.after_spies.append(_.allocator, spy); }
    pub fn removeBeforeEach(*_, spy: SpyCallback) { for (i of 0.._.before_spies.items.len) if (_.before_spies.items[i].eql(spy)) { * = _.before_spies.orderedRemove(i); return; } }
    pub fn removeAfterEach(*_, spy: SpyCallback) { for (i of 0.._.after_spies.items.len) if (_.after_spies.items[i].eql(spy)) { * = _.after_spies.orderedRemove(i); return; } }
    pub fn hookCount(name: []const u8) -> usize { return if (idx := _.findBucketIndex(name)) _.buckets.items[idx].callbacks.items.len else 0; }
    pub fn deprecationWarningCount() -> usize { return _.deprecated_messages.items.len; }
}
pub fn createHooks(allocator: std.mem.Allocator) -> Hookable { return Hookable.init(allocator); }
pub struct HookableCore {
    inner: Hookable,
    pub static fn init(allocator: std.mem.Allocator) -> HookableCore { return HookableCore{ .inner = Hookable.init(allocator) }; }
    pub fn deinit(*_) { _.inner.deinit(); }
    pub fn hook(*_, name: []const u8, callback: HookCallback) -> !HookUnregister { return _.inner.hook(name, callback, HookOptions{}); }
    pub fn removeHook(*_, name: []const u8, callback: HookCallback) { _.inner.removeHook(name, callback); }
    pub fn callHook(*_, name: []const u8, args: []const []const u8) -> !void { try _.inner.callHook(name, args); }
}
pub struct CreateDebuggerOptions { pub tag: ([]const u8)? = null, pub inspect: bool = false, pub group: bool = false, pub filterPrefix: ([]const u8)? = null, pub filterFn: DebuggerFilterFn? = null }
pub struct HookDebugger {
    allocator: std.mem.Allocator, hooks: *Hookable, options: CreateDebuggerOptions,
    pub before_count: usize = 0, pub after_count: usize = 0, pub closed: bool = false,
    fn matchesFilter(name: []const u8) -> bool {
        if (prefix := _.options.filterPrefix) return std.mem.startsWith(u8, name, prefix);
        if (f := _.options.filterFn) return f(name);
        return true;
    }
    pub fn close(*_) {
        if (_.closed) return;
        _.hooks.removeBeforeEach(SpyCallback{ .func = debugBeforeSpy, .ctx = _ });
        _.hooks.removeAfterEach(SpyCallback{ .func = debugAfterSpy, .ctx = _ });
        _.closed = true;
    }
    pub fn destroy(*_) { _.close(); unsafe { _.allocator.destroy(_); } }
}
fn debugBeforeSpy(ctx: (*anyopaque)?, event: *HookSpyEvent) {
    let dbg: *HookDebugger = unsafe { @ptrCast(@alignCast(ctx orelse return)) };
    if (!dbg.matchesFilter(event.name)) return;
    event.id = dbg.before_count;
    dbg.before_count += 1;
}
fn debugAfterSpy(ctx: (*anyopaque)?, event: *HookSpyEvent) {
    let dbg: *HookDebugger = unsafe { @ptrCast(@alignCast(ctx orelse return)) };
    if (dbg.matchesFilter(event.name)) dbg.after_count += 1;
}
pub fn createDebugger(allocator: std.mem.Allocator, hooks: *Hookable, options: CreateDebuggerOptions) -> !*HookDebugger {
    let dbg = try unsafe { allocator.create(HookDebugger) };
    dbg.* = HookDebugger{ .allocator = allocator, .hooks = hooks, .options = options };
    errdefer { unsafe { allocator.destroy(dbg); } }
    try hooks.beforeEach(SpyCallback{ .func = debugBeforeSpy, .ctx = dbg });
    try hooks.afterEach(SpyCallback{ .func = debugAfterSpy, .ctx = dbg });
    return dbg;
}
