// cpc_cp/src/cli.cp
// Phase 1 & Phase 2 Full CLI Command Handlers for `cpc_cp`:
//   compile (default & subcommand, --lib, -o, --emit-dir, --force, -I, --beam/--nest, --fuzz, --workers, --profile),
//   check (lexer + parser + sema + strict + strict-raii + caps + --fix + --inc daemon),
//   fix, brief, fmt, dcp/emit-types, map, show, affected, daemon, deadcode, demangle, dump, lex, batch-check.
// 100% Safe CP + Strict-RAII (0 manual allocators outside unsafe).

import std from "std";
import { OwnedBytes, ManagedVec, RaiiColError } from "cap:col";
import { exists, writeFileSync } from "cap:fs";
import { TokenKind, tokenKindName } from "./token.cp";
import { tokenize } from "./lexer.cp";
import { activeLimits, checkSourceSizeWith, checkTokenCountWith } from "./limits.cp";
import { DiagnosticBag } from "./diagnostic.cp";
import { AstPool } from "./ast_pool.cp";
import { dumpModule } from "./ast_dump.cp";
import { collectStrictDiagnostics, collectStrictRaiiDiagnostics } from "./strict.cp";
import { formatSource } from "./formatter.cp";
import { Parser } from "./parser/state.cp";
import { parseModuleWithRecovery } from "./parser/decl.cp";
import { readFileOwned, withExtension, pathParent, isFilePath } from "./resolver.cp";
import { SourceMap, demangleStackTrace } from "./source_map.cp";
import {
    PackageCaps, parseCapsCsv, loadCapsFromManifest, checkCapabilities,
} from "./caps.cp";
import { BriefOptions, resolveZigBin, verifySingleBrief } from "./brief.cp";
import { DcpEmitter } from "./dcp.cp";
import { analyzeDeadcode } from "./deadcode.cp";
import {
    buildSymbolIndex, queryMap, renderMapText, renderMapJson,
    queryShow, renderShowText, renderShowJson,
    computeAffected, renderAffectedText, renderAffectedJson,
} from "./symgraph_query.cp";
import {
    DaemonRequest, encodeResponseJson, defaultSocketPath,
    runDaemon, clientStatus, clientStop, clientCheck,
} from "./daemon.cp";
import { analyzeModule } from "./sema/mod.cp";
import { Codegen } from "./codegen/state.cp";
import { emitModule } from "./codegen/mod.cp";
import { parseModuleIntoPool } from "./modular_pool.cp";
import { populateLibModeImportedMetadata } from "./modular_meta.cp";
import { ModularOptions, compileModular, ensureDirRecursive } from "./modular.cp";

@c {
    fn open(pathname: [*c]const u8, flags: c_int): c_int;
    fn read(fd: c_int, buf: [*c]u8, count: usize): isize;
    fn write(fd: c_int, buf: [*c]const u8, count: usize): isize;
    fn close(fd: c_int): c_int;
}

pub fn writeStdout(s: []const u8) {
    if (s.len == 0) return;
    unsafe { * = write(1, @ptrCast(s.ptr), s.len); }
}

pub fn writeStderr(s: []const u8) {
    if (s.len == 0) return;
    unsafe { * = write(2, @ptrCast(s.ptr), s.len); }
}

pub fn printlnOut(s: []const u8) {
    writeStdout(s);
    writeStdout("\n");
}

pub fn printlnErr(s: []const u8) {
    writeStderr(s);
    writeStderr("\n");
}

pub fn monotonicNs(): i64 {
    let ts: std.os.linux.timespec = .{ .sec = 0, .nsec = 0 };
    unsafe { * = std.os.linux.clock_gettime(.MONOTONIC, &ts); }
    return (ts.sec as i64) * 1000000000 + (ts.nsec as i64);
}

pub fn readProcCmdline(alloc: std.mem.Allocator): OwnedBytes {
    let out = OwnedBytes.init(alloc);
    const fd = unsafe { open("/proc/self/cmdline", 0) };
    if (fd < 0) return out;
    defer { unsafe { * = close(fd); } }
    let tmp: [4096]u8 = [0; 4096];
    while (true) {
        const n = unsafe { read(fd, &tmp[0], tmp.len) };
        if (n <= 0) break;
        out.appendSlice(tmp[0..@intCast(n)]) catch break;
    }
    return out;
}

fn readStdinAll(alloc: std.mem.Allocator): OwnedBytes {
    let out = OwnedBytes.init(alloc);
    let tmp: [8192]u8 = [0; 8192];
    while (true) {
        const n = unsafe { read(0, &tmp[0], tmp.len) };
        if (n <= 0) break;
        out.appendSlice(tmp[0..@intCast(n)]) catch break;
    }
    return out;
}

pub struct ArgsCursor {
    pub raw: OwnedBytes,
    pub pos: usize,

    ~init() {
        _.raw.~init();
    }

    pub fn next(*_): ([]const u8)? {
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

fn parseUsizeArg(s: []const u8): usize? {
    if (s.len == 0) return null;
    let val: usize = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] < '0' || s[i] > '9') return null;
        val = val * 10 + ((s[i] - '0') as usize);
    }
    return val;
}

