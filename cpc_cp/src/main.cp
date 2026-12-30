// cpc_cp/src/main.cp
// Phase 0 Pure-CP Compiler Frontend CLI (Strict-RAII, 0 manual heap leaks):
//   cpc_cp check [--brief] [--json] [--strict] [--strict-raii] [--fix] <file.cp>
//   cpc_cp fmt [--check] [--stdout] <file.cp>
//   cpc_cp dump <file.cp>
//   cpc_cp lex <file.cp>
//   cpc_cp batch-check [--strict] [--strict-raii] <file1.cp> <file2.cp> ...

import std from "std";
import { OwnedBytes, ManagedVec, RaiiColError } from "cap:col";
import { exists, writeFileSync } from "cap:fs";
import { Token, TokenKind, tokenKindName } from "./token.cp";
import { tokenize } from "./lexer.cp";
import { activeLimits, checkSourceSizeWith, checkTokenCountWith } from "./limits.cp";
import { DiagnosticBag } from "./diagnostic.cp";
import { AstPool } from "./ast_pool.cp";
import { dumpModule } from "./ast_dump.cp";
import { collectStrictDiagnostics, collectStrictRaiiDiagnostics } from "./strict.cp";
import { formatSource } from "./formatter.cp";
import { Parser } from "./parser/state.cp";
import { parseModuleWithRecovery } from "./parser/decl.cp";

pub const CPC_CP_VERSION: string = "0.1.0-phase0";

@c {
    fn open(pathname: [*c]const u8, flags: c_int): c_int;
    fn read(fd: c_int, buf: [*c]u8, count: usize): isize;
    fn write(fd: c_int, buf: [*c]const u8, count: usize): isize;
    fn close(fd: c_int): c_int;
    fn exit(status: c_int): noreturn;
}

fn writeStdout(s: []const u8) {
    if (s.len == 0) return;
    unsafe {
        * = write(1, @ptrCast(s.ptr), s.len);
    }
}

fn writeStderr(s: []const u8) {
    if (s.len == 0) return;
    unsafe {
        * = write(2, @ptrCast(s.ptr), s.len);
    }
}

fn printlnOut(s: []const u8) {
    writeStdout(s);
    writeStdout("\n");
}

fn printlnErr(s: []const u8) {
    writeStderr(s);
    writeStderr("\n");
}

fn monotonicNs(): i64 {
    let ts: std.os.linux.timespec = .{ .sec = 0, .nsec = 0 };
    unsafe {
        * = std.os.linux.clock_gettime(.MONOTONIC, &ts);
    }
    return (ts.sec as i64) * 1000000000 + (ts.nsec as i64);
}

fn readProcCmdline(alloc: std.mem.Allocator): OwnedBytes {
    let out = OwnedBytes.init(alloc);
    const fd = unsafe { open("/proc/self/cmdline", 0) };
    if (fd < 0) return out;
    defer {
        unsafe { * = close(fd); }
    }
    let tmp: [4096]u8 = [0; 4096];
    while (true) {
        const n = unsafe { read(fd, &tmp[0], tmp.len) };
        if (n <= 0) break;
        out.appendSlice(tmp[0..@intCast(n)]) catch break;
    }
    return out;
}

struct ArgsCursor {
    raw: OwnedBytes,
    pos: usize,

    ~init() {
        _.raw.~init();
    }

    fn next(*_): ([]const u8)? {
        const buf = _.raw.asSlice();
        if (_.pos >= buf.len) return null;
        let end = _.pos;
        while (end < buf.len && buf[end] != 0) : (end += 1) {}
        const tok = buf[_.pos..end];
        _.pos = if (end < buf.len) end + 1 else buf.len;
        if (tok.len == 0 && _.pos >= buf.len) return null;
        return tok;
    }
}

fn readFileToOwned(alloc: std.mem.Allocator, path: []const u8): OwnedBytes? {
    let cpath = OwnedBytes.init(alloc);
    cpath.appendSlice(path) catch return null;
    cpath.appendByte(0) catch return null;

    const fd = unsafe { open(@ptrCast(cpath.asSlice().ptr), 0) };
    if (fd < 0) return null;
    defer {
        unsafe { * = close(fd); }
    }

    let out = OwnedBytes.init(alloc);
    let tmp: [16384]u8 = [0; 16384];
    while (true) {
        const n = unsafe { read(fd, &tmp[0], tmp.len) };
        if (n < 0) return null;
        if (n == 0) break;
        out.appendSlice(tmp[0..@intCast(n)]) catch return null;
    }
    return out;
}

