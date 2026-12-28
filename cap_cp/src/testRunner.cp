// cap_cp/src/testRunner.cp
// Unified Pure-CP Test Runner for CP (.cp) and Frontend JS/TS (.js/.mjs/.cjs/.ts/.mts/.cts/.jsx/.tsx) suites.
// Features:
// - Full `cap test --help` / `-h` usage output
// - Recursive test file discovery for both CP and JS/TS test files (absolute or relative paths, multi-target)
// - Parallel execution (`--jobs N`, 1..16 native OS threads) for frontend suites
// - Machine-readable `--json` report to stdout (100% compatible with legacy Zig `cap test --json` schema)
// - Filter (`-k` / `--filter`), `--timeout <sec>`, `-x` / `--bail`, accurate non-zero exit code on failure
// - 100% Strict-RAII compliant (zero raw manual heap allocations, zero hardcoded dev paths)

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { exists, isDirectory } from "cap:fs";
import { deinitBytesVec } from "./manifest.cp";
import { joinPath2, listDirEntries, resolveCpcBin } from "./fastfs.cp";
import { runTestFileNative } from "./nativeBuilder.cp";
import { runJsTestZeroNode, ZeroNodeOutcome } from "./jsZeroNodeRunner.cp";

pub const RUNTIME_AUTO: u8 = 0;
pub const RUNTIME_QUICKJS: u8 = 1;
pub const RUNTIME_NODE: u8 = 2;

pub fn parseRuntimeMode(s: []const u8): u8 {
    if (std.mem.eql(u8, s, "quickjs") || std.mem.eql(u8, s, "zero-node") || std.mem.eql(u8, s, "qjs")) {
        return RUNTIME_QUICKJS;
    }
    if (std.mem.eql(u8, s, "node")) {
        return RUNTIME_NODE;
    }
    return RUNTIME_AUTO;
}

fn defaultRuntimeModeFromEnv(): u8 {
    const ptr = unsafe { std.c.getenv("CAP_TEST_RUNTIME") };
    if (ptr == null) return RUNTIME_AUTO;
    return parseRuntimeMode(std.mem.span(ptr.?));
}

pub err TestRunnerError {
    OutOfMemory,
    IoFailed,
    TargetNotFound,
}

pub struct TestOptions {
    pub show_help: bool,
    pub json_output: bool,
    pub bail: bool,
    pub is_modular: bool,
    pub parallel_obj: bool,
    pub jobs: usize,
    pub timeout_sec: usize,
    pub filter: []const u8,
    pub runtime_mode: u8,
    pub affected: bool,
    pub base_ref: []const u8,
}

pub fn defaultTestOptions(): TestOptions {
    return TestOptions{
        show_help: false,
        json_output: false,
        bail: false,
        is_modular: false,
        parallel_obj: false,
        jobs: 1,
        timeout_sec: 0,
        filter: "",
        runtime_mode: defaultRuntimeModeFromEnv(),
        affected: false,
        base_ref: "HEAD",
    };
}

pub struct TestFileResult {
    pub passed: bool,
    pub duration_ms: i64,
    pub executed: bool,
    pub is_frontend: bool,
}

pub struct TestSuiteSummary {
    pub passed: usize,
    pub failed: usize,
    pub total: usize,
    pub duration_ms: i64,
}

@c {
    fn system(command: [*c]const u8): c_int;
    fn write(fd: c_int, buf: [*c]const u8, count: usize): isize;
    fn popen(command: [*c]const u8, mode: [*c]const u8): usize;
    fn fread(ptr: [*c]u8, size: usize, nmemb: usize, stream: usize): usize;
    fn pclose(stream: usize): c_int;
}

fn writeStdout(s: []const u8) {
    if (s.len == 0) return;
    unsafe {
        * = write(1, @ptrCast(s.ptr), s.len);
    }
}

fn nowMonotonicMs(): i64 {
    let ts: std.os.linux.timespec = std.mem.zeroes(std.os.linux.timespec);
    unsafe {
        * = std.os.linux.clock_gettime(.MONOTONIC, &ts);
    }
    return @as(i64, @intCast(ts.sec)) * 1000 + @divTrunc(@as(i64, @intCast(ts.nsec)), 1000000);
}

