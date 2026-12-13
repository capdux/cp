// nan::isolate_heap — Nan::GetHeapStatistics, GC prologue/epilogue hooks & external memory accounting
const std = @import("std");

/// V8 garbage collection type flags (`v8::GCType`).
pub const GC_TYPE_SCAVENGE: u32 = 1 << 0;
pub const GC_TYPE_MARK_SWEEP_COMPACT: u32 = 1 << 1;
pub const GC_TYPE_INCREMENTAL_MARKING: u32 = 1 << 2;
pub const GC_TYPE_PROCESS_WEAK_CALLBACKS: u32 = 1 << 3;
pub const GC_TYPE_ALL: u32 = GC_TYPE_SCAVENGE | GC_TYPE_MARK_SWEEP_COMPACT | GC_TYPE_INCREMENTAL_MARKING | GC_TYPE_PROCESS_WEAK_CALLBACKS;

/// V8 GC callback flags (`v8::GCCallbackFlags`).
pub const GC_CALLBACK_FLAG_NONE: u32 = 0;
pub const GC_CALLBACK_FLAG_CONSTRUCT_RETAINED_OBJECT_INFOS: u32 = 1 << 1;
pub const GC_CALLBACK_FLAG_FORCED: u32 = 1 << 2;
pub const GC_CALLBACK_FLAG_SYNCHRONOUS_PHANTOM_CALLBACK_PROCESSING: u32 = 1 << 3;
pub const GC_CALLBACK_FLAG_COLLECT_ALL_AVAILABLE_GARBAGE: u32 = 1 << 4;
pub const GC_CALLBACK_FLAG_COLLECT_ALL_EXTERNAL_MEMORY: u32 = 1 << 5;
pub const GC_CALLBACK_FLAG_IN_FINALIZE: u32 = 1 << 6;

/// Heap memory statistics snapshot matching `v8::HeapStatistics`.
pub struct NanHeapStatistics {
    pub total_heap_size: usize,
    pub total_heap_size_executable: usize,
    pub total_physical_size: usize,
    pub total_available_size: usize,
    pub used_heap_size: usize,
    pub heap_size_limit: usize,
    pub malloced_memory: usize,
    pub peak_malloced_memory: usize,
    pub external_memory: usize,
    pub does_zap_garbage: bool,
    pub number_of_native_contexts: usize,
    pub number_of_detached_contexts: usize,

    pub static fn defaultStats(): NanHeapStatistics {
        return NanHeapStatistics{
            total_heap_size: 4 * 1024 * 1024,
            total_heap_size_executable: 512 * 1024,
            total_physical_size: 4 * 1024 * 1024,
            total_available_size: 2048 * 1024 * 1024,
            used_heap_size: 1024 * 1024,
            heap_size_limit: 2048 * 1024 * 1024,
            malloced_memory: 256 * 1024,
            peak_malloced_memory: 512 * 1024,
            external_memory: 0,
            does_zap_garbage: false,
            number_of_native_contexts: 1,
            number_of_detached_contexts: 0,
        };
    }

    pub fn utilizationPercent(): f64 {
        if (_.total_heap_size == 0) return 0.0;
        let used_f: f64 = @floatFromInt(_.used_heap_size);
        let total_f: f64 = @floatFromInt(_.total_heap_size);
        return (used_f * 100.0) / total_f;
    }

    pub fn remainingBeforeLimit(): usize {
        if (_.used_heap_size >= _.heap_size_limit) return 0;
        return _.heap_size_limit - _.used_heap_size;
    }
}

/// GC hook callback signature (`NAN_GC_CALLBACK`).
pub const NanGcCallbackFn = *const fn (u32, u32) void;

/// Registered GC prologue or epilogue hook entry.
pub struct NanGcHookEntry {
    pub id: u64,
    pub gc_type_filter: u32,
    pub callback: NanGcCallbackFn,
    pub active: bool,
    pub invocation_count: u64,
}

/// Isolate-level GC & external memory manager (`Nan::AddGCPrologueCallback`, `Nan::AdjustExternalMemory`).
pub struct NanIsolateHeap {
    pub stats: NanHeapStatistics,
    pub external_memory_bytes: i64,
    pub prologue_hooks: std.ArrayList(NanGcHookEntry),
    pub epilogue_hooks: std.ArrayList(NanGcHookEntry),
    pub next_hook_id: u64,
    pub gc_cycles: u64,
    pub low_memory_notifications: u64,
    pub idle_notifications: u64,