struct CheckFlags {
    brief: bool = false,
    json: bool = false,
    strict: bool = false,
    strict_raii: bool = false,
    fix: bool = false,
}

fn printUsage() {
    printlnOut("cpc_cp v" + CPC_CP_VERSION + " — Self-Hosted Pure-CP Compiler Frontend");
    printlnOut("Usage:");
    printlnOut("  cpc_cp check [--brief] [--json] [--strict] [--strict-raii] [--fix] <file.cp>");
    printlnOut("  cpc_cp fmt [--check] [--stdout] <file.cp>");
    printlnOut("  cpc_cp dump <file.cp>");
    printlnOut("  cpc_cp lex <file.cp>");
    printlnOut("  cpc_cp batch-check [--strict] [--strict-raii] <file1.cp> [file2.cp ...]");
    printlnOut("  cpc_cp version | help");
}

fn runFrontendChecks(
    alloc: std.mem.Allocator,
    source: []const u8,
    strict_mode: bool,
    strict_raii_mode: bool,
    diags: *DiagnosticBag,
): RaiiColError!void {
    const limits = activeLimits();
    const size_ok = checkSourceSizeWith(limits, diags, source.len)?;
    if (!size_ok) return;

    const lex_out = tokenize(alloc, source)?;
    const lex_pool = lex_out.string_pool.asSlice();

    const tok_ok = checkTokenCountWith(limits, diags, lex_out.tokens.len)?;
    if (!tok_ok) return;

    let pool = AstPool.init(alloc);
    let parser = Parser.init(
        alloc,
        source,
        lex_out.tokens.asSlice(),
        lex_pool,
        &pool,
        diags,
        limits,
    );
    * = parseModuleWithRecovery(&parser)?;

    if (strict_mode) {
        * = collectStrictDiagnostics(alloc, source, diags)?;
    }
    if (strict_raii_mode) {
        * = collectStrictRaiiDiagnostics(alloc, source, diags)?;
    }
    diags.markCascades(source);
}

fn cmdCheck(alloc: std.mem.Allocator, args: *ArgsCursor): c_int {
    let flags = CheckFlags{};
    let target: []const u8 = "";
    while (arg := args.next()) {
        if (std.mem.eql(u8, arg, "--brief")) {
            flags.brief = true;
        } else if (std.mem.eql(u8, arg, "--json")) {
            flags.json = true;
        } else if (std.mem.eql(u8, arg, "--strict")) {
            flags.strict = true;
        } else if (std.mem.eql(u8, arg, "--strict-raii")) {
            flags.strict_raii = true;
        } else if (std.mem.eql(u8, arg, "--fix")) {
            flags.fix = true;
        } else if (!std.mem.startsWith(u8, arg, "-")) {
            target = arg;
        }
    }
    if (target.len == 0) {
        printlnErr("error: missing <file.cp> for 'check'");
        return 2;
    }

    const src_opt = readFileToOwned(alloc, target);
    if (src_opt == null) {
        let msg = OwnedBytes.init(alloc);
        msg.appendFmt("error: failed to read file '{s}'", .{target}) catch {};
        printlnErr(msg.asSlice());
        return 2;
    }
    const src_buf = src_opt.?;

    let diags = DiagnosticBag.init(alloc);
    runFrontendChecks(alloc, src_buf.asSlice(), flags.strict, flags.strict_raii, &diags) catch {
        printlnErr("error: out of memory during check");
        return 2;
    };

    if (flags.fix && diags.hasErrors()) {
        let fixed = OwnedBytes.init(alloc);
        const applied = diags.applyFixes(src_buf.asSlice(), &fixed) catch 0;
        if (applied > 0) {
            writeFileSync(target, fixed.asSlice());
            let note = OwnedBytes.init(alloc);
            note.appendFmt("fixed {d} issue(s) in {s}\n", .{ applied, target }) catch {};
            writeStdout(note.asSlice());
            diags.clear();
            runFrontendChecks(alloc, fixed.asSlice(), flags.strict, flags.strict_raii, &diags) catch {};
        }
    }

    let out = OwnedBytes.init(alloc);
    if (flags.brief && flags.json) {
        diags.renderBriefJson(src_buf.asSlice(), null, &out) catch {};
        out.appendByte('\n') catch {};
    } else if (flags.brief) {
        diags.renderBriefText(src_buf.asSlice(), target, null, &out) catch {};
    } else if (flags.json) {
        diags.renderJson(src_buf.asSlice(), target, &out) catch {};
        out.appendByte('\n') catch {};
    } else if (diags.count() == 0) {
        out.appendFmt("ok: {s} (0 errors)\n", .{target}) catch {};
    } else {
        diags.renderAll(src_buf.asSlice(), target, &out) catch {};
    }

    if (diags.hasErrors()) {
        writeStderr(out.asSlice());
        return 1;
    }
    writeStdout(out.asSlice());
    return 0;
}

