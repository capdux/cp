// cpc_cp/src/brief.cp
// 1:1 lossless port of cpc/src/brief.rs:
// Token-saving multi-file verifier (`cpc brief [-n N] [--zig ...] [--require-backup] [--strict-raii]`):
// invokes parser + `strict.cp` purity gates + optional Zig `ast-check` subprocess,
// rendering exact `== <file>: PASS/FAIL` and `   gates: {...}` summary format.
// 100% Safe CP + Strict-RAII (0 manual allocators outside unsafe, 0 `std.fs.cwd()`).

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { exists, isDirectory, writeFileSync, remove } from "cap:fs";
import { LineIndex } from "./span.cp";
import { StrSlice, DiagnosticBag } from "./diagnostic.cp";
import { tokenize } from "./lexer.cp";
import { activeLimits } from "./limits.cp";
import { AstPool } from "./ast_pool.cp";
import { collectStrictRaiiDiagnostics, scanPurityGates } from "./strict.cp";
import { Parser } from "./parser/state.cp";
import { parseModuleWithRecovery } from "./parser/decl.cp";
import { readFileOwned, isFilePath, pathExists, joinPaths } from "./resolver.cp";

// ============================================================================
// Public Options & Result Structures
// ============================================================================

pub struct BriefOptions {
    pub max: usize = 8,
    pub zig: ([]const u8)? = null,
    pub require_backup: bool = false,
    pub keep_zig: bool = false,
    pub strict_raii: bool = false,
}

pub struct GateResult {
    pub backup: bool = false,
    pub zig_block: usize = 0,
    pub var_decl: usize = 0,
    pub tuple_at_n: usize = 0,
    pub anyopaque: usize = 0,
    pub raw_alloc: usize = 0,
    pub zig_unmanaged: usize = 0,
    pub has_ratio: bool = false,
    /// Rounded ratio * 1000 (e.g. 1.025 -> 1025) for exact formatting without float drift.
    pub ratio_milli: u64 = 0,
    pub ratio_ok: bool = true,
}

pub struct BriefReport {
    pub passed: bool = true,
    pub files_checked: usize = 0,
    pub files_failed: usize = 0,
    pub output: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): BriefReport {
        return BriefReport{
            passed: true,
            files_checked: 0,
            files_failed: 0,
            output: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.output.~init();
    }
}

struct BriefErrItem {
    code: StrSlice = StrSlice{},
    msg: StrSlice = StrSlice{},
    line: usize = 0,
    suggestion: StrSlice = StrSlice{},
}

struct CodeCount {
    code: StrSlice = StrSlice{},
    count: usize = 0,
}

// ============================================================================
// String & File Utilities
// ============================================================================

fn internStr(pool: *OwnedBytes, s: []const u8): RaiiColError!StrSlice {
    if (s.len == 0) return StrSlice{ start: 0, len: 0 };
    const start = pool.len as u32;
    pool.appendSlice(s)?;
    return StrSlice{ start: start, len: s.len as u32 };
}

fn isIdentByte(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '_';
}

fn isAsciiSpace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\r' || b == '\n';
}

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isAsciiSpace(s[start])) : (start += 1) {}
    let end = s.len;
    while (end > start && isAsciiSpace(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

fn countLines(s: []const u8): usize {
    if (s.len == 0) return 0;
    let count: usize = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] == '\n') count += 1;
    }
    if (s[s.len - 1] != '\n') count += 1;
    return count;
}

pub fn truncateChars(s: []const u8, max_chars: usize): []const u8 {
    let chars: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        if (chars >= max_chars) return s[0..i];
        const seq_len = std.unicode.utf8ByteSequenceLength(s[i]) catch 1;
        const next_i = if (i + seq_len <= s.len) (i + seq_len) else s.len;
        chars += 1;
        i = next_i;
    }
    return s;
}

fn isExecutableFile(path: []const u8): bool {
    if (!isFilePath(path)) return false;
    const io = std.Io.Threaded.global_single_threaded.io();
    const st = std.Io.Dir.statFile(.cwd(), io, path, .{}) catch return false;
    if (st.kind != .file) return false;
    return (@intFromEnum(st.permissions) & 0o111) != 0;
}