fn envStrictRaii(): bool {
    if (ptr := std.c.getenv("CPC_STRICT_RAII")) {
        const s = std.mem.span(ptr);
        return std.mem.eql(u8, s, "1") || std.mem.eql(u8, s, "true");
    }
    return false;
}

fn readFileIntoOwned(alloc: std.mem.Allocator, path: []const u8, out: *OwnedBytes): bool {
    out.clear();
    if (buf := readFileOwned(alloc, path)) {
        out.appendSlice(buf.asSlice()) catch return false;
        return true;
    }
    return false;
}

fn splitCsvInto(csv: []const u8, out: *ManagedVec<[]const u8>): RaiiColError!void {
    let pos: usize = 0;
    while (pos < csv.len) {
        let end = pos;
        while (end < csv.len && csv[end] != ',') : (end += 1) {}
        const tok = std.mem.trim(u8, csv[pos..end], " \t");
        if (tok.len > 0) out.push(tok)?;
        pos = end + 1;
    }
}

// ============================================================================
// Compile Command (`cpc_cp [compile] [flags] <input.cp>`)
// ============================================================================

fn compileSingleFileToZig(
    alloc: std.mem.Allocator,
    input_path: []const u8,
    include_paths: []const ([]const u8),
    is_lib: bool,
    is_beam: bool,
    is_fuzz: bool,
    fuzz_target: ([]const u8)?,
    workers: ([]const u8)?,
    profile: []const u8,
    zig_out: *OwnedBytes,
    err_out: *OwnedBytes,
    sm_out: (*SourceMap)?,
): RaiiColError!bool {
    let src_buf = OwnedBytes.init(alloc);
    if (!readFileIntoOwned(alloc, input_path, &src_buf)) {
        err_out.appendFmt("error: failed to read '{s}'\n", .{input_path})?;
        return false;
    }
    const source = src_buf.asSlice();

    let pool = AstPool.init(alloc);
    let diags = DiagnosticBag.init(alloc);
    let mod = parseModuleIntoPool(alloc, &pool, source, &diags)?;
    if (!diags.hasErrors()) {
        * = analyzeModule(alloc, source, &pool, &mod, &diags, false)?;
    }
    if (diags.hasErrors()) {
        diags.markCascades(source);
        diags.renderAll(source, input_path, err_out)?;
        return false;
    }

    let cg = Codegen.init(alloc, source, &pool)?;
    cg.is_lib_mode = is_lib;
    cg.is_beam_mode = is_beam;
    cg.is_fuzz_mode = is_fuzz;
    cg.build_profile = cg.internStr(profile)?;
    if (ft := fuzz_target) cg.fuzz_target_filter = cg.internStr(ft)?;
    if (w := workers) cg.cli_workers_spec = cg.internStr(w)?;
    if (is_lib) {
        populateLibModeImportedMetadata(alloc, input_path, &pool, source, mod, include_paths, &cg)?;
    }
    cg.initSource(input_path, source)?;
    const emitted = emitModule(&cg, mod)?;
    if (cg.errors.len > 0) {
        let ei: usize = 0;
        while (ei < cg.errors.len) : (ei += 1) {
            err_out.appendFmt("error[codegen] {s}: {s}\n", .{ input_path, cg.strSlice(cg.errors.items[ei].msg) })?;
        }
        return false;
    }

    zig_out.clear();
    zig_out.appendSlice(emitted.asSlice())?;

    if (sm := sm_out) {
        const smp = cg.source_map_pool.asSlice();
        let i: usize = 0;
        while (i < cg.source_map_entries.len) : (i += 1) {
            const e = cg.source_map_entries.items[i];
            sm.addEntry(e.zig_line, e.zig_col, e.cpFileText(smp), e.cp_line, e.cp_col, e.symbolText(smp))?;
        }
    }
    return true;
}

