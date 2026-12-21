// Source: _ref/vinyl-fs (https://github.com/gulpjs/vinyl-fs, v4.0.2, MIT)
// ============================================================================
// lib/gulp/vfs.cp — High-Speed Multi-Threaded Vinyl Pipeline (src / pipe / dest)
// Absorbs Vite/Rolldown unified Plugin Hook + Bazel no-op unchanged-file write
// ============================================================================

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { VinylFile } from "./vinyl.cp";
import { resolveConcurrency } from "./bach.cp";

/// Single-file transform function (used by `pipe` and multi-threaded `pipeParallel`).
pub type TransformFn = *const fn (std.mem.Allocator, *VinylFile) anyerror!void;
pub type LifecycleHookFn = *const fn () anyerror!void;
pub type BundleHookFn = *const fn (std.mem.Allocator, *ManagedVec<VinylFile>) anyerror!void;

/// Vite / Rolldown-inspired unified plugin lifecycle hooks for pluggable toolchains
/// (SWC / Rspack / Less / Tailwind / PostCSS / Minifier).
pub struct TaskPlugin {
    pub name: []const u8 = "anonymous",
    pub build_start: LifecycleHookFn? = null,
    pub transform: TransformFn? = null,
    pub generate_bundle: BundleHookFn? = null,
    pub build_end: LifecycleHookFn? = null,
}

/// Match a single glob pattern supporting `*`, `**`, `?`, and `{a,b}` brace alternation.
pub fn globMatch(pattern: []const u8, text: []const u8): bool {
    // Handle brace expansion `{a,b}` (first level)
    if (lbrace := std.mem.indexOfScalar(u8, pattern, '{')) {
        if (rbrace := std.mem.indexOfScalarPos(u8, pattern, lbrace + 1, '}')) {
            const prefix = pattern[0..lbrace];
            const inner = pattern[lbrace + 1 .. rbrace];
            const suffix = pattern[rbrace + 1 ..];
            let it = std.mem.splitScalar(u8, inner, ',');
            while (alt := it.next()) {
                let buf: [512]u8 = undefined;
                if (prefix.len + alt.len + suffix.len <= buf.len) {
                    @memcpy(buf[0..prefix.len], prefix);
                    @memcpy(buf[prefix.len .. prefix.len + alt.len], alt);
                    @memcpy(buf[prefix.len + alt.len .. prefix.len + alt.len + suffix.len], suffix);
                    const cand = buf[0 .. prefix.len + alt.len + suffix.len];
                    if (globMatch(cand, text)) return true;
                }
            }
            return false;
        }
    }
    return globMatchCore(pattern, text);
}

fn globMatchCore(pat: []const u8, txt: []const u8): bool {
    let pi: usize = 0;
    let ti: usize = 0;
    let star_pi: usize? = null;
    let star_ti: usize = 0;

    while (ti < txt.len) {
        if (pi + 1 < pat.len && pat[pi] == '*' && pat[pi + 1] == '*') {
            // `**` matches across path separators
            let next_pi = pi + 2;
            if (next_pi < pat.len && pat[next_pi] == '/') next_pi += 1;
            if (next_pi == pat.len) return true;
            let k: usize = ti;
            while (k <= txt.len) : (k += 1) {
                if (globMatchCore(pat[next_pi..], txt[k..])) return true;
            }
            return false;
        } else if (pi < pat.len && (pat[pi] == '?' || pat[pi] == txt[ti])) {
            pi += 1;
            ti += 1;
        } else if (pi < pat.len && pat[pi] == '*') {
            star_pi = pi;
            star_ti = ti;
            pi += 1;
        } else if (sp := star_pi) {
            if (txt[star_ti] == '/') return false;
            star_ti += 1;
            ti = star_ti;
            pi = sp + 1;
        } else {
            return false;
        }
    }
    while (pi < pat.len && (pat[pi] == '*' || pat[pi] == '/')) {
        if (pat[pi] == '*') {
            pi += 1;
        } else {
            break;
        }
    }
    return pi == pat.len;
}