/// Resolve the Zig binary path using strict priority:
/// `--zig` > `$ZIG_BIN` > `vendor/zig/zig` > `../vendor/zig/zig` > `/data/dev/cp/vendor/zig/zig` > `zig`
pub fn resolveZigBin(alloc: std.mem.Allocator, explicit: ([]const u8)?): RaiiColError!OwnedBytes {
    if (p := explicit) {
        if (p.len > 0) {
            return OwnedBytes.fromSlice(alloc, p);
        }
    }
    if (env_ptr := std.c.getenv("ZIG_BIN")) {
        const trimmed = trimAscii(std.mem.span(env_ptr));
        if (trimmed.len > 0) {
            return OwnedBytes.fromSlice(alloc, trimmed);
        }
    }
    const candidates: [3]([]const u8) = [
        "vendor/zig/zig",
        "../vendor/zig/zig",
        "/data/dev/cp/vendor/zig/zig",
    ];
    let i: usize = 0;
    while (i < candidates.len) : (i += 1) {
        if (isExecutableFile(candidates[i])) {
            return OwnedBytes.fromSlice(alloc, candidates[i]);
        }
    }
    // Search $PATH for an executable `zig` binary (so std.process.run works with single-threaded Io)
    if (path_ptr := std.c.getenv("PATH")) {
        const path_env = std.mem.span(path_ptr);
        let start: usize = 0;
        let idx: usize = 0;
        while (idx <= path_env.len) : (idx += 1) {
            if (idx == path_env.len || path_env[idx] == ':') {
                const dir = path_env[start..idx];
                if (dir.len > 0) {
                    const cand = joinPaths(alloc, dir, "zig")?;
                    if (isExecutableFile(cand.asSlice())) {
                        return cand;
                    }
                }
                start = idx + 1;
            }
        }
    }
    return OwnedBytes.fromSlice(alloc, "zig");
}

// ============================================================================
// Comment/String/Unsafe Stripping & Static Purity Gates
// ============================================================================

pub fn stripStringsAndCommentsForGate(alloc: std.mem.Allocator, txt: []const u8): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    out.reserve(txt.len)?;
    let i: usize = 0;
    let in_double = false;
    let in_single = false;
    let in_backtick = false;
    let in_block_comment = false;

    while (i < txt.len) {
        const b = txt[i];
        if (in_block_comment) {
            if (b == '*' && i + 1 < txt.len && txt[i + 1] == '/') {
                in_block_comment = false;
                i += 2;
                continue;
            }
            if (b == '\n') out.appendByte('\n')?;
            i += 1;
            continue;
        }
        if (in_double) {
            if (b == '\\' && i + 1 < txt.len) { i += 2; continue; }
            if (b == '"') in_double = false;
            if (b == '\n') out.appendByte('\n')?;
            i += 1;
            continue;
        }
        if (in_single) {
            if (b == '\\' && i + 1 < txt.len) { i += 2; continue; }
            if (b == '\'') in_single = false;
            if (b == '\n') out.appendByte('\n')?;
            i += 1;
            continue;
        }
        if (in_backtick) {
            if (b == '\\' && i + 1 < txt.len) { i += 2; continue; }
            if (b == '`') in_backtick = false;
            if (b == '\n') out.appendByte('\n')?;
            i += 1;
            continue;
        }
        if (b == '/' && i + 1 < txt.len && txt[i + 1] == '/') {
            while (i < txt.len && txt[i] != '\n') : (i += 1) {}
            continue;
        }
        if (b == '\\' && i + 1 < txt.len && txt[i + 1] == '\\') {
            out.appendByte(' ')?;
            while (i < txt.len && txt[i] != '\n') : (i += 1) {}
            continue;
        }
        if (b == '/' && i + 1 < txt.len && txt[i + 1] == '*') {
            in_block_comment = true;
            i += 2;
            continue;
        }
        if (b == '"') { in_double = true; out.appendByte(' ')?; i += 1; continue; }
        if (b == '\'') { in_single = true; out.appendByte(' ')?; i += 1; continue; }
        if (b == '`') { in_backtick = true; out.appendByte(' ')?; i += 1; continue; }
        out.appendByte(b)?;
        i += 1;
    }
    return out;
}

