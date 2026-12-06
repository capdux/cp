const std = @import("std");
const main_mod = @import("main.zig");

const DiscoveredTask = struct {
    name: []u8,
    src_glob: ?[]u8 = null,
    dest_dir: ?[]u8 = null,
    is_parallel: bool = false,
    is_series: bool = false,
    deps: std.ArrayList([]u8) = .empty,

    fn deinit(self: *DiscoveredTask, allocator: std.mem.Allocator) void {
        allocator.free(self.name);
        if (self.src_glob) |s| allocator.free(s);
        if (self.dest_dir) |d| allocator.free(d);
        for (self.deps.items) |dep| allocator.free(dep);
        self.deps.deinit(allocator);
    }
};

fn fileExists(path: []const u8) bool {
    return (main_mod.fs_shim.cwd().statFile(path) catch null) != null;
}

pub fn hasTaskFileInCwd() bool {
    return fileExists("task.cp") or
        fileExists("capfile.cp") or
        fileExists("build.cp") or
        fileExists("gulpfile.js") or
        fileExists("gulpfile.mjs") or
        fileExists("gulpfile.ts");
}

fn findExistingTaskFile() ?[]const u8 {
    const cands = [_][]const u8{ "task.cp", "capfile.cp", "build.cp" };
    for (cands) |c| {
        if (fileExists(c)) return c;
    }
    return null;
}

fn findGulpfile() ?[]const u8 {
    const cands = [_][]const u8{ "gulpfile.js", "gulpfile.mjs", "gulpfile.ts" };
    for (cands) |c| {
        if (fileExists(c)) return c;
    }
    return null;
}

fn isIdent(c: u8) bool {
    return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9') or c == '_' or c == '-';
}

fn extractFirstQuotedArg(src: []const u8, start: usize) ?[]const u8 {
    var i = start;
    while (i < src.len and (src[i] == ' ' or src[i] == '\t' or src[i] == '\n' or src[i] == '\r')) : (i += 1) {}
    if (i >= src.len) return null;
    const q = src[i];
    if (q != '\'' and q != '"') return null;
    i += 1;
    const begin = i;
    while (i < src.len and src[i] != q and src[i] != '\n') : (i += 1) {}
    if (i >= src.len or src[i] != q) return null;
    return src[begin..i];
}

fn addUniqueTask(allocator: std.mem.Allocator, list: *std.ArrayList(DiscoveredTask), name: []const u8) !*DiscoveredTask {
    for (list.items) |*t| {
        if (std.mem.eql(u8, t.name, name)) return t;
    }
    try list.append(allocator, .{ .name = try allocator.dupe(u8, name) });
    return &list.items[list.items.len - 1];
}

fn parseDepsInsideParens(allocator: std.mem.Allocator, slice: []const u8, out: *std.ArrayList([]u8)) !void {
    var i: usize = 0;
    while (i < slice.len) {
        if (slice[i] == '\'' or slice[i] == '"') {
            const q = slice[i];
            i += 1;
            const b = i;
            while (i < slice.len and slice[i] != q) : (i += 1) {}
            if (i > b) try out.append(allocator, try allocator.dupe(u8, slice[b..i]));
            if (i < slice.len) i += 1;
        } else if ((slice[i] >= 'a' and slice[i] <= 'z') or (slice[i] >= 'A' and slice[i] <= 'Z') or slice[i] == '_') {
            const b = i;
            while (i < slice.len and isIdent(slice[i])) : (i += 1) {}
            const tok = slice[b..i];
            if (!std.mem.eql(u8, tok, "series") and !std.mem.eql(u8, tok, "parallel") and !std.mem.eql(u8, tok, "gulp")) {
                try out.append(allocator, try allocator.dupe(u8, tok));
            }
        } else {
            i += 1;
        }
    }
}