    pub static fn init(): NanIsolateHeap {
        return NanIsolateHeap{
            stats: NanHeapStatistics.defaultStats(),
            external_memory_bytes: 0,
            prologue_hooks: .empty,
            epilogue_hooks: .empty,
            next_hook_id: 1,
            gc_cycles: 0,
            low_memory_notifications: 0,
            idle_notifications: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.prologue_hooks.deinit(allocator);
        _.epilogue_hooks.deinit(allocator);
    }

    /// `Nan::AddGCPrologueCallback(cb, gc_type_filter)`
    pub fn addGcPrologueCallback(*_, allocator: std.mem.Allocator, cb: NanGcCallbackFn, gc_type_filter: u32): !u64 {
        let id = _.next_hook_id;
        _.next_hook_id += 1;
        try _.prologue_hooks.append(allocator, NanGcHookEntry{
            id: id,
            gc_type_filter: if (gc_type_filter == 0) GC_TYPE_ALL else gc_type_filter,
            callback: cb,
            active: true,
            invocation_count: 0,
        });
        return id;
    }

    /// `Nan::RemoveGCPrologueCallback(cb)`
    pub fn removeGcPrologueCallback(*_, id: u64): bool {
        for (i of 0.._.prologue_hooks.items.len) {
            if (_.prologue_hooks.items[i].id == id and _.prologue_hooks.items[i].active) {
                _.prologue_hooks.items[i].active = false;
                return true;
            }
        }
        return false;
    }

    /// `Nan::AddGCEpilogueCallback(cb, gc_type_filter)`
    pub fn addGcEpilogueCallback(*_, allocator: std.mem.Allocator, cb: NanGcCallbackFn, gc_type_filter: u32): !u64 {
        let id = _.next_hook_id;
        _.next_hook_id += 1;
        try _.epilogue_hooks.append(allocator, NanGcHookEntry{
            id: id,
            gc_type_filter: if (gc_type_filter == 0) GC_TYPE_ALL else gc_type_filter,
            callback: cb,
            active: true,
            invocation_count: 0,
        });
        return id;
    }

    /// `Nan::RemoveGCEpilogueCallback(cb)`
    pub fn removeGcEpilogueCallback(*_, id: u64): bool {
        for (i of 0.._.epilogue_hooks.items.len) {
            if (_.epilogue_hooks.items[i].id == id and _.epilogue_hooks.items[i].active) {
                _.epilogue_hooks.items[i].active = false;
                return true;
            }
        }
        return false;
    }

    /// `Nan::AdjustExternalMemory(int64_t change_in_bytes)`
    pub fn adjustExternalMemory(*_, delta: i64): i64 {
        _.external_memory_bytes += delta;
        if (_.external_memory_bytes < 0) _.external_memory_bytes = 0;
        _.stats.external_memory = @intCast(_.external_memory_bytes);
        return _.external_memory_bytes;
    }

    /// `Nan::GetHeapStatistics(&stats)`
    pub fn getHeapStatistics(): NanHeapStatistics {
        return _.stats;
    }

    /// Trigger a simulated GC cycle invoking all matching prologue and epilogue hooks.
    pub fn runGcCycle(*_, gc_type: u32, flags: u32): usize {
        let invoked: usize = 0;
        for (i of 0.._.prologue_hooks.items.len) {
            let h = _.prologue_hooks.items[i];
            if (h.active and (h.gc_type_filter & gc_type) != 0) {
                h.callback(gc_type, flags);
                _.prologue_hooks.items[i].invocation_count += 1;
                invoked += 1;
            }
        }
        _.gc_cycles += 1;
        if (_.stats.used_heap_size > 512 * 1024) {
            _.stats.used_heap_size -= 128 * 1024;
        }
        for (i of 0.._.epilogue_hooks.items.len) {
            let h = _.epilogue_hooks.items[i];
            if (h.active and (h.gc_type_filter & gc_type) != 0) {
                h.callback(gc_type, flags);
                _.epilogue_hooks.items[i].invocation_count += 1;
                invoked += 1;
            }
        }
        return invoked;
    }

    /// `Nan::LowMemoryNotification()`
    pub fn lowMemoryNotification(*_) {
        _.low_memory_notifications += 1;
        * = _.runGcCycle(GC_TYPE_MARK_SWEEP_COMPACT, GC_CALLBACK_FLAG_COLLECT_ALL_AVAILABLE_GARBAGE);
    }

    /// `Nan::IdleNotification(int idle_time_in_ms)` -> returns `true` when no more idle work remains.
    pub fn idleNotification(*_, idle_ms: i32): bool {
        _.idle_notifications += 1;
        if (idle_ms <= 0) return false;
        * = _.runGcCycle(GC_TYPE_INCREMENTAL_MARKING, GC_CALLBACK_FLAG_NONE);
        return true;
    }
}