/// Extract static directory prefix before the first glob wildcard (`*`, `?`, `{`).
pub fn globBaseDir(pattern: []const u8): []const u8 {
    let first_wild: usize = pattern.len;
    let idx: usize = 0;
    while (idx < pattern.len) : (idx += 1) {
        const c = pattern[idx];
        if (c == '*' || c == '?' || c == '{' || c == '[') {
            first_wild = idx;
            break;
        }
    }
    if (first_wild == pattern.len) {
        if (slash := std.mem.lastIndexOfScalar(u8, pattern, '/')) {
            return pattern[0..slash];
        }
        return ".";
    }
    const prefix = pattern[0..first_wild];
    if (slash := std.mem.lastIndexOfScalar(u8, prefix, '/')) {
        if (slash == 0) return ".";
        return prefix[0..slash];
    }
    return ".";
}

fn getIo(): std.Io {
    return std.Io.Threaded.global_single_threaded.io();
}

pub struct SrcOptions {
    pub since_ms: i64 = 0, // skip files with mtime_ms <= since_ms (`since: lastRun(task)`)
    pub read: bool = true,
    pub allow_empty: bool = true,
    pub base: ([]const u8)? = null,
    pub sourcemaps: bool = false,
}

pub struct DestOptions {
    pub sourcemaps: bool = false,
    pub overwrite: bool = true,
}

pub struct WatchOptions {
    pub interval_ms: u64 = 200,
    pub max_cycles: usize = 0, // 0 = run forever; >0 = bounded cycles for deterministic tests
}

pub type WatchCallback = *const fn () anyerror!void;
pub type FileChangeCallback = *const fn (std.mem.Allocator, []const u8) anyerror!void;

pub fn fileMtimeMs(path: []const u8): i64 {
    if (st := std.Io.Dir.statFile(.cwd(), getIo(), path, .{}) catch null) {
        return @as(i64, @intCast(@divTrunc(st.mtime.nanoseconds, 1_000_000)));
    }
    return 0;
}

pub fn fileExists(path: []const u8): bool {
    const st = std.Io.Dir.statFile(.cwd(), getIo(), path, .{}) catch null;
    return st != null;
}

pub fn ensureDir(dir_path: []const u8) {
    if (dir_path.len == 0 || std.mem.eql(u8, dir_path, ".")) return;
    std.Io.Dir.createDirPath(.cwd(), getIo(), dir_path) catch {};
}

pub fn readFileBytes(alloc: std.mem.Allocator, path: []const u8): ([]u8)? {
    return std.Io.Dir.readFileAlloc(.cwd(), getIo(), path, alloc, @enumFromInt(64 * 1024 * 1024)) catch null;
}

pub fn writeFileBytes(path: []const u8, data: []const u8): void! {
    if (slash := std.mem.lastIndexOfScalar(u8, path, '/')) {
        if (slash > 0) ensureDir(path[0..slash]);
    }
    const io = getIo();
    const f = std.Io.Dir.createFile(.cwd(), io, path, .{ .truncate = true })?;
    defer f.close(io);
    f.writeStreamingAll(io, data)?;
}

fn walkDirCollect(
    alloc: std.mem.Allocator,
    root_dir: []const u8,
    rel_dir: []const u8,
    out: *ManagedVec<[]u8>,
): void! {
    const io = getIo();
    const open_path = if (rel_dir.len == 0) root_dir else std.fmt.allocPrint(alloc, "{s}/{s}", .{ root_dir, rel_dir })?;
    defer {
        if (rel_dir.len > 0) { unsafe { alloc.free(open_path); } }
    }
    let dir = std.Io.Dir.openDir(.cwd(), io, open_path, .{ .iterate = true }) catch return;
    defer dir.close(io);

    let it = dir.iterate();
    while (entry := it.next(io) catch null) {
        if (std.mem.eql(u8, entry.name, ".git") ||
            std.mem.eql(u8, entry.name, ".cap") ||
            std.mem.eql(u8, entry.name, "node_modules") ||
            std.mem.eql(u8, entry.name, "cap_modules"))
        {
            continue;
        }
        const child_rel = if (rel_dir.len == 0)
            unsafe { alloc.dupe(u8, entry.name) }?
        else
            std.fmt.allocPrint(alloc, "{s}/{s}", .{ rel_dir, entry.name })?;

        if (entry.kind == .directory) {
            walkDirCollect(alloc, root_dir, child_rel, out)?;
            unsafe { alloc.free(child_rel); }
        } else if (entry.kind == .file) {
            const full_rel = if (std.mem.eql(u8, root_dir, "."))
                child_rel
            else
                std.fmt.allocPrint(alloc, "{s}/{s}", .{ std.mem.trimEnd(u8, root_dir, "/"), child_rel })?;
            if (!std.mem.eql(u8, root_dir, ".")) { unsafe { alloc.free(child_rel); } }
            out.push(full_rel)?;
        } else {
            unsafe { alloc.free(child_rel); }
        }
    }
}