/// Static parser converting `gulpfile.js` / `gulpfile.mjs` / `gulpfile.ts` into a runnable `task.cp`.
fn generateTaskCpFromGulpfile(allocator: std.mem.Allocator, gulpfile_path: []const u8) ![]u8 {
    const content = try main_mod.fs_shim.cwd().readFileAlloc(allocator, gulpfile_path, 4 * 1024 * 1024);
    defer allocator.free(content);

    var tasks: std.ArrayList(DiscoveredTask) = .empty;
    defer {
        for (tasks.items) |*t| t.deinit(allocator);
        tasks.deinit(allocator);
    }

    var lines = std.mem.splitScalar(u8, content, '\n');
    var current_task: ?usize = null;

    while (lines.next()) |raw_line| {
        const line = std.mem.trim(u8, raw_line, " \t\r");
        if (line.len == 0 or std.mem.startsWith(u8, line, "//")) continue;

        // Pattern 1: gulp.task('name', ...) or task('name', ...)
        if (std.mem.indexOf(u8, line, "task(")) |tpos| {
            if (extractFirstQuotedArg(line, tpos + 5)) |tname| {
                if (tname.len > 0) {
                    const t = try addUniqueTask(allocator, &tasks, tname);
                    current_task = tasks.items.len - 1;
                    if (std.mem.indexOf(u8, line, "series(")) |spos| {
                        t.is_series = true;
                        if (std.mem.indexOfScalarPos(u8, line, spos + 7, ')')) |epos| {
                            try parseDepsInsideParens(allocator, line[spos + 7 .. epos], &t.deps);
                        }
                    } else if (std.mem.indexOf(u8, line, "parallel(")) |ppos| {
                        t.is_parallel = true;
                        if (std.mem.indexOfScalarPos(u8, line, ppos + 9, ')')) |epos| {
                            try parseDepsInsideParens(allocator, line[ppos + 9 .. epos], &t.deps);
                        }
                    }
                }
            }
        }

        // Pattern 2: export [async] function name(...)
        if (std.mem.startsWith(u8, line, "export ")) {
            var rest = std.mem.trimStart(u8, line["export ".len..], " \t");
            if (std.mem.startsWith(u8, rest, "async ")) {
                rest = std.mem.trimStart(u8, rest["async ".len..], " \t");
            }
            if (std.mem.startsWith(u8, rest, "function ")) {
                const after_fn = std.mem.trimStart(u8, rest["function ".len..], " \t");
                var end: usize = 0;
                while (end < after_fn.len and isIdent(after_fn[end])) : (end += 1) {}
                if (end > 0) {
                    _ = try addUniqueTask(allocator, &tasks, after_fn[0..end]);
                    current_task = tasks.items.len - 1;
                }
            } else if (std.mem.startsWith(u8, rest, "const ")) {
                const after_c = std.mem.trimStart(u8, rest["const ".len..], " \t");
                var end: usize = 0;
                while (end < after_c.len and isIdent(after_c[end])) : (end += 1) {}
                if (end > 0) {
                    const t = try addUniqueTask(allocator, &tasks, after_c[0..end]);
                    current_task = tasks.items.len - 1;
                    if (std.mem.indexOf(u8, rest, "series(")) |spos| {
                        t.is_series = true;
                        if (std.mem.indexOfScalarPos(u8, rest, spos + 7, ')')) |epos| {
                            try parseDepsInsideParens(allocator, rest[spos + 7 .. epos], &t.deps);
                        }
                    } else if (std.mem.indexOf(u8, rest, "parallel(")) |ppos| {
                        t.is_parallel = true;
                        if (std.mem.indexOfScalarPos(u8, rest, ppos + 9, ')')) |epos| {
                            try parseDepsInsideParens(allocator, rest[ppos + 9 .. epos], &t.deps);
                        }
                    }
                }
            }
        }

        // Pattern 3: exports.name = ...
        if (std.mem.startsWith(u8, line, "exports.")) {
            const after_e = line["exports.".len..];
            var end: usize = 0;
            while (end < after_e.len and isIdent(after_e[end])) : (end += 1) {}
            if (end > 0) {
                const t = try addUniqueTask(allocator, &tasks, after_e[0..end]);
                current_task = tasks.items.len - 1;
                if (std.mem.indexOf(u8, line, "series(")) |spos| {
                    t.is_series = true;
                    if (std.mem.indexOfScalarPos(u8, line, spos + 7, ')')) |epos| {
                        try parseDepsInsideParens(allocator, line[spos + 7 .. epos], &t.deps);
                    }
                } else if (std.mem.indexOf(u8, line, "parallel(")) |ppos| {
                    t.is_parallel = true;
                    if (std.mem.indexOfScalarPos(u8, line, ppos + 9, ')')) |epos| {
                        try parseDepsInsideParens(allocator, line[ppos + 9 .. epos], &t.deps);
                    }
                }
            }
        }

        // Capture src('...') and dest('...') inside current task body
        if (current_task) |cidx| {
            if (tasks.items[cidx].src_glob == null) {
                if (std.mem.indexOf(u8, line, "src(")) |sp| {
                    if (extractFirstQuotedArg(line, sp + 4)) |glob| {
                        tasks.items[cidx].src_glob = try allocator.dupe(u8, glob);
                    }
                }
            }
            if (tasks.items[cidx].dest_dir == null) {
                if (std.mem.indexOf(u8, line, "dest(")) |dp| {
                    if (extractFirstQuotedArg(line, dp + 5)) |dir| {
                        tasks.items[cidx].dest_dir = try allocator.dupe(u8, dir);
                    }
                }
            }
        }
    }

    // Emit clean, compilable CP `task.cp`
    var out: std.ArrayList(u8) = .empty;
    defer out.deinit(allocator);
    try out.appendSlice(allocator, "// Auto-generated by `cap task` from ");
    try out.appendSlice(allocator, gulpfile_path);
    try out.appendSlice(allocator, "\n// Edit freely to customize native multi-threaded CP build pipelines!\n\n");
    try out.appendSlice(allocator, "const std = @import(\"std\");\n");
    try out.appendSlice(allocator, "import { Undertaker, TaskMeta, TaskSpec, fnTask, refTask, series, parallel, src, runTaskCliFromOsArgv } from \"cap:gulp\";\n\n");

    if (tasks.items.len == 0) {
        try out.appendSlice(allocator, "fn defaultTask(): void! {\n    std.debug.print(\"Running migrated default task...\\n\", .{});\n}\n\n");
    } else {
        for (tasks.items) |t| {
            if (t.is_series or t.is_parallel) continue;
            const safe_fn = try std.fmt.allocPrint(allocator, "task_{s}", .{t.name});
            defer allocator.free(safe_fn);
            for (safe_fn) |*ch| {
                if (ch.* == '-') ch.* = '_';
            }
            const hdr = try std.fmt.allocPrint(allocator, "fn {s}(): void! {{\n", .{safe_fn});
            defer allocator.free(hdr);
            try out.appendSlice(allocator, hdr);

            if (t.src_glob != null and t.dest_dir != null) {
                const body = try std.fmt.allocPrint(
                    allocator,
                    "    const alloc = std.heap.page_allocator;\n    let pipe = src(alloc, \"{s}\")?;\n    defer pipe.deinit();\n    * = pipe.dest(\"{s}\")?;\n",
                    .{ t.src_glob.?, t.dest_dir.? },
                );
                defer allocator.free(body);
                try out.appendSlice(allocator, body);
            } else {
                const body = try std.fmt.allocPrint(
                    allocator,
                    "    // TODO(migrate): ported from {s} task '{s}'\n    std.debug.print(\"  [task:{s}] executed\\n\", .{{}});\n",
                    .{ gulpfile_path, t.name, t.name },
                );
                defer allocator.free(body);
                try out.appendSlice(allocator, body);
            }
            try out.appendSlice(allocator, "}\n\n");
        }
    }

    try out.appendSlice(allocator, "pub fn main(): void! {\n");
    try out.appendSlice(allocator, "    const alloc = std.heap.page_allocator;\n");
    try out.appendSlice(allocator, "    let runner = Undertaker.init(alloc);\n");
    try out.appendSlice(allocator, "    defer runner.deinit();\n\n");

    if (tasks.items.len == 0) {
        try out.appendSlice(allocator, "    runner.register(\"default\", fnTask(defaultTask), TaskMeta{ .desc = \"Default task\" })?;\n");
    } else {
        for (tasks.items) |t| {
            if (t.is_series or t.is_parallel) {
                const arr_name = try std.fmt.allocPrint(allocator, "deps_{s}", .{t.name});
                defer allocator.free(arr_name);
                for (arr_name) |*ch| {
                    if (ch.* == '-') ch.* = '_';
                }
                const arr_hdr = try std.fmt.allocPrint(allocator, "    const {s}: [{d}]TaskSpec = [", .{ arr_name, t.deps.items.len });
                defer allocator.free(arr_hdr);
                try out.appendSlice(allocator, arr_hdr);
                for (t.deps.items, 0..) |d, di| {
                    if (di > 0) try out.appendSlice(allocator, ", ");
                    const r = try std.fmt.allocPrint(allocator, "refTask(\"{s}\")", .{d});
                    defer allocator.free(r);
                    try out.appendSlice(allocator, r);
                }
                try out.appendSlice(allocator, "];\n");
                const comb = if (t.is_parallel) "parallel" else "series";
                const reg = try std.fmt.allocPrint(
                    allocator,
                    "    runner.register(\"{s}\", {s}({s}[0..]), TaskMeta{{ .desc = \"Composed ({s}) from {s}\" }})?;\n",
                    .{ t.name, comb, arr_name, comb, gulpfile_path },
                );
                defer allocator.free(reg);
                try out.appendSlice(allocator, reg);
            } else {
                const safe_fn = try std.fmt.allocPrint(allocator, "task_{s}", .{t.name});
                defer allocator.free(safe_fn);
                for (safe_fn) |*ch| {
                    if (ch.* == '-') ch.* = '_';
                }
                if (t.src_glob != null and t.dest_dir != null) {
                    const reg = try std.fmt.allocPrint(
                        allocator,
                        "    const in_{s}: [1][]const u8 = [\"{s}\"];\n    const out_{s}: [1][]const u8 = [\"{s}\"];\n    runner.register(\"{s}\", fnTask({s}), TaskMeta{{ .desc = \"Pipeline {s} -> {s}\", .inputs = in_{s}[0..], .outputs = out_{s}[0..] }})?;\n",
                        .{ safe_fn, t.src_glob.?, safe_fn, t.dest_dir.?, t.name, safe_fn, t.src_glob.?, t.dest_dir.?, safe_fn, safe_fn },
                    );
                    defer allocator.free(reg);
                    try out.appendSlice(allocator, reg);
                } else {
                    const reg = try std.fmt.allocPrint(
                        allocator,
                        "    runner.register(\"{s}\", fnTask({s}), TaskMeta{{ .desc = \"Migrated from {s}\" }})?;\n",
                        .{ t.name, safe_fn, gulpfile_path },
                    );
                    defer allocator.free(reg);
                    try out.appendSlice(allocator, reg);
                }
            }
        }
    }

    try out.appendSlice(allocator, "\n    runTaskCliFromOsArgv(*runner)?;\n");
    try out.appendSlice(allocator, "}\n");

    return try out.toOwnedSlice(allocator);
}

