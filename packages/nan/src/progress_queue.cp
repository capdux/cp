// nan::progress_queue — Nan::AsyncBareProgressQueueWorker & AsyncProgressQueueWorker
const std = @import("std");
import { NanCallback } from "./callbacks.cp";
import { NanValue } from "./value.cp";

/// Queued progress batch item delivered from worker thread to JS main loop.
pub struct NanProgressBatch {
    pub seq: u64,
    pub data: []u8,
}

/// `Nan::AsyncBareProgressQueueWorker<T>` preserving every sent progress packet in FIFO order.
pub struct NanAsyncProgressQueueWorker {
    pub queue: std.ArrayList(NanProgressBatch),
    pub next_seq: u64,
    pub max_queue_depth: usize,
    pub dropped_count: u64,
    pub delivered_count: u64,
    pub cancelled: bool,
    pub completed: bool,
    pub error_message: []const u8,
    pub progress_cb: NanCallback,
    pub done_cb: NanCallback,

    pub static fn init(max_depth: usize, progress_cb: NanCallback, done_cb: NanCallback): NanAsyncProgressQueueWorker {
        return NanAsyncProgressQueueWorker{
            queue: .empty,
            next_seq: 1,
            max_queue_depth: max_depth,
            dropped_count: 0,
            delivered_count: 0,
            cancelled: false,
            completed: false,
            error_message: "",
            progress_cb: progress_cb,
            done_cb: done_cb,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (item of _.queue.items) {
            unsafe { allocator.free(item.data); }
        }
        _.queue.deinit(allocator);
    }

    /// Enqueue a copy of `payload` from the background thread (`ExecutionProgress::Send`).
    pub fn send(*_, allocator: std.mem.Allocator, payload: []const u8): !bool {
        if (_.cancelled or _.completed) return false;
        if (_.max_queue_depth > 0 and _.queue.items.len >= _.max_queue_depth) {
            _.dropped_count += 1;
            return false;
        }
        let copy = try unsafe { allocator.dupe(u8, payload) };
        let seq = _.next_seq;
        _.next_seq += 1;
        try _.queue.append(allocator, NanProgressBatch{ seq: seq, data: copy });
        return true;
    }

    /// Drain all pending progress packets on the JS event loop (`HandleProgressCallback`).
    pub fn flushProgress(*_, allocator: std.mem.Allocator): usize {
        let flushed: usize = 0;
        let i: usize = 0;
        while (i < _.queue.items.len) : (i += 1) {
            let item = _.queue.items[i];
            let args: [2]NanValue = std.mem.zeroes([2]NanValue);
            args[0] = NanValue.fromUint32(@truncate(item.seq));
            args[1] = NanValue.fromString(item.data);
            * = _.progress_cb.call(NanValue.undefinedVal(), &args);
            unsafe { allocator.free(item.data); }
            flushed += 1;
            _.delivered_count += 1;
        }
        _.queue.clearRetainingCapacity();
        return flushed;
    }

    /// Cancel further progress sends.
    pub fn cancel(*_) {
        _.cancelled = true;
    }

    /// Mark worker finished, flush remaining progress, and invoke `done_cb`.
    pub fn finish(*_, allocator: std.mem.Allocator, result: NanValue): NanValue? {
        * = _.flushProgress(allocator);
        _.completed = true;
        if (_.error_message.len > 0) {
            let err_args: [1]NanValue = std.mem.zeroes([1]NanValue);
            err_args[0] = NanValue{
                kind: .error_val,
                bool_val: true,
                i32_val: 0,
                u32_val: 0,
                f64_val: 0.0,
                str_val: _.error_message,
                obj_id: 0,
                ext_ptr: 0,
            };
            return _.done_cb.call(NanValue.undefinedVal(), &err_args).toLocal();
        }
        let ok_args: [2]NanValue = std.mem.zeroes([2]NanValue);
        ok_args[0] = NanValue.nullVal();
        ok_args[1] = result;
        return _.done_cb.call(NanValue.undefinedVal(), &ok_args).toLocal();
    }

    pub fn pendingCount(): usize {
        return _.queue.items.len;
    }
}