pub fn cmdCompile(alloc: std.mem.Allocator, args: *ArgsCursor): c_int {
    let input: []const u8 = "";
    let output: ([]const u8)? = null;
    let emit_dir: ([]const u8)? = null;
    let force = false;
    let is_lib = false;
    let is_beam = false;
    let is_fuzz = false;
    let fuzz_target: ([]const u8)? = null;
    let workers: ([]const u8)? = null;
    let profile: []const u8 = "full";
    let includes = ManagedVec<[]const u8>.init(alloc);

    while (arg := args.next()) {
        if (std.mem.eql(u8, arg, "--lib")) {
            is_lib = true;
        } else if (std.mem.eql(u8, arg, "--force")) {
            force = true;
        } else if (std.mem.eql(u8, arg, "--beam") || std.mem.eql(u8, arg, "-b")
            || std.mem.eql(u8, arg, "--nest") || std.mem.eql(u8, arg, "-n"))
        {
            is_beam = true;
        } else if (std.mem.eql(u8, arg, "--fuzz")) {
            is_fuzz = true;
        } else if (std.mem.eql(u8, arg, "--fuzz-target")) {
            fuzz_target = args.next();
        } else if (std.mem.eql(u8, arg, "-o") || std.mem.eql(u8, arg, "--output")) {
            output = args.next();
        } else if (std.mem.eql(u8, arg, "--emit-dir")) {
            emit_dir = args.next();
        } else if (std.mem.eql(u8, arg, "-I") || std.mem.eql(u8, arg, "--include")) {
            if (inc := args.next()) { includes.push(inc) catch {}; }
        } else if (std.mem.eql(u8, arg, "--workers")) {
            workers = args.next();
        } else if (std.mem.eql(u8, arg, "--profile")) {
            if (p := args.next()) profile = p;
        } else if (!std.mem.startsWith(u8, arg, "-")) {
            input = arg;
        }
    }

    if (input.len == 0) {
        printlnErr("error: missing <input.cp> for compile");
        return 2;
    }

    if (dir := emit_dir) {
        const res = compileModular(alloc, ModularOptions{
            entry: input,
            emit_dir: dir,
            include_paths: includes.asSlice(),
            beam: is_beam,
            lib: is_lib,
            is_fuzz: is_fuzz,
            fuzz_target: fuzz_target,
            workers: workers,
            force: force,
            profile: profile,
            quiet: false,
        }) catch {
            printlnErr("error: out of memory during modular compile");
            return 2;
        };
        if (!res.ok) {
            writeStderr(res.errors.asSlice());
            return 1;
        }
        printlnOut(res.summary_line.asSlice());
        return 0;
    }

    let zig_out = OwnedBytes.init(alloc);
    let err_out = OwnedBytes.init(alloc);
    const out_target = output orelse "";
    let sm = SourceMap.init(alloc, input, out_target) catch {
        printlnErr("error: out of memory");
        return 2;
    };
    const ok = compileSingleFileToZig(
        alloc, input, includes.asSlice(), is_lib, is_beam, is_fuzz,
        fuzz_target, workers, profile, &zig_out, &err_out,
        if (output != null) &sm else null,
    ) catch {
        printlnErr("error: out of memory during compile");
        return 2;
    };
    if (!ok) {
        writeStderr(err_out.asSlice());
        return 1;
    }

    if (out_path := output) {
        const par = pathParent(out_path);
        if (par.len > 0) ensureDirRecursive(alloc, par) catch {};
        let need_write = true;
        if (isFilePath(out_path)) {
            if (existing := readFileOwned(alloc, out_path)) {
                if (std.mem.eql(u8, existing.asSlice(), zig_out.asSlice())) need_write = false;
            }
        }
        if (need_write) writeFileSync(out_path, zig_out.asSlice());
        let sm_json = OwnedBytes.init(alloc);
        sm.toJson(&sm_json) catch {};
        if (map_p := withExtension(alloc, out_path, "zig.map") catch null) {
            writeFileSync(map_p.asSlice(), sm_json.asSlice());
        }
    } else {
        writeStdout(zig_out.asSlice());
    }
    return 0;
}

// ============================================================================
// Full Frontend + Sema + Strict + Caps Check (`cmdCheck` & `cmdFix`)
// ============================================================================

struct CheckFlags {
    brief: bool = false,
    json: bool = false,
    strict: bool = false,
    strict_raii: bool = false,
    fix: bool = false,
    incremental: bool = false,
    has_max: bool = false,
    max: usize = 0,
    deny_ffi: bool = false,
    deny_unsafe: bool = false,
    no_manifest_caps: bool = false,
    caps_csv: ([]const u8)? = null,
    socket: ([]const u8)? = null,
}

fn runFullChecks(
    alloc: std.mem.Allocator,
    file_path: []const u8,
    source: []const u8,
    flags: CheckFlags,
    diags: *DiagnosticBag,
): RaiiColError!void {
    const limits = activeLimits();
    if (!checkSourceSizeWith(limits, diags, source.len)?) return;

    const lex_out = tokenize(alloc, source)?;
    if (!checkTokenCountWith(limits, diags, lex_out.tokens.len)?) return;

    let pool = AstPool.init(alloc);
    let parser = Parser.init(
        alloc, source, lex_out.tokens.asSlice(), lex_out.string_pool.asSlice(),
        &pool, diags, limits,
    );
    let mod = parseModuleWithRecovery(&parser)?;

    // Run full Phase 2 Semantic Analyzer (types, borrow, ownership, strict-raii E0230/E0231)
    if (!diags.hasErrors()) {
        * = analyzeModule(alloc, source, &pool, &mod, diags, flags.strict_raii)?;
    }
    if (flags.strict) {
        * = collectStrictDiagnostics(alloc, source, diags)?;
    }
    if (flags.strict_raii) {
        * = collectStrictRaiiDiagnostics(alloc, source, diags)?;
    }

    // Package capability / FFI / unsafe boundary checks
    let policy = PackageCaps.unrestricted();
    if (!flags.no_manifest_caps) {
        if (mp := loadCapsFromManifest(alloc, file_path)?) {
            policy = mp;
        }
    }
    let cli_has_caps = false;
    let cli_mask: u16 = 0;
    if (csv := flags.caps_csv) {
        const parsed = parseCapsCsv(alloc, csv)?;
        if (parsed.ok) {
            cli_has_caps = true;
            cli_mask = parsed.caps_mask;
        }
    }
    policy = policy.withCliOverrides(cli_has_caps, cli_mask, flags.deny_ffi, flags.deny_unsafe);
    if (policy.isRestricted()) {
        const cap_bag = checkCapabilities(alloc, file_path, source, &pool, mod, policy)?;
        cap_bag.pushIntoDiagnostics(diags)?;
    }

    diags.markCascades(source);
}

