// Comprehensive CP Test Suite for cap:gulp (Vinyl + Bach Multi-Threaded + Undertaker + Vinyl-FS)
const std = @import("std");
import { test, expect_eq } from "cap:test";
import {
    VinylFile,
    TaskFn,
    TaskSpec,
    TaskMeta,
    Undertaker,
    VinylPipeline,
    GulpPlugin,
    fnTask,
    refTask,
    series,
    parallel,
    runParallelFns,
    globMatch,
    globBaseDir,
    ensureDir,
    writeFileBytes,
    readFileBytes,
} from "cap:gulp";

let g_parallel_counter = std.atomic.Value(usize).init(0);
let g_series_order: usize = 0;

fn parWorkerA(): void! {
    * = g_parallel_counter.fetchAdd(1, .acq_rel);
}

fn parWorkerB(): void! {
    * = g_parallel_counter.fetchAdd(10, .acq_rel);
}

fn parWorkerC(): void! {
    * = g_parallel_counter.fetchAdd(100, .acq_rel);
}

fn stepOne(): void! {
    g_series_order = g_series_order * 10 + 1;
}

fn stepTwo(): void! {
    g_series_order = g_series_order * 10 + 2;
}

fn upperTransform(alloc: std.mem.Allocator, file: *VinylFile): void! {
    let out = alloc.alloc(u8, file.contents.len)?;
    defer alloc.free(out);
    let i: usize = 0;
    while (i < file.contents.len) : (i += 1) {
        const c = file.contents[i];
        out[i] = if (c >= 'a' && c <= 'z') c - 32 else c;
    }
    file.setContents(alloc, out)?;
}

test("cap:gulp - VinylFile path helpers, clone & setExtname") {
    const alloc = std.testing.allocator;
    let vf = VinylFile.initOwned(alloc, ".", "src", "src/styles/app.less", "body { color: red; }") catch unreachable;
    defer vf.deinit(alloc);

    expect_eq(vf.isBuffer(), true);
    expect_eq(vf.isNull(), false);
    expect_eq(std.mem.eql(u8, vf.relative(), "styles/app.less"), true);
    expect_eq(std.mem.eql(u8, vf.dirname(), "src/styles"), true);
    expect_eq(std.mem.eql(u8, vf.basename(), "app.less"), true);
    expect_eq(std.mem.eql(u8, vf.stem(), "app"), true);
    expect_eq(std.mem.eql(u8, vf.extname(), ".less"), true);

    vf.setExtname(alloc, ".css") catch unreachable;
    expect_eq(std.mem.eql(u8, vf.basename(), "app.css"), true);
    expect_eq(vf.history.items.len, 2);

    let cloned = vf.clone(alloc) catch unreachable;
    defer cloned.deinit(alloc);
    expect_eq(std.mem.eql(u8, cloned.contents, "body { color: red; }"), true);
}

test("cap:gulp - globMatch with *, **, ?, and {a,b} braces") {
    expect_eq(globMatch("src/**/*.css", "src/a/b/main.css"), true);
    expect_eq(globMatch("src/**/*.css", "src/main.css"), true);
    expect_eq(globMatch("src/**/*.{js,ts}", "src/ui/btn.ts"), true);
    expect_eq(globMatch("src/**/*.{js,ts}", "src/ui/btn.css"), false);
    expect_eq(globMatch("a?c.js", "abc.js"), true);
    expect_eq(std.mem.eql(u8, globBaseDir("src/styles/**/*.css"), "src/styles"), true);
}

test("cap:gulp - multi-threaded bach.parallel & series execution") {
    const alloc = std.heap.page_allocator;
    g_parallel_counter.store(0, .release);
    let par_runner = Undertaker.init(alloc);
    defer par_runner.deinit();
    par_runner.opts.max_jobs = 4;
    const par_specs: [3]TaskSpec = [fnTask(parWorkerA), fnTask(parWorkerB), fnTask(parWorkerC)];
    par_runner.taskSpec("par", parallel(par_specs[0..])) catch unreachable;
    par_runner.run("par") catch unreachable;
    expect_eq(g_parallel_counter.load(.acquire), 111);

    g_series_order = 0;
    let runner = Undertaker.init(alloc);
    defer runner.deinit();
    runner.taskFn("one", stepOne) catch unreachable;
    runner.taskFn("two", stepTwo) catch unreachable;
    const seq: [2]TaskSpec = [refTask("one"), refTask("two")];
    runner.taskSpec("both", series(seq[0..])) catch unreachable;
    runner.run("both") catch unreachable;
    expect_eq(g_series_order, 12);
}

test("cap:gulp - Undertaker cycle detection") {
    const alloc = std.heap.page_allocator;
    let runner = Undertaker.init(alloc);
    defer runner.deinit();

    const a_deps: [1]TaskSpec = [refTask("b")];
    const b_deps: [1]TaskSpec = [refTask("a")];
    runner.taskSpec("a", series(a_deps[0..])) catch unreachable;
    runner.taskSpec("b", series(b_deps[0..])) catch unreachable;

    let got_cycle = false;
    runner.run("a") catch |e| {
        if (e == error.CyclicTaskDependency) got_cycle = true;
    };
    expect_eq(got_cycle, true);
}

test("cap:gulp - VinylPipeline multi-threaded pipeParallel + Plugin Hook + no-op dest") {
    const alloc = std.heap.page_allocator;
    const root = "temp/test_gulp_vfs_unit";
    ensureDir("temp/test_gulp_vfs_unit/src");
    writeFileBytes("temp/test_gulp_vfs_unit/src/a.txt", "hello") catch unreachable;
    writeFileBytes("temp/test_gulp_vfs_unit/src/b.txt", "world") catch unreachable;

    const pats: [1][]const u8 = ["temp/test_gulp_vfs_unit/src/*.txt"];
    let pipe = VinylPipeline.src(alloc, pats[0..]) catch unreachable;
    defer pipe.deinit();
    expect_eq(pipe.files.items.len, 2);

    const plugin = GulpPlugin{
        .name = "uppercase",
        .transform = upperTransform,
    };
    * = pipe.usePlugin(plugin, 4) catch unreachable;
    * = pipe.dest("temp/test_gulp_vfs_unit/dist") catch unreachable;
    expect_eq(pipe.written_count, 2);

    if (out_a := readFileBytes(alloc, "temp/test_gulp_vfs_unit/dist/a.txt")) {
        defer alloc.free(out_a);
        expect_eq(std.mem.eql(u8, out_a, "HELLO"), true);
    } else {
        expect_eq(true, false);
    }

    // Second dest() with identical bytes must skip writes (Bazel no-op optimization!)
    let pipe2 = VinylPipeline.src(alloc, pats[0..]) catch unreachable;
    defer pipe2.deinit();
    * = pipe2.pipeParallel(upperTransform, 4) catch unreachable;
    * = pipe2.dest("temp/test_gulp_vfs_unit/dist") catch unreachable;
    expect_eq(pipe2.written_count, 0);
    expect_eq(pipe2.skipped_unchanged, 2);

    std.Io.Dir.deleteTree(.cwd(), std.Io.Threaded.global_single_threaded.io(), root) catch {};
}
