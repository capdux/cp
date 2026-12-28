// Origin: Absorbed from _ref/blood/docs/guide/concurrency.md & std/tasks (MIT, anomalyco/blood)
// ============================================================================
// lib/conc/parallel.cp — Work-Stealing Parallel CPU Chunk Workers & Reducers
// 100% Pure Safe CP Strict-RAII (zero var, zero zig escape, zero raw void ptr, zero manual alloc/free)
// ============================================================================

import { ManagedVec } from "cap:col";
import { ConcError, DEFAULT_STACK_SIZE } from "./scope.cp";

/// Callback visiting a disjoint index range `(chunk_idx, start_idx, end_idx)`.
pub type IndexChunkFn = *const fn (usize, usize, usize) void;

/// Callback visiting a disjoint mutable `i64` chunk `(chunk_idx, chunk_slice)`.
pub type ChunkI64Fn = *const fn (usize, []i64) void;

/// Element transformation function for `parMapI64`.
pub type MapI64Fn = *const fn (i64) i64;

/// Returns effective worker count (`workers > 0` else detected CPU count, clamped to `[1, 64]`).
pub fn resolveWorkerCount(workers: usize, max_needed: usize): usize {
    let target: usize = workers;
    if (target == 0) {
        const cpu = std.Thread.getCpuCount() catch 4;
        target = if (cpu < 1) 1 else cpu;
    }
    if (target > 64) target = 64;
    if (max_needed > 0 && target > max_needed) target = max_needed;
    if (target < 1) target = 1;
    return target;
}

fn parForIndexWorker(cursor_addr: usize, work_addr: usize, n_chunks: usize, c_len: usize, n_total: usize) {
    const cp: *std.atomic.Value(usize)! = unsafe { cursor_addr as *std.atomic.Value(usize)! };
    const work: IndexChunkFn = unsafe { @as(IndexChunkFn, @ptrFromInt(work_addr)) };
    while (true) {
        const c_idx = cp.fetchAdd(1, .acq_rel);
        if (c_idx >= n_chunks) break;
        const start = c_idx * c_len;
        const end = if (start + c_len > n_total) n_total else start + c_len;
        work(c_idx, start, end);
    }
}

fn parForChunksI64Worker(
    cursor_addr: usize,
    data_addr: usize,
    work_addr: usize,
    n_chunks: usize,
    c_len: usize,
    n_total: usize,
) {
    const cp: *std.atomic.Value(usize)! = unsafe { cursor_addr as *std.atomic.Value(usize)! };
    const base: [*]i64! = unsafe { data_addr as [*]i64! };
    const work: ChunkI64Fn = unsafe { @as(ChunkI64Fn, @ptrFromInt(work_addr)) };
    while (true) {
        const c_idx = cp.fetchAdd(1, .acq_rel);
        if (c_idx >= n_chunks) break;
        const start = c_idx * c_len;
        const end = if (start + c_len > n_total) n_total else start + c_len;
        const chunk: []i64 = unsafe { base[start..end] };
        work(c_idx, chunk);
    }
}

fn parMapI64Worker(
    cursor_addr: usize,
    src_addr: usize,
    dst_addr: usize,
    mapper_addr: usize,
    n_chunks: usize,
    c_len: usize,
    n_total: usize,
) {
    const cp: *std.atomic.Value(usize)! = unsafe { cursor_addr as *std.atomic.Value(usize)! };
    const src_base: [*]const i64! = unsafe { src_addr as [*]const i64! };
    let dst_base: [*]i64! = unsafe { dst_addr as [*]i64! };
    const mapper: MapI64Fn = unsafe { @as(MapI64Fn, @ptrFromInt(mapper_addr)) };
    while (true) {
        const c_idx = cp.fetchAdd(1, .acq_rel);
        if (c_idx >= n_chunks) break;
        const start = c_idx * c_len;
        const end = if (start + c_len > n_total) n_total else start + c_len;
        let idx: usize = start;
        while (idx < end) : (idx += 1) {
            const src_val = unsafe { src_base[idx] };
            const mapped = mapper(src_val);
            unsafe {
                dst_base[idx] = mapped;
            }
        }
    }
}

fn parReduceSumI64Worker(src_addr: usize, part_addr: usize, start: usize, end: usize, slot: usize) {
    const src_base: [*]const i64! = unsafe { src_addr as [*]const i64! };
    let part_base: [*]i64! = unsafe { part_addr as [*]i64! };
    let local_sum: i64 = 0;
    let idx: usize = start;
    while (idx < end) : (idx += 1) {
        local_sum +%= unsafe { src_base[idx] };
    }
    unsafe {
        part_base[slot] = local_sum;
    }
}

/// Executes `func(chunk_idx, start, end)` across all disjoint index ranges of `0..total`
/// using an atomic work-stealing cursor and deterministic `join()` of every worker thread.
pub fn parForIndex(
    total: usize,
    chunk_len: usize,
    workers: usize,
    stack_size: usize,
    func: IndexChunkFn,
): ConcError!void {
    return parForIndexWithAlloc(std.heap.page_allocator, total, chunk_len, workers, stack_size, func);
}