fn executeCheck(alloc: std.mem.Allocator, target: []const u8, flags: CheckFlags): c_int {
    if (target.len == 0) {
        printlnErr("error: missing <file.cp> for 'check'");
        return 2;
    }

    // Incremental daemon fast path (when requested and no --fix / --caps overrides)
    const has_cap_overrides = flags.caps_csv != null || flags.deny_ffi || flags.deny_unsafe;
    if (flags.incremental && !flags.fix && !has_cap_overrides) {
        const sock_buf = if (s := flags.socket)
            (OwnedBytes.fromSlice(alloc, s) catch return 2)
        else
            (defaultSocketPath(alloc) catch return 2);
        let req = DaemonRequest.makeCheck(
            alloc, target, flags.strict, flags.strict_raii, flags.brief, flags.json,
        ) catch return 2;
        if (flags.has_max) {
            req.has_max = true;
            req.max = flags.max;
        }
        const inc_res = clientCheck(alloc, sock_buf.asSlice(), &req) catch return 2;
        if (inc_res.error_count > 0) {
            let di: usize = 0;
            while (di < inc_res.diagnostics.len) : (di += 1) {
                writeStderr(inc_res.diagRendered(di));
                writeStderr("\n");
            }
            return 1;
        }
        let ok_l = OwnedBytes.init(alloc);
        ok_l.appendFmt("ok: {s} (0 errors)\n", .{target}) catch {};
        writeStdout(ok_l.asSlice());
        return 0;
    }

    let src_buf = OwnedBytes.init(alloc);
    if (!readFileIntoOwned(alloc, target, &src_buf)) {
        let msg = OwnedBytes.init(alloc);
        msg.appendFmt("error: failed to read file '{s}'", .{target}) catch {};
        printlnErr(msg.asSlice());
        return 2;
    }

    let diags = DiagnosticBag.init(alloc);
    runFullChecks(alloc, target, src_buf.asSlice(), flags, &diags) catch {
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
            src_buf.clear();
            src_buf.appendSlice(fixed.asSlice()) catch {};
            runFullChecks(alloc, target, src_buf.asSlice(), flags, &diags) catch {};
        }
    }

    const max_opt: usize? = if (flags.has_max) flags.max else null;
    let out = OwnedBytes.init(alloc);
    if (flags.brief && flags.json) {
        diags.renderBriefJson(src_buf.asSlice(), max_opt, &out) catch {};
        out.appendByte('\n') catch {};
    } else if (flags.brief) {
        diags.renderBriefText(src_buf.asSlice(), target, max_opt, &out) catch {};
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

pub fn cmdCheck(alloc: std.mem.Allocator, args: *ArgsCursor): c_int {
    let flags = CheckFlags{ strict_raii: envStrictRaii() };
    let target: []const u8 = "";
    while (arg := args.next()) {
        if (std.mem.eql(u8, arg, "--brief") || std.mem.eql(u8, arg, "-b")) {
            flags.brief = true;
        } else if (std.mem.eql(u8, arg, "--json")) {
            flags.json = true;
        } else if (std.mem.eql(u8, arg, "--strict")) {
            flags.strict = true;
        } else if (std.mem.eql(u8, arg, "--strict-raii")) {
            flags.strict_raii = true;
        } else if (std.mem.eql(u8, arg, "--fix")) {
            flags.fix = true;
        } else if (std.mem.eql(u8, arg, "--inc") || std.mem.eql(u8, arg, "-i") || std.mem.eql(u8, arg, "--incremental")) {
            flags.incremental = true;
        } else if (std.mem.eql(u8, arg, "--max")) {
            if (v := args.next()) {
                if (n := parseUsizeArg(v)) { flags.has_max = true; flags.max = n; }
            }
        } else if (std.mem.eql(u8, arg, "--caps")) {
            flags.caps_csv = args.next();
        } else if (std.mem.eql(u8, arg, "--deny-ffi")) {
            flags.deny_ffi = true;
        } else if (std.mem.eql(u8, arg, "--deny-unsafe")) {
            flags.deny_unsafe = true;
        } else if (std.mem.eql(u8, arg, "--no-manifest-caps")) {
            flags.no_manifest_caps = true;
        } else if (std.mem.eql(u8, arg, "--socket")) {
            flags.socket = args.next();
        } else if (!std.mem.startsWith(u8, arg, "-")) {
            target = arg;
        }
    }
    return executeCheck(alloc, target, flags);
}

pub fn cmdFix(alloc: std.mem.Allocator, args: *ArgsCursor): c_int {
    let flags = CheckFlags{ fix: true, strict_raii: envStrictRaii() };
    let target: []const u8 = "";
    while (arg := args.next()) {
        if (std.mem.eql(u8, arg, "--brief") || std.mem.eql(u8, arg, "-b")) {
            flags.brief = true;
        } else if (std.mem.eql(u8, arg, "--json")) {
            flags.json = true;
        } else if (!std.mem.startsWith(u8, arg, "-")) {
            target = arg;
        }
    }
    return executeCheck(alloc, target, flags);
}

// ============================================================================
// Brief, Fmt, Dcp, Deadcode, Demangle
// ============================================================================

pub fn cmdBrief(alloc: std.mem.Allocator, args: *ArgsCursor): c_int {
    let opts = BriefOptions{ strict_raii: envStrictRaii() };
    let dead = false;
    let files = ManagedVec<[]const u8>.init(alloc);
    while (arg := args.next()) {
        if (std.mem.eql(u8, arg, "-n") || std.mem.eql(u8, arg, "--max")) {
            if (v := args.next()) {
                if (n := parseUsizeArg(v)) opts.max = n;
            }
        } else if (std.mem.eql(u8, arg, "--zig")) {
            opts.zig = args.next();
        } else if (std.mem.eql(u8, arg, "--require-backup")) {
            opts.require_backup = true;
        } else if (std.mem.eql(u8, arg, "--keep-zig")) {
            opts.keep_zig = true;
        } else if (std.mem.eql(u8, arg, "--strict-raii")) {
            opts.strict_raii = true;
        } else if (std.mem.eql(u8, arg, "--dead") || std.mem.eql(u8, arg, "--deadcode")) {
            dead = true;
        } else if (!std.mem.startsWith(u8, arg, "-")) {
            files.push(arg) catch break;
        }
    }
    if (dead) {
        const rep = analyzeDeadcode(alloc, files.asSlice()) catch return 2;
        let out = OwnedBytes.init(alloc);
        rep.formatReport(&out) catch {};
        writeStdout(out.asSlice());
        return if (rep.isClean()) 0 else 1;
    }
    if (files.len == 0) {
        printlnErr("error: missing <file.cp> for 'brief'");
        return 2;
    }
    const zig_bin = resolveZigBin(alloc, opts.zig) catch return 2;
    let out = OwnedBytes.init(alloc);
    let all_ok = true;
    const empty_inc: [0]([]const u8) = .{};
    let i: usize = 0;
    while (i < files.len) : (i += 1) {
        let zig_code = OwnedBytes.init(alloc);
        let err_buf = OwnedBytes.init(alloc);
        const cg_ok = compileSingleFileToZig(
            alloc, files.items[i], &empty_inc, true, false, false, null, null, "full",
            &zig_code, &err_buf, null,
        ) catch false;
        const provided: ([]const u8)? = if (cg_ok && zig_code.len > 0) zig_code.asSlice() else null;
        const ok = verifySingleBrief(
            alloc, opts, zig_bin.asSlice(), files.items[i], i, provided, &out,
        ) catch false;
        if (!ok) all_ok = false;
    }
    writeStdout(out.asSlice());
    return if (all_ok) 0 else 1;
}

pub fn cmdFmt(alloc: std.mem.Allocator, args: *ArgsCursor): c_int {
    let check_only = false;
    let to_stdout = false;
    let targets = ManagedVec<[]const u8>.init(alloc);
    while (arg := args.next()) {
        if (std.mem.eql(u8, arg, "--check")) {
            check_only = true;
        } else if (std.mem.eql(u8, arg, "--stdout")) {
            to_stdout = true;
        } else if (!std.mem.startsWith(u8, arg, "-")) {
            targets.push(arg) catch break;
        }
    }
    if (targets.len == 0) {
        printlnErr("error: missing <file.cp> for 'fmt'");
        return 2;
    }

    let exit_code: c_int = 0;
    let i: usize = 0;
    while (i < targets.len) : (i += 1) {
        const target = targets.items[i];
        let src_buf = OwnedBytes.init(alloc);
        if (!readFileIntoOwned(alloc, target, &src_buf)) {
            let msg = OwnedBytes.init(alloc);
            msg.appendFmt("error: failed to read file '{s}'", .{target}) catch {};
            printlnErr(msg.asSlice());
            return 2;
        }
        const formatted = formatSource(alloc, src_buf.asSlice()) catch return 2;
        if (to_stdout) {
            writeStdout(formatted.asSlice());
            continue;
        }
        const unchanged = std.mem.eql(u8, src_buf.asSlice(), formatted.asSlice());
        if (check_only) {
            let msg = OwnedBytes.init(alloc);
            if (unchanged) {
                msg.appendFmt("ok: {s} (formatted)\n", .{target}) catch {};
                writeStdout(msg.asSlice());
            } else {
                msg.appendFmt("diff: {s} needs formatting\n", .{target}) catch {};
                writeStderr(msg.asSlice());
                exit_code = 1;
            }
        } else {
            if (!unchanged) writeFileSync(target, formatted.asSlice());
            let msg = OwnedBytes.init(alloc);
            msg.appendFmt("formatted: {s}\n", .{target}) catch {};
            writeStdout(msg.asSlice());
        }
    }
    return exit_code;
}

pub fn cmdDcp(alloc: std.mem.Allocator, args: *ArgsCursor): c_int {
    let target: []const u8 = "";
    let output: ([]const u8)? = null;
    while (arg := args.next()) {
        if (std.mem.eql(u8, arg, "-o") || std.mem.eql(u8, arg, "--output")) {
            output = args.next();
        } else if (!std.mem.startsWith(u8, arg, "-")) {
            target = arg;
        }
    }
    if (target.len == 0) {
        printlnErr("error: missing <file.cp> for 'dcp'");
        return 2;
    }
    let src_buf = OwnedBytes.init(alloc);
    if (!readFileIntoOwned(alloc, target, &src_buf)) {
        printlnErr("error: failed to read file");
        return 2;
    }
    let pool = AstPool.init(alloc);
    let diags = DiagnosticBag.init(alloc);
    const mod = parseModuleIntoPool(alloc, &pool, src_buf.asSlice(), &diags) catch return 2;
    if (diags.hasErrors()) {
        let err_out = OwnedBytes.init(alloc);
        diags.renderAll(src_buf.asSlice(), target, &err_out) catch {};
        writeStderr(err_out.asSlice());
        return 1;
    }
    let emitter = DcpEmitter.init(alloc);
    const defs = emitter.emitModule(&pool, src_buf.asSlice(), mod) catch return 2;
    if (out_p := output) {
        const par = pathParent(out_p);
        if (par.len > 0) ensureDirRecursive(alloc, par) catch {};
        writeFileSync(out_p, defs);
    } else {
        writeStdout(defs);
    }
    return 0;
}

pub fn cmdDeadcode(alloc: std.mem.Allocator, args: *ArgsCursor): c_int {
    let paths = ManagedVec<[]const u8>.init(alloc);
    while (arg := args.next()) {
        if (!std.mem.startsWith(u8, arg, "-")) paths.push(arg) catch break;
    }
    const rep = analyzeDeadcode(alloc, paths.asSlice()) catch return 2;
    let out = OwnedBytes.init(alloc);
    rep.formatReport(&out) catch {};
    writeStdout(out.asSlice());
    return if (rep.isClean()) 0 else 1;
}

pub fn cmdDemangle(alloc: std.mem.Allocator, args: *ArgsCursor): c_int {
    let trace_file: ([]const u8)? = null;
    let map_file: ([]const u8)? = null;
    while (arg := args.next()) {
        if (std.mem.eql(u8, arg, "-m") || std.mem.eql(u8, arg, "--map")) {
            map_file = args.next();
        } else if (!std.mem.startsWith(u8, arg, "-")) {
            trace_file = arg;
        }
    }
    let trace_buf = OwnedBytes.init(alloc);
    if (tf := trace_file) {
        if (!readFileIntoOwned(alloc, tf, &trace_buf)) {
            printlnErr("error: failed to read trace file");
            return 2;
        }
    } else {
        const stdin_b = readStdinAll(alloc);
        trace_buf.appendSlice(stdin_b.asSlice()) catch {};
    }
    if (mf := map_file) {
        let map_raw = OwnedBytes.init(alloc);
        if (readFileIntoOwned(alloc, mf, &map_raw)) {
            const sm_opt = SourceMap.fromJson(alloc, map_raw.asSlice()) catch null;
            if (sm := sm_opt) {
                const demangled = demangleStackTrace(alloc, trace_buf.asSlice(), &sm) catch return 2;
                writeStdout(demangled.asSlice());
                return 0;
            }
        }
    }
    const demangled = demangleStackTrace(alloc, trace_buf.asSlice(), null) catch return 2;
    writeStdout(demangled.asSlice());
    return 0;
}

// ============================================================================
// Symbol Graph & Daemon Commands (`map`, `show`, `affected`, `daemon`)
// ============================================================================

pub fn cmdMap(alloc: std.mem.Allocator, args: *ArgsCursor): c_int {
    let path: []const u8 = ".";
    let docs = false;
    let json = false;
    let sig_filter: ([]const u8)? = null;
    while (arg := args.next()) {
        if (std.mem.eql(u8, arg, "--docs")) {
            docs = true;
        } else if (std.mem.eql(u8, arg, "--json")) {
            json = true;
        } else if (std.mem.eql(u8, arg, "--sig")) {
            sig_filter = args.next();
        } else if (!std.mem.startsWith(u8, arg, "-")) {
            path = arg;
        }
    }
    const idx = buildSymbolIndex(alloc, path) catch return 2;
    const res = queryMap(alloc, &idx, sig_filter) catch return 2;
    let out = OwnedBytes.init(alloc);
    if (json) {
        renderMapJson(&idx, &res, docs, &out) catch return 2;
        out.appendByte('\n') catch {};
    } else {
        renderMapText(&idx, &res, docs, &out) catch return 2;
    }
    writeStdout(out.asSlice());
    return 0;
}

pub fn cmdShow(alloc: std.mem.Allocator, args: *ArgsCursor): c_int {
    let symbol: []const u8 = "";
    let root: []const u8 = ".";
    let callers = false;
    let docs = false;
    let expanded = false;
    let json = false;
    while (arg := args.next()) {
        if (std.mem.eql(u8, arg, "--root")) {
            if (r := args.next()) root = r;
        } else if (std.mem.eql(u8, arg, "--callers")) {
            callers = true;
        } else if (std.mem.eql(u8, arg, "--docs")) {
            docs = true;
        } else if (std.mem.eql(u8, arg, "--expanded")) {
            expanded = true;
        } else if (std.mem.eql(u8, arg, "--json")) {
            json = true;
        } else if (!std.mem.startsWith(u8, arg, "-")) {
            symbol = arg;
        }
    }
    if (symbol.len == 0) {
        printlnErr("error: missing <symbol> for 'show'");
        return 2;
    }
    const idx = buildSymbolIndex(alloc, root) catch return 2;
    const res = queryShow(alloc, &idx, symbol, callers, expanded) catch return 2;
    let out = OwnedBytes.init(alloc);
    if (json) {
        renderShowJson(&idx, &res, docs, &out) catch return 2;
        out.appendByte('\n') catch {};
    } else {
        renderShowText(&idx, &res, docs, expanded, &out) catch return 2;
    }
    writeStdout(out.asSlice());
    return 0;
}

pub fn cmdAffected(alloc: std.mem.Allocator, args: *ArgsCursor): c_int {
    let root: []const u8 = ".";
    let json = false;
    let changed = ManagedVec<[]const u8>.init(alloc);
    let tests = ManagedVec<[]const u8>.init(alloc);
    while (arg := args.next()) {
        if (std.mem.eql(u8, arg, "--root")) {
            if (r := args.next()) root = r;
        } else if (std.mem.eql(u8, arg, "--json")) {
            json = true;
        } else if (std.mem.eql(u8, arg, "--changed")) {
            if (v := args.next()) { splitCsvInto(v, &changed) catch {}; }
        } else if (std.mem.eql(u8, arg, "--tests")) {
            if (v := args.next()) { splitCsvInto(v, &tests) catch {}; }
        }
    }
    const rep = computeAffected(alloc, root, changed.asSlice(), tests.asSlice()) catch return 2;
    let out = OwnedBytes.init(alloc);
    if (json) {
        renderAffectedJson(&rep, &out) catch return 2;
        out.appendByte('\n') catch {};
    } else {
        renderAffectedText(&rep, &out) catch return 2;
    }
    writeStdout(out.asSlice());
    return 0;
}

pub fn cmdDaemon(alloc: std.mem.Allocator, args: *ArgsCursor): c_int {
    let socket: ([]const u8)? = null;
    let idle_timeout: u64 = 1800;
    let do_status = false;
    let do_stop = false;
    while (arg := args.next()) {
        if (std.mem.eql(u8, arg, "--socket")) {
            socket = args.next();
        } else if (std.mem.eql(u8, arg, "--idle-timeout")) {
            if (v := args.next()) {
                if (n := parseUsizeArg(v)) idle_timeout = n as u64;
            }
        } else if (std.mem.eql(u8, arg, "--status")) {
            do_status = true;
        } else if (std.mem.eql(u8, arg, "--stop")) {
            do_stop = true;
        }
    }
    const sock_buf = if (s := socket)
        (OwnedBytes.fromSlice(alloc, s) catch return 2)
    else
        (defaultSocketPath(alloc) catch return 2);

    if (do_status) {
        const resp_opt = clientStatus(alloc, sock_buf.asSlice()) catch null;
        if (resp := resp_opt) {
            let out = OwnedBytes.init(alloc);
            encodeResponseJson(&resp, &out) catch {};
            writeStdout(out.asSlice());
            return 0;
        }
        printlnErr("error: daemon not running");
        return 1;
    }
    if (do_stop) {
        const resp_opt = clientStop(alloc, sock_buf.asSlice()) catch null;
        if (resp := resp_opt) {
            let out = OwnedBytes.init(alloc);
            encodeResponseJson(&resp, &out) catch {};
            writeStdout(out.asSlice());
            return 0;
        }
        printlnErr("error: failed to stop daemon");
        return 1;
    }
    runDaemon(alloc, sock_buf.asSlice(), idle_timeout) catch {
        printlnErr("error: daemon exited with error");
        return 1;
    };
    return 0;
}

// ============================================================================
// Phase 0 Diagnostic Utilities (`dump`, `lex`, `batch-check`)
// ============================================================================

pub fn cmdDump(alloc: std.mem.Allocator, args: *ArgsCursor): c_int {
    let target: []const u8 = "";
    while (arg := args.next()) {
        if (!std.mem.startsWith(u8, arg, "-")) { target = arg; break; }
    }
    if (target.len == 0) { printlnErr("error: missing <file.cp> for 'dump'"); return 2; }
    let src_buf = OwnedBytes.init(alloc);
    if (!readFileIntoOwned(alloc, target, &src_buf)) { printlnErr("error: failed to read file"); return 2; }

    const lex_out = tokenize(alloc, src_buf.asSlice()) catch return 2;
    let pool = AstPool.init(alloc);
    let diags = DiagnosticBag.init(alloc);
    let parser = Parser.init(
        alloc, src_buf.asSlice(), lex_out.tokens.asSlice(), lex_out.string_pool.asSlice(),
        &pool, &diags, activeLimits(),
    );
    const mod = parseModuleWithRecovery(&parser) catch return 2;
    const dumped = dumpModule(alloc, &pool, src_buf.asSlice(), mod) catch return 2;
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

pub fn cmdLex(alloc: std.mem.Allocator, args: *ArgsCursor): c_int {
    let target: []const u8 = "";
    let verbose = false;
    while (arg := args.next()) {
        if (std.mem.eql(u8, arg, "-v") || std.mem.eql(u8, arg, "--verbose")) {
            verbose = true;
        } else if (!std.mem.startsWith(u8, arg, "-")) {
            target = arg;
        }
    }
    if (target.len == 0) { printlnErr("error: missing <file.cp> for 'lex'"); return 2; }
    let src_buf = OwnedBytes.init(alloc);
    if (!readFileIntoOwned(alloc, target, &src_buf)) { printlnErr("error: failed to read file"); return 2; }

    const t0 = monotonicNs();
    const lex_out = tokenize(alloc, src_buf.asSlice()) catch return 2;
    const elapsed_us = @divTrunc(monotonicNs() - t0, 1000);
    let err_count: usize = 0;
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < lex_out.tokens.len) : (i += 1) {
        const tok = lex_out.tokens.items[i];
        if (tok.kind == TokenKind.Error) err_count += 1;
        if (verbose) {
            out.appendFmt("{d}: {s} [{d}..{d}]\n", .{ i, tokenKindName(tok.kind), tok.span.start, tok.span.end }) catch break;
        }
    }
    out.appendFmt("lex: {s} tokens={d} errors={d} bytes={d} elapsed_us={d}\n", .{
        target, lex_out.tokens.len, err_count, src_buf.len, elapsed_us,
    }) catch {};
    writeStdout(out.asSlice());
    return if (err_count > 0) 1 else 0;
}

pub fn cmdBatchCheck(alloc: std.mem.Allocator, args: *ArgsCursor): c_int {
    let flags = CheckFlags{ strict_raii: envStrictRaii() };
    let show_diag = false;
    let files = ManagedVec<[]const u8>.init(alloc);
    let list_storage = ManagedVec<OwnedBytes>.init(alloc);
    defer {
        let li: usize = 0;
        while (li < list_storage.len) : (li += 1) { list_storage.items[li].~init(); }
    }

    while (arg := args.next()) {
        if (std.mem.eql(u8, arg, "--strict")) {
            flags.strict = true;
        } else if (std.mem.eql(u8, arg, "--strict-raii")) {
            flags.strict_raii = true;
        } else if (std.mem.eql(u8, arg, "--diag")) {
            show_diag = true;
        } else if (arg.len > 1 && arg[0] == '@') {
            let lbuf = OwnedBytes.init(alloc);
            if (readFileIntoOwned(alloc, arg[1..], &lbuf)) {
                list_storage.push(move lbuf) catch {};
                const raw_slice = list_storage.items[list_storage.len - 1].asSlice();
                let pos: usize = 0;
                while (pos < raw_slice.len) {
                    let end = pos;
                    while (end < raw_slice.len && raw_slice[end] != '\n' && raw_slice[end] != '\r') : (end += 1) {}
                    if (end > pos) files.push(raw_slice[pos..end]) catch break;
                    pos = end + 1;
                }
            }
        } else if (!std.mem.startsWith(u8, arg, "-")) {
            files.push(arg) catch break;
        }
    }
    if (files.len == 0) { printlnErr("error: no files provided to 'batch-check'"); return 2; }

    const t0 = monotonicNs();
    let passed: usize = 0;
    let failed: usize = 0;
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < files.len) : (i += 1) {
        const path = files.items[i];
        let src_buf = OwnedBytes.init(alloc);
        if (!readFileIntoOwned(alloc, path, &src_buf)) {
            out.appendFmt("FAIL -1 {s} (unreadable)\n", .{path}) catch {};
            failed += 1;
            continue;
        }
        let diags = DiagnosticBag.init(alloc);
        runFullChecks(alloc, path, src_buf.asSlice(), flags, &diags) catch {
            out.appendFmt("FAIL -2 {s} (oom)\n", .{path}) catch {};
            failed += 1;
            continue;
        };
        if (!diags.hasErrors()) {
            out.appendFmt("PASS 0 {s}\n", .{path}) catch {};
            passed += 1;
        } else {
            out.appendFmt("FAIL {d} {s}\n", .{ diags.count(), path }) catch {};
            if (show_diag) diags.renderBriefText(src_buf.asSlice(), path, 3, &out) catch {};
            failed += 1;
        }
    }
    const elapsed_ns: u64 = if (monotonicNs() > t0) ((monotonicNs() - t0) as u64) else 0;
    out.appendFmt("SUMMARY total={d} pass={d} fail={d} elapsed_ms={d}.{d:0>3}\n", .{
        files.len, passed, failed, elapsed_ns / 1000000, (elapsed_ns % 1000000) / 1000,
    }) catch {};
    writeStdout(out.asSlice());
    return if (failed > 0) 1 else 0;
}