fn cmdFmt(alloc: std.mem.Allocator, args: *ArgsCursor): c_int {
    let check_only = false;
    let to_stdout = false;
    let target: []const u8 = "";
    while (arg := args.next()) {
        if (std.mem.eql(u8, arg, "--check")) {
            check_only = true;
        } else if (std.mem.eql(u8, arg, "--stdout")) {
            to_stdout = true;
        } else if (!std.mem.startsWith(u8, arg, "-")) {
            target = arg;
        }
    }
    if (target.len == 0) {
        printlnErr("error: missing <file.cp> for 'fmt'");
        return 2;
    }

    const src_opt = readFileToOwned(alloc, target);
    if (src_opt == null) {
        let msg = OwnedBytes.init(alloc);
        msg.appendFmt("error: failed to read file '{s}'", .{target}) catch {};
        printlnErr(msg.asSlice());
        return 2;
    }
    const src_buf = src_opt.?;

    const formatted = formatSource(alloc, src_buf.asSlice()) catch {
        printlnErr("error: out of memory during fmt");
        return 2;
    };

    if (to_stdout) {
        writeStdout(formatted.asSlice());
        return 0;
    }
    const unchanged = std.mem.eql(u8, src_buf.asSlice(), formatted.asSlice());
    if (check_only) {
        if (unchanged) {
            let msg = OwnedBytes.init(alloc);
            msg.appendFmt("ok: {s} (formatted)\n", .{target}) catch {};
            writeStdout(msg.asSlice());
            return 0;
        }
        let msg = OwnedBytes.init(alloc);
        msg.appendFmt("diff: {s} needs formatting\n", .{target}) catch {};
        writeStderr(msg.asSlice());
        return 1;
    }
    if (!unchanged) {
        writeFileSync(target, formatted.asSlice());
    }
    let msg = OwnedBytes.init(alloc);
    msg.appendFmt("formatted: {s}\n", .{target}) catch {};
    writeStdout(msg.asSlice());
    return 0;
}

fn cmdDump(alloc: std.mem.Allocator, args: *ArgsCursor): c_int {
    let target: []const u8 = "";
    while (arg := args.next()) {
        if (!std.mem.startsWith(u8, arg, "-")) {
            target = arg;
            break;
        }
    }
    if (target.len == 0) {
        printlnErr("error: missing <file.cp> for 'dump'");
        return 2;
    }

    const src_opt = readFileToOwned(alloc, target);
    if (src_opt == null) {
        printlnErr("error: failed to read file");
        return 2;
    }
    const src_buf = src_opt.?;

    const limits = activeLimits();
    const lex_out = tokenize(alloc, src_buf.asSlice()) catch {
        printlnErr("error: tokenize failed");
        return 2;
    };

    let pool = AstPool.init(alloc);
    let diags = DiagnosticBag.init(alloc);
    let parser = Parser.init(
        alloc,
        src_buf.asSlice(),
        lex_out.tokens.asSlice(),
        lex_out.string_pool.asSlice(),
        &pool,
        &diags,
        limits,
    );
    const mod = parseModuleWithRecovery(&parser) catch {
        printlnErr("error: parse failed (OOM)");
        return 2;
    };

    const dumped = dumpModule(alloc, &pool, src_buf.asSlice(), mod) catch {
        printlnErr("error: dumpModule failed");
        return 2;
    };
    writeStdout(dumped.asSlice());

    if (diags.hasErrors()) {
        let err_out = OwnedBytes.init(alloc);
        diags.markCascades(src_buf.asSlice());
        diags.renderBriefText(src_buf.asSlice(), target, null, &err_out) catch {};
        writeStderr(err_out.asSlice());
        return 1;
    }
    return 0;
}

