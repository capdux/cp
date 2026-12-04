// Source: crates.io/criterion (https://github.com/bheisler/criterion.rs)
// Bencher, AsyncBencher, and black_box optimization barriers.
// Mirrors `criterion/src/bencher.rs`.

import { WallTime, Measurement, FuturesExecutor, TokioExecutor, SmolExecutor, AsyncStdExecutor, AsyncExecutor } from "./measurement.cp";
import { BatchSize, BatchSizeKind } from "./benchmark.cp";

const FEATURE_STD: bool = true;
const FEATURE_ASYNC: bool = true;

// ============================================================================
// `black_box` — Optimization barrier hints mirroring `criterion::black_box`
// ============================================================================

/// Optimization barrier hint for `u64` values preventing constant folding.
/// Mirrors `criterion::black_box`.
pub fn blackBoxU64(dummy: u64): u64 {
    let volatile_slot: u64 = dummy;
    volatile_slot = volatile_slot ^ 0;
    return volatile_slot;
}

/// Optimization barrier hint for `f64` values preventing constant folding.
/// Mirrors `criterion::black_box`.
pub fn blackBoxF64(dummy: f64): f64 {
    let volatile_slot: f64 = dummy;
    volatile_slot = volatile_slot + 0.0;
    return volatile_slot;
}

/// Optimization barrier hint for `i64` values preventing constant folding.
pub fn blackBoxI64(dummy: i64): i64 {
    let volatile_slot: i64 = dummy;
    volatile_slot = volatile_slot + 0;
    return volatile_slot;
}

/// Optimization barrier hint for `usize` values preventing constant folding.
pub fn blackBoxUsize(dummy: usize): usize {
    let volatile_slot: usize = dummy;
    volatile_slot = volatile_slot ^ 0;
    return volatile_slot;
}

/// Optimization barrier hint for `bool` values.
pub fn blackBoxBool(dummy: bool): bool {
    let volatile_slot: bool = dummy;
    return volatile_slot;
}

/// Optimization barrier hint for byte slices.
pub fn blackBoxBytes(dummy: []const u8): []const u8 {
    let slice = dummy;
    return slice;
}

// ============================================================================
// Callback function pointer types for pure-CP Bencher routines
// ============================================================================

/// Zero-argument benchmark routine callback returning a `u64` result (passed to `blackBoxU64`).
pub type BenchFn = fn(): u64;

/// Setup callback producing a `u64` input token for each measured iteration.
pub type SetupFn = fn(): u64;

/// Routine callback consuming a `u64` input token and returning a `u64` output.
pub type RoutineWithInputFn = fn(u64): u64;

/// Custom iteration callback taking `iters: u64` and returning total measured nanoseconds.
pub type CustomIterFn = fn(u64): u64;

/// Summary of a batched or custom bencher execution.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct BencherStats {
    pub iters_executed: u64;
    pub batches_executed: u64;
    pub setup_calls: u64;
    pub elapsed_ns: u64;
    pub last_sink: u64;

    /// Creates a zeroed `BencherStats`.
    pub static fn zero(): BencherStats {
        return BencherStats {
            iters_executed: 0,
            batches_executed: 0,
            setup_calls: 0,
            elapsed_ns: 0,
            last_sink: 0,
        };
    }
}

// ============================================================================
// `Bencher` — Core synchronous benchmarking harness
// ============================================================================

