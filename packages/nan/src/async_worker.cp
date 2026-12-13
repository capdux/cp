// nan::async_worker — Nan::AsyncResource, Nan::AsyncWorker, AsyncProgressWorker & AsyncQueueWorker
const std = @import("std");
import { NanCallback } from "./callbacks.cp";
import { NanValue } from "./value.cp";

/// Lifecycle state of an asynchronous libuv worker (`Nan::AsyncWorker`).
pub enum NanWorkState {
    pending,
    queued,
    executing,
    completed_ok,
    completed_error,
    destroyed,
}

/// `Nan::AsyncResource` tracking async_hooks execution context IDs.
pub struct NanAsyncResource {
    pub name: []const u8,
    pub async_id: u64,
    pub trigger_async_id: u64,
    pub active: bool,
    pub invocations: u64,

    pub static fn init(name: []const u8, async_id: u64, trigger_id: u64): NanAsyncResource {
        return NanAsyncResource{
            name: name,
            async_id: async_id,
            trigger_async_id: trigger_id,
            active: true,
            invocations: 0,
        };
    }

    pub fn runInAsyncScope(*_, target: NanValue, cb: *NanCallback, args: []const NanValue): NanValue? {
        if (!_.active) return null;
        _.invocations += 1;
        let res = cb.call(target, args);
        return res.toLocal();
    }

    pub fn destroy(*_) {
        _.active = false;
    }
}

/// Progress event payload for `Nan::AsyncProgressWorkerBase`.
pub struct NanProgressEvent {
    pub step: u64,
    pub total: u64,
    pub payload: []const u8,
}

/// Worker execution hook signature (`Execute()`).
pub const NanWorkerExecuteFn = *const fn (*NanAsyncWorker) void;

/// `Nan::AsyncWorker` synchronous/threadpool work unit with error propagation and callback dispatch.
pub struct NanAsyncWorker {
    pub resource: NanAsyncResource,
    pub state: NanWorkState,
    pub callback: NanCallback,
    pub execute_fn: NanWorkerExecuteFn?,
    pub error_msg: []const u8,
    pub user_data: usize,
    pub result_value: NanValue,
    pub progress_events: std.ArrayList(NanProgressEvent),

    pub static fn init(resource_name: []const u8, async_id: u64, cb: NanCallback, exec_fn: NanWorkerExecuteFn?): NanAsyncWorker {
        return NanAsyncWorker{
            resource: NanAsyncResource.init(resource_name, async_id, 1),
            state: .pending,
            callback: cb,
            execute_fn: exec_fn,
            error_msg: "",
            user_data: 0,
            result_value: NanValue.undefinedVal(),
            progress_events: .empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.progress_events.deinit(allocator);
        _.resource.destroy();
        _.state = .destroyed;
    }

    pub fn setErrorMessage(*_, msg: []const u8) {
        _.error_msg = msg;
    }

    pub fn errorMessage(): []const u8 {
        return _.error_msg;
    }

    pub fn hasError(): bool {
        return _.error_msg.len > 0;
    }

    /// Record a progress event (`ExecutionProgress::Send`).
    pub fn sendProgress(*_, allocator: std.mem.Allocator, step: u64, total: u64, payload: []const u8): !void {
        try _.progress_events.append(allocator, NanProgressEvent{
            step: step,
            total: total,
            payload: payload,
        });
    }

    /// Execute the worker lifecycle: `Execute()` -> `WorkComplete()` -> `HandleOKCallback()` / `HandleErrorCallback()`.
    pub fn runSync(*_): NanValue? {
        _.state = .executing;
        if (exec := _.execute_fn) {
            exec(_);
        }
        if (_.hasError()) {
            _.state = .completed_error;
            let err_args: [1]NanValue = std.mem.zeroes([1]NanValue);
            err_args[0] = NanValue{
                kind: .error_val,
                bool_val: true,
                i32_val: 0,
                u32_val: 0,
                f64_val: 0.0,
                str_val: _.error_msg,
                obj_id: 0,
                ext_ptr: 0,
            };
            return _.resource.runInAsyncScope(NanValue.undefinedVal(), &_.callback, &err_args);
        }
        _.state = .completed_ok;
        let ok_args: [2]NanValue = std.mem.zeroes([2]NanValue);
        ok_args[0] = NanValue.nullVal();
        ok_args[1] = _.result_value;
        return _.resource.runInAsyncScope(NanValue.undefinedVal(), &_.callback, &ok_args);
    }
}

/// Queue managing `Nan::AsyncQueueWorker(worker)` dispatches.
pub struct NanAsyncWorkQueue {
    pub queued_count: u64,
    pub completed_count: u64,
    pub failed_count: u64,

    pub static fn init(): NanAsyncWorkQueue {
        return NanAsyncWorkQueue{
            queued_count: 0,
            completed_count: 0,
            failed_count: 0,
        };
    }

    /// Equivalent to `Nan::AsyncQueueWorker(worker)`.
    pub fn queueAndDrain(*_, worker: *NanAsyncWorker): NanValue? {
        worker.state = .queued;
        _.queued_count += 1;
        let out = worker.runSync();
        if (worker.state == .completed_error) {
            _.failed_count += 1;
        } else {
            _.completed_count += 1;
        }
        return out;
    }
}