pub fn printTestHelp() {
    writeStdout(
        "Usage: cap test [dir|file ...] [options]\n" +
        "\n" +
        "Run CP (.cp) and native frontend JS/TS test suites.\n" +
        "Default directory: test/\n" +
        "\n" +
        "Supported Frontend Extensions:\n" +
        "  .js, .mjs, .cjs, .ts, .mts, .cts, .jsx, .tsx\n" +
        "  Auto-discovered filenames: *.test.*, *.spec.*, *_test.*, test_*.*\n" +
        "\n" +
        "Options:\n" +
        "  -k, --filter <pattern>    Only run test files whose path contains <pattern>\n" +
        "  --affected                Only run CP test files affected by git changes\n" +
        "  --base <ref>              Git base ref for --affected diff (default: HEAD)\n" +
        "  -m, --modular             Share modular Zig cache (.cap/test-mod/) across CP tests\n" +
        "  -o, --obj                 Enable parallel per-module .o cache & incremental link\n" +
        "  --timeout <sec>           Set per-file timeout in seconds\n" +
        "  -x, --bail                Stop running remaining test files immediately on first failure\n" +
        "  --json                    Emit machine-readable JSON test report to stdout\n" +
        "  -j, --jobs <n>            Number of parallel workers (1..16)\n" +
        "  --zero-node               Force built-in zero-Node JS/TS engine (QuickJS-NG + SWC)\n" +
        "  --runtime <mode>          JS/TS test runtime: auto (default), quickjs, or node\n" +
        "                            (also configurable via CAP_TEST_RUNTIME env var)\n" +
        "  -h, --help                Show this help message\n"
    );
}

pub fn isFrontendExtension(path: []const u8): bool {
    if (std.mem.endsWith(u8, path, ".js")) return true;
    if (std.mem.endsWith(u8, path, ".mjs")) return true;
    if (std.mem.endsWith(u8, path, ".cjs")) return true;
    if (std.mem.endsWith(u8, path, ".ts")) return true;
    if (std.mem.endsWith(u8, path, ".mts")) return true;
    if (std.mem.endsWith(u8, path, ".cts")) return true;
    if (std.mem.endsWith(u8, path, ".jsx")) return true;
    if (std.mem.endsWith(u8, path, ".tsx")) return true;
    return false;
}

pub fn isJsxExtension(path: []const u8): bool {
    return std.mem.endsWith(u8, path, ".jsx") || std.mem.endsWith(u8, path, ".tsx");
}

pub fn isFrontendTestFileName(name: []const u8): bool {
    if (!isFrontendExtension(name)) return false;
    if (std.mem.endsWith(u8, name, ".d.ts")) return false;
    const dot_idx_opt = std.mem.lastIndexOfScalar(u8, name, '.');
    if (dot_idx_opt == null) return false;
    const stem = name[0..dot_idx_opt.?];
    if (std.mem.endsWith(u8, stem, ".test")) return true;
    if (std.mem.endsWith(u8, stem, ".spec")) return true;
    if (std.mem.endsWith(u8, stem, "_test")) return true;
    if (std.mem.startsWith(u8, stem, "test_")) return true;
    return false;
}

pub fn isCpTestFileName(name: []const u8): bool {
    return std.mem.endsWith(u8, name, ".cp") && !std.mem.endsWith(u8, name, ".d.cp");
}

fn isSkippedTestDir(name: []const u8): bool {
    if (std.mem.eql(u8, name, "fixtures")) return true;
    if (std.mem.eql(u8, name, ".cap")) return true;
    if (std.mem.eql(u8, name, "temp")) return true;
    if (std.mem.eql(u8, name, "node_modules")) return true;
    if (std.mem.eql(u8, name, "cap_modules")) return true;
    if (std.mem.eql(u8, name, "dist")) return true;
    if (std.mem.eql(u8, name, "build")) return true;
    if (std.mem.eql(u8, name, "bin")) return true;
    if (std.mem.eql(u8, name, ".git")) return true;
    return false;
}

fn normalizeDedupKey(p: []const u8): []const u8 {
    let s = p;
    while (std.mem.startsWith(u8, s, "./")) {
        s = s[2..];
    }
    return s;
}

fn containsDedup(list: *const ManagedVec<OwnedBytes>, candidate: []const u8): bool {
    const key = normalizeDedupKey(candidate);
    let i: usize = 0;
    while (i < list.items.len) : (i += 1) {
        if (std.mem.eql(u8, normalizeDedupKey(list.items[i].asSlice()), key)) return true;
    }
    return false;
}