fn cmdLex(alloc: std.mem.Allocator, args: *ArgsCursor): c_int {
    let target: []const u8 = "";
    let verbose = false;
    while (arg := args.next()) {
        if (std.mem.eql(u8, arg, "-v") || std.mem.eql(u8, arg, "--verbose")) {
            verbose = true;
        } else if (!std.mem.startsWith(u8, arg, "-")) {
            target = arg;
        }
    }
    if (target.len == 0) {
        printlnErr("error: missing <file.cp> for 'lex'");
        return 2;
    }

    const src_opt = readFileToOwned(alloc, target);
    if (src_opt == null) {
        printlnErr("error: failed to read file");
        return 2;
    }
    const src_buf = src_opt.?;

    const t0 = monotonicNs();
    const lex_out = tokenize(alloc, src_buf.asSlice()) catch {
        printlnErr("error: tokenize failed");
        return 2;
    };
    const t1 = monotonicNs();
    const elapsed_us = @divTrunc(t1 - t0, 1000);

    let err_count: usize = 0;
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < lex_out.tokens.len) : (i += 1) {
        const tok = lex_out.tokens.items[i];
        if (tok.kind == TokenKind.Error) err_count += 1;
        if (verbose) {
            out.appendFmt("{d}: {s} [{d}..{d}]\n", .{
                i,
                tokenKindName(tok.kind),
                tok.span.start,
                tok.span.end,
            }) catch break;
        }
    }
    out.appendFmt("lex: {s} tokens={d} errors={d} bytes={d} elapsed_us={d}\n", .{
        target,
        lex_out.tokens.len,
        err_count,
        src_buf.len,
        elapsed_us,
    }) catch {};
    writeStdout(out.asSlice());
    return if (err_count > 0) 1 else 0;
}

fn checkOneBatchFile(
    alloc: std.mem.Allocator,
    path: []const u8,
    strict_mode: bool,
    strict_raii_mode: bool,
    show_diag: bool,
    out: *OwnedBytes,
): bool {
    const src_opt = readFileToOwned(alloc, path);
    if (src_opt == null) {
        out.appendFmt("FAIL -1 {s} (unreadable)\n", .{path}) catch {};
        return false;
    }
    const src_buf = src_opt.?;

    let diags = DiagnosticBag.init(alloc);
    runFrontendChecks(alloc, src_buf.asSlice(), strict_mode, strict_raii_mode, &diags) catch {
        out.appendFmt("FAIL -2 {s} (oom)\n", .{path}) catch {};
        return false;
    };

    const err_cnt = diags.count();
    if (!diags.hasErrors()) {
        out.appendFmt("PASS 0 {s}\n", .{path}) catch {};
        return true;
    }
    out.appendFmt("FAIL {d} {s}\n", .{ err_cnt, path }) catch {};
    if (show_diag) {
        diags.renderBriefText(src_buf.asSlice(), path, 3, out) catch {};
    }
    return false;
}