pub fn stripUnsafeBlocksForGate(alloc: std.mem.Allocator, cleaned: []const u8): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    out.reserve(cleaned.len)?;
    const len = cleaned.len;
    let i: usize = 0;

    while (i < len) {
        if (std.mem.startsWith(u8, cleaned[i..], "unsafe")
            && (i == 0 || !isIdentByte(cleaned[i - 1]))
            && (i + 6 >= len || !isIdentByte(cleaned[i + 6])))
        {
            let j = i + 6;
            while (j < len && isAsciiSpace(cleaned[j])) : (j += 1) {}
            if (j < len && cleaned[j] == '{') {
                let depth: usize = 1;
                j += 1;
                while (j < len && depth > 0) : (j += 1) {
                    if (cleaned[j] == '{') { depth += 1; }
                    else if (cleaned[j] == '}') { depth -= 1; }
                    else if (cleaned[j] == '\n') { out.appendByte('\n')?; }
                }
                out.appendByte(' ')?;
                i = j;
                continue;
            }
            if (std.mem.startsWith(u8, cleaned[j..], "fn")
                && (j + 2 >= len || !isIdentByte(cleaned[j + 2])))
            {
                let k = j + 2;
                let paren_depth: usize = 0;
                let found_brace = false;
                while (k < len) : (k += 1) {
                    const ch = cleaned[k];
                    if (ch == '(') { paren_depth += 1; }
                    else if (ch == ')') { if (paren_depth > 0) paren_depth -= 1; }
                    else if (ch == '{' && paren_depth == 0) { found_brace = true; break; }
                    else if (ch == ';' && paren_depth == 0) { break; }
                    else if (ch == '\n') { out.appendByte('\n')?; }
                }
                if (found_brace) {
                    let depth: usize = 1;
                    k += 1;
                    while (k < len && depth > 0) : (k += 1) {
                        if (cleaned[k] == '{') { depth += 1; }
                        else if (cleaned[k] == '}') { depth -= 1; }
                        else if (cleaned[k] == '\n') { out.appendByte('\n')?; }
                    }
                    out.appendByte(' ')?;
                    i = k;
                    continue;
                }
            }
        }
        out.appendByte(cleaned[i])?;
        i += 1;
    }
    return out;
}

pub fn scanGates(alloc: std.mem.Allocator, txt: []const u8, bak_path: []const u8): RaiiColError!GateResult {
    const backup = bak_path.len > 0 && pathExists(bak_path);
    let has_ratio = false;
    let ratio_milli: u64 = 0;
    let ratio_ok = true;

    if (backup) {
        has_ratio = true;
        const a = countLines(txt);
        let b: usize = 0;
        const bak_opt = readFileOwned(alloc, bak_path);
        if (bak_buf := bak_opt) {
            b = countLines(bak_buf.asSlice());
        }
        if (b > 0) {
            const r: f64 = (a as f64) / (b as f64);
            const scaled: f64 = r * 1000.0 + 0.5;
            ratio_milli = scaled as u64;
            ratio_ok = r <= 1.2;
        } else {
            ratio_milli = 0;
            ratio_ok = true;
        }
    }

    const pg = scanPurityGates(alloc, txt)?;
    return GateResult{
        backup: backup,
        zig_block: pg.zig_block as usize,
        var_decl: pg.var_decl as usize,
        tuple_at_n: pg.tuple_at_n as usize,
        anyopaque: pg.anyopaque as usize,
        raw_alloc: pg.raw_alloc as usize,
        zig_unmanaged: pg.zig_unmanaged as usize,
        has_ratio: has_ratio,
        ratio_milli: ratio_milli,
        ratio_ok: ratio_ok,
    };
}

fn appendRatioFormatted(out: *OwnedBytes, ratio_milli: u64): RaiiColError!void {
    const whole = ratio_milli / 1000;
    let frac = ratio_milli % 1000;
    if (frac == 0) {
        out.appendFmt("{d}.0", .{whole})?;
        return;
    }
    let digits: [3]u8 = [
        ('0' + ((frac / 100) % 10) as u8),
        ('0' + ((frac / 10) % 10) as u8),
        ('0' + (frac % 10) as u8),
    ];
    let len: usize = 3;
    while (len > 1 && digits[len - 1] == '0') : (len -= 1) {}
    out.appendFmt("{d}.{s}", .{ whole, digits[0..len] })?;
}