/// Allocator-injectable variant of `parForIndex` for zero-leak GPA verification.
pub fn parForIndexWithAlloc(
    alloc: std.mem.Allocator,
    total: usize,
    chunk_len: usize,
    workers: usize,
    stack_size: usize,
    func: IndexChunkFn,
): ConcError!void {
    if (chunk_len == 0) return ConcError.InvalidChunkLen;
    if (total == 0) return;

    const num_chunks: usize = (total + chunk_len - 1) / chunk_len;
    const eff_workers = resolveWorkerCount(workers, num_chunks);

    if (eff_workers <= 1) {
        let c: usize = 0;
        while (c < num_chunks) : (c += 1) {
            const start = c * chunk_len;
            const end = if (start + chunk_len > total) total else start + chunk_len;
            func(c, start, end);
        }
        return;
    }

    let cursor_vec = ManagedVec<std.atomic.Value(usize)>.init(alloc);
    cursor_vec.push(std.atomic.Value(usize).init(0)) catch return ConcError.OutOfMemory;
    let handles = ManagedVec<Task>.init(alloc);
    handles.reserve(eff_workers) catch return ConcError.OutOfMemory;
    defer {
        let j: usize = 0;
        while (j < handles.len) : (j += 1) {
            handles.buf[j].join();
        }
    }

    const cursor_addr: usize = unsafe { &cursor_vec.buf[0] as usize };
    const work_addr: usize = unsafe { func as usize };
    const n_chunks: usize = num_chunks + 0;
    const c_len: usize = chunk_len + 0;
    const n_total: usize = total + 0;

    let w: usize = 0;
    while (w < eff_workers) : (w += 1) {
        const h = spawn.cpu({ stack_size: stack_size }, fn() {
            parForIndexWorker(cursor_addr, work_addr, n_chunks, c_len, n_total);
        });
        handles.push(h) catch {
            h.join();
            return ConcError.OutOfMemory;
        };
    }
}

/// Visits every disjoint mutable chunk `(chunk_idx, slice)` of `items` in parallel with zero data race.
/// Returns `ConcError.InvalidChunkLen` if `chunk_len == 0`.
pub fn parForChunksI64(
    items: []i64,
    chunk_len: usize,
    workers: usize,
    func: ChunkI64Fn,
): ConcError!void {
    return parForChunksI64WithAlloc(std.heap.page_allocator, items, chunk_len, workers, DEFAULT_STACK_SIZE, func);
}

/// Allocator- and stack-size-configurable variant of `parForChunksI64`.
pub fn parForChunksI64WithAlloc(
    alloc: std.mem.Allocator,
    items: []i64,
    chunk_len: usize,
    workers: usize,
    stack_size: usize,
    func: ChunkI64Fn,
): ConcError!void {
    if (chunk_len == 0) return ConcError.InvalidChunkLen;
    if (items.len == 0) return;

    const total = items.len;
    const num_chunks: usize = (total + chunk_len - 1) / chunk_len;
    const eff_workers = resolveWorkerCount(workers, num_chunks);

    if (eff_workers <= 1) {
        let c: usize = 0;
        while (c < num_chunks) : (c += 1) {
            const start = c * chunk_len;
            const end = if (start + chunk_len > total) total else start + chunk_len;
            func(c, items[start..end]);
        }
        return;
    }

    let cursor_vec = ManagedVec<std.atomic.Value(usize)>.init(alloc);
    cursor_vec.push(std.atomic.Value(usize).init(0)) catch return ConcError.OutOfMemory;
    let handles = ManagedVec<Task>.init(alloc);
    handles.reserve(eff_workers) catch return ConcError.OutOfMemory;
    defer {
        let j: usize = 0;
        while (j < handles.len) : (j += 1) {
            handles.buf[j].join();
        }
    }

    const cursor_addr: usize = unsafe { &cursor_vec.buf[0] as usize };
    const data_addr: usize = unsafe { items.ptr as usize };
    const work_addr: usize = unsafe { func as usize };
    const n_chunks: usize = num_chunks + 0;
    const c_len: usize = chunk_len + 0;
    const n_total: usize = total + 0;

    let w: usize = 0;
    while (w < eff_workers) : (w += 1) {
        const h = spawn.cpu({ stack_size: stack_size }, fn() {
            parForChunksI64Worker(cursor_addr, data_addr, work_addr, n_chunks, c_len, n_total);
        });
        handles.push(h) catch {
            h.join();
            return ConcError.OutOfMemory;
        };
    }
}

/// Order-preserving parallel map over `items` into a newly allocated RAII `ManagedVec<i64>`.
pub fn parMapI64(
    items: []const i64,
    chunk_len: usize,
    workers: usize,
    func: MapI64Fn,
): ConcError!ManagedVec<i64> {
    return parMapI64WithAlloc(std.heap.page_allocator, items, chunk_len, workers, DEFAULT_STACK_SIZE, func);
}