fn strLess(_: void, a: []u8, b: []u8): bool {
    return std.mem.order(u8, a, b) == .lt;
}

/// Expand one or more glob patterns (supporting `!negation`) into sorted matching relative paths.
pub fn globFiles(alloc: std.mem.Allocator, cwd: []const u8, patterns: []const []const u8): ManagedVec<[]u8>! {
    let all_files = ManagedVec<[]u8>.init(alloc);
    defer {
        for (p of all_files.items) { unsafe { alloc.free(p); } }
        all_files.deinit();
    }

    // Narrow traversal root when `cwd == "."` and all positive patterns share a non-root base directory.
    let scan_root: []const u8 = cwd;
    if (std.mem.eql(u8, cwd, ".")) {
        let common_idx: usize? = null;
        let can_narrow = true;
        let pi: usize = 0;
        while (pi < patterns.len) : (pi += 1) {
            const raw_pat = patterns[pi];
            if (raw_pat.len == 0 || raw_pat[0] == '!') continue;
            const b = globBaseDir(if (std.mem.startsWith(u8, raw_pat, "./")) raw_pat[2..] else raw_pat);
            if (std.mem.eql(u8, b, ".") || b.len == 0) {
                can_narrow = false;
                break;
            }
            if (prev_idx := common_idx) {
                const prev_pat = patterns[prev_idx];
                const prev_b = globBaseDir(if (std.mem.startsWith(u8, prev_pat, "./")) prev_pat[2..] else prev_pat);
                if (!std.mem.eql(u8, prev_b, b)) {
                    can_narrow = false;
                    break;
                }
            } else {
                common_idx = pi;
            }
        }
        if (can_narrow) {
            if (idx := common_idx) {
                const p0 = patterns[idx];
                scan_root = globBaseDir(if (std.mem.startsWith(u8, p0, "./")) p0[2..] else p0);
            }
        }
    }

    walkDirCollect(alloc, scan_root, "", &all_files)?;

    let matched = ManagedVec<[]u8>.init(alloc);
    errdefer {
        for (p of matched.items) { unsafe { alloc.free(p); } }
        matched.deinit();
    }

    for (rel of all_files.items) {
        let included = false;
        for (raw_pat of patterns) {
            if (raw_pat.len == 0) continue;
            if (raw_pat[0] == '!') {
                if (globMatch(raw_pat[1..], rel)) included = false;
            } else {
                const clean_pat = if (std.mem.startsWith(u8, raw_pat, "./")) raw_pat[2..] else raw_pat;
                if (globMatch(clean_pat, rel)) included = true;
            }
        }
        if (included) {
            matched.push(unsafe { alloc.dupe(u8, rel) }?)?;
        }
    }
    std.mem.sort([]u8, matched.items, {}, strLess);
    return matched;
}

struct TransformSliceCtx {
    pub alloc: std.mem.Allocator,
    pub files: []VinylFile,
    pub transform_fn: TransformFn,
    pub failed: std.atomic.Value(bool),
}

fn transformSliceWorker(ctx: *TransformSliceCtx) {
    let i: usize = 0;
    while (i < ctx.files.len) : (i += 1) {
        ctx.transform_fn(ctx.alloc, &ctx.files[i]) catch {
            ctx.failed.store(true, .release);
            return;
        };
    }
}