pub fn formatGates(
    g: GateResult,
    require_backup: bool,
    strict_raii: bool,
    out: *OwnedBytes,
    out_violation_count: *usize,
): RaiiColError!void {
    let bad: [8]([]const u8) = ["", "", "", "", "", "", "", ""];
    let bad_len: usize = 0;

    if (require_backup && !g.backup) { bad[bad_len] = "backup"; bad_len += 1; }
    if (g.zig_block > 0) { bad[bad_len] = "zig{}"; bad_len += 1; }
    if (g.var_decl > 0) { bad[bad_len] = "var"; bad_len += 1; }
    if (g.tuple_at_n > 0) { bad[bad_len] = "tuple.@N"; bad_len += 1; }
    if (g.anyopaque > 0) { bad[bad_len] = "anyopaque"; bad_len += 1; }
    if (strict_raii && g.raw_alloc > 0) { bad[bad_len] = "raw_alloc"; bad_len += 1; }
    if (strict_raii && g.zig_unmanaged > 0) { bad[bad_len] = "zig_unmanaged"; bad_len += 1; }
    if (g.has_ratio && !g.ratio_ok) { bad[bad_len] = "ratio_ok"; bad_len += 1; }

    out_violation_count.* = bad_len;

    const bak_s: []const u8 = if (g.backup) "True" else "False";
    out.appendFmt(
        "   gates: {{'backup': {s}, 'zig{{}}': {d}, 'var': {d}, 'tuple.@N': {d}, 'anyopaque': {d}, 'raw_alloc': {d}, 'zig_unmanaged': {d}",
        .{ bak_s, g.zig_block, g.var_decl, g.tuple_at_n, g.anyopaque, g.raw_alloc, g.zig_unmanaged },
    )?;
    if (g.has_ratio) {
        out.appendSlice(", 'ratio': ")?;
        appendRatioFormatted(out, g.ratio_milli)?;
        out.appendSlice(", 'ratio_ok': ")?;
        out.appendSlice(if (g.ratio_ok) "True" else "False")?;
    }
    out.appendByte('}')?;

    if (bad_len == 0) {
        out.appendSlice("  OK")?;
    } else {
        out.appendSlice("  VIOLATIONS=[")?;
        let i: usize = 0;
        while (i < bad_len) : (i += 1) {
            if (i > 0) out.appendSlice(", ")?;
            out.appendByte('\'')?;
            out.appendSlice(bad[i])?;
            out.appendByte('\'')?;
        }
        out.appendByte(']')?;
    }
}

// ============================================================================
// Zig `ast-check` Subprocess & Error Parser
// ============================================================================

pub fn isZigAstErrorLine(line: []const u8): bool {
    const zig_idx = std.mem.indexOf(u8, line, ".zig:") ?? return false;
    const rest = line[zig_idx + 5 ..];
    const c1 = std.mem.indexOfScalar(u8, rest, ':') ?? return false;
    const line_num = rest[0..c1];
    if (line_num.len == 0) return false;
    let i: usize = 0;
    while (i < line_num.len) : (i += 1) {
        if (line_num[i] < '0' || line_num[i] > '9') return false;
    }
    const rest2 = rest[c1 + 1 ..];
    const c2 = std.mem.indexOfScalar(u8, rest2, ':') ?? return false;
    const col_num = rest2[0..c2];
    if (col_num.len == 0) return false;
    let j: usize = 0;
    while (j < col_num.len) : (j += 1) {
        if (col_num[j] < '0' || col_num[j] > '9') return false;
    }
    const tail = rest2[c2 + 1 ..];
    return std.mem.startsWith(u8, tail, " error");
}

fn appendReplacedPath(out: *OwnedBytes, src: []const u8, from_s: []const u8, to_s: []const u8): RaiiColError!void {
    if (from_s.len == 0) {
        out.appendSlice(src)?;
        return;
    }
    let pos: usize = 0;
    while (pos < src.len) {
        if (rel := std.mem.indexOf(u8, src[pos..], from_s)) {
            out.appendSlice(src[pos .. pos + rel])?;
            out.appendSlice(to_s)?;
            pos += rel + from_s.len;
        } else {
            out.appendSlice(src[pos..])?;
            break;
        }
    }
}