fn collectTestFilesRec(
    alloc: std.mem.Allocator,
    dir_path: []const u8,
    out: *ManagedVec<OwnedBytes>,
): void!TestRunnerError {
    let entries = listDirEntries(alloc, dir_path) catch return;
    defer deinitBytesVec(&entries);

    let i: usize = 0;
    while (i < entries.items.len) : (i += 1) {
        const name = entries.items[i].asSlice();
        const child = joinPath2(alloc, dir_path, name) catch return TestRunnerError.OutOfMemory;
        if (isDirectory(child.asSlice())) {
            if (!isSkippedTestDir(name)) {
                collectTestFilesRec(alloc, child.asSlice(), out)?;
            }
        } else if (isCpTestFileName(name) || isFrontendTestFileName(name)) {
            if (!containsDedup(out, child.asSlice())) {
                let owned = OwnedBytes.init(alloc);
                owned.appendSlice(child.asSlice()) catch return TestRunnerError.OutOfMemory;
                out.push(move owned) catch return TestRunnerError.OutOfMemory;
            }
        }
    }
}

fn sortOwnedPaths(list: *ManagedVec<OwnedBytes>) {
    if (list.items.len < 2) return;
    // Insertion sort on OwnedBytes items (avoids raw_alloc and preserves RAII ownership)
    let i: usize = 1;
    while (i < list.items.len) : (i += 1) {
        let j = i;
        while (j > 0 && std.mem.order(u8, list.items[j - 1].asSlice(), list.items[j].asSlice()) == .gt) : (j -= 1) {
            const tmp = list.items[j - 1];
            list.items[j - 1] = list.items[j];
            list.items[j] = tmp;
        }
    }
}

fn appendShellSingleQuoted(out: *OwnedBytes, s: []const u8): void!TestRunnerError {
    out.appendByte('\'') catch return TestRunnerError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] == '\'') {
            out.appendSlice("'\\''") catch return TestRunnerError.OutOfMemory;
        } else {
            out.appendByte(s[i]) catch return TestRunnerError.OutOfMemory;
        }
    }
    out.appendByte('\'') catch return TestRunnerError.OutOfMemory;
}

fn runShellCmd(alloc: std.mem.Allocator, cmd: []const u8): i32!TestRunnerError {
    let buf = OwnedBytes.init(alloc);
    buf.appendSlice(cmd) catch return TestRunnerError.OutOfMemory;
    buf.appendByte(0) catch return TestRunnerError.OutOfMemory;
    return unsafe { system(@ptrCast(buf.asSlice().ptr)) };
}

fn runShellCapture(alloc: std.mem.Allocator, cmd: []const u8, out: *OwnedBytes): i32!TestRunnerError {
    let c_cmd = OwnedBytes.init(alloc);
    c_cmd.appendSlice(cmd) catch return TestRunnerError.OutOfMemory;
    c_cmd.appendByte(0) catch return TestRunnerError.OutOfMemory;
    const fp = unsafe { popen(@ptrCast(c_cmd.asSlice().ptr), "r") };
    if (fp == 0) return -1;
    let buf: [4096]u8 = [0; 4096];
    while (true) {
        const n = unsafe { fread(&buf[0], 1, buf.len, fp) };
        if (n == 0) break;
        out.appendSlice(buf[0..n]) catch {
            * = unsafe { pclose(fp) };
            return TestRunnerError.OutOfMemory;
        };
    }
    return unsafe { pclose(fp) };
}

fn appendCapturedLines(
    alloc: std.mem.Allocator,
    raw: []const u8,
    cp_only: bool,
    out: *ManagedVec<OwnedBytes>,
): void!TestRunnerError {
    let start: usize = 0;
    while (start <= raw.len) {
        let end = start;
        while (end < raw.len && raw[end] != '\n') : (end += 1) {}
        const line = std.mem.trim(u8, raw[start..end], " \t\r");
        if (line.len > 0) {
            if (!cp_only || isCpTestFileName(line)) {
                if (!containsDedup(out, line)) {
                    let owned = OwnedBytes.init(alloc);
                    owned.appendSlice(line) catch return TestRunnerError.OutOfMemory;
                    out.push(move owned) catch return TestRunnerError.OutOfMemory;
                }
            }
        }
        if (end >= raw.len) break;
        start = end + 1;
    }
}