/// In-memory multi-threaded Vinyl file pipeline (`src() -> pipe() -> dest()`).
pub struct VinylPipeline {
    pub alloc: std.mem.Allocator,
    pub files: ManagedVec<VinylFile>,
    pub written_count: usize = 0,
    pub skipped_unchanged: usize = 0,

    pub static fn init(alloc: std.mem.Allocator): VinylPipeline {
        return VinylPipeline{
            .alloc = alloc,
            .files = ManagedVec<VinylFile>.init(alloc),
            .written_count = 0,
            .skipped_unchanged = 0,
        };
    }

    pub fn deinit(*_) {
        for (*f of _.files.items) f.deinit(_.alloc);
        _.files.deinit();
    }

    /// Load files matching glob pattern(s) into memory as `VinylFile`s (vinyl-fs `src`).
    pub static fn src(alloc: std.mem.Allocator, patterns: []const []const u8): VinylPipeline! {
        return VinylPipeline.srcWithOptions(alloc, patterns, SrcOptions{});
    }

    /// Load files with `since_ms` incremental filtering, optional `read`, and automatic `.map` SourceMap loading.
    pub static fn srcWithOptions(alloc: std.mem.Allocator, patterns: []const []const u8, opts: SrcOptions): VinylPipeline! {
        let pipeline = VinylPipeline.init(alloc);
        errdefer pipeline.deinit();

        const base = opts.base orelse (if (patterns.len > 0) globBaseDir(patterns[0]) else ".");
        let paths = globFiles(alloc, ".", patterns)?;
        defer {
            for (p of paths.items) { unsafe { alloc.free(p); } }
            paths.deinit();
        }

        if (!opts.allow_empty && paths.items.len == 0) {
            return error.NoMatchingFiles;
        }

        for (rel of paths.items) {
            const mtime_ms = fileMtimeMs(rel);
            if (opts.since_ms > 0 && mtime_ms > 0 && mtime_ms <= opts.since_ms) {
                continue;
            }
            if (opts.read) {
                if (bytes := readFileBytes(alloc, rel)) {
                    defer { unsafe { alloc.free(bytes); } }
                    let vf = VinylFile.initOwned(alloc, ".", base, rel, bytes)?;
                    vf.stat_mtime = @as(i128, mtime_ms) * 1_000_000;
                    if (opts.sourcemaps) {
                        const map_path = std.fmt.allocPrint(alloc, "{s}.map", .{rel})?;
                        defer { unsafe { alloc.free(map_path); } }
                        if (map_bytes := readFileBytes(alloc, map_path)) {
                            defer { unsafe { alloc.free(map_bytes); } }
                            vf.setSourceMap(alloc, map_bytes)?;
                        }
                    }
                    pipeline.files.push(vf)?;
                }
            } else {
                let vf = VinylFile.initOwned(alloc, ".", base, rel, "")?;
                vf.has_contents = false;
                vf.stat_mtime = @as(i128, mtime_ms) * 1_000_000;
                pipeline.files.push(vf)?;
            }
        }
        return pipeline;
    }

    /// Number of buffered Vinyl files currently in the pipeline.
    pub fn len(): usize {
        return _.files.items.len;
    }

    /// Transform every file sequentially in memory.
    pub fn pipe(*_, transform_fn: TransformFn): (*VinylPipeline)! {
        let i: usize = 0;
        while (i < _.files.items.len) : (i += 1) {
            transform_fn(_.alloc, &_.files.items[i])?;
        }
        return _;
    }

    /// Replace all occurrences of `needle` with `replacement` across all buffered files
    /// in the pipeline (drop-in replacement for `gulp-replace`).
    pub fn replaceLiteral(*_, needle: []const u8, replacement: []const u8): (*VinylPipeline)! {
        if (needle.len == 0) return _;
        for (*f of _.files.items) {
            if (!f.has_contents) continue;
            if (std.mem.indexOf(u8, f.contents, needle) == null) continue;
            const replaced = replaceAllBytes(_.alloc, f.contents, needle, replacement)?;
            defer { unsafe { _.alloc.free(replaced); } }
            f.setContents(_.alloc, replaced)?;
        }
        return _;
    }

