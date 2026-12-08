// Step-wise reduction, finalization, and parallel/serial pipeline builders
// mirroring `crates.io/gix-features@0.50.0/src/parallel/{reduce.rs,serial.rs,in_parallel.rs}`.

const std = @import("std");
import { StepAction, SequenceId, ChunkOptimization, optimizeChunkSizeAndThreadLimit } from "./parallel.cp";

/// Error kind for parallel/serial pipeline execution.
pub enum PipelineErrorKind {
    None,
    Interrupted,
    WorkerFailed,
    ReduceFailed,
    EmptyInput,
}

pub struct PipelineError {
    pub kind: PipelineErrorKind,
    pub msg: []const u8,

    pub static fn ok(): PipelineError {
        return PipelineError { kind: PipelineErrorKind.None, msg: "" };
    }
    pub static fn interrupted(): PipelineError {
        return PipelineError { kind: PipelineErrorKind.Interrupted, msg: "pipeline interrupted" };
    }
    pub static fn workerFailed(msg: []const u8): PipelineError {
        return PipelineError { kind: PipelineErrorKind.WorkerFailed, msg: msg };
    }
    pub static fn reduceFailed(msg: []const u8): PipelineError {
        return PipelineError { kind: PipelineErrorKind.ReduceFailed, msg: msg };
    }
    pub fn isOk(): bool {
        return _.kind == PipelineErrorKind.None;
    }
}

/// Statistics collected during a pipeline run.
pub struct PipelineStats {
    pub items_processed: usize,
    pub chunks_processed: usize,
    pub errors_seen: usize,
    pub early_stopped: bool,
    pub threads_configured: usize,
    pub chunk_size_used: usize,

    pub static fn zero(): PipelineStats {
        return PipelineStats {
            items_processed: 0,
            chunks_processed: 0,
            errors_seen: 0,
            early_stopped: false,
            threads_configured: 1,
            chunk_size_used: 1,
        };
    }
}

/// Configuration for `inParallel` / `inParallelIf` / `inParallelWithFinalize`.
pub struct ParallelOptions {
    pub thread_limit: usize?,
    pub chunk_size: usize,
    pub available_threads: usize?,
    pub eager: bool,

    pub static fn defaultOptions(): ParallelOptions {
        return ParallelOptions {
            thread_limit: null,
            chunk_size: 1000,
            available_threads: null,
            eager: false,
        };
    }

    pub fn withThreadLimit(limit: usize?): ParallelOptions {
        return ParallelOptions {
            thread_limit: limit,
            chunk_size: _.chunk_size,
            available_threads: _.available_threads,
            eager: _.eager,
        };
    }

    pub fn withChunkSize(sz: usize): ParallelOptions {
        return ParallelOptions {
            thread_limit: _.thread_limit,
            chunk_size: sz,
            available_threads: _.available_threads,
            eager: _.eager,
        };
    }

    pub fn optimize(num_items: usize?): ChunkOptimization {
        return optimizeChunkSizeAndThreadLimit(_.chunk_size, num_items, _.thread_limit, _.available_threads);
    }
}

/// Mode selector for `EagerIterIf` (mirrors `gix_features::parallel::EagerIterIf`).
pub enum EagerMode {
    Eager,
    OnDemand,
}

/// Iterator wrapper that yields chunks either eagerly or on-demand based on `EagerMode`.
pub struct EagerIterIf<T> {
    pub mode: EagerMode,
    data: []const T,
    pos: usize,
    chunk_size: usize,

    pub static fn new(data: []const T, chunk_size: usize, condition: bool): EagerIterIf<T> {
        return EagerIterIf<T> {
            mode: if (condition) EagerMode.Eager else EagerMode.OnDemand,
            data: data,
            pos: 0,
            chunk_size: if (chunk_size == 0) 1 else chunk_size,
        };
    }

