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

const DetectedTools = struct {
    has_htmlmin: bool = false,
    has_replace: bool = false,
    has_less: bool = false,
    has_lightningcss: bool = false,
    has_tailwind: bool = false,
    has_swc: bool = false,
    has_rspack: bool = false,
    has_sass: bool = false,
    has_serve: bool = false,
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
        fileExists("gulpfile.cjs") or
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
    const cands = [_][]const u8{ "gulpfile.js", "gulpfile.mjs", "gulpfile.cjs", "gulpfile.ts" };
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

fn findTaskByName(list: []const DiscoveredTask, name: []const u8) ?usize {
    for (list, 0..) |t, idx| {
        if (std.mem.eql(u8, t.name, name)) return idx;
    }
    return null;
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

fn detectFrontendTools(content: []const u8) DetectedTools {
    var d = DetectedTools{};
    if (std.mem.indexOf(u8, content, "htmlmin") != null or std.mem.indexOf(u8, content, "minify-html") != null) d.has_htmlmin = true;
    if (std.mem.indexOf(u8, content, "gulp-replace") != null or std.mem.indexOf(u8, content, "replace(") != null) d.has_replace = true;
    if (std.mem.indexOf(u8, content, "gulp-less") != null or std.mem.indexOf(u8, content, "from 'less'") != null or std.mem.indexOf(u8, content, "from \"less\"") != null or std.mem.indexOf(u8, content, "require('less')") != null) d.has_less = true;
    if (std.mem.indexOf(u8, content, "lightningcss") != null or std.mem.indexOf(u8, content, "clean-css") != null or std.mem.indexOf(u8, content, "autoprefixer") != null) d.has_lightningcss = true;
    if (std.mem.indexOf(u8, content, "tailwindcss") != null or std.mem.indexOf(u8, content, "tailwind.css") != null) d.has_tailwind = true;
    if (std.mem.indexOf(u8, content, "swc") != null) d.has_swc = true;
    if (std.mem.indexOf(u8, content, "rspack") != null) d.has_rspack = true;
    if (std.mem.indexOf(u8, content, "sass") != null or std.mem.indexOf(u8, content, ".scss") != null) d.has_sass = true;
    if (std.mem.indexOf(u8, content, "gulp-connect") != null or std.mem.indexOf(u8, content, "miniserve") != null) d.has_serve = true;
    return d;
}

/// Static parser converting `gulpfile.js` / `gulpfile.mjs` / `gulpfile.cjs` / `gulpfile.ts`
/// into a runnable, multi-threaded, zero-Node CP `task.cp` powered by `@cap/*` native plugins.
fn generateTaskCpFromGulpfile(allocator: std.mem.Allocator, gulpfile_path: []const u8) ![]u8 {
    const content = try main_mod.fs_shim.cwd().readFileAlloc(allocator, gulpfile_path, 4 * 1024 * 1024);
    defer allocator.free(content);

    const tools = detectFrontendTools(content);

    var tasks: std.ArrayList(DiscoveredTask) = .empty;
    defer {
        for (tasks.items) |*t| t.deinit(allocator);
        tasks.deinit(allocator);
    }

    var exported_names: std.ArrayList([]u8) = .empty;
    defer {
        for (exported_names.items) |n| allocator.free(n);
        exported_names.deinit(allocator);
    }

    var lines = std.mem.splitScalar(u8, content, '\n');
    var current_task: ?usize = null;
    var in_export_block = false;

    while (lines.next()) |raw_line| {
        const line = std.mem.trim(u8, raw_line, " \t\r");
        if (line.len == 0 or std.mem.startsWith(u8, line, "//")) continue;

        // Pattern 0: ESM `export { a, b, def as default }` block
        if (std.mem.startsWith(u8, line, "export {") or std.mem.startsWith(u8, line, "export{")) {
            in_export_block = true;
        }
        if (in_export_block) {
            var scan_part = line;
            if (std.mem.indexOfScalar(u8, scan_part, '{')) |lb| scan_part = scan_part[lb + 1 ..];
            if (std.mem.indexOf(u8, scan_part, "//")) |cm| scan_part = scan_part[0..cm];
            if (std.mem.indexOfScalar(u8, scan_part, '}')) |rb| {
                scan_part = scan_part[0..rb];
                in_export_block = false;
            }
            var parts = std.mem.splitScalar(u8, scan_part, ',');
            while (parts.next()) |raw_p| {
                const p = std.mem.trim(u8, raw_p, " \t\r;");
                if (p.len == 0) continue;
                // Handle `def as default` -> use exported name or local name
                if (std.mem.indexOf(u8, p, " as ")) |as_pos| {
                    const alias = std.mem.trim(u8, p[as_pos + 4 ..], " \t");
                    if (alias.len > 0 and isIdent(alias[0])) {
                        try exported_names.append(allocator, try allocator.dupe(u8, alias));
                    }
                } else if (isIdent(p[0])) {
                    var end: usize = 0;
                    while (end < p.len and isIdent(p[end])) : (end += 1) {}
                    if (end > 0) try exported_names.append(allocator, try allocator.dupe(u8, p[0..end]));
                }
            }
            continue;
        }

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

        // Pattern 2: export [async] function name(...) or export const name = ...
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

    // If ESM `export { ... }` found tasks (like apbma/gulpfile.js), register them cleanly
    if (tasks.items.len == 0 and exported_names.items.len > 0) {
        const is_real_frontend = tools.has_htmlmin or tools.has_less or tools.has_tailwind or tools.has_swc or tools.has_lightningcss;
        if (is_real_frontend) {
            return try generateFrontendTaskCp(allocator, gulpfile_path, tools);
        }
        for (exported_names.items) |ename| {
            _ = try addUniqueTask(allocator, &tasks, ename);
        }
    }

    // Emit clean, compilable CP `task.cp`
    var out: std.ArrayList(u8) = .empty;
    defer out.deinit(allocator);
    try out.appendSlice(allocator, "// Auto-generated by `cap task` from ");
    try out.appendSlice(allocator, gulpfile_path);
    try out.appendSlice(allocator, "\n// Edit freely to customize native multi-threaded CP build pipelines!\n\n");
    try out.appendSlice(allocator, "const std = @import(\"std\");\n");
    try out.appendSlice(allocator, "import { Undertaker, TaskMeta, TaskSpec, fnTask, refTask, series, parallel, src, runTaskCliFromOsArgv } from \"cap:task\";\n\n");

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

/// Generate a full native multi-threaded zero-Node frontend build `task.cp` wired to `@cap/*`
/// Rust native plugins when migrating a real-world frontend `gulpfile.js` (e.g. apbma).
fn generateFrontendTaskCp(allocator: std.mem.Allocator, gulpfile_path: []const u8, tools: DetectedTools) ![]u8 {
    var out: std.ArrayList(u8) = .empty;
    defer out.deinit(allocator);

    try out.appendSlice(allocator, "// Auto-generated by `cap task` from ");
    try out.appendSlice(allocator, gulpfile_path);
    try out.appendSlice(allocator, "\n// Zero-Node native multi-threaded frontend build powered by @cap/* Rust toolchains!\n\n");
    try out.appendSlice(allocator, "const std = @import(\"std\");\n");
    try out.appendSlice(allocator, "import {\n    Undertaker,\n    TaskMeta,\n    TaskSpec,\n    VinylPipeline,\n    SrcOptions,\n    DestOptions,\n    ServeOptions,\n    serveStatic,\n    fnTask,\n    refTask,\n    series,\n    parallel,\n    runTaskCliFromOsArgv,\n} from \"cap:task\";\n");

    if (tools.has_htmlmin) {
        try out.appendSlice(allocator, "import { minifyHtmlPlugin } from \"@cap/minify-html\";\n");
    }
    if (tools.has_less) {
        try out.appendSlice(allocator, "import { lessPlugin } from \"@cap/less\";\n");
    }
    if (tools.has_lightningcss) {
        try out.appendSlice(allocator, "import { lightningCssPlugin } from \"@cap/lightningcss\";\n");
    }
    if (tools.has_tailwind) {
        try out.appendSlice(allocator, "import { scanAndCompile as twScanAndCompile, DEFAULT_MINIFY_OPTS as TW_MINIFY_OPTS } from \"@cap/tailwind\";\n");
    }
    if (tools.has_swc) {
        try out.appendSlice(allocator, "import { swcTransformPlugin, swcMinifyPlugin } from \"@cap/swc\";\n");
    }
    try out.appendSlice(allocator, "\nfn taskIo(): std.Io {\n    return std.Io.Threaded.global_single_threaded.io();\n}\n\n");

    // 1. clean task
    try out.appendSlice(allocator,
        \\fn task_clean(): void! {
        \\    const io = taskIo();
        \\    std.Io.Dir.cwd().deleteTree(io, "dist") catch {};
        \\    std.Io.Dir.cwd().createDirPath(io, "dist")?;
        \\}
        \\
        \\
    );

    // 2. html task
    if (tools.has_htmlmin) {
        try out.appendSlice(allocator,
            \\fn task_html(): void! {
            \\    const alloc = std.heap.page_allocator;
            \\    const pats: [1][]const u8 = ["src/**/*.html"];
            \\    let pipe = VinylPipeline.srcWithOptions(alloc, pats[0..], SrcOptions{ .base = "src", .allow_empty = true })?;
            \\    defer pipe.deinit();
            \\    * = pipe.replaceLiteral("href=\"\"", "href=\"javascript:;\"")?;
            \\    * = pipe.usePlugin(minifyHtmlPlugin(), 0)?;
            \\    const n = pipe.len();
            \\    * = pipe.dest("dist")?;
            \\    std.debug.print("  [html] minified {d} HTML file(s) -> dist/\n", .{n});
            \\}
            \\
            \\
        );
    }

    // 3. less task (page & component .less -> CSS -> LightningCSS minify)
    if (tools.has_less) {
        try out.appendSlice(allocator,
            \\fn task_less(): void! {
            \\    const alloc = std.heap.page_allocator;
            \\    const pats: [2][]const u8 = ["src/page/**/*.less", "src/img/**/*.less"];
            \\    let pipe = VinylPipeline.srcWithOptions(alloc, pats[0..], SrcOptions{ .base = "src", .allow_empty = true })?;
            \\    defer pipe.deinit();
            \\    * = pipe.usePlugin(lessPlugin(), 0)?;
            \\
        );
        if (tools.has_lightningcss) {
            try out.appendSlice(allocator, "    * = pipe.usePlugin(lightningCssPlugin(), 0)?;\n");
        }
        try out.appendSlice(allocator,
            \\    const n = pipe.len();
            \\    * = pipe.destWithOptions("dist", DestOptions{ .sourcemaps = true })?;
            \\    std.debug.print("  [less] compiled {d} Less file(s) -> dist/\n", .{n});
            \\}
            \\
            \\
        );
    }

    // 4. tailwind v4 task
    if (tools.has_tailwind) {
        try out.appendSlice(allocator,
            \\fn task_twcss(): void! {
            \\    const alloc = std.heap.page_allocator;
            \\    const io = taskIo();
            \\    const cwd = std.Io.Dir.cwd();
            \\    const input_css = cwd.readFileAlloc(io, "src/tailwind.css", alloc, .limited(256 * 1024)) catch return;
            \\    defer alloc.free(input_css);
            \\    const out_css = twScanAndCompile(alloc, input_css, "src", TW_MINIFY_OPTS)?;
            \\    defer alloc.free(out_css);
            \\    cwd.createDirPath(io, "dist")?;
            \\    let f = cwd.createFile(io, "dist/tailwind.css", .{})?;
            \\    f.writeStreamingAll(io, out_css)?;
            \\    f.close(io);
            \\    std.debug.print("  [twcss] compiled Tailwind v4 ({d} bytes) -> dist/tailwind.css\n", .{out_css.len});
            \\}
            \\
            \\
        );
    }

    // 5. js/ts SWC multi-threaded transpile + minify task
    if (tools.has_swc) {
        try out.appendSlice(allocator,
            \\fn task_js(): void! {
            \\    const alloc = std.heap.page_allocator;
            \\    const pats: [2][]const u8 = ["src/**/*.ts", "src/**/*.js"];
            \\    let pipe = VinylPipeline.srcWithOptions(alloc, pats[0..], SrcOptions{ .base = "src", .allow_empty = true })?;
            \\    defer pipe.deinit();
            \\    * = pipe.usePlugin(swcTransformPlugin(), 0)?;
            \\    * = pipe.usePlugin(swcMinifyPlugin(), 0)?;
            \\    const n = pipe.len();
            \\    * = pipe.destWithOptions("dist", DestOptions{ .sourcemaps = true })?;
            \\    std.debug.print("  [js] transpiled & minified {d} JS/TS file(s) via SWC -> dist/\n", .{n});
            \\}
            \\
            \\
        );
    }

    // 6. native static dev server task
    try out.appendSlice(allocator,
        \\fn task_serve(): void! {
        \\    const alloc = std.heap.page_allocator;
        \\    serveStatic(alloc, ServeOptions{
        \\        .root = "dist",
        \\        .port = 3011,
        \\        .spa_index = "app.html",
        \\        .cors = true,
        \\        .no_cache = true,
        \\    })?;
        \\}
        \\
        \\
    );

    // main() registering all tasks + parallel build DAG
    try out.appendSlice(allocator,
        \\pub fn main(): void! {
        \\    const alloc = std.heap.page_allocator;
        \\    let runner = Undertaker.init(alloc);
        \\    defer runner.deinit();
        \\
        \\    runner.register("clean", fnTask(task_clean), TaskMeta{ .desc = "Clean dist/ directory" })?;
        \\
    );

    var par_tasks: std.ArrayList([]const u8) = .empty;
    defer par_tasks.deinit(allocator);

    if (tools.has_htmlmin) {
        try out.appendSlice(allocator, "    const in_html: [1][]const u8 = [\"src/**/*.html\"];\n    const out_html: [1][]const u8 = [\"dist\"];\n    runner.register(\"html\", fnTask(task_html), TaskMeta{ .desc = \"Minify HTML (@cap/minify-html)\", .inputs = in_html[0..], .outputs = out_html[0..] })?;\n");
        try par_tasks.append(allocator, "html");
    }
    if (tools.has_less) {
        try out.appendSlice(allocator, "    const in_less: [2][]const u8 = [\"src/page/**/*.less\", \"src/img/**/*.less\"];\n    const out_less: [1][]const u8 = [\"dist\"];\n    runner.register(\"less\", fnTask(task_less), TaskMeta{ .desc = \"Compile Less + LightningCSS (@cap/less + @cap/lightningcss)\", .inputs = in_less[0..], .outputs = out_less[0..] })?;\n");
        try par_tasks.append(allocator, "less");
    }
    if (tools.has_tailwind) {
        try out.appendSlice(allocator, "    const in_tw: [2][]const u8 = [\"src/tailwind.css\", \"src/**/*.html\"];\n    const out_tw: [1][]const u8 = [\"dist/tailwind.css\"];\n    runner.register(\"twcss\", fnTask(task_twcss), TaskMeta{ .desc = \"Compile Tailwind CSS v4 (@cap/tailwind)\", .inputs = in_tw[0..], .outputs = out_tw[0..] })?;\n");
        try par_tasks.append(allocator, "twcss");
    }
    if (tools.has_swc) {
        try out.appendSlice(allocator, "    const in_js: [2][]const u8 = [\"src/**/*.ts\", \"src/**/*.js\"];\n    const out_js: [1][]const u8 = [\"dist\"];\n    runner.register(\"js\", fnTask(task_js), TaskMeta{ .desc = \"Transpile & minify JS/TS (@cap/swc)\", .inputs = in_js[0..], .outputs = out_js[0..] })?;\n");
        try par_tasks.append(allocator, "js");
    }
    try out.appendSlice(allocator, "    runner.register(\"serve\", fnTask(task_serve), TaskMeta{ .desc = \"Start native static dev server (cap:task serveStatic)\" })?;\n");

    const build_hdr = try std.fmt.allocPrint(allocator, "    const par_build: [{d}]TaskSpec = [", .{par_tasks.items.len});
    defer allocator.free(build_hdr);
    try out.appendSlice(allocator, build_hdr);
    for (par_tasks.items, 0..) |pt, pi| {
        if (pi > 0) try out.appendSlice(allocator, ", ");
        const r = try std.fmt.allocPrint(allocator, "refTask(\"{s}\")", .{pt});
        defer allocator.free(r);
        try out.appendSlice(allocator, r);
    }
    try out.appendSlice(allocator, "];\n");
    try out.appendSlice(allocator, "    runner.register(\"build\", parallel(par_build[0..]), TaskMeta{ .desc = \"Multi-threaded parallel frontend build\" })?;\n");
    try out.appendSlice(allocator, "    const def_deps: [1]TaskSpec = [refTask(\"build\")];\n");
    try out.appendSlice(allocator, "    runner.register(\"default\", series(def_deps[0..]), TaskMeta{ .desc = \"Default frontend build\" })?;\n\n");
    try out.appendSlice(allocator, "    runTaskCliFromOsArgv(*runner)?;\n");
    try out.appendSlice(allocator, "}\n");

    return try out.toOwnedSlice(allocator);
}

fn generateStarterTaskCp() []const u8 {
    return
    \\// CP Native Multi-Threaded Build Pipeline (`cap task`)
    \\const std = @import("std");
    \\import { Undertaker, TaskMeta, TaskSpec, fnTask, refTask, series, parallel, src, runTaskCliFromOsArgv } from "cap:task";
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

fn containsAsciiIgnoreCase(haystack: []const u8, needle: []const u8) bool {
    if (needle.len == 0 or haystack.len < needle.len) return false;
    var i: usize = 0;
    while (i + needle.len <= haystack.len) : (i += 1) {
        var matched = true;
        var j: usize = 0;
        while (j < needle.len) : (j += 1) {
            if (std.ascii.toUpper(haystack[i + j]) != std.ascii.toUpper(needle[j])) {
                matched = false;
                break;
            }
        }
        if (matched) return true;
    }
    return false;
}

/// Inspect `{pkg_dir}/cap.json` and print a `[cap license]` notice when the package
/// uses a copyleft license (LGPL/GPL/AGPL) or declares an explicit `license_notice`.
pub fn emitPackageLicenseNotice(
    allocator: std.mem.Allocator,
    pkg_dir: []const u8,
    pkg_display: []const u8,
) void {
    const manifest_path = std.fmt.allocPrint(allocator, "{s}/cap.json", .{pkg_dir}) catch return;
    defer allocator.free(manifest_path);
    const raw = main_mod.fs_shim.cwd().readFileAlloc(allocator, manifest_path, 512 * 1024) catch return;
    defer allocator.free(raw);

    var parsed = std.json.parseFromSlice(std.json.Value, allocator, raw, .{}) catch return;
    defer parsed.deinit();
    if (parsed.value != .object) return;
    const obj = parsed.value.object;

    const license = if (obj.get("license")) |v| (if (v == .string) v.string else "") else "";
    const explicit_notice = if (obj.get("license_notice")) |v| (if (v == .string) v.string else "") else "";

    const is_lgpl = containsAsciiIgnoreCase(license, "LGPL");
    const is_agpl = containsAsciiIgnoreCase(license, "AGPL");
    const is_gpl = !is_lgpl and !is_agpl and containsAsciiIgnoreCase(license, "GPL");

    if (explicit_notice.len > 0) {
        std.debug.print("[cap license] {s} ({s}): {s}\n", .{ pkg_display, if (license.len > 0) license else "custom", explicit_notice });
    } else if (is_lgpl) {
        std.debug.print("[cap license] {s} ({s}): dynamically linked LGPL library; retain license text and allow replacing shared .so when redistributing.\n", .{ pkg_display, license });
    } else if (is_agpl) {
        std.debug.print("[cap license] {s} ({s}): AGPL copyleft dependency; review network/redistribution source-disclosure obligations.\n", .{ pkg_display, license });
    } else if (is_gpl) {
        std.debug.print("[cap license] {s} ({s}): GPL copyleft dependency; review redistribution license compatibility.\n", .{ pkg_display, license });
    }
}

/// Scan a project's `cap.json` dependencies for `@cap/*` or local packages with copyleft licenses.
pub fn scanManifestLicenseNotices(allocator: std.mem.Allocator, manifest_content: []const u8) void {
    var parsed = std.json.parseFromSlice(std.json.Value, allocator, manifest_content, .{}) catch return;
    defer parsed.deinit();
    if (parsed.value != .object) return;
    const obj = parsed.value.object;

    const dep_keys = [_][]const u8{ "deps", "dependencies" };
    for (dep_keys) |dk| {
        if (obj.get(dk)) |dv| {
            if (dv != .object) continue;
            var it = dv.object.iterator();
            while (it.next()) |entry| {
                const dep_name = entry.key_ptr.*;
                const roots = [_][]const u8{ "cap_modules", "/data/dev/cp/packages" };
                for (roots) |root| {
                    const pdir = std.fmt.allocPrint(allocator, "{s}/{s}", .{ root, dep_name }) catch continue;
                    defer allocator.free(pdir);
                    const cpath = std.fmt.allocPrint(allocator, "{s}/cap.json", .{pdir}) catch continue;
                    defer allocator.free(cpath);
                    if (main_mod.fs_shim.cwd().readFileAlloc(allocator, cpath, 16)) |probe| {
                        allocator.free(probe);
                        emitPackageLicenseNotice(allocator, pdir, dep_name);
                        break;
                    } else |_| {
                        // Also try emitting directly if file was larger than 16 bytes (FileTooBig)
                        emitPackageLicenseNotice(allocator, pdir, dep_name);
                        break;
                    }
                }
            }
        }
    }
}

fn hostPrebuiltTargetKey() []const u8 {
    const builtin = @import("builtin");
    const os_str = switch (builtin.os.tag) {
        .linux => "linux",
        .macos => "macos",
        .windows => "windows",
        else => "linux",
    };
    const arch_str = switch (builtin.cpu.arch) {
        .x86_64 => "x86_64",
        .aarch64 => "aarch64",
        else => "x86_64",
    };
    return os_str ++ "-" ++ arch_str;
}

fn strListContains(list: []const []const u8, needle: []const u8) bool {
    for (list) |item| {
        if (std.mem.eql(u8, item, needle)) return true;
    }
    return false;
}

fn appendPrebuiltFromPkgDir(
    allocator: std.mem.Allocator,
    pkg_dir: []const u8,
    pkg_disp: []const u8,
    target_key: []const u8,
    seen_pb_dirs: *std.ArrayList([]const u8),
    zig_argv: *std.ArrayList([]const u8),
    owned_strs: *std.ArrayList([]u8),
) !bool {
    const pb_dir = try std.fmt.allocPrint(allocator, "{s}/prebuilt/{s}", .{ pkg_dir, target_key });
    if (strListContains(seen_pb_dirs.items, pb_dir)) {
        allocator.free(pb_dir);
        return true;
    }
    var dir = std.Io.Dir.openDir(.cwd(), main_mod.global_io, pb_dir, .{ .iterate = true }) catch {
        allocator.free(pb_dir);
        return false;
    };
    defer dir.close(main_mod.global_io);

    var static_archives: std.ArrayList([]u8) = .empty;
    defer static_archives.deinit(allocator);
    var shared_flags: std.ArrayList([]u8) = .empty;
    defer shared_flags.deinit(allocator);

    var it = dir.iterate();
    while (try it.next(main_mod.global_io)) |entry| {
        if (std.mem.startsWith(u8, entry.name, "lib") and std.mem.endsWith(u8, entry.name, ".a") and entry.name.len > 5) {
            const a_path = try std.fmt.allocPrint(allocator, "{s}/{s}", .{ pb_dir, entry.name });
            try owned_strs.append(allocator, a_path);
            try static_archives.append(allocator, a_path);
        } else if (std.mem.startsWith(u8, entry.name, "lib") and std.mem.endsWith(u8, entry.name, ".so") and entry.name.len > 6) {
            const lib_stem = entry.name[3 .. entry.name.len - 3];
            const lflag = try std.fmt.allocPrint(allocator, "-l{s}", .{lib_stem});
            try owned_strs.append(allocator, lflag);
            try shared_flags.append(allocator, lflag);
        } else if (std.mem.startsWith(u8, entry.name, "lib") and std.mem.endsWith(u8, entry.name, ".dylib") and entry.name.len > 9) {
            const lib_stem = entry.name[3 .. entry.name.len - 6];
            const lflag = try std.fmt.allocPrint(allocator, "-l{s}", .{lib_stem});
            try owned_strs.append(allocator, lflag);
            try shared_flags.append(allocator, lflag);
        }
    }

    if (static_archives.items.len == 0 and shared_flags.items.len == 0) {
        allocator.free(pb_dir);
        return false;
    }

    emitPackageLicenseNotice(allocator, pkg_dir, pkg_disp);
    try owned_strs.append(allocator, pb_dir);
    try seen_pb_dirs.append(allocator, pb_dir);

    if (shared_flags.items.len > 0) {
        try zig_argv.append(allocator, "-L");
        try zig_argv.append(allocator, pb_dir);
        try zig_argv.append(allocator, "-rpath");
        try zig_argv.append(allocator, pb_dir);
    }

    // Append static shims (.a) before shared libs (-l) so ELF linkers resolve shim -> .so symbols
    for (static_archives.items) |a_path| {
        try zig_argv.append(allocator, a_path);
    }
    for (shared_flags.items) |lflag| {
        try zig_argv.append(allocator, lflag);
    }
    // If package has C++ shim sources in c/, link libstdc++
    if (static_archives.items.len > 0) {
        const c_dir_path = try std.fmt.allocPrint(allocator, "{s}/c", .{pkg_dir});
        defer allocator.free(c_dir_path);
        if (std.Io.Dir.openDir(.cwd(), main_mod.global_io, c_dir_path, .{ .iterate = true })) |cdir_val| {
            var cdir = cdir_val;
            defer cdir.close(main_mod.global_io);
            var cit = cdir.iterate();
            while (try cit.next(main_mod.global_io)) |centry| {
                if (std.mem.endsWith(u8, centry.name, ".cpp") or std.mem.endsWith(u8, centry.name, ".cc") or std.mem.endsWith(u8, centry.name, ".cxx")) {
                    try zig_argv.append(allocator, "-lstdc++");
                    break;
                }
            }
        } else |_| {}
    }
    return true;
}

fn appendPrebuiltByPkgName(
    allocator: std.mem.Allocator,
    pkg_name: []const u8,
    target_key: []const u8,
    seen_pb_dirs: *std.ArrayList([]const u8),
    zig_argv: *std.ArrayList([]const u8),
    owned_strs: *std.ArrayList([]u8),
) !void {
    const roots = [_][]const u8{
        "cap_modules",
        "/data/dev/cp/packages",
    };
    for (roots) |root| {
        const pkg_dir = try std.fmt.allocPrint(allocator, "{s}/{s}", .{ root, pkg_name });
        defer allocator.free(pkg_dir);
        if (try appendPrebuiltFromPkgDir(allocator, pkg_dir, pkg_name, target_key, seen_pb_dirs, zig_argv, owned_strs)) {
            break;
        }
    }
}

/// Scan `task_file` and optional modular manifest directory (`<emit_dir>/.cp_modular_manifest.txt`)
/// for direct & transitive `@cap/*` / package imports and collect `-L`, `-rpath`, `.a`, `-l` flags
/// for any prebuilt native libraries in `<pkg>/prebuilt/<os>-<arch>/`.
pub fn collectCapPrebuiltLinkFlagsEx(
    allocator: std.mem.Allocator,
    task_file: []const u8,
    manifest_dir_opt: ?[]const u8,
    zig_argv: *std.ArrayList([]const u8),
    owned_strs: *std.ArrayList([]u8),
) !void {
    const target_key = hostPrebuiltTargetKey();
    var seen_keys: std.ArrayList([]const u8) = .empty;
    defer seen_keys.deinit(allocator);
    var seen_pb_dirs: std.ArrayList([]const u8) = .empty;
    defer seen_pb_dirs.deinit(allocator);

    // 1. Primary pass: scan `.cp_modular_manifest.txt` for all direct + transitive modules & usedPkg entries
    if (manifest_dir_opt) |mdir| {
        const mpath = try std.fmt.allocPrint(allocator, "{s}/.cp_modular_manifest.txt", .{mdir});
        defer allocator.free(mpath);
        if (main_mod.fs_shim.cwd().readFileAlloc(allocator, mpath, 2 * 1024 * 1024)) |mcontent| {
            defer allocator.free(mcontent);
            var lines = std.mem.splitScalar(u8, mcontent, '\n');
            while (lines.next()) |raw_line| {
                const line = std.mem.trim(u8, raw_line, " \r\t");
                if (std.mem.startsWith(u8, line, "module=")) {
                    const body = line["module=".len..];
                    const abs_path = if (std.mem.indexOf(u8, body, " -> ")) |arrow| body[0..arrow] else body;
                    const markers = [_][]const u8{ "/cap_modules/", "/packages/" };
                    var matched = false;
                    for (markers) |marker| {
                        if (std.mem.indexOf(u8, abs_path, marker)) |idx| {
                            const start = idx + marker.len;
                            if (start >= abs_path.len) continue;
                            const rest = abs_path[start..];
                            var pkg_len: usize = rest.len;
                            if (rest[0] == '@') {
                                if (std.mem.indexOfScalar(u8, rest, '/')) |s1| {
                                    const after1 = rest[s1 + 1 ..];
                                    if (std.mem.indexOfScalar(u8, after1, '/')) |s2| {
                                        pkg_len = s1 + 1 + s2;
                                    }
                                }
                            } else if (std.mem.indexOfScalar(u8, rest, '/')) |s1| {
                                pkg_len = s1;
                            }
                            if (pkg_len == 0) continue;
                            const pkg_key = rest[0..pkg_len];
                            if (!strListContains(seen_keys.items, pkg_key)) {
                                const key_dup = try allocator.dupe(u8, pkg_key);
                                try owned_strs.append(allocator, key_dup);
                                try seen_keys.append(allocator, key_dup);
                                const pkg_root = abs_path[0 .. start + pkg_len];
                                _ = try appendPrebuiltFromPkgDir(allocator, pkg_root, pkg_key, target_key, &seen_pb_dirs, zig_argv, owned_strs);
                            }
                            matched = true;
                            break;
                        }
                    }
                    if (!matched) {
                        if (std.mem.indexOf(u8, abs_path, "/src/")) |src_idx| {
                            if (src_idx > 0) {
                                const pkg_root = abs_path[0..src_idx];
                                if (!strListContains(seen_keys.items, pkg_root)) {
                                    const key_dup = try allocator.dupe(u8, pkg_root);
                                    try owned_strs.append(allocator, key_dup);
                                    try seen_keys.append(allocator, key_dup);
                                    _ = try appendPrebuiltFromPkgDir(allocator, pkg_root, pkg_root, target_key, &seen_pb_dirs, zig_argv, owned_strs);
                                }
                            }
                        }
                    }
                } else if (std.mem.startsWith(u8, line, "usedPkg=")) {
                    const raw_pkg = line["usedPkg=".len..];
                    if (raw_pkg.len == 0 or std.mem.startsWith(u8, raw_pkg, "cap:")) continue;
                    var pkg_len: usize = raw_pkg.len;
                    if (raw_pkg[0] == '@') {
                        if (std.mem.indexOfScalar(u8, raw_pkg, '/')) |s1| {
                            const after1 = raw_pkg[s1 + 1 ..];
                            if (std.mem.indexOfScalar(u8, after1, '/')) |s2| {
                                pkg_len = s1 + 1 + s2;
                            }
                        }
                    } else if (std.mem.indexOfScalar(u8, raw_pkg, '/')) |s1| {
                        pkg_len = s1;
                    }
                    const pkg = raw_pkg[0..pkg_len];
                    if (!strListContains(seen_keys.items, pkg)) {
                        const key_dup = try allocator.dupe(u8, pkg);
                        try owned_strs.append(allocator, key_dup);
                        try seen_keys.append(allocator, key_dup);
                        try appendPrebuiltByPkgName(allocator, pkg, target_key, &seen_pb_dirs, zig_argv, owned_strs);
                    }
                }
            }
        } else |_| {}
    }

    // 2. Fallback pass: scan `task_file` for `@cap/<pkg>` imports
    const content = main_mod.fs_shim.cwd().readFileAlloc(allocator, task_file, 2 * 1024 * 1024) catch return;
    defer allocator.free(content);

    var pos: usize = 0;
    const needle = "@cap/";
    while (std.mem.indexOfPos(u8, content, pos, needle)) |idx| {
        const start = idx + needle.len;
        var end = start;
        while (end < content.len and content[end] != '"' and content[end] != '\'' and content[end] != '/' and content[end] != ' ' and content[end] != '\t' and content[end] != '\n' and content[end] != '\r') : (end += 1) {}
        pos = if (end < content.len) end + 1 else content.len;
        const pkg_name = content[start..end];
        if (pkg_name.len == 0) continue;

        const full_pkg = try std.fmt.allocPrint(allocator, "@cap/{s}", .{pkg_name});
        if (strListContains(seen_keys.items, full_pkg)) {
            allocator.free(full_pkg);
            continue;
        }
        try owned_strs.append(allocator, full_pkg);
        try seen_keys.append(allocator, full_pkg);
        try appendPrebuiltByPkgName(allocator, full_pkg, target_key, &seen_pb_dirs, zig_argv, owned_strs);
    }
}

/// Scan `task.cp` for `from "@cap/<pkg>"` imports and collect `-L`, `-l`, `-rpath` flags
/// for any prebuilt native `.so` libraries in `/data/dev/cp/packages/@cap/<pkg>/prebuilt/<os>-<arch>/`.
pub fn collectCapPrebuiltLinkFlags(
    allocator: std.mem.Allocator,
    task_file: []const u8,
    zig_argv: *std.ArrayList([]const u8),
    owned_strs: *std.ArrayList([]u8),
) !void {
    return collectCapPrebuiltLinkFlagsEx(allocator, task_file, null, zig_argv, owned_strs);
}

pub fn printUsage() void {
    const msg =
        \\Usage: cap task [name] [options]
        \\       cap task.cp [name] [options]
        \\
        \\Run native multi-threaded CP build/task pipelines (task.cp -> capfile.cp -> build.cp).
        \\If no task.cp exists and gulpfile.js/mjs/cjs/ts is present, auto-generates task.cp on first run.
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
            "/data/dev/cp/packages",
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

        var zig_argv: std.ArrayList([]const u8) = .empty;
        defer zig_argv.deinit(allocator);
        var owned_strs: std.ArrayList([]u8) = .empty;
        defer {
            for (owned_strs.items) |s| allocator.free(s);
            owned_strs.deinit(allocator);
        }

        try zig_argv.appendSlice(allocator, &.{
            "zig",
            "build-exe",
            entry_zig,
            emit_flag,
            "--cache-dir",
            ".cap/task/zig-cache",
            "-O",
            "Debug",
            "-lc",
        });
        try collectCapPrebuiltLinkFlags(allocator, tf, &zig_argv, &owned_strs);

        var zchild = try std.process.spawn(main_mod.global_io, .{ .argv = zig_argv.items });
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