fn cmdBatchCheck(alloc: std.mem.Allocator, args: *ArgsCursor): c_int {
    let strict_mode = false;
    let strict_raii_mode = false;
    let show_diag = false;
    let files = ManagedVec<[]const u8>.init(alloc);
    let list_storage = ManagedVec<OwnedBytes>.init(alloc);
    defer {
        let li: usize = 0;
        while (li < list_storage.len) : (li += 1) {
            list_storage.items[li].~init();
        }
    }

    while (arg := args.next()) {
        if (std.mem.eql(u8, arg, "--strict")) {
            strict_mode = true;
        } else if (std.mem.eql(u8, arg, "--strict-raii")) {
            strict_raii_mode = true;
        } else if (std.mem.eql(u8, arg, "--diag")) {
            show_diag = true;
        } else if (arg.len > 1 && arg[0] == '@') {
            const list_opt = readFileToOwned(alloc, arg[1..]);
            if (list_opt != null) {
                list_storage.push(move list_opt.?) catch {};
                const raw_slice = list_storage.items[list_storage.len - 1].asSlice();
                let pos: usize = 0;
                while (pos < raw_slice.len) {
                    let end = pos;
                    while (end < raw_slice.len && raw_slice[end] != '\n' && raw_slice[end] != '\r') : (end += 1) {}
                    if (end > pos) {
                        files.push(raw_slice[pos..end]) catch break;
                    }
                    pos = end + 1;
                }
            }
        } else if (!std.mem.startsWith(u8, arg, "-")) {
            files.push(arg) catch break;
        }
    }

    if (files.len == 0) {
        printlnErr("error: no files provided to 'batch-check'");
        return 2;
    }

    const t0 = monotonicNs();
    let passed: usize = 0;
    let failed: usize = 0;
    let out = OwnedBytes.init(alloc);

    let i: usize = 0;
    while (i < files.len) : (i += 1) {
        const ok = checkOneBatchFile(
            alloc,
            files.items[i],
            strict_mode,
            strict_raii_mode,
            show_diag,
            &out,
        );
        if (ok) {
            passed += 1;
        } else {
            failed += 1;
        }
    }
    const t1 = monotonicNs();
    const elapsed_ns: u64 = if (t1 > t0) ((t1 - t0) as u64) else 0;
    const elapsed_ms_whole: u64 = elapsed_ns / 1000000;
    const elapsed_ms_frac: u64 = (elapsed_ns % 1000000) / 1000;

    out.appendFmt("SUMMARY total={d} pass={d} fail={d} elapsed_ms={d}.{d:0>3}\n", .{
        files.len,
        passed,
        failed,
        elapsed_ms_whole,
        elapsed_ms_frac,
    }) catch {};
    writeStdout(out.asSlice());
    return if (failed > 0) 1 else 0;
}

pub fn main() {
    const alloc = std.heap.c_allocator;
    let exit_code: c_int = 0;

    {
        const cmdline_raw = readProcCmdline(alloc);
        let args = ArgsCursor{ raw: move cmdline_raw, pos: 0 };
        * = args.next();
        const cmd_opt = args.next();
        if (cmd_opt == null) {
            printUsage();
        } else {
            const cmd = cmd_opt.?;
            if (std.mem.eql(u8, cmd, "version") || std.mem.eql(u8, cmd, "--version") || std.mem.eql(u8, cmd, "-V")) {
                printlnOut("cpc_cp " + CPC_CP_VERSION);
            } else if (std.mem.eql(u8, cmd, "help") || std.mem.eql(u8, cmd, "--help") || std.mem.eql(u8, cmd, "-h")) {
                printUsage();
            } else if (std.mem.eql(u8, cmd, "check")) {
                exit_code = cmdCheck(alloc, &args);
            } else if (std.mem.eql(u8, cmd, "fmt")) {
                exit_code = cmdFmt(alloc, &args);
            } else if (std.mem.eql(u8, cmd, "dump")) {
                exit_code = cmdDump(alloc, &args);
            } else if (std.mem.eql(u8, cmd, "lex")) {
                exit_code = cmdLex(alloc, &args);
            } else if (std.mem.eql(u8, cmd, "batch-check")) {
                exit_code = cmdBatchCheck(alloc, &args);
            } else if (exists(cmd)) {
                // Shorthand: `cpc_cp <file.cp>` runs check
                let fake = OwnedBytes.init(alloc);
                fake.appendSlice(cmd) catch {};
                fake.appendByte(0) catch {};
                let single_args = ArgsCursor{ raw: move fake, pos: 0 };
                exit_code = cmdCheck(alloc, &single_args);
            } else {
                let msg = OwnedBytes.init(alloc);
                msg.appendFmt("error: unknown subcommand '{s}' (run 'cpc_cp help')", .{cmd}) catch {};
                printlnErr(msg.asSlice());
                exit_code = 2;
            }
        }
    }

    if (exit_code != 0) {
        unsafe { exit(exit_code); }
    }
}