    /// Transform files in parallel across CP native OS threads (`std.Thread`),
    /// partitioning `files` into `jobs` contiguous slices (zero lock contention!).
    pub fn pipeParallel(*_, transform_fn: TransformFn, max_jobs: usize): (*VinylPipeline)! {
        const n = _.files.items.len;
        if (n == 0) return _;
        const jobs = @min(resolveConcurrency(max_jobs), n);
        if (jobs <= 1) {
            return _.pipe(transform_fn);
        }

        let ctxs = unsafe { _.alloc.alloc(TransformSliceCtx, jobs) }?;
        defer { unsafe { _.alloc.free(ctxs); } }
        let threads = unsafe { _.alloc.alloc(std.Thread?, jobs) }?;
        defer { unsafe { _.alloc.free(threads); } }

        const chunk = (n + jobs - 1) / jobs;
        let w: usize = 0;
        let active: usize = 0;
        while (w < jobs) : (w += 1) {
            const start = w * chunk;
            if (start >= n) break;
            const end = @min(start + chunk, n);
            ctxs[w] = TransformSliceCtx{
                .alloc = _.alloc,
                .files = _.files.items[start..end],
                .transform_fn = transform_fn,
                .failed = std.atomic.Value(bool).init(false),
            };
            threads[w] = std.Thread.spawn(.{}, transformSliceWorker, .{ &ctxs[w] }) catch null;
            if (threads[w] == null) transformSliceWorker(&ctxs[w]);
            active += 1;
        }

        let any_failed = false;
        let i: usize = 0;
        while (i < active) : (i += 1) {
            if (th := threads[i]) th.join();
            if (ctxs[i].failed.load(.acquire)) any_failed = true;
        }
        if (any_failed) return error.ParallelTransformFailed;
        return _;
    }

    /// Apply a Vite/Rolldown-style `TaskPlugin` (with multi-threaded `transform` hook!).
    pub fn usePlugin(*_, plugin: TaskPlugin, max_jobs: usize): (*VinylPipeline)! {
        if (bs := plugin.build_start) { bs()?; }
        if (tf := plugin.transform) {
            * = _.pipeParallel(tf, max_jobs)?;
        }
        if (gb := plugin.generate_bundle) { gb(_.alloc, &_.files)?; }
        if (be := plugin.build_end) { be()?; }
        return _;
    }

    /// Write pipeline files to `out_dir` (vinyl-fs `dest`).
    /// Bazel-inspired optimization: compares existing destination bytes before writing —
    /// unchanged files are skipped without bumping mtime!
    pub fn dest(*_, out_dir: []const u8): (*VinylPipeline)! {
        return _.destWithOptions(out_dir, DestOptions{});
    }

    /// Write pipeline files with optional SourceMap `.map` sidecar emission and overwrite control.
    pub fn destWithOptions(*_, out_dir: []const u8, opts: DestOptions): (*VinylPipeline)! {
        ensureDir(out_dir);
        const clean_out = std.mem.trimEnd(u8, out_dir, "/");
        for (f of _.files.items) {
            const rel = f.relative();
            if (rel.len == 0) continue;
            const target_path = std.fmt.allocPrint(_.alloc, "{s}/{s}", .{ clean_out, rel })?;
            defer { unsafe { _.alloc.free(target_path); } }

            if (!opts.overwrite && fileExists(target_path)) {
                _.skipped_unchanged += 1;
                continue;
            }

            // Skip write if destination already has byte-identical content (preserves mtime!)
            let skipped = false;
            if (existing := readFileBytes(_.alloc, target_path)) {
                defer { unsafe { _.alloc.free(existing); } }
                if (std.mem.eql(u8, existing, f.contents)) {
                    _.skipped_unchanged += 1;
                    skipped = true;
                }
            }
            if (!skipped) {
                writeFileBytes(target_path, f.contents)?;
                _.written_count += 1;
            }

            if (opts.sourcemaps) {
                if (sm := f.source_map) {
                    const map_path = std.fmt.allocPrint(_.alloc, "{s}.map", .{target_path})?;
                    defer { unsafe { _.alloc.free(map_path); } }
                    writeFileBytes(map_path, sm)?;
                }
            }
        }
        return _;
    }