fn filterAffectedTestsInternal(
    alloc: std.mem.Allocator,
    test_files: *ManagedVec<OwnedBytes>,
    base_ref: []const u8,
    quiet: bool,
): void!TestRunnerError {
    const total_before = test_files.items.len;
    if (total_before == 0) return;

    const eff_base: []const u8 = if (base_ref.len > 0) base_ref else "HEAD";

    let changed_cp = ManagedVec<OwnedBytes>.init(alloc);
    defer deinitBytesVec(&changed_cp);

    // 1. Committed/staged/working diff against base_ref
    let diff_base_cmd = OwnedBytes.init(alloc);
    diff_base_cmd.appendSlice("git diff --name-only ") catch return TestRunnerError.OutOfMemory;
    appendShellSingleQuoted(&diff_base_cmd, eff_base)?;
    diff_base_cmd.appendSlice(" 2>/dev/null") catch return TestRunnerError.OutOfMemory;

    let out1 = OwnedBytes.init(alloc);
    const rc1 = runShellCapture(alloc, diff_base_cmd.asSlice(), &out1)?;
    if (rc1 != 0) {
        if (!quiet) {
            std.debug.print(
                "Warning: --affected could not run 'git diff --name-only {s}'; falling back to all {d} discovered test(s).\n",
                .{ eff_base, total_before },
            );
        }
        return;
    }
    appendCapturedLines(alloc, out1.asSlice(), true, &changed_cp)?;

    // 2. Unstaged working-tree diff
    let out2 = OwnedBytes.init(alloc);
    const rc2 = runShellCapture(alloc, "git diff --name-only 2>/dev/null", &out2)?;
    if (rc2 != 0) {
        if (!quiet) {
            std.debug.print(
                "Warning: --affected could not run 'git diff --name-only'; falling back to all {d} discovered test(s).\n",
                .{total_before},
            );
        }
        return;
    }
    appendCapturedLines(alloc, out2.asSlice(), true, &changed_cp)?;

    // 3. Untracked non-ignored files
    let out3 = OwnedBytes.init(alloc);
    const rc3 = runShellCapture(alloc, "git ls-files --others --exclude-standard 2>/dev/null", &out3)?;
    if (rc3 != 0) {
        if (!quiet) {
            std.debug.print(
                "Warning: --affected could not run 'git ls-files'; falling back to all {d} discovered test(s).\n",
                .{total_before},
            );
        }
        return;
    }
    appendCapturedLines(alloc, out3.asSlice(), true, &changed_cp)?;

    if (changed_cp.items.len == 0) {
        deinitBytesVec(test_files);
        test_files.* = ManagedVec<OwnedBytes>.init(alloc);
        if (!quiet) {
            std.debug.print(
                "Affected: 0/{d} test file(s) changed — skipping all unaffected tests.\n",
                .{total_before},
            );
        }
        return;
    }

    // 4. Invoke `cpc affected --changed <c1> ... --tests <t1> ...`
    const cpc_bin = resolveCpcBin(alloc);
    let aff_cmd = OwnedBytes.init(alloc);
    appendShellSingleQuoted(&aff_cmd, cpc_bin.asSlice())?;
    aff_cmd.appendSlice(" affected") catch return TestRunnerError.OutOfMemory;

    let ci: usize = 0;
    while (ci < changed_cp.items.len) : (ci += 1) {
        aff_cmd.appendSlice(" --changed ") catch return TestRunnerError.OutOfMemory;
        appendShellSingleQuoted(&aff_cmd, changed_cp.items[ci].asSlice())?;
    }
    let ti: usize = 0;
    while (ti < test_files.items.len) : (ti += 1) {
        aff_cmd.appendSlice(" --tests ") catch return TestRunnerError.OutOfMemory;
        appendShellSingleQuoted(&aff_cmd, test_files.items[ti].asSlice())?;
    }
    aff_cmd.appendSlice(" 2>/dev/null") catch return TestRunnerError.OutOfMemory;

    let aff_out = OwnedBytes.init(alloc);
    const rc_aff = runShellCapture(alloc, aff_cmd.asSlice(), &aff_out)?;
    if (rc_aff != 0) {
        if (!quiet) {
            std.debug.print(
                "Warning: 'cpc affected' returned non-zero status ({d}); falling back to all {d} discovered test(s).\n",
                .{ rc_aff, total_before },
            );
        }
        return;
    }

    let affected_set = ManagedVec<OwnedBytes>.init(alloc);
    defer deinitBytesVec(&affected_set);
    appendCapturedLines(alloc, aff_out.asSlice(), false, &affected_set)?;

    let kept_files = ManagedVec<OwnedBytes>.init(alloc);
    let fi: usize = 0;
    while (fi < test_files.items.len) : (fi += 1) {
        const p = test_files.items[fi].asSlice();
        if (containsDedup(&affected_set, p)) {
            let owned = OwnedBytes.init(alloc);
            owned.appendSlice(p) catch {
                deinitBytesVec(&kept_files);
                return TestRunnerError.OutOfMemory;
            };
            kept_files.push(move owned) catch {
                deinitBytesVec(&kept_files);
                return TestRunnerError.OutOfMemory;
            };
        }
    }

    const kept_count = kept_files.items.len;
    const skipped_count = total_before - kept_count;
    deinitBytesVec(test_files);
    test_files.* = move kept_files;

    if (!quiet) {
        std.debug.print(
            "Affected: {d}/{d} test file(s) selected (skipped {d} unaffected, base={s})\n",
            .{ kept_count, total_before, skipped_count, eff_base },
        );
    }
}