    pub fn next(*_): ([]const T)? {
        if (_.pos >= _.data.len) return null;
        const end = @min(_.data.len, _.pos + _.chunk_size);
        const out = _.data[_.pos..end];
        _.pos = end;
        return out;
    }

    pub fn remaining(): usize {
        if (_.pos >= _.data.len) return 0;
        return _.data.len - _.pos;
    }
}

/// Step-by-step pull-based pipeline mirroring `gix_features::parallel::reduce::Stepwise`.
pub struct Stepwise<T> {
    data: []const T,
    pos: usize,
    chunk_size: usize,
    pub stats: PipelineStats,
    pub err: PipelineError,

    pub static fn new(data: []const T, opts: ParallelOptions): Stepwise<T> {
        const opt = opts.optimize(data.len);
        let st = PipelineStats.zero();
        st.threads_configured = opt.threads_to_use;
        st.chunk_size_used = opt.chunk_size;
        return Stepwise<T> {
            data: data,
            pos: 0,
            chunk_size: opt.chunk_size,
            stats: st,
            err: PipelineError.ok(),
        };
    }

    /// Pull the next chunk slice, updating pipeline statistics.
    pub fn nextChunk(*_): ([]const T)? {
        if (_.pos >= _.data.len or _.stats.early_stopped or !_.err.isOk()) return null;
        const end = @min(_.data.len, _.pos + _.chunk_size);
        const chunk = _.data[_.pos..end];
        _.pos = end;
        _.stats.chunks_processed += 1;
        _.stats.items_processed += chunk.len;
        return chunk;
    }

    /// Request early termination of remaining chunks.
    pub fn stop(*_) {
        _.stats.early_stopped = true;
    }

    /// Abort with a pipeline error.
    pub fn fail(*_, err: PipelineError) {
        _.err = err;
        _.stats.errors_seen += 1;
    }

    pub fn isComplete(): bool {
        return _.pos >= _.data.len or _.stats.early_stopped or !_.err.isOk();
    }

    pub fn finalize(): PipelineStats {
        return _.stats;
    }
}

/// Counting & summing reducer useful for aggregation pipelines (object counts, byte totals).
pub struct CountingReducer {
    pub count: usize,
    pub sum: u64,
    pub min_val: u64,
    pub max_val: u64,

    pub static fn new(): CountingReducer {
        return CountingReducer {
            count: 0,
            sum: 0,
            min_val: std.math.maxInt(u64),
            max_val: 0,
        };
    }

    pub fn feed(*_, val: u64): StepAction {
        _.count += 1;
        _.sum += val;
        if (val < _.min_val) _.min_val = val;
        if (val > _.max_val) _.max_val = val;
        return StepAction.Continue;
    }

    pub fn average(): f64 {
        if (_.count == 0) return 0.0;
        return @as(f64, @floatFromInt(_.sum)) / @as(f64, @floatFromInt(_.count));
    }
}

/// Execute a slice-chunked pipeline with a finalizer callback
/// (mirrors `gix_features::parallel::in_parallel_with_finalize`).
pub struct ParallelFinalizeRunner<In, State, Out, Acc> {
    pub static fn run(
        items: []const In,
        opts: ParallelOptions,
        init_state: fn () State,
        consume: fn (In, *State) Out,
        acc: *Acc,
        reduce_fn: fn (*Acc, Out) StepAction,
        finalize_state: fn (*State, *Acc) void,
    ) {
        const opt = opts.optimize(items.len);
        let state = init_state();
        let pos: usize = 0;
        let stopped = false;

        while (pos < items.len and !stopped) {
            const end = @min(items.len, pos + opt.chunk_size);
            let i = pos;
            while (i < end) {
                const out = consume(items[i], &state);
                if (reduce_fn(acc, out) == StepAction.Break) {
                    stopped = true;
                    break;
                }
                i += 1;
            }
            pos = end;
        }

        finalize_state(&state, acc);
    }
}