    /// Create symbolic links in `out_dir` pointing to each `VinylFile`'s source path (or `f.symlink`).
    pub fn symlink(*_, out_dir: []const u8): (*VinylPipeline)! {
        const io = getIo();
        ensureDir(out_dir);
        const clean_out = std.mem.trimEnd(u8, out_dir, "/");
        for (f of _.files.items) {
            const rel = f.relative();
            if (rel.len == 0) continue;
            const link_path = std.fmt.allocPrint(_.alloc, "{s}/{s}", .{ clean_out, rel })?;
            defer { unsafe { _.alloc.free(link_path); } }

            if (slash := std.mem.lastIndexOfScalar(u8, link_path, '/')) {
                if (slash > 0) ensureDir(link_path[0..slash]);
            }
            // Remove existing link/file before creating fresh symlink
            std.Io.Dir.deleteFile(.cwd(), io, link_path) catch {};
            const target = f.symlink orelse f.path;
            const abs_target = std.Io.Dir.realPathFileAlloc(.cwd(), io, target, _.alloc) catch unsafe { _.alloc.dupe(u8, target) }?;
            defer { unsafe { _.alloc.free(abs_target); } }
            std.Io.Dir.symLink(.cwd(), io, abs_target, link_path, .{})?;
            _.written_count += 1;
        }
        return _;
    }
}

struct WatchedStamp {
    pub path: []u8,
    pub mtime_ns: i128,
    pub size: u64,
}

fn findStamp(stamps: []const WatchedStamp, path: []const u8): usize? {
    let i: usize = 0;
    while (i < stamps.len) : (i += 1) {
        if (std.mem.eql(u8, stamps[i].path, path)) return i;
    }
    return null;
}

/// Vite-style single-file incremental watcher: invokes `on_change(alloc, changed_path)`
/// ONLY for files matching `patterns` whose mtime or byte size changed since the previous poll.
pub fn watchIncremental(
    alloc: std.mem.Allocator,
    patterns: []const []const u8,
    on_change: FileChangeCallback,
    opts: WatchOptions,
): usize! {
    const io = getIo();
    let stamps = ManagedVec<WatchedStamp>.init(alloc);
    defer {
        for (s of stamps.items) { unsafe { alloc.free(s.path); } }
        stamps.deinit();
    }

    // Initial baseline snapshot
    let init_paths = globFiles(alloc, ".", patterns)?;
    defer {
        for (p of init_paths.items) { unsafe { alloc.free(p); } }
        init_paths.deinit();
    }
    for (rel of init_paths.items) {
        if (st := std.Io.Dir.statFile(.cwd(), io, rel, .{}) catch null) {
            stamps.push(WatchedStamp{
                .path = unsafe { alloc.dupe(u8, rel) }?,
                .mtime_ns = st.mtime.nanoseconds,
                .size = st.size,
            })?;
        }
    }

    let triggered: usize = 0;
    let cycle: usize = 0;
    while (opts.max_cycles == 0 || cycle < opts.max_cycles) : (cycle += 1) {
        std.Io.sleep(io, std.Io.Duration.fromMilliseconds(@as(i64, @intCast(opts.interval_ms))), .awake) catch {};

        let cur_paths = globFiles(alloc, ".", patterns)?;
        defer {
            for (p of cur_paths.items) { unsafe { alloc.free(p); } }
            cur_paths.deinit();
        }
        for (rel of cur_paths.items) {
            const st = std.Io.Dir.statFile(.cwd(), io, rel, .{}) catch continue;
            if (idx := findStamp(stamps.items, rel)) {
                if (stamps.items[idx].mtime_ns != st.mtime.nanoseconds || stamps.items[idx].size != st.size) {
                    stamps.items[idx].mtime_ns = st.mtime.nanoseconds;
                    stamps.items[idx].size = st.size;
                    on_change(alloc, rel)?;
                    triggered += 1;
                }
            } else {
                stamps.push(WatchedStamp{
                    .path = unsafe { alloc.dupe(u8, rel) }?,
                    .mtime_ns = st.mtime.nanoseconds,
                    .size = st.size,
                })?;
                on_change(alloc, rel)?;
                triggered += 1;
            }
        }
    }
    return triggered;
}

