// Source: _ref/undertaker (https://github.com/gulpjs/undertaker, v2.0.0, MIT)
// ============================================================================
// lib/gulp/undertaker.cp — Task Registry, DAG Cycle Check, Multi-Threaded
// Executor, Bazel/Turborepo Action Digest Cache & --timings Profiler
// ============================================================================

const std = @import("std");
import { ManagedVec } from "cap:col";
import { TaskFn, TaskKind, TaskSpec, fnTask, resolveConcurrency, runParallelFns } from "./bach.cp";
import { globFiles, readFileBytes, fileExists, ensureDir, writeFileBytes } from "./vfs.cp";

pub struct TaskMeta {
    pub desc: []const u8 = "",
    pub inputs: []const []const u8 = &empty_str_slice,
    pub outputs: []const []const u8 = &empty_str_slice,
}

let empty_str_slice: [0][]const u8 = [];

pub struct TaskEntry {
    pub name: []const u8 = "",
    pub spec: TaskSpec = TaskSpec{},
    pub meta: TaskMeta = TaskMeta{},
    pub last_run_ms: i64 = 0,
}

pub struct TaskTimingRecord {
    pub name: []const u8 = "",
    pub elapsed_ms: f64 = 0.0,
    pub cache_hit: bool = false,
}

pub type TaskStartHook = *const fn ([]const u8) void;
pub type TaskStopHook = *const fn ([]const u8, f64, bool) void;

pub struct TaskHooks {
    pub on_start: TaskStartHook? = null,
    pub on_stop: TaskStopHook? = null,
    pub on_error: TaskStartHook? = null,
}

pub struct RunOptions {
    pub use_cache: bool = true,
    pub show_timings: bool = false,
    pub max_jobs: usize = 0, // 0 = auto CPU count
    pub cache_dir: []const u8 = ".cap/task-cache",
    pub hooks: TaskHooks = TaskHooks{},
}

/// Core Undertaker registry & multi-threaded DAG task runner.
pub struct Undertaker {
    pub alloc: std.mem.Allocator,
    pub entries: ManagedVec<TaskEntry>,
    pub timings: ManagedVec<TaskTimingRecord>,
    pub opts: RunOptions = RunOptions{},