/// Filters `test_files` in-place to only those transitively affected by git changes against `base_ref`.
pub fn filterAffectedTests(
    alloc: std.mem.Allocator,
    test_files: *ManagedVec<OwnedBytes>,
    base_ref: []const u8,
): void!TestRunnerError {
    return filterAffectedTestsInternal(alloc, test_files, base_ref, false);
}

fn hasSystemNode(alloc: std.mem.Allocator): bool {
    const rc = runShellCmd(alloc, "command -v node >/dev/null 2>&1") catch return false;
    return rc == 0;
}

fn runJsTestViaNode(
    alloc: std.mem.Allocator,
    file_path: []const u8,
    timeout_sec: usize,
    quiet: bool,
): bool {
    let cmd = OwnedBytes.init(alloc);
    if (timeout_sec > 0) {
        cmd.appendFmt("timeout {d}s ", .{timeout_sec}) catch return false;
    }

    if (isJsxExtension(file_path)) {
        cmd.appendSlice("bun test ") catch return false;
    } else {
        cmd.appendSlice("NODE_NO_WARNINGS=1 node --test ") catch return false;
    }
    appendShellSingleQuoted(&cmd, file_path) catch return false;
    if (quiet) {
        cmd.appendSlice(" >/dev/null 2>&1") catch return false;
    }

    const rc = runShellCmd(alloc, cmd.asSlice()) catch return false;
    return rc == 0;
}

/// Runs a single JS/TS test file via built-in Zero-Node QuickJS+SWC engine (default/auto),
/// with optional graceful fallback to `node --test` when unsupported Node system builtins are needed.
pub fn runJsTestFile(
    alloc: std.mem.Allocator,
    file_path: []const u8,
    timeout_sec: usize,
    quiet: bool,
    runtime_mode: u8,
): bool {
    if (runtime_mode == RUNTIME_NODE) {
        return runJsTestViaNode(alloc, file_path, timeout_sec, quiet);
    }

    const outcome = runJsTestZeroNode(alloc, file_path, timeout_sec, quiet);
    if (outcome == .Passed) return true;
    if (runtime_mode == RUNTIME_QUICKJS) return false;

    if (outcome == .UnsupportedBuiltin || outcome == .RuntimeUnavailable) {
        if (hasSystemNode(alloc)) {
            return runJsTestViaNode(alloc, file_path, timeout_sec, quiet);
        }
    }
    return false;
}

fn appendJsonEscaped(out: *OwnedBytes, s: []const u8): void!TestRunnerError {
    out.appendByte('"') catch return TestRunnerError.OutOfMemory;
    const hex = "0123456789abcdef";
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '"') {
            out.appendSlice("\\\"") catch return TestRunnerError.OutOfMemory;
        } else if (c == '\\') {
            out.appendSlice("\\\\") catch return TestRunnerError.OutOfMemory;
        } else if (c == '\n') {
            out.appendSlice("\\n") catch return TestRunnerError.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice("\\r") catch return TestRunnerError.OutOfMemory;
        } else if (c == '\t') {
            out.appendSlice("\\t") catch return TestRunnerError.OutOfMemory;
        } else if (c == 0x08) {
            out.appendSlice("\\b") catch return TestRunnerError.OutOfMemory;
        } else if (c == 0x0c) {
            out.appendSlice("\\f") catch return TestRunnerError.OutOfMemory;
        } else if (c < 0x20) {
            out.appendSlice("\\u00") catch return TestRunnerError.OutOfMemory;
            out.appendByte(hex[c >> 4]) catch return TestRunnerError.OutOfMemory;
            out.appendByte(hex[c & 0x0f]) catch return TestRunnerError.OutOfMemory;
        } else {
            out.appendByte(c) catch return TestRunnerError.OutOfMemory;
        }
    }
    out.appendByte('"') catch return TestRunnerError.OutOfMemory;
}