fn generateStarterTaskCp() []const u8 {
    return
    \\// CP Native Multi-Threaded Build Pipeline (`cap task`)
    \\const std = @import("std");
    \\import { Undertaker, TaskMeta, TaskSpec, fnTask, refTask, series, parallel, src, runTaskCliFromOsArgv } from "cap:gulp";
    \\
    \\fn copyAssets(): void! {
    \\    const alloc = std.heap.page_allocator;
    \\    let pipe = src(alloc, "src/**/*")?;
    \\    defer pipe.deinit();
    \\    * = pipe.dest("dist")?;
    \\}
    \\
    \\pub fn main(): void! {
    \\    const alloc = std.heap.page_allocator;
    \\    let runner = Undertaker.init(alloc);
    \\    defer runner.deinit();
    \\
    \\    const in_assets: [1][]const u8 = ["src/**/*"];
    \\    const out_assets: [1][]const u8 = ["dist"];
    \\    runner.register("assets", fnTask(copyAssets), TaskMeta{
    \\        .desc = "Copy project assets into dist/",
    \\        .inputs = in_assets[0..],
    \\        .outputs = out_assets[0..],
    \\    })?;
    \\    const build_deps: [1]TaskSpec = [refTask("assets")];
    \\    runner.register("build", series(build_deps[0..]), TaskMeta{ .desc = "Default build pipeline" })?;
    \\
    \\    runTaskCliFromOsArgv(*runner)?;
    \\}
    \\
    ;
}

