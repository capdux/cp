// Parallel & serial execution orchestration, chunk-size optimization, in-order reassembly,
// eager chunking, and step-wise reduction mirroring `crates.io/gix-features@0.50.0/src/parallel/`.

const std = @import("std");

/// Sequential chunk/item counter used to restore original ordering after out-of-order processing.
pub const SequenceId = usize;

/// Result of `optimizeChunkSizeAndThreadLimit`.
pub struct ChunkOptimization {
    pub chunk_size: usize,
    pub thread_limit: usize?,
    pub threads_to_use: usize,
}

/// Compute optimal `(chunk_size, thread_limit, threads_to_use)` matching
/// `gix_features::parallel::optimize_chunk_size_and_thread_limit`.
pub fn optimizeChunkSizeAndThreadLimit(
    desired_chunk_size: usize,
    num_items: usize?,
    thread_limit: usize?,
    available_threads: usize?,
): ChunkOptimization {
    let avail: usize = available_threads orelse 1;
    if (avail == 0) avail = 1;
    if (lim := thread_limit) {
        if (lim > 0) avail = lim;
    }

    const lower: usize = 50;
    const upper: usize = 1000;

    if (items := num_items) {
        const desired_chunks_per_thread: usize = 2;
        const raw_cs = items / (avail * desired_chunks_per_thread);
        let chunk_size: usize = raw_cs;
        if (chunk_size < 1) chunk_size = 1;
        if (chunk_size > upper) chunk_size = upper;
        const num_chunks = items / chunk_size;
        let eff_threads: usize = avail;
        if (num_chunks <= avail) {
            eff_threads = num_chunks / desired_chunks_per_thread;
            if (eff_threads < 1) eff_threads = 1;
        }
        return ChunkOptimization {
            chunk_size: chunk_size,
            thread_limit: eff_threads,
            threads_to_use: eff_threads,
        };
    } else {
        let chunk_size: usize = desired_chunk_size;
        if (avail != 1) {
            if (chunk_size < lower) {
                chunk_size = lower;
            } else if (chunk_size > upper) {
                chunk_size = upper;
            }
        }
        return ChunkOptimization {
            chunk_size: chunk_size,
            thread_limit: avail,
            threads_to_use: avail,
        };
    }
}

/// Returns the effective number of threads for a given optional `thread_limit`
/// (mirrors `gix_features::parallel::num_threads`).
pub fn numThreads(thread_limit: usize?, logical_cores_override: usize?): usize {
    const cores: usize = logical_cores_override orelse 1;
    const safe_cores: usize = if (cores == 0) 1 else cores;
    if (lim := thread_limit) {
        return if (lim == 0) safe_cores else lim;
    }
    return safe_cores;
}

/// Stored `(SequenceId, T)` entry inside `InOrderReorderer`.
pub struct SequencedEntry<T> {
    pub id: SequenceId,
    pub value: T,
}

/// Reassembles out-of-order `(SequenceId, T)` items starting from `0` into strict sequential order.
/// Mirrors `gix_features::parallel::in_order::InOrderIter`.
pub struct InOrderReorderer<T> {
    alloc: std.mem.Allocator,
    store: std.ArrayList(SequencedEntry<T>),
    next_chunk: SequenceId,
    pub is_done: bool,

    pub static fn init(alloc: std.mem.Allocator): InOrderReorderer<T> {
        return InOrderReorderer<T> {
            alloc: alloc,
            store: .empty,
            next_chunk: 0,
            is_done: false,
        };
    }

    pub fn deinit(*_) {
        _.store.deinit(_.alloc);
    }

    /// Submit an out-of-order `(id, value)` pair. If `id == next_chunk`, returns `value` immediately;
    /// otherwise buffers it in `store` and returns `null`.
    pub fn push(*_, id: SequenceId, value: T): !T? {
        if (_.is_done) return null;
        if (id == _.next_chunk) {
            _.next_chunk += 1;
            return value;
        }
        std.debug.assert(id > _.next_chunk);
        try _.store.append(_.alloc, SequencedEntry<T> { id: id, value: value });
        return null;
    }

    /// Pop the next ready item in sequence from the internal buffer, if present.
    pub fn popReady(*_): T? {
        if (_.is_done) return null;
        let i: usize = 0;
        while (i < _.store.items.len) {
            if (_.store.items[i].id == _.next_chunk) {
                const entry = _.store.swapRemove(i);
                _.next_chunk += 1;
                return entry.value;
            }
            i += 1;
        }
        return null;
    }

    /// Mark an upstream error, clearing buffered entries and terminating sequence output.
    pub fn fail(*_) {
        _.is_done = true;
        _.store.clearRetainingCapacity();
    }

    pub fn bufferedCount(): usize {
        return _.store.items.len;
    }

    pub fn nextExpectedId(): SequenceId {
        return _.next_chunk;
    }
}

/// Eagerly chunks a slice into fixed-size batches of `chunk_size` (mirrors `EagerIter` / `EagerIterIf`).
pub struct EagerChunkIter<T> {
    data: []const T,
    pos: usize,
    pub chunk_size: usize,

    pub static fn new(data: []const T, chunk_size: usize): EagerChunkIter<T> {
        return EagerChunkIter<T> {
            data: data,
            pos: 0,
            chunk_size: if (chunk_size == 0) 1 else chunk_size,
        };
    }

    pub fn nextChunk(*_): ([]const T)? {
        if (_.pos >= _.data.len) return null;
        const end = @min(_.data.len, _.pos + _.chunk_size);
        const slice = _.data[_.pos..end];
        _.pos = end;
        return slice;
    }

    pub fn remaining(): usize {
        if (_.pos >= _.data.len) return 0;
        return _.data.len - _.pos;
    }
}

/// Action returned by `StepwiseReducer` after feeding each output item.
pub enum StepAction {
    Continue,
    Break,
}

/// Identity collector reducer (mirrors `gix_features::parallel::reduce::IdentityWithResult`).
pub struct IdentityReducer<T> {
    alloc: std.mem.Allocator,
    pub items: std.ArrayList(T),

    pub static fn init(alloc: std.mem.Allocator): IdentityReducer<T> {
        return IdentityReducer<T> { alloc: alloc, items: .empty };
    }

    pub fn feed(*_, item: T): !StepAction {
        try _.items.append(_.alloc, item);
        return StepAction.Continue;
    }

    pub fn finalize(*_): []T {
        return _.items.toOwnedSlice(_.alloc) catch &.{};
    }

    pub fn deinit(*_) {
        _.items.deinit(_.alloc);
    }
}

/// Result pair returned by `joinPair`.
pub struct JoinPair<A, B> {
    pub left: A,
    pub right: B,
}

/// Execute two independent computations and return both results (`gix_features::parallel::join`).
pub fn joinPair<A, B>(left_fn: fn () A, right_fn: fn () B): JoinPair<A, B> {
    return JoinPair<A, B> { left: left_fn(), right: right_fn() };
}

/// Process a slice with per-worker state initialization, element transform, and reduction
/// (mirrors `gix_features::parallel::in_parallel` / `in_parallel_with_slice`).
pub struct SliceMapReduce<In, State, Out, Acc> {
    pub static fn run(
        items: []const In,
        init_state: fn () State,
        consume: fn (In, *State) Out,
        acc: *Acc,
        reduce_fn: fn (*Acc, Out) StepAction,
    ) {
        let state = init_state();
        for (item of items) {
            const out = consume(item, &state);
            if (reduce_fn(acc, out) == StepAction.Break) break;
        }
    }
}