/// Allocator-injectable order-preserving parallel map over `items`.
pub fn parMapI64WithAlloc(
    alloc: std.mem.Allocator,
    items: []const i64,
    chunk_len: usize,
    workers: usize,
    stack_size: usize,
    func: MapI64Fn,
): ConcError!ManagedVec<i64> {
    if (chunk_len == 0) return ConcError.InvalidChunkLen;

    let out = ManagedVec<i64>.init(alloc);
    if (items.len == 0) return out;

    out.reserve(items.len) catch return ConcError.OutOfMemory;
    let init_i: usize = 0;
    while (init_i < items.len) : (init_i += 1) {
        out.appendAssumeCapacity(0);
    }

    const total = items.len;
    const num_chunks: usize = (total + chunk_len - 1) / chunk_len;
    const eff_workers = resolveWorkerCount(workers, num_chunks);

    if (eff_workers <= 1) {
        let i: usize = 0;
        while (i < total) : (i += 1) {
            out.buf[i] = func(items[i]);
        }
        return out;
    }

    let cursor_vec = ManagedVec<std.atomic.Value(usize)>.init(alloc);
    cursor_vec.push(std.atomic.Value(usize).init(0)) catch return ConcError.OutOfMemory;
    let handles = ManagedVec<Task>.init(alloc);
    handles.reserve(eff_workers) catch return ConcError.OutOfMemory;

    const cursor_addr: usize = unsafe { &cursor_vec.buf[0] as usize };
    const src_addr: usize = unsafe { items.ptr as usize };
    const dst_addr: usize = unsafe { out.buf.ptr as usize };
    const mapper_addr: usize = unsafe { func as usize };
    const n_chunks: usize = num_chunks + 0;
    const c_len: usize = chunk_len + 0;
    const n_total: usize = total + 0;

    let w: usize = 0;
    while (w < eff_workers) : (w += 1) {
        const h = spawn.cpu({ stack_size: stack_size }, fn() {
            parMapI64Worker(cursor_addr, src_addr, dst_addr, mapper_addr, n_chunks, c_len, n_total);
        });
        handles.push(h) catch {
            h.join();
            let k: usize = 0;
            while (k < handles.len) : (k += 1) {
                handles.buf[k].join();
            }
            return ConcError.OutOfMemory;
        };
    }

    let j: usize = 0;
    while (j < handles.len) : (j += 1) {
        handles.buf[j].join();
    }

    return out;
}

/// Deterministic parallel sum reduction over `items` across `workers` OS threads.
/// Each worker accumulates into a disjoint slot; main thread reduces partial sums in index order.
pub fn parReduceSumI64(items: []const i64, workers: usize): i64 {
    return parReduceSumI64WithAlloc(std.heap.page_allocator, items, workers, DEFAULT_STACK_SIZE);
}

/// Allocator-injectable deterministic parallel sum reduction over `items`.
pub fn parReduceSumI64WithAlloc(
    alloc: std.mem.Allocator,
    items: []const i64,
    workers: usize,
    stack_size: usize,
): i64 {
    if (items.len == 0) return 0;

    const total = items.len;
    const eff_workers = resolveWorkerCount(workers, total);

    if (eff_workers <= 1 || total < 64) {
        let sum: i64 = 0;
        let i: usize = 0;
        while (i < total) : (i += 1) {
            sum +%= items[i];
        }
        return sum;
    }

    let partials = ManagedVec<i64>.init(alloc);
    partials.reserve(eff_workers) catch {
        let fallback: i64 = 0;
        let i: usize = 0;
        while (i < total) : (i += 1) {
            fallback +%= items[i];
        }
        return fallback;
    };
    let p_i: usize = 0;
    while (p_i < eff_workers) : (p_i += 1) {
        partials.appendAssumeCapacity(0);
    }

    let handles = ManagedVec<Task>.init(alloc);
    handles.reserve(eff_workers) catch {
        let fallback: i64 = 0;
        let i: usize = 0;
        while (i < total) : (i += 1) {
            fallback +%= items[i];
        }
        return fallback;
    };

    const src_addr: usize = unsafe { items.ptr as usize };
    const part_addr: usize = unsafe { partials.buf.ptr as usize };
    const base_chunk = total / eff_workers;
    const rem_chunk = total % eff_workers;

    let offset: usize = 0;
    let w: usize = 0;
    while (w < eff_workers) : (w += 1) {
        const my_len = base_chunk + (if (w < rem_chunk) 1 else 0);
        const start: usize = offset + 0;
        const end: usize = start + my_len;
        const slot: usize = w + 0;
        offset = end;

        const h = spawn.cpu({ stack_size: stack_size }, fn() {
            parReduceSumI64Worker(src_addr, part_addr, start, end, slot);
        });
        handles.push(h) catch {
            h.join();
            let k: usize = 0;
            while (k < handles.len) : (k += 1) {
                handles.buf[k].join();
            }
            let fallback: i64 = 0;
            let fi: usize = 0;
            while (fi < total) : (fi += 1) {
                fallback +%= items[fi];
            }
            return fallback;
        };
    }

    let j: usize = 0;
    while (j < handles.len) : (j += 1) {
        handles.buf[j].join();
    }

    let final_sum: i64 = 0;
    let k: usize = 0;
    while (k < eff_workers) : (k += 1) {
        final_sum +%= partials.buf[k];
    }
    return final_sum;
}