/// Runs `<zig_bin> ast-check <zig_path>`. Returns `true` if exit code == 0.
pub fn runZigAstCheck(
    alloc: std.mem.Allocator,
    zig_bin: []const u8,
    zig_path: []const u8,
    display_zig_path: []const u8,
    max_errs: usize,
    out_lines: *OwnedBytes,
    out_total: *usize,
): RaiiColError!bool {
    out_lines.clear();
    out_total.* = 0;

    let threaded = std.Io.Threaded.init(alloc, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const argv: [3]([]const u8) = [zig_bin, "ast-check", zig_path];
    const res = std.process.run(alloc, io, .{ .argv = &argv }) catch {
        out_lines.appendFmt("    [ast-check] failed to execute '{s}' ast-check\n", .{zig_bin})?;
        out_total.* = 1;
        return false;
    };
    defer {
        unsafe {
            alloc.free(res.stdout);
            alloc.free(res.stderr);
        }
    }

    const ok = switch (res.term) {
        .exited => |code| code == 0,
        else => false,
    };
    if (ok) return true;

    let combined = OwnedBytes.init(alloc);
    appendReplacedPath(&combined, res.stderr, zig_path, display_zig_path)?;
    combined.appendByte('\n')?;
    appendReplacedPath(&combined, res.stdout, zig_path, display_zig_path)?;
    const text = combined.asSlice();

    let matched_count: usize = 0;
    let shown: usize = 0;
    let line_start: usize = 0;
    let i: usize = 0;
    while (i <= text.len) : (i += 1) {
        if (i == text.len || text[i] == '\n') {
            let line_end = i;
            if (line_end > line_start && text[line_end - 1] == '\r') line_end -= 1;
            const line = text[line_start..line_end];
            if (isZigAstErrorLine(line)) {
                matched_count += 1;
                if (shown < max_errs) {
                    out_lines.appendSlice("    [ast-check] ")?;
                    out_lines.appendSlice(truncateChars(line, 180))?;
                    out_lines.appendByte('\n')?;
                    shown += 1;
                }
            }
            line_start = i + 1;
        }
    }

    if (matched_count > 0) {
        out_total.* = matched_count;
        return false;
    }

    // Fallback: emit non-empty trimmed lines
    let fallback_count: usize = 0;
    shown = 0;
    line_start = 0;
    i = 0;
    while (i <= text.len) : (i += 1) {
        if (i == text.len || text[i] == '\n') {
            let line_end = i;
            if (line_end > line_start && text[line_end - 1] == '\r') line_end -= 1;
            const line = trimAscii(text[line_start..line_end]);
            if (line.len > 0) {
                fallback_count += 1;
                if (shown < max_errs) {
                    out_lines.appendSlice("    [ast-check] ")?;
                    out_lines.appendSlice(truncateChars(line, 180))?;
                    out_lines.appendByte('\n')?;
                    shown += 1;
                }
            }
            line_start = i + 1;
        }
    }
    out_total.* = fallback_count;
    return false;
}

// ============================================================================
// Single-File & Multi-File Brief Runner
// ============================================================================

/// Verify a single `.cp` file, optionally running `zig ast-check` against `provided_zig_code`
/// (or existing `<stem>.zig` when `provided_zig_code` is null).
pub fn verifySingleBrief(
    alloc: std.mem.Allocator,
    opts: BriefOptions,
    zig_bin: []const u8,
    cp_arg: []const u8,
    file_idx: usize,
    provided_zig_code: ([]const u8)?,
    out: *OwnedBytes,
): RaiiColError!bool {
    const stem = if (std.mem.endsWith(u8, cp_arg, ".cp")) cp_arg[0 .. cp_arg.len - 3] else cp_arg;
    let cp_path = OwnedBytes.init(alloc);
    cp_path.appendSlice(stem)?;
    cp_path.appendSlice(".cp")?;

    let zig_path = OwnedBytes.init(alloc);
    zig_path.appendSlice(stem)?;
    zig_path.appendSlice(".zig")?;

    let bak_path = OwnedBytes.init(alloc);
    bak_path.appendSlice(stem)?;
    bak_path.appendSlice("_.zig")?;

    if (!pathExists(cp_path.asSlice())) {
        out.appendFmt("== {s}: FAIL(not found)\n", .{cp_path.asSlice()})?;
        return false;
    }

    const code_opt = readFileOwned(alloc, cp_path.asSlice());
    if (code_opt == null) {
        out.appendFmt("== {s}: FAIL(read error)\n", .{cp_path.asSlice()})?;
        return false;
    }
    const code_buf = code_opt.?;
    const code = code_buf.asSlice();
    let line_idx = LineIndex.build(alloc, code)?;
    defer line_idx.line_starts.~init();

    // Step 1: Parse + Strict-RAII diagnostics + cascade folding
    const lex_out = tokenize(alloc, code)?;
    let ast_pool = AstPool.init(alloc);
    let diags = DiagnosticBag.init(alloc);
    let parser = Parser.init(
        alloc,
        code,
        lex_out.tokens.asSlice(),
        lex_out.string_pool.asSlice(),
        &ast_pool,
        &diags,
        activeLimits(),
    );
    * = parseModuleWithRecovery(&parser)?;
    if (opts.strict_raii) {
        * = collectStrictRaiiDiagnostics(alloc, code, &diags)?;
    }
    diags.markCascades(code);

    let err_pool = OwnedBytes.init(alloc);
    let errs = ManagedVec<BriefErrItem>.init(alloc);
    let has_root = false;
    let d_i: usize = 0;
    while (d_i < diags.items.len) : (d_i += 1) {
        if (!diags.items.items[d_i].has_cascade) {
            has_root = true;
            break;
        }
    }

    const diag_pool = diags.pool.asSlice();
    d_i = 0;
    while (d_i < diags.items.len) : (d_i += 1) {
        const d = diags.items.items[d_i];
        if (has_root && d.has_cascade) continue;
        let line_num: usize = 1;
        if (d.has_span) {
            line_num = line_idx.lineCol(d.span.start).line as usize;
        }
        const sug_raw = d.suggestionText(diag_pool);
        const help_raw = d.helpText(diag_pool);
        const sug = if (sug_raw.len > 0) sug_raw else help_raw;
        errs.push(BriefErrItem{
            code: internStr(&err_pool, d.codeText(diag_pool))?,
            msg: internStr(&err_pool, d.messageText(diag_pool))?,
            line: line_num,
            suggestion: internStr(&err_pool, sug)?,
        })?;
    }

    // Step 2: Optional Zig ast-check when parsing passed
    let status: []const u8 = "PASS";
    let ast_check_lines = OwnedBytes.init(alloc);
    let ast_check_total: usize = 0;

    if (errs.len > 0) {
        status = "FAIL(cpc)";
    } else if (zig_code := provided_zig_code) {
        const zig_existed = pathExists(zig_path.asSlice());
        const use_temp_zig = !opts.keep_zig || zig_existed;
        let check_zig = OwnedBytes.init(alloc);
        if (use_temp_zig) {
            const pid = std.os.linux.getpid();
            check_zig.appendFmt("/tmp/cpc_brief_cp_{d}_{d}.zig", .{ pid, file_idx })?;
        } else {
            check_zig.appendSlice(zig_path.asSlice())?;
        }
        writeFileSync(check_zig.asSlice(), zig_code);
        const ast_ok = runZigAstCheck(
            alloc,
            zig_bin,
            check_zig.asSlice(),
            zig_path.asSlice(),
            opts.max,
            &ast_check_lines,
            &ast_check_total,
        )?;
        if (!ast_ok) {
            status = "FAIL(ast-check)";
        }
        if (use_temp_zig && pathExists(check_zig.asSlice())) {
            remove(check_zig.asSlice());
        }
    } else if (isFilePath(zig_path.asSlice())) {
        const ast_ok = runZigAstCheck(
            alloc,
            zig_bin,
            zig_path.asSlice(),
            zig_path.asSlice(),
            opts.max,
            &ast_check_lines,
            &ast_check_total,
        )?;
        if (!ast_ok) {
            status = "FAIL(ast-check)";
        }
    }

    // Step 3: Render compact summary
    out.appendFmt("== {s}: {s}\n", .{ cp_path.asSlice(), status })?;

    if (ast_check_lines.len > 0) {
        out.appendSlice(ast_check_lines.asSlice())?;
        out.appendFmt("    total ast-check errors: {d}\n", .{ast_check_total})?;
    }

    if (errs.len > 0) {
        const ep = err_pool.asSlice();
        let code_counts = ManagedVec<CodeCount>.init(alloc);
        let code_map = ManagedStringMap<usize>.init(alloc);
        let ei: usize = 0;
        while (ei < errs.len) : (ei += 1) {
            const c = errs.items[ei].code.slice(ep);
            if (idx_c := code_map.get(c)) {
                code_counts.items[idx_c].count += 1;
            } else {
                const new_idx = code_counts.len;
                code_map.put(c, new_idx)?;
                code_counts.push(CodeCount{ code: errs.items[ei].code, count: 1 })?;
            }
        }
        // Sort by count descending, then code ascending
        let a: usize = 0;
        while (a < code_counts.len) : (a += 1) {
            let b = a + 1;
            while (b < code_counts.len) : (b += 1) {
                const ca = code_counts.items[a];
                const cb = code_counts.items[b];
                const swap = (cb.count > ca.count)
                    || (cb.count == ca.count && std.mem.order(u8, cb.code.slice(ep), ca.code.slice(ep)) == .lt);
                if (swap) {
                    code_counts.items[a] = cb;
                    code_counts.items[b] = ca;
                }
            }
        }

        out.appendFmt("   total={d} by code: ", .{errs.len})?;
        let ci: usize = 0;
        while (ci < code_counts.len) : (ci += 1) {
            if (ci > 0) out.appendSlice(", ")?;
            out.appendFmt("{s} x{d}", .{ code_counts.items[ci].code.slice(ep), code_counts.items[ci].count })?;
        }
        out.appendByte('\n')?;

        let seen = ManagedStringMap<bool>.init(alloc);
        let dedup_key = OwnedBytes.init(alloc);
        let shown: usize = 0;
        ei = 0;
        while (ei < errs.len && shown < opts.max) : (ei += 1) {
            const e = errs.items[ei];
            const ec = e.code.slice(ep);
            const em = e.msg.slice(ep);
            dedup_key.clear();
            dedup_key.appendSlice(ec)?;
            dedup_key.appendByte(0x1f)?;
            dedup_key.appendSlice(truncateChars(em, 60))?;
            if (seen.contains(dedup_key.asSlice())) continue;
            seen.put(dedup_key.asSlice(), true)?;

            out.appendFmt("   {s} L{d}: {s}\n", .{ ec, e.line, truncateChars(em, 100) })?;
            if (e.line > 0) {
                const src_line = trimAscii(line_idx.lineText(code, e.line as u32));
                if (src_line.len > 0) {
                    out.appendFmt("        | {s}\n", .{truncateChars(src_line, 100)})?;
                }
            }
            const esug = e.suggestion.slice(ep);
            if (esug.len > 0) {
                out.appendFmt("        -> suggestion: {s}\n", .{truncateChars(esug, 100)})?;
            }
            shown += 1;
        }
    }

    // Step 4: Static purity gates
    const gates = scanGates(alloc, code, bak_path.asSlice())?;
    let violation_count: usize = 0;
    formatGates(gates, opts.require_backup, opts.strict_raii, out, &violation_count)?;
    out.appendByte('\n')?;

    return std.mem.eql(u8, status, "PASS") && violation_count == 0;
}

/// Multi-file verifier matching `cpc/src/brief.rs::run_brief`.
pub fn runBrief(
    alloc: std.mem.Allocator,
    opts: BriefOptions,
    files: []const ([]const u8),
): RaiiColError!BriefReport {
    let report = BriefReport.init(alloc);
    const zig_bin = resolveZigBin(alloc, opts.zig)?;

    let i: usize = 0;
    while (i < files.len) : (i += 1) {
        report.files_checked += 1;
        const ok = verifySingleBrief(
            alloc,
            opts,
            zig_bin.asSlice(),
            files[i],
            i,
            null,
            &report.output,
        )?;
        if (!ok) {
            report.passed = false;
            report.files_failed += 1;
        }
    }
    return report;
}