fn writeTestJsonReport(
    alloc: std.mem.Allocator,
    passed_count: usize,
    failed_count: usize,
    total_count: usize,
    total_time_ms: i64,
    files: *const ManagedVec<OwnedBytes>,
    results: *const ManagedVec<TestFileResult>,
): void!TestRunnerError {
    let out = OwnedBytes.init(alloc);
    out.appendFmt(
        "{{\"passed\":{d},\"failed\":{d},\"total\":{d},\"duration_ms\":{d},\"tests\":[",
        .{ passed_count, failed_count, total_count, total_time_ms },
    ) catch return TestRunnerError.OutOfMemory;

    let emitted: usize = 0;
    let i: usize = 0;
    while (i < results.items.len && i < files.items.len) : (i += 1) {
        const r = results.items[i];
        if (!r.executed) continue;
        if (emitted > 0) out.appendByte(',') catch return TestRunnerError.OutOfMemory;
        out.appendSlice("{\"file\":") catch return TestRunnerError.OutOfMemory;
        appendJsonEscaped(&out, files.items[i].asSlice())?;
        if (r.passed) {
            out.appendFmt(",\"status\":\"passed\",\"duration_ms\":{d}}}", .{r.duration_ms}) catch return TestRunnerError.OutOfMemory;
        } else {
            out.appendFmt(",\"status\":\"failed\",\"duration_ms\":{d},\"error\":\"TestExecutionFailed\"}}", .{r.duration_ms}) catch return TestRunnerError.OutOfMemory;
        }
        emitted += 1;
    }

    out.appendSlice("]}\n") catch return TestRunnerError.OutOfMemory;
    writeStdout(out.asSlice());
}

struct FrontendWorkerCtx {
    files: []const OwnedBytes,
    results: []TestFileResult,
    timeout_sec: usize,
    runtime_mode: u8,
    next_idx: *std.atomic.Value(usize),
}

fn frontendWorkerRun(ctx: *const FrontendWorkerCtx) {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    while (true) {
        const idx = ctx.next_idx.fetchAdd(1, .monotonic);
        if (idx >= ctx.files.len) break;
        const tfile = ctx.files[idx].asSlice();
        const t0 = nowMonotonicMs();
        const ok = runJsTestFile(arena.allocator(), tfile, ctx.timeout_sec, true, ctx.runtime_mode);
        const dt = nowMonotonicMs() - t0;
        ctx.results[idx] = TestFileResult{
            passed: ok,
            duration_ms: if (dt < 0) 0 else dt,
            executed: true,
            is_frontend: true,
        };
        * = arena.reset(.retain_capacity);
    }
}

