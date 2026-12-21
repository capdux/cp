// Source: _ref/bach (https://github.com/gulpjs/bach, v2.0.1, MIT)
// ============================================================================
// lib/gulp/bach.cp — Multi-Threaded Task Composition (series / parallel)
// Uses CP native OS threads (std.Thread) with bounded concurrency (`max_jobs`)
// ============================================================================

const std = @import("std");

/// Function signature for a zero-argument build task.
pub type TaskFn = *const fn () anyerror!void;

/// Composable execution node (single function, serial chain, or parallel fan-out).
pub const TaskKind = enum {
    Func,
    Named,
    Series,
    Parallel,
};

pub struct TaskSpec {
    pub kind: TaskKind = TaskKind.Func,
    pub name: []const u8 = "",
    pub func: TaskFn? = null,
    pub children: []const TaskSpec = &empty_specs,
}

let empty_specs: [0]TaskSpec = [];

/// Create a TaskSpec from a CP function pointer.
pub fn fnTask(f: TaskFn): TaskSpec {
    return TaskSpec{
        .kind = TaskKind.Func,
        .name = "",
        .func = f,
        .children = &empty_specs,
    };
}

/// Create a TaskSpec referencing a registered task by name.
pub fn refTask(name: []const u8): TaskSpec {
    return TaskSpec{
        .kind = TaskKind.Named,
        .name = name,
        .func = null,
        .children = &empty_specs,
    };
}

/// Compose tasks to run strictly in sequence (bach.series).
pub fn series(items: []const TaskSpec): TaskSpec {
    return TaskSpec{
        .kind = TaskKind.Series,
        .name = "series",
        .func = null,
        .children = items,
    };
}

/// Compose tasks to run concurrently across CP OS threads (bach.parallel).
pub fn parallel(items: []const TaskSpec): TaskSpec {
    return TaskSpec{
        .kind = TaskKind.Parallel,
        .name = "parallel",
        .func = null,
        .children = items,
    };
}

/// Per-worker thread state for bounded parallel execution.
struct ParallelWorkerCtx {
    pub func: TaskFn,
    pub failed: std.atomic.Value(bool),
    pub elapsed_ns: i64,
}

fn runWorkerEntry(ctx: *ParallelWorkerCtx) {
    const io = std.Io.Threaded.global_single_threaded.io();
    const t0 = std.Io.Timestamp.now(io, .awake);
    ctx.func() catch {
        ctx.failed.store(true, .release);
    };
    const t1 = std.Io.Timestamp.now(io, .awake);
    ctx.elapsed_ns = @as(i64, @intCast(t0.durationTo(t1).toNanoseconds()));
}

/// Returns effective worker thread limit (`requested_jobs > 0` else CPU core count, clamped to [1, 32]).
pub fn resolveConcurrency(requested_jobs: usize): usize {
    if (requested_jobs > 0) {
        return if (requested_jobs > 32) 32 else requested_jobs;
    }
    const cpu = std.Thread.getCpuCount() catch 4;
    if (cpu < 1) return 1;
    if (cpu > 32) return 32;
    return cpu;
}

/// Execute a slice of `TaskFn` strictly in sequence (stop on first error).
pub fn runSeriesFns(fns: []const TaskFn): void! {
    for (f of fns) {
        f()?;
    }
}

/// Execute a slice of `TaskFn` concurrently on native OS threads (`std.Thread`),
/// bounded to at most `max_jobs` threads at a time.
pub fn runParallelFns(alloc: std.mem.Allocator, fns: []const TaskFn, max_jobs: usize): void! {
    if (fns.len == 0) return;
    if (fns.len == 1) {
        fns[0]()?;
        return;
    }
    const jobs = resolveConcurrency(max_jobs);
    if (jobs <= 1) {
        runSeriesFns(fns)?;
        return;
    }

    let any_failed = false;
    let offset: usize = 0;
    while (offset < fns.len) {
        const batch_len = @min(jobs, fns.len - offset);
        let ctxs = unsafe { alloc.alloc(ParallelWorkerCtx, batch_len) }?;
        defer { unsafe { alloc.free(ctxs); } }
        let threads = unsafe { alloc.alloc(std.Thread?, batch_len) }?;
        defer { unsafe { alloc.free(threads); } }

        let i: usize = 0;
        while (i < batch_len) : (i += 1) {
            ctxs[i] = ParallelWorkerCtx{
                .func = fns[offset + i],
                .failed = std.atomic.Value(bool).init(false),
                .elapsed_ns = 0,
            };
            threads[i] = std.Thread.spawn(.{}, runWorkerEntry, .{ &ctxs[i] }) catch null;
            if (threads[i] == null) {
                // Fallback inline if OS thread spawn limit reached
                runWorkerEntry(&ctxs[i]);
            }
        }

        i = 0;
        while (i < batch_len) : (i += 1) {
            if (th := threads[i]) {
                th.join();
            }
            if (ctxs[i].failed.load(.acquire)) {
                any_failed = true;
            }
        }
        if (any_failed) return error.ParallelTaskFailed;
        offset += batch_len;
    }
}
