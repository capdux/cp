// nan::isolate — Unified NanIsolate runtime integrating heap, objects, persistents, contexts, microtasks & event loop
const std = @import("std");
import { NanValue, NanMaybeLocal, NanMaybeBool, NanHandleScope } from "./value.cp";
import { NanPersistent, NanPersistentTable, NanWeakCallbackType } from "./persistent.cp";
import { NanIsolateHeap, NanHeapStatistics } from "./isolate_heap.cp";
import { NanObjectStore } from "./object_store.cp";
import { NanContextStack } from "./context_sandbox.cp";
import { NanMicrotaskQueue, NanMicrotaskFn, NanAddonModule } from "./addon_registry.cp";
import { NanEventLoop } from "./uv_loop_bridge.cp";
import { NanTryCatch, NanError } from "./errors_trycatch.cp";
import { NanExternalStringPool } from "./external_string.cp";
import { NanAsyncWorkQueue, NanAsyncWorker } from "./async_worker.cp";

/// Unified V8/NAN Isolate runtime container (`v8::Isolate::GetCurrent()`).
pub struct NanIsolate {
    pub isolate_id: u64,
    pub node_abi: u32,
    pub heap: NanIsolateHeap,
    pub objects: NanObjectStore,
    pub persistents: NanPersistentTable,
    pub contexts: NanContextStack,
    pub microtasks: NanMicrotaskQueue,
    pub event_loop: NanEventLoop,
    pub try_catch: NanTryCatch,
    pub external_strings: NanExternalStringPool,
    pub work_queue: NanAsyncWorkQueue,
    pub scope_depth: u32,
    pub terminated: bool,

    pub static fn init(isolate_id: u64, node_abi: u32): NanIsolate {
        return NanIsolate{
            isolate_id: isolate_id,
            node_abi: node_abi,
            heap: NanIsolateHeap.init(),
            objects: NanObjectStore.init(),
            persistents: NanPersistentTable.init(),
            contexts: NanContextStack.init(),
            microtasks: NanMicrotaskQueue.init(),
            event_loop: NanEventLoop.init(),
            try_catch: NanTryCatch.init(),
            external_strings: NanExternalStringPool.init(),
            work_queue: NanAsyncWorkQueue.init(),
            scope_depth: 0,
            terminated: false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.external_strings.deinit(allocator);
        _.event_loop.deinit(allocator);
        _.microtasks.deinit(allocator);
        _.contexts.deinit(allocator);
        _.persistents.deinit(allocator);
        _.objects.deinit(allocator);
        _.heap.deinit(allocator);
    }

    pub fn enterHandleScope(*_): NanHandleScope {
        let sc = NanHandleScope.enter(_.scope_depth);
        _.scope_depth += 1;
        return sc;
    }

    pub fn exitHandleScope(*_, sc: *NanHandleScope) {
        sc.close();
        if (_.scope_depth > 0) _.scope_depth -= 1;
    }

    pub fn newObject(*_, allocator: std.mem.Allocator): !NanValue {
        return try _.objects.newObject(allocator);
    }

    pub fn newArray(*_, allocator: std.mem.Allocator, len: usize): !NanValue {
        return try _.objects.newArray(allocator, len);
    }

    pub fn setProp(*_, allocator: std.mem.Allocator, obj: NanValue, key: []const u8, val: NanValue): !NanMaybeBool {
        return try _.objects.setProp(allocator, obj.obj_id, key, val);
    }

    pub fn getProp(obj: NanValue, key: []const u8): NanMaybeLocal {
        return _.objects.getProp(obj.obj_id, key);
    }

    pub fn createPersistent(*_, allocator: std.mem.Allocator, val: NanValue): !NanPersistent {
        return try _.persistents.create(allocator, val);
    }

    pub fn makeWeak(*_, handle: *NanPersistent, param: usize, kind: NanWeakCallbackType): bool {
        return _.persistents.markWeak(handle, param, kind);
    }

    pub fn throwError(*_, err: NanError) {
        _.try_catch.throwError(err);
    }

    pub fn hasPendingException(): bool {
        return _.try_catch.hasCaught();
    }

    pub fn clearException(*_) {
        _.try_catch.reset();
    }

    pub fn adjustExternalMemory(*_, delta: i64): i64 {
        return _.heap.adjustExternalMemory(delta);
    }

    pub fn getHeapStatistics(): NanHeapStatistics {
        return _.heap.getHeapStatistics();
    }

    pub fn enqueueMicrotask(*_, allocator: std.mem.Allocator, cb: NanMicrotaskFn, data: usize): !void {
        try _.microtasks.enqueue(allocator, cb, data);
    }

    pub fn performMicrotaskCheckpoint(*_): usize {
        return _.microtasks.performCheckpoint();
    }

    pub fn queueAsyncWorker(*_, worker: *NanAsyncWorker): NanValue? {
        return _.work_queue.queueAndDrain(worker);
    }

    pub fn terminateExecution(*_) {
        _.terminated = true;
    }

    pub fn isExecutionTerminating(): bool {
        return _.terminated;
    }

    pub fn cancelTerminateExecution(*_) {
        _.terminated = false;
    }

    pub fn createAddon(*_, name: []const u8, worker_id: u32): NanAddonModule {
        return NanAddonModule.init(name, _.node_abi, worker_id);
    }
}