/// Discovers and runs CP & JS/TS test suites with full option support.
pub fn runTestCommand(
    alloc: std.mem.Allocator,
    targets: *const ManagedVec<OwnedBytes>,
    opts: TestOptions,
): TestSuiteSummary!TestRunnerError {
    if (opts.show_help) {
        printTestHelp();
        return TestSuiteSummary{ passed: 0, failed: 0, total: 0, duration_ms: 0 };
    }

    let eff_targets = ManagedVec<OwnedBytes>.init(alloc);
    defer deinitBytesVec(&eff_targets);
    if (targets.items.len == 0) {
        let def_t = OwnedBytes.init(alloc);
        def_t.appendSlice("test") catch return TestRunnerError.OutOfMemory;
        eff_targets.push(move def_t) catch return TestRunnerError.OutOfMemory;
    } else {
        let ti: usize = 0;
        while (ti < targets.items.len) : (ti += 1) {
            let cp_t = OwnedBytes.init(alloc);
            cp_t.appendSlice(targets.items[ti].asSlice()) catch return TestRunnerError.OutOfMemory;
            eff_targets.push(move cp_t) catch return TestRunnerError.OutOfMemory;
        }
    }

    let test_files = ManagedVec<OwnedBytes>.init(alloc);
    defer deinitBytesVec(&test_files);

    let ti: usize = 0;
    while (ti < eff_targets.items.len) : (ti += 1) {
        const target = eff_targets.items[ti].asSlice();
        if (!exists(target)) {
            if (opts.json_output) {
                let empty_res = ManagedVec<TestFileResult>.init(alloc);
                writeTestJsonReport(alloc, 0, 0, 0, 0, &test_files, &empty_res)?;
            } else {
                std.debug.print("Error: Test target '{s}' not found.\n", .{target});
            }
            return TestRunnerError.TargetNotFound;
        }

        if (isDirectory(target)) {
            collectTestFilesRec(alloc, target, &test_files)?;
        } else if (std.mem.endsWith(u8, target, ".cp") || isFrontendExtension(target)) {
            if (!containsDedup(&test_files, target)) {
                let owned = OwnedBytes.init(alloc);
                owned.appendSlice(target) catch return TestRunnerError.OutOfMemory;
                test_files.push(move owned) catch return TestRunnerError.OutOfMemory;
            }
        }
    }

    sortOwnedPaths(&test_files);

    const discovered_total = test_files.items.len;
    if (opts.filter.len > 0) {
        let filtered = ManagedVec<OwnedBytes>.init(alloc);
        let fi: usize = 0;
        while (fi < test_files.items.len) : (fi += 1) {
            const p = test_files.items[fi].asSlice();
            if (std.mem.indexOf(u8, p, opts.filter) != null) {
                let kept = OwnedBytes.init(alloc);
                kept.appendSlice(p) catch {
                    deinitBytesVec(&filtered);
                    return TestRunnerError.OutOfMemory;
                };
                filtered.push(move kept) catch {
                    deinitBytesVec(&filtered);
                    return TestRunnerError.OutOfMemory;
                };
            }
        }
        deinitBytesVec(&test_files);
        test_files = move filtered;
    }

    if (test_files.items.len == 0) {
        if (opts.json_output) {
            let empty_res = ManagedVec<TestFileResult>.init(alloc);
            writeTestJsonReport(alloc, 0, 0, 0, 0, &test_files, &empty_res)?;
        } else if (opts.filter.len > 0) {
            std.debug.print("No test files matched filter '{s}' (scanned {d} file(s)).\n", .{ opts.filter, discovered_total });
        } else {
            std.debug.print("No test files found.\n", .{});
        }
        return TestSuiteSummary{ passed: 0, failed: 0, total: 0, duration_ms: 0 };
    }

    if (opts.affected) {
        filterAffectedTestsInternal(alloc, &test_files, opts.base_ref, opts.json_output)?;
        if (test_files.items.len == 0) {
            if (opts.json_output) {
                let empty_res = ManagedVec<TestFileResult>.init(alloc);
                writeTestJsonReport(alloc, 0, 0, 0, 0, &test_files, &empty_res)?;
            }
            return TestSuiteSummary{ passed: 0, failed: 0, total: 0, duration_ms: 0 };
        }
    }

    let clamped_jobs = opts.jobs;
    if (clamped_jobs < 1) clamped_jobs = 1;
    if (clamped_jobs > 16) clamped_jobs = 16;
    const jobs_count = if (clamped_jobs < test_files.items.len) clamped_jobs else test_files.items.len;

    let all_frontend = true;
    let ci: usize = 0;
    while (ci < test_files.items.len) : (ci += 1) {
        if (!isFrontendExtension(test_files.items[ci].asSlice())) {
            all_frontend = false;
            break;
        }
    }
    const use_parallel_frontend = !opts.bail && jobs_count > 1 && all_frontend;

    if (!opts.json_output) {
        if (opts.filter.len > 0) {
            std.debug.print("Filter: '{s}' ({d}/{d} matched)\n", .{ opts.filter, test_files.items.len, discovered_total });
        }
        if (use_parallel_frontend) {
            std.debug.print("Discovered {d} test file(s). Running in parallel ({d} workers)...\n\n", .{ test_files.items.len, jobs_count });
        } else {
            std.debug.print("Discovered {d} test file(s). Running...\n\n", .{test_files.items.len});
        }
    }

    let results = ManagedVec<TestFileResult>.init(alloc);
    let ri: usize = 0;
    while (ri < test_files.items.len) : (ri += 1) {
        results.push(TestFileResult{
            passed: false,
            duration_ms: 0,
            executed: false,
            is_frontend: isFrontendExtension(test_files.items[ri].asSlice()),
        }) catch return TestRunnerError.OutOfMemory;
    }

    const suite_start = nowMonotonicMs();
    let passed_count: usize = 0;
    let failed_count: usize = 0;

    if (use_parallel_frontend) {
        let next_idx = std.atomic.Value(usize).init(0);
        const ctx = FrontendWorkerCtx{
            files: test_files.items,
            results: results.items,
            timeout_sec: opts.timeout_sec,
            runtime_mode: opts.runtime_mode,
            next_idx: &next_idx,
        };
        let threads: [16](std.Thread?) = [null; 16];
        let w: usize = 0;
        while (w < jobs_count) : (w += 1) {
            threads[w] = std.Thread.spawn(.{}, frontendWorkerRun, .{&ctx}) catch null;
        }
        w = 0;
        while (w < jobs_count) : (w += 1) {
            if (threads[w] != null) {
                threads[w].?.join();
            }
        }
        // Drain any remaining items in case a thread spawn failed
        frontendWorkerRun(&ctx);

        let idx: usize = 0;
        while (idx < test_files.items.len) : (idx += 1) {
            const r = results.items[idx];
            if (r.passed) {
                passed_count += 1;
                if (!opts.json_output) {
                    std.debug.print("  ▶ Running {s} ... ✓ PASSED ({d}ms)\n", .{ test_files.items[idx].asSlice(), r.duration_ms });
                }
            } else {
                failed_count += 1;
                if (!opts.json_output) {
                    std.debug.print("  ▶ Running {s} ... ✗ FAILED ({d}ms)\n", .{ test_files.items[idx].asSlice(), r.duration_ms });
                    // Re-run failed test verbosely so caller sees assertion details
                    * = runJsTestFile(alloc, test_files.items[idx].asSlice(), opts.timeout_sec, false, opts.runtime_mode);
                }
            }
        }
    } else {
        let idx: usize = 0;
        while (idx < test_files.items.len) : (idx += 1) {
            const tfile = test_files.items[idx].asSlice();
            const is_fe = isFrontendExtension(tfile);
            if (!opts.json_output) {
                if (is_fe) {
                    std.debug.print("  ▶ Running {s} ...\n", .{tfile});
                } else {
                    std.debug.print("  ▶ Running {s} ... ", .{tfile});
                }
            }
            const t0 = nowMonotonicMs();
            const ok = if (is_fe)
                runJsTestFile(alloc, tfile, opts.timeout_sec, opts.json_output, opts.runtime_mode)
            else
                runTestFileNative(alloc, tfile, ".") catch false;
            const dt_raw = nowMonotonicMs() - t0;
            const dt = if (dt_raw < 0) 0 else dt_raw;

            results.items[idx] = TestFileResult{
                passed: ok,
                duration_ms: dt,
                executed: true,
                is_frontend: is_fe,
            };

            if (ok) {
                passed_count += 1;
                if (!opts.json_output) {
                    std.debug.print("  ✓ PASSED {s} ({d}ms)\n", .{ tfile, dt });
                }
            } else {
                failed_count += 1;
                if (!opts.json_output) {
                    std.debug.print("  ✗ FAILED {s} ({d}ms)\n", .{ tfile, dt });
                }
                if (opts.bail) {
                    if (!opts.json_output) {
                        std.debug.print("  ⚡ --bail triggered: stopping remaining test(s).\n", .{});
                    }
                    break;
                }
            }
        }
    }

    const total_raw = nowMonotonicMs() - suite_start;
    const total_time_ms = if (total_raw < 0) 0 else total_raw;

    if (opts.json_output) {
        writeTestJsonReport(alloc, passed_count, failed_count, test_files.items.len, total_time_ms, &test_files, &results)?;
    } else {
        std.debug.print("\n--------------------------------------------------\n", .{});
        if (opts.filter.len > 0) {
            std.debug.print("Filter: \"{s}\" ({d}/{d} matched)\n", .{ opts.filter, test_files.items.len, discovered_total });
        }
        std.debug.print("Tests:  {d} passed, {d} failed, {d} total\n", .{ passed_count, failed_count, test_files.items.len });
        std.debug.print("Time:   {d}ms\n", .{total_time_ms});
        std.debug.print("--------------------------------------------------\n", .{});
    }

    return TestSuiteSummary{
        passed: passed_count,
        failed: failed_count,
        total: test_files.items.len,
        duration_ms: total_time_ms,
    };
}
