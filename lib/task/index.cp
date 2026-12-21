// ============================================================================
// lib/task/index.cp — CP Native Multi-Threaded Build & Task Engine (`cap:task`)
// Unifies: Vinyl + Bach (Multi-Threaded) + Undertaker (Action Digest Cache)
//          + Vinyl-FS (Vite/Rolldown Plugin Hooks + No-Op Dest Write)
// ============================================================================

const std = @import("std");
import { ManagedVec } from "cap:col";

export { VinylFile } from "./vinyl.cp";
export {
    TaskFn,
    TaskKind,
    TaskSpec,
    fnTask,
    refTask,
    series,
    parallel,
    resolveConcurrency,
    runSeriesFns,
    runParallelFns,
} from "./bach.cp";
export {
    TaskMeta,
    TaskEntry,
    TaskTimingRecord,
    TaskStartHook,
    TaskStopHook,
    TaskHooks,
    RunOptions,
    Undertaker,
} from "./undertaker.cp";
export {
    TransformFn,
    LifecycleHookFn,
    BundleHookFn,
    TaskPlugin,
    SrcOptions,
    DestOptions,
    WatchOptions,
    WatchCallback,
    FileChangeCallback,
    VinylPipeline,
    globMatch,
    globBaseDir,
    globFiles,
    fileMtimeMs,
    fileExists,
    ensureDir,
    readFileBytes,
    writeFileBytes,
    watch,
    watchIncremental,
    replaceAllBytes,
    exec,
} from "./vfs.cp";
export {
    ServeOptions,
    mimeTypeForPath,
    buildStaticHttpResponse,
    serveStatic,
} from "./serve.cp";

import { Undertaker } from "./undertaker.cp";
import { VinylPipeline } from "./vfs.cp";

/// Convenience helper: create a single-pattern `VinylPipeline` (`src("src/**/*.css")`).
pub fn src(alloc: std.mem.Allocator, pattern: []const u8): VinylPipeline! {
    const pats: [1][]const u8 = [pattern];
    return VinylPipeline.src(alloc, pats[0..]);
}

/// Convenience helper: create a multi-pattern `VinylPipeline` (`srcMany(alloc, &[_][]const u8{...})`).
pub fn srcMany(alloc: std.mem.Allocator, patterns: []const []const u8): VinylPipeline! {
    return VinylPipeline.src(alloc, patterns);
}

/// Standard CLI entrypoint helper for `task.cp` scripts invoked by `cap task`.
/// Parses `--tasks`, `--timings`, `--no-cache`, `--jobs=<n>`, and target task name (default: "default" or "build").
pub fn runTaskCli(runner: *Undertaker, args: []const []const u8): void! {
    let list_only = false;
    let target_name: []const u8 = "";

    for (arg of args) {
        if (std.mem.eql(u8, arg, "--tasks") || std.mem.eql(u8, arg, "-T") || std.mem.eql(u8, arg, "--list")) {
            list_only = true;
        } else if (std.mem.eql(u8, arg, "--timings")) {
            runner.opts.show_timings = true;
        } else if (std.mem.eql(u8, arg, "--no-cache")) {
            runner.opts.use_cache = false;
        } else if (std.mem.startsWith(u8, arg, "--jobs=")) {
            const val = arg[7..];
            runner.opts.max_jobs = std.fmt.parseInt(usize, val, 10) catch 0;
        } else if (!std.mem.startsWith(u8, arg, "-") && target_name.len == 0) {
            target_name = arg;
        }
    }

    if (list_only) {
        runner.printTree();
        return;
    }

    if (target_name.len == 0) {
        if (runner.findIndex("default") != null) {
            target_name = "default";
        } else if (runner.findIndex("build") != null) {
            target_name = "build";
        } else {
            runner.printTree();
            return;
        }
    }
    runner.run(target_name)?;
}

/// Zero-boilerplate CLI entrypoint reading `/proc/self/cmdline` (Zig 0.17 compatible).
pub fn runTaskCliFromOsArgv(runner: *Undertaker): void! {
    const io = std.Io.Threaded.global_single_threaded.io();
    let args_list = ManagedVec<[]const u8>.init(runner.alloc);
    defer args_list.deinit();

    if (f := std.Io.Dir.openFileAbsolute(io, "/proc/self/cmdline", .{}) catch null) {
        defer f.close(io);
        let raw_buf: [8192]u8 = undefined;
        let rdr = f.reader(io, &.{});
        const n = rdr.interface.readSliceShort(&raw_buf) catch 0;
        let it = std.mem.splitScalar(u8, raw_buf[0..n], 0);
        * = it.next(); // skip argv[0]
        while (tok := it.next()) {
            if (tok.len > 0) args_list.push(tok)?;
        }
    }
    runTaskCli(runner, args_list.items)?;
}