pub fn printUsage() void {
    const msg =
        \\Usage: cap task [name] [options]
        \\
        \\Run native multi-threaded CP build/task pipelines (task.cp -> capfile.cp -> build.cp).
        \\If no task.cp exists and gulpfile.js/mjs/ts is present, auto-generates task.cp on first run.
        \\
        \\Options:
        \\  -T, --tasks, --list   List registered tasks and dependency tree
        \\  --timings             Print per-task execution timings and cache HIT/MISS report
        \\  --no-cache            Bypass Bazel/Turborepo Action Digest cache
        \\  --jobs=<n>            Max parallel OS worker threads (default: CPU core count)
        \\  --init                Generate task.cp (from gulpfile.js if present, else starter template)
        \\  --file=<path>         Specify custom task script path
        \\  -h, --help            Show this help message
        \\
    ;
    std.Io.File.stdout().writeStreamingAll(main_mod.global_io, msg) catch {};
}

pub fn handleTask(allocator: std.mem.Allocator, args: []const []const u8) !void {
    var init_only = false;
    var explicit_file: ?[]const u8 = null;
    var forward_args: std.ArrayList([]const u8) = .empty;
    defer forward_args.deinit(allocator);

    for (args) |arg| {
        if (std.mem.eql(u8, arg, "-h") or std.mem.eql(u8, arg, "--help")) {
            printUsage();
            return;
        } else if (std.mem.eql(u8, arg, "--init")) {
            init_only = true;
        } else if (std.mem.startsWith(u8, arg, "--file=")) {
            explicit_file = arg["--file=".len..];
        } else {
            try forward_args.append(allocator, arg);
        }
    }

    var task_file: ?[]const u8 = explicit_file orelse findExistingTaskFile();
    if (init_only or task_file == null) {
        if (findGulpfile()) |gf| {
            const generated = try generateTaskCpFromGulpfile(allocator, gf);
            defer allocator.free(generated);
            const f = try std.Io.Dir.createFile(.cwd(), main_mod.global_io, "task.cp", .{ .truncate = true });
            defer f.close(main_mod.global_io);
            try f.writeStreamingAll(main_mod.global_io, generated);
            std.debug.print("✨ Auto-generated task.cp from {s}\n", .{gf});
            task_file = "task.cp";
            if (init_only) return;
        } else if (init_only) {
            const f = try std.Io.Dir.createFile(.cwd(), main_mod.global_io, "task.cp", .{ .truncate = true });
            defer f.close(main_mod.global_io);
            try f.writeStreamingAll(main_mod.global_io, generateStarterTaskCp());
            std.debug.print("✨ Created starter task.cp\n", .{});
            return;
        } else {
            std.debug.print("Error: No task.cp (or capfile.cp / build.cp / gulpfile.js) found. Run `cap task --init` to create one.\n", .{});
            return error.TaskFileNotFound;
        }
    }

    const tf = task_file.?;
    const stem = std.Io.Dir.path.stem(tf);
    const bin_path = try std.fmt.allocPrint(allocator, ".cap/task/{s}", .{stem});
    defer allocator.free(bin_path);

    // Incremental check: only rebuild task runner binary if task.cp is newer than cached binary
    var needs_build = true;
    if (main_mod.fs_shim.cwd().statFile(tf)) |src_st| {
        if (main_mod.fs_shim.cwd().statFile(bin_path)) |bin_st| {
            if (bin_st.mtime.nanoseconds >= src_st.mtime.nanoseconds) {
                needs_build = false;
            }
        } else |_| {}
    } else |_| {}

    if (needs_build) {
        std.Io.Dir.createDirPath(.cwd(), main_mod.global_io, ".cap/task/zig") catch {};
        std.Io.Dir.createDirPath(.cwd(), main_mod.global_io, ".cap/task/zig-cache") catch {};

        const cpc_exe = "/data/dev/cp/cpc/target/release/cpc";
        const cpc_bin: []const u8 = if (fileExists(cpc_exe)) cpc_exe else "cpc";
        const cpc_argv = [_][]const u8{
            cpc_bin,
            "compile",
            "--emit-dir",
            ".cap/task/zig",
            tf,
            "-I",
            "cap_modules",
            "-I",
            "/data/dev/cp/cap/cap_modules",
            "-I",
            "/data/dev/cp/lib",
        };
        var cchild = try std.process.spawn(main_mod.global_io, .{ .argv = &cpc_argv });
        const cres = try cchild.wait(main_mod.global_io);
        switch (cres) {
            .exited => |c| if (c != 0) return error.TaskBuildFailed,
            else => return error.TaskBuildFailed,
        }

        const entry_zig = if (fileExists(".cap/task/zig/__cp_entry.zig"))
            try allocator.dupe(u8, ".cap/task/zig/__cp_entry.zig")
        else
            try std.fmt.allocPrint(allocator, ".cap/task/zig/{s}.zig", .{stem});
        defer allocator.free(entry_zig);

        const emit_flag = try std.fmt.allocPrint(allocator, "-femit-bin={s}", .{bin_path});
        defer allocator.free(emit_flag);
        const zig_argv = [_][]const u8{
            "zig",
            "build-exe",
            entry_zig,
            emit_flag,
            "--cache-dir",
            ".cap/task/zig-cache",
            "-O",
            "Debug",
            "-lc",
        };
        var zchild = try std.process.spawn(main_mod.global_io, .{ .argv = &zig_argv });
        const zres = try zchild.wait(main_mod.global_io);
        switch (zres) {
            .exited => |c| if (c != 0) return error.TaskBuildFailed,
            else => return error.TaskBuildFailed,
        }
    }

    // Execute compiled native task runner forwarding CLI args
    var run_argv: std.ArrayList([]const u8) = .empty;
    defer run_argv.deinit(allocator);
    try run_argv.append(allocator, bin_path);
    for (forward_args.items) |fa| try run_argv.append(allocator, fa);

    var rchild = try std.process.spawn(main_mod.global_io, .{ .argv = run_argv.items });
    const rres = try rchild.wait(main_mod.global_io);
    switch (rres) {
        .exited => |c| if (c != 0) return error.TaskFailed,
        else => return error.TaskFailed,
    }
}