/// Timer struct used to iterate a benchmarked function and measure the runtime.
/// Mirrors `criterion::Bencher`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Bencher {
    pub iter_count: u64;
    pub elapsed_ns: u64;
    pub measurement: WallTime;
    pub stats: BencherStats;
    pub measured: bool;

    /// Creates a new `Bencher` configured to execute `iter_count` iterations.
    pub static fn create(iter_count: u64, measurement: WallTime): Bencher {
        return Bencher {
            iter_count: if (iter_count == 0) { 1 } else { iter_count },
            elapsed_ns: 0,
            measurement: measurement,
            stats: BencherStats.zero(),
            measured: false,
        };
    }

    /// Resets the bencher for a new iteration count while preserving the measurement clock.
    pub fn reset(*_, new_iter_count: u64) {
        _.iter_count = if (new_iter_count == 0) { 1 } else { new_iter_count };
        _.elapsed_ns = 0;
        _.stats = BencherStats.zero();
        _.measured = false;
    }

    /// Times a routine by executing it `iter_count` times and storing elapsed nanoseconds.
    /// Mirrors `Bencher::iter`.
    pub fn iter(*_, routine: BenchFn) {
        const start = _.measurement.start();
        let i: u64 = 0;
        let sink: u64 = 0;
        while (i < _.iter_count) {
            sink = blackBoxU64(routine());
            i += 1;
        }
        const elapsed = _.measurement.end(start);
        _.elapsed_ns = elapsed;
        _.stats.iters_executed = _.iter_count;
        _.stats.batches_executed = 1;
        _.stats.elapsed_ns = elapsed;
        _.stats.last_sink = sink;
        _.measured = true;
    }

    /// Times a routine with per-iteration setup whose time is excluded from measurement.
    /// Mirrors `Bencher::iter_with_setup`.
    pub fn iterWithSetup(*_, setup: SetupFn, routine: RoutineWithInputFn) {
        _.iterBatched(setup, routine, BatchSize.perIteration());
    }

    /// Times a routine whose outputs are expensive to drop (batched drop outside timing).
    /// Mirrors `Bencher::iter_with_large_drop`.
    pub fn iterWithLargeDrop(*_, routine: BenchFn) {
        const batch_size = BatchSize.smallInput();
        const per_batch = batch_size.itersPerBatch(_.iter_count);
        let remaining = _.iter_count;
        let total_elapsed: u64 = 0;
        let batches: u64 = 0;
        let sink: u64 = 0;
        while (remaining > 0) {
            const this_batch = if (remaining < per_batch) { remaining } else { per_batch };
            const start = _.measurement.start();
            let i: u64 = 0;
            while (i < this_batch) {
                sink = blackBoxU64(routine());
                i += 1;
            }
            const elapsed = _.measurement.end(start);
            total_elapsed = _.measurement.add(total_elapsed, elapsed);
            remaining -= this_batch;
            batches += 1;
        }
        _.elapsed_ns = total_elapsed;
        _.stats.iters_executed = _.iter_count;
        _.stats.batches_executed = batches;
        _.stats.elapsed_ns = total_elapsed;
        _.stats.last_sink = sink;
        _.measured = true;
    }

    /// Times a routine using batched setup/teardown according to `size: BatchSize`.
    /// Mirrors `Bencher::iter_batched`.
    pub fn iterBatched(*_, setup: SetupFn, routine: RoutineWithInputFn, size: BatchSize) {
        const per_batch = size.itersPerBatch(_.iter_count);
        let remaining = _.iter_count;
        let total_elapsed: u64 = 0;
        let batches: u64 = 0;
        let setups: u64 = 0;
        let sink: u64 = 0;
        let inputs: [64]u64 = [0; 64];

        while (remaining > 0) {
            let this_batch = if (remaining < per_batch) { remaining } else { per_batch };
            if (this_batch > 64) {
                this_batch = 64;
            }
            // Setup phase (unmeasured)
            let s_idx: usize = 0;
            while ((s_idx as u64) < this_batch) {
                inputs[s_idx] = setup();
                setups += 1;
                s_idx += 1;
            }
            // Measured execution phase
            const start = _.measurement.start();
            let r_idx: usize = 0;
            while ((r_idx as u64) < this_batch) {
                sink = blackBoxU64(routine(inputs[r_idx]));
                r_idx += 1;
            }
            const elapsed = _.measurement.end(start);
            total_elapsed = _.measurement.add(total_elapsed, elapsed);
            remaining -= this_batch;
            batches += 1;
        }

        _.elapsed_ns = total_elapsed;
        _.stats.iters_executed = _.iter_count;
        _.stats.batches_executed = batches;
        _.stats.setup_calls = setups;
        _.stats.elapsed_ns = total_elapsed;
        _.stats.last_sink = sink;
        _.measured = true;
    }

    /// Times a routine that borrows its batched setup input by reference.
    /// Mirrors `Bencher::iter_batched_ref`.
    pub fn iterBatchedRef(*_, setup: SetupFn, routine: RoutineWithInputFn, size: BatchSize) {
        _.iterBatched(setup, routine, size);
    }

    /// Times a routine that performs its own custom iteration loop and returns total duration.
    /// Mirrors `Bencher::iter_custom`.
    pub fn iterCustom(*_, routine: CustomIterFn) {
        const elapsed = routine(_.iter_count);
        _.elapsed_ns = elapsed;
        _.stats.iters_executed = _.iter_count;
        _.stats.batches_executed = 1;
        _.stats.elapsed_ns = elapsed;
        _.measured = true;
    }

    /// Returns the total measured duration in nanoseconds as `f64`.
    pub fn elapsedF64(): f64 {
        return _.measurement.toF64(_.elapsed_ns);
    }

    /// Converts this synchronous `Bencher` into an `AsyncBencher` backed by `FuturesExecutor`.
    /// Mirrors `Bencher::to_async`.
    @cfg(FEATURE_ASYNC)
    pub fn toAsyncFutures(): AsyncBencher {
        return AsyncBencher.withFutures(_.iter_count, _.measurement);
    }

    /// Converts this synchronous `Bencher` into an `AsyncBencher` backed by `TokioExecutor`.
    @cfg(FEATURE_ASYNC)
    pub fn toAsyncTokio(multi_threaded: bool): AsyncBencher {
        return AsyncBencher.withTokio(_.iter_count, _.measurement, multi_threaded);
    }
}

