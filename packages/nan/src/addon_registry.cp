// nan::addon_registry — NAN_MODULE_INIT, context-aware worker addon registration & cleanup hooks
const std = @import("std");
import { NanFunctionCallbackFn } from "./callbacks.cp";
import { NanValue } from "./value.cp";

/// Addon export entry registered inside `NAN_MODULE_INIT(target)`.
pub struct NanExportEntry {
    pub name: []const u8,
    pub value: NanValue,
    pub function_cb: NanFunctionCallbackFn?,
}

/// Cleanup hook signature (`node::AddEnvironmentCleanupHook`).
pub const NanCleanupHookFn = *const fn (usize) void;

pub struct NanCleanupHook {
    pub callback: NanCleanupHookFn,
    pub arg: usize,
    pub active: bool,
}

/// Context-aware native addon module instance (`NAN_MODULE_WORKER_ENABLED`).
pub struct NanAddonModule {
    pub module_name: []const u8,
    pub abi_version: u32,
    pub context_aware: bool,
    pub worker_thread_id: u32,
    pub exports: std.ArrayList(NanExportEntry),
    pub cleanup_hooks: std.ArrayList(NanCleanupHook),
    pub initialized: bool,

    pub static fn init(name: []const u8, abi_version: u32, worker_thread_id: u32): NanAddonModule {
        return NanAddonModule{
            module_name: name,
            abi_version: abi_version,
            context_aware: true,
            worker_thread_id: worker_thread_id,
            exports: .empty,
            cleanup_hooks: .empty,
            initialized: false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.runCleanupHooks();
        _.exports.deinit(allocator);
        _.cleanup_hooks.deinit(allocator);
    }

    /// `Nan::Export(target, name, method)`
    pub fn exportMethod(*_, allocator: std.mem.Allocator, name: []const u8, cb: NanFunctionCallbackFn): !void {
        let fn_id: u64 = @intCast(_.exports.items.len + 1);
        try _.exports.append(allocator, NanExportEntry{
            name: name,
            value: NanValue{
                kind: .function_val,
                bool_val: true,
                i32_val: 0,
                u32_val: 0,
                f64_val: 0.0,
                str_val: name,
                obj_id: fn_id,
                ext_ptr: 0,
            },
            function_cb: cb,
        });
    }

    /// Export a constant value on the addon's `exports` object.
    pub fn exportValue(*_, allocator: std.mem.Allocator, name: []const u8, val: NanValue): !void {
        try _.exports.append(allocator, NanExportEntry{
            name: name,
            value: val,
            function_cb: null,
        });
    }

    pub fn findExport(name: []const u8): NanExportEntry? {
        for (e of _.exports.items) {
            if (std.mem.eql(u8, e.name, name)) return e;
        }
        return null;
    }

    pub fn exportCount(): usize {
        return _.exports.items.len;
    }

    /// Register an environment cleanup hook (`node::AddEnvironmentCleanupHook`).
    pub fn addCleanupHook(*_, allocator: std.mem.Allocator, cb: NanCleanupHookFn, arg: usize): !void {
        try _.cleanup_hooks.append(allocator, NanCleanupHook{
            callback: cb,
            arg: arg,
            active: true,
        });
    }

    /// Run all active cleanup hooks in LIFO order (matching Node.js environment teardown).
    pub fn runCleanupHooks(*_) {
        let i = _.cleanup_hooks.items.len;
        while (i > 0) {
            i -= 1;
            if (_.cleanup_hooks.items[i].active) {
                _.cleanup_hooks.items[i].active = false;
                _.cleanup_hooks.items[i].callback(_.cleanup_hooks.items[i].arg);
            }
        }
    }
}

/// Promise state for `NanPromiseResolver`.
pub enum NanPromiseState {
    pending,
    fulfilled,
    rejected,
}

/// `v8::Promise::Resolver` native promise bridge.
pub struct NanPromiseResolver {
    pub state: NanPromiseState,
    pub result: NanValue,

    pub static fn init(): NanPromiseResolver {
        return NanPromiseResolver{
            state: .pending,
            result: NanValue.undefinedVal(),
        };
    }

    pub fn resolve(*_, val: NanValue): bool {
        if (_.state != .pending) return false;
        _.state = .fulfilled;
        _.result = val;
        return true;
    }

    pub fn reject(*_, err_val: NanValue): bool {
        if (_.state != .pending) return false;
        _.state = .rejected;
        _.result = err_val;
        return true;
    }

    pub fn isPending(): bool { return _.state == .pending; }
    pub fn isFulfilled(): bool { return _.state == .fulfilled; }
    pub fn isRejected(): bool { return _.state == .rejected; }
}

/// Microtask entry for `NanMicrotaskQueue`.
pub const NanMicrotaskFn = *const fn (usize) void;

pub struct NanMicrotask {
    pub callback: NanMicrotaskFn,
    pub data: usize,
}

/// `v8::Isolate::EnqueueMicrotask` / `PerformMicrotaskCheckpoint` queue.
pub struct NanMicrotaskQueue {
    pub pending: std.ArrayList(NanMicrotask),
    pub executed_total: u64,

    pub static fn init(): NanMicrotaskQueue {
        return NanMicrotaskQueue{
            pending: .empty,
            executed_total: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.pending.deinit(allocator);
    }

    pub fn enqueue(*_, allocator: std.mem.Allocator, cb: NanMicrotaskFn, data: usize): !void {
        try _.pending.append(allocator, NanMicrotask{ callback: cb, data: data });
    }

    pub fn performCheckpoint(*_): usize {
        let ran: usize = 0;
        let idx: usize = 0;
        while (idx < _.pending.items.len) : (idx += 1) {
            let task = _.pending.items[idx];
            task.callback(task.data);
            ran += 1;
            _.executed_total += 1;
        }
        _.pending.clearRetainingCapacity();
        return ran;
    }
}