    pub static fn init(alloc: std.mem.Allocator): Undertaker {
        return Undertaker{
            .alloc = alloc,
            .entries = ManagedVec<TaskEntry>.init(alloc),
            .timings = ManagedVec<TaskTimingRecord>.init(alloc),
            .opts = RunOptions{},
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit();
        _.timings.deinit();
    }

    /// Register a task with optional description and Bazel/Turborepo `inputs`/`outputs` cache spec.
    pub fn register(*_, name: []const u8, spec: TaskSpec, meta: TaskMeta): void! {
        for (*e of _.entries.items) {
            if (std.mem.eql(u8, e.name, name)) {
                e.spec = spec;
                e.meta = meta;
                return;
            }
        }
        _.entries.push(TaskEntry{
            .name = name,
            .spec = spec,
            .meta = meta,
            .last_run_ms = 0,
        })?;
    }

    /// Convenience: register a function task.
    pub fn taskFn(*_, name: []const u8, f: TaskFn): void! {
        _.register(name, fnTask(f), TaskMeta{})?;
    }

    /// Convenience: register a composed (`series` / `parallel`) task.
    pub fn taskSpec(*_, name: []const u8, spec: TaskSpec): void! {
        _.register(name, spec, TaskMeta{})?;
    }

    pub fn findIndex(name: []const u8): usize? {
        let idx: usize = 0;
        while (idx < _.entries.items.len) : (idx += 1) {
            if (std.mem.eql(u8, _.entries.items[idx].name, name)) return idx;
        }
        return null;
    }

    /// Returns last run timestamp in milliseconds (for incremental `since` filtering).
    pub fn lastRun(name: []const u8): i64 {
        if (idx := _.findIndex(name)) {
            return _.entries.items[idx].last_run_ms;
        }
        return 0;
    }

    /// Print self-documenting task tree (like `gulp --tasks` / `just --list`).
    pub fn printTree() {
        std.debug.print("Available tasks ({d}):\n", .{_.entries.items.len});
        for (e of _.entries.items) {
            const kind_tag = switch (e.spec.kind) {
                .Func => "fn",
                .Named => "ref",
                .Series => "series",
                .Parallel => "parallel",
            };
            if (e.meta.desc.len > 0) {
                std.debug.print("  ├── {s:<18} [{s:<8}]  {s}\n", .{ e.name, kind_tag, e.meta.desc });
            } else {
                std.debug.print("  ├── {s:<18} [{s:<8}]\n", .{ e.name, kind_tag });
            }
            if (e.spec.children.len > 0) {
                for (ch of e.spec.children) {
                    if (ch.name.len > 0) {
                        std.debug.print("  │     └── {s}\n", .{ch.name});
                    }
                }
            }
        }
    }

    /// Compute deterministic Action Digest (SHA-256 of task name + sorted input files & contents).
    fn computeActionDigest(name: []const u8, inputs: []const []const u8): []u8! {
        let hasher = std.crypto.hash.sha2.Sha256.init(.{});
        hasher.update("cap-task-v1\x00");
        hasher.update(name);
        hasher.update("\x00");

        let matched = globFiles(_.alloc, ".", inputs)?;
        defer {
            for (p of matched.items) { unsafe { _.alloc.free(p); } }
            matched.deinit();
        }

        for (rel of matched.items) {
            hasher.update(rel);
            hasher.update("\x00");
            if (bytes := readFileBytes(_.alloc, rel)) {
                defer { unsafe { _.alloc.free(bytes); } }
                hasher.update(bytes);
            }
            hasher.update("\x00");
        }
        let digest: [32]u8 = undefined;
        hasher.final(&digest);
        const hex = std.fmt.bytesToHex(digest, .lower);
        return unsafe { _.alloc.dupe(u8, hex[0..]) };
    }

    fn checkActionCache(name: []const u8, meta: TaskMeta): ([]u8)? {
        if (!_.opts.use_cache || meta.inputs.len == 0 || meta.outputs.len == 0) return null;
        const digest = _.computeActionDigest(name, meta.inputs) catch return null;
        const marker_path = std.fmt.allocPrint(_.alloc, "{s}/{s}.ok", .{ _.opts.cache_dir, digest }) catch {
            unsafe { _.alloc.free(digest); }
            return null;
        };
        defer { unsafe { _.alloc.free(marker_path); } }
        if (!fileExists(marker_path)) {
            unsafe { _.alloc.free(digest); }
            return null;
        }
        // Verify all declared outputs still exist on disk
        for (out_p of meta.outputs) {
            if (!fileExists(out_p)) {
                unsafe { _.alloc.free(digest); }
                return null;
            }
        }
        return digest;
    }

    fn saveActionCache(name: []const u8, meta: TaskMeta) {
        if (!_.opts.use_cache || meta.inputs.len == 0 || meta.outputs.len == 0) return;
        const digest = _.computeActionDigest(name, meta.inputs) catch return;
        defer { unsafe { _.alloc.free(digest); } }
        ensureDir(_.opts.cache_dir);
        const marker_path = std.fmt.allocPrint(_.alloc, "{s}/{s}.ok", .{ _.opts.cache_dir, digest }) catch return;
        defer { unsafe { _.alloc.free(marker_path); } }
        writeFileBytes(marker_path, name) catch {};
    }

    /// Execute a registered task by name with cycle detection, Action Digest cache & timing profiler.
    pub fn run(*_, name: []const u8): void! {
        let stack = ManagedVec<[]const u8>.init(_.alloc);
        defer stack.deinit();
        _.runInternal(name, &stack)?;
        if (_.opts.show_timings) {
            _.printTimings();
        }
    }

    fn runInternal(*_, name: []const u8, stack: *ManagedVec<[]const u8>): void! {
        // DAG cycle detection
        for (active of stack.items) {
            if (std.mem.eql(u8, active, name)) {
                std.debug.print("✗ Cyclic task dependency detected involving '{s}'\n", .{name});
                return error.CyclicTaskDependency;
            }
        }
        const idx = _.findIndex(name) orelse {
            std.debug.print("✗ Task '{s}' is not registered.\n", .{name});
            return error.TaskNotFound;
        };
        const entry = _.entries.items[idx];

        // Bazel/Turborepo Action Digest cache check
        if (hit_digest := _.checkActionCache(name, entry.meta)) {
            defer { unsafe { _.alloc.free(hit_digest); } }
            if (h := _.opts.hooks.on_start) h(name);
            std.debug.print("  ⚡ [HIT]  {s} (cached {s})\n", .{ name, hit_digest[0..12] });
            _.timings.push(TaskTimingRecord{
                .name = name,
                .elapsed_ms = 0.0,
                .cache_hit = true,
            }) catch {};
            if (h := _.opts.hooks.on_stop) h(name, 0.0, true);
            return;
        }

        stack.push(name)?;
        defer { * = stack.pop(); }

        if (h := _.opts.hooks.on_start) h(name);
        const io = std.Io.Threaded.global_single_threaded.io();
        const t0 = std.Io.Timestamp.now(io, .awake);
        std.debug.print("  ▶ [RUN]  {s}...\n", .{name});
        _.execSpec(entry.spec, stack) catch |e| {
            if (h := _.opts.hooks.on_error) h(name);
            return e;
        };
        const t1 = std.Io.Timestamp.now(io, .awake);
        const elapsed_ns = t0.durationTo(t1).toNanoseconds();
        const elapsed_ms: f64 = @as(f64, @floatFromInt(elapsed_ns)) / 1_000_000.0;

        _.entries.items[idx].last_run_ms = @as(i64, @intCast(t1.toMilliseconds()));
        _.saveActionCache(name, entry.meta);
        std.debug.print("  ✓ [DONE] {s} ({d:.2}ms)\n", .{ name, elapsed_ms });
        _.timings.push(TaskTimingRecord{
            .name = name,
            .elapsed_ms = elapsed_ms,
            .cache_hit = false,
        }) catch {};
        if (h := _.opts.hooks.on_stop) h(name, elapsed_ms, false);
    }

    fn execSpec(*_, spec: TaskSpec, stack: *ManagedVec<[]const u8>): void! {
        switch (spec.kind) {
            .Func => {
                if (f := spec.func) {
                    f()?;
                }
            },
            .Named => {
                _.runInternal(spec.name, stack)?;
            },
            .Series => {
                for (ch of spec.children) {
                    _.execSpec(ch, stack)?;
                }
            },
            .Parallel => {
                // Collect direct runnable leaves or spawn threads per child
                let jobs = resolveConcurrency(_.opts.max_jobs);
                if (spec.children.len <= 1 || jobs <= 1) {
                    for (ch of spec.children) {
                        _.execSpec(ch, stack)?;
                    }
                    return;
                }
                // Check if all children are pure Func tasks -> fast native OS thread fan-out
                let all_funcs = true;
                for (ch of spec.children) {
                    if (ch.kind != TaskKind.Func || ch.func == null) {
                        all_funcs = false;
                        break;
                    }
                }
                if (all_funcs) {
                    let fns = unsafe { _.alloc.alloc(TaskFn, spec.children.len) }?;
                    defer { unsafe { _.alloc.free(fns); } }
                    let i: usize = 0;
                    while (i < spec.children.len) : (i += 1) {
                        fns[i] = spec.children[i].func.?;
                    }
                    runParallelFns(_.alloc, fns, jobs)?;
                    return;
                }
                // Mixed named/nested parallel tasks: spawn OS threads for independent branches
                let branch_ctxs = unsafe { _.alloc.alloc(BranchWorkerCtx, spec.children.len) }?;
                defer { unsafe { _.alloc.free(branch_ctxs); } }
                let threads = unsafe { _.alloc.alloc(std.Thread?, spec.children.len) }?;
                defer { unsafe { _.alloc.free(threads); } }

                let offset: usize = 0;
                let any_failed = false;
                while (offset < spec.children.len) {
                    const batch = @min(jobs, spec.children.len - offset);
                    let i: usize = 0;
                    while (i < batch) : (i += 1) {
                        branch_ctxs[offset + i] = BranchWorkerCtx{
                            .runner = _,
                            .spec = spec.children[offset + i],
                            .failed = std.atomic.Value(bool).init(false),
                        };
                        threads[offset + i] = std.Thread.spawn(.{}, runBranchWorker, .{ &branch_ctxs[offset + i] }) catch null;
                        if (threads[offset + i] == null) {
                            runBranchWorker(&branch_ctxs[offset + i]);
                        }
                    }
                    i = 0;
                    while (i < batch) : (i += 1) {
                        if (th := threads[offset + i]) {
                            th.join();
                        }
                        if (branch_ctxs[offset + i].failed.load(.acquire)) {
                            any_failed = true;
                        }
                    }
                    if (any_failed) return error.ParallelTaskFailed;
                    offset += batch;
                }
            },
        }
    }

    pub fn printTimings() {
        std.debug.print("\nTask Timings Summary:\n", .{});
        let total_ms: f64 = 0.0;
        let hits: usize = 0;
        for (r of _.timings.items) {
            total_ms += r.elapsed_ms;
            if (r.cache_hit) {
                hits += 1;
                std.debug.print("  [HIT ] {s:<22}   0.00ms\n", .{r.name});
            } else {
                std.debug.print("  [MISS] {s:<22} {d:>7.2}ms\n", .{ r.name, r.elapsed_ms });
            }
        }
        std.debug.print("  Total: {d:.2}ms ({d}/{d} cache hits)\n", .{ total_ms, hits, _.timings.items.len });
    }
}

struct BranchWorkerCtx {
    pub runner: *Undertaker,
    pub spec: TaskSpec,
    pub failed: std.atomic.Value(bool),
}

fn runBranchWorker(ctx: *BranchWorkerCtx) {
    let local_stack = ManagedVec<[]const u8>.init(ctx.runner.alloc);
    defer local_stack.deinit();
    ctx.runner.execSpec(ctx.spec, &local_stack) catch {
        ctx.failed.store(true, .release);
    };
}