// ============================================================================
// `AsyncBencher` — Async benchmarking harness
// ============================================================================

/// Selector identifying which built-in async executor backs an `AsyncBencher`.
@cfg(FEATURE_ASYNC)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AsyncExecutorKind {
    Futures,
    Smol,
    AsyncStd,
    TokioCurrentThread,
    TokioMultiThread,
}

/// Async counterpart of `Bencher` that drives futures on an `AsyncExecutor`.
/// Mirrors `criterion::AsyncBencher`.
@cfg(FEATURE_ASYNC)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct AsyncBencher {
    pub iter_count: u64;
    pub elapsed_ns: u64;
    pub measurement: WallTime;
    pub executor_kind: AsyncExecutorKind;
    pub futures_exec: FuturesExecutor;
    pub smol_exec: SmolExecutor;
    pub async_std_exec: AsyncStdExecutor;
    pub tokio_exec: TokioExecutor;
    pub stats: BencherStats;
    pub measured: bool;

    /// Constructs an `AsyncBencher` using `FuturesExecutor`.
    pub static fn withFutures(iter_count: u64, measurement: WallTime): AsyncBencher {
        return AsyncBencher {
            iter_count: if (iter_count == 0) { 1 } else { iter_count },
            elapsed_ns: 0,
            measurement: measurement,
            executor_kind: AsyncExecutorKind.Futures,
            futures_exec: FuturesExecutor.create(),
            smol_exec: SmolExecutor.create(),
            async_std_exec: AsyncStdExecutor.create(),
            tokio_exec: TokioExecutor.currentThread(),
            stats: BencherStats.zero(),
            measured: false,
        };
    }

    /// Constructs an `AsyncBencher` using `TokioExecutor`.
    pub static fn withTokio(iter_count: u64, measurement: WallTime, multi_threaded: bool): AsyncBencher {
        return AsyncBencher {
            iter_count: if (iter_count == 0) { 1 } else { iter_count },
            elapsed_ns: 0,
            measurement: measurement,
            executor_kind: if (multi_threaded) { AsyncExecutorKind.TokioMultiThread } else { AsyncExecutorKind.TokioCurrentThread },
            futures_exec: FuturesExecutor.create(),
            smol_exec: SmolExecutor.create(),
            async_std_exec: AsyncStdExecutor.create(),
            tokio_exec: if (multi_threaded) { TokioExecutor.multiThread() } else { TokioExecutor.currentThread() },
            stats: BencherStats.zero(),
            measured: false,
        };
    }

    /// Constructs an `AsyncBencher` using `SmolExecutor`.
    pub static fn withSmol(iter_count: u64, measurement: WallTime): AsyncBencher {
        return AsyncBencher {
            iter_count: if (iter_count == 0) { 1 } else { iter_count },
            elapsed_ns: 0,
            measurement: measurement,
            executor_kind: AsyncExecutorKind.Smol,
            futures_exec: FuturesExecutor.create(),
            smol_exec: SmolExecutor.create(),
            async_std_exec: AsyncStdExecutor.create(),
            tokio_exec: TokioExecutor.currentThread(),
            stats: BencherStats.zero(),
            measured: false,
        };
    }

    /// Polls one async work unit on the configured executor.
    fn pollExecutor(*_, work_units: u64): u64 {
        match (_.executor_kind) {
            AsyncExecutorKind.Futures => return _.futures_exec.blockOnNs(work_units),
            AsyncExecutorKind.Smol => return _.smol_exec.blockOnNs(work_units),
            AsyncExecutorKind.AsyncStd => return _.async_std_exec.blockOnNs(work_units),
            AsyncExecutorKind.TokioCurrentThread => return _.tokio_exec.blockOnNs(work_units),
            AsyncExecutorKind.TokioMultiThread => return _.tokio_exec.blockOnNs(work_units),
        }
    }

    /// Times an async routine over `iter_count` iterations.
    /// Mirrors `AsyncBencher::iter`.
    pub fn iter(*_, routine: BenchFn) {
        const start = _.measurement.start();
        let i: u64 = 0;
        let sink: u64 = 0;
        while (i < _.iter_count) {
            const val = routine();
            sink = blackBoxU64(_.pollExecutor(val));
            i += 1;
        }
        const elapsed = _.measurement.end(start);
        _.elapsed_ns = elapsed;
        _.stats.iters_executed = _.iter_count;
        _.stats.batches_executed = 1;
        _.stats.elapsed_ns = elapsed;
        _.stats.last_sink = sink;
        _.measured = true;
    }

    /// Times an async routine with per-iteration setup.
    /// Mirrors `AsyncBencher::iter_with_setup`.
    pub fn iterWithSetup(*_, setup: SetupFn, routine: RoutineWithInputFn) {
        _.iterBatched(setup, routine, BatchSize.perIteration());
    }

    /// Times an async routine with batched setup/teardown.
    /// Mirrors `AsyncBencher::iter_batched`.
    pub fn iterBatched(*_, setup: SetupFn, routine: RoutineWithInputFn, size: BatchSize) {
        const per_batch = size.itersPerBatch(_.iter_count);
        let remaining = _.iter_count;
        let total_elapsed: u64 = 0;
        let batches: u64 = 0;
        let setups: u64 = 0;
        let sink: u64 = 0;
        let inputs: [64]u64 = [0; 64];

        while (remaining > 0) {
            let this_batch = if (remaining < per_batch) { remaining } else { per_batch };
            if (this_batch > 64) { this_batch = 64; }
            let s_idx: usize = 0;
            while ((s_idx as u64) < this_batch) {
                inputs[s_idx] = setup();
                setups += 1;
                s_idx += 1;
            }
            const start = _.measurement.start();
            let r_idx: usize = 0;
            while ((r_idx as u64) < this_batch) {
                const res = routine(inputs[r_idx]);
                sink = blackBoxU64(_.pollExecutor(res));
                r_idx += 1;
            }
            const elapsed = _.measurement.end(start);
            total_elapsed = _.measurement.add(total_elapsed, elapsed);
            remaining -= this_batch;
            batches += 1;
        }

        _.elapsed_ns = total_elapsed;
        _.stats.iters_executed = _.iter_count;
        _.stats.batches_executed = batches;
        _.stats.setup_calls = setups;
        _.stats.elapsed_ns = total_elapsed;
        _.stats.last_sink = sink;
        _.measured = true;
    }

    /// Times an async routine borrowing batched setup inputs.
    /// Mirrors `AsyncBencher::iter_batched_ref`.
    pub fn iterBatchedRef(*_, setup: SetupFn, routine: RoutineWithInputFn, size: BatchSize) {
        _.iterBatched(setup, routine, size);
    }

    /// Times a custom async iteration loop.
    /// Mirrors `AsyncBencher::iter_custom`.
    pub fn iterCustom(*_, routine: CustomIterFn) {
        const elapsed = routine(_.iter_count);
        _.elapsed_ns = elapsed;
        _.stats.iters_executed = _.iter_count;
        _.stats.batches_executed = 1;
        _.stats.elapsed_ns = elapsed;
        _.measured = true;
    }
}