/// Gulp-style watcher: runs `cb()` whenever any file matching `patterns` changes.
pub fn watch(
    alloc: std.mem.Allocator,
    patterns: []const []const u8,
    cb: WatchCallback,
    opts: WatchOptions,
): usize! {
    const io = getIo();
    let stamps = ManagedVec<WatchedStamp>.init(alloc);
    defer {
        for (s of stamps.items) { unsafe { alloc.free(s.path); } }
        stamps.deinit();
    }

    let init_paths = globFiles(alloc, ".", patterns)?;
    defer {
        for (p of init_paths.items) { unsafe { alloc.free(p); } }
        init_paths.deinit();
    }
    for (rel of init_paths.items) {
        if (st := std.Io.Dir.statFile(.cwd(), io, rel, .{}) catch null) {
            stamps.push(WatchedStamp{
                .path = unsafe { alloc.dupe(u8, rel) }?,
                .mtime_ns = st.mtime.nanoseconds,
                .size = st.size,
            })?;
        }
    }

    let triggered: usize = 0;
    let cycle: usize = 0;
    while (opts.max_cycles == 0 || cycle < opts.max_cycles) : (cycle += 1) {
        std.Io.sleep(io, std.Io.Duration.fromMilliseconds(@as(i64, @intCast(opts.interval_ms))), .awake) catch {};

        let cur_paths = globFiles(alloc, ".", patterns)?;
        defer {
            for (p of cur_paths.items) { unsafe { alloc.free(p); } }
            cur_paths.deinit();
        }
        let changed = false;
        for (rel of cur_paths.items) {
            const st = std.Io.Dir.statFile(.cwd(), io, rel, .{}) catch continue;
            if (idx := findStamp(stamps.items, rel)) {
                if (stamps.items[idx].mtime_ns != st.mtime.nanoseconds || stamps.items[idx].size != st.size) {
                    stamps.items[idx].mtime_ns = st.mtime.nanoseconds;
                    stamps.items[idx].size = st.size;
                    changed = true;
                }
            } else {
                stamps.push(WatchedStamp{
                    .path = unsafe { alloc.dupe(u8, rel) }?,
                    .mtime_ns = st.mtime.nanoseconds,
                    .size = st.size,
                })?;
                changed = true;
            }
        }
        if (changed) {
            cb()?;
            triggered += 1;
        }
    }
    return triggered;
}

/// Replace all occurrences of `needle` in `input` with `replacement` (caller owns result).
pub fn replaceAllBytes(
    alloc: std.mem.Allocator,
    input: []const u8,
    needle: []const u8,
    replacement: []const u8,
): ([]u8)! {
    if (needle.len == 0) return unsafe { alloc.dupe(u8, input) };
    let out = OwnedBytes.init(alloc);
    let pos: usize = 0;
    while (pos < input.len) {
        if (idx := std.mem.indexOfPos(u8, input, pos, needle)) {
            out.appendSlice(input[pos..idx])?;
            out.appendSlice(replacement)?;
            pos = idx + needle.len;
        } else {
            out.appendSlice(input[pos..])?;
            break;
        }
    }
    return out.toOwnedSlice();
}

/// Run an external CLI command (e.g. Rspack / Tailwind / Less bridge) from inside a CP task.
pub fn exec(alloc: std.mem.Allocator, argv: []const []const u8): void! {
    const io = getIo();
    const res = std.process.run(alloc, io, .{ .argv = argv })?;
    defer { unsafe { alloc.free(res.stdout); } }
    defer { unsafe { alloc.free(res.stderr); } }
    switch (res.term) {
        .exited => |code| {
            if (code != 0) return error.ExecFailed;
        },
        else => return error.ExecFailed,
    }
}
