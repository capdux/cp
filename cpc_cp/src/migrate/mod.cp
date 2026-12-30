// cpc_cp/src/migrate/mod.cp
// 1:1 lossless port of `cpc/src/migrate/mod.rs`:
// `cap from -ts/-js/-rs` Project Migration Engine Orchestrator.
// Coordinates 3-tier dependency resolution (`deps.cp` + `deps_resolve.cp` + `registry.cp`),
// recursive dependency conversion (`cap_modules/`), JS 5-tier type inference (`js_infer.cp`),
// TS/Rust structural transpilation (`ts.cp` / `rs.cp`), import rewriting, in-process `cpc_cp`
// parse & semantic `--verify` self-healing autofix (`lexer` + `parser` + `sema` + `diagnostic`),
// `cap.json` emission, and `migrate.md` report generation.
// 100% Safe CP + Strict-RAII (0 manual allocators, 0 `var`, 0 `zig{}`, 0 `std.fs.cwd()`).

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { exists, mkdir, writeFileSync } from "cap:fs";
import { StrSlice, DiagnosticBag } from "../diagnostic.cp";
import { tokenize } from "../lexer.cp";
import { activeLimits } from "../limits.cp";
import { AstPool } from "../ast_pool.cp";
import { Parser } from "../parser/state.cp";
import { parseModuleWithRecovery } from "../parser/decl.cp";
import { analyzeModule } from "../sema/mod.cp";
import {
    StringList,
    pathExists, isFilePath, isDirPath, pathParent, pathFileName,
    joinPaths, readFileOwned
} from "../resolver.cp";
import {
    SourceLang, DepTierKind, DepTier, ResolvedTier, DepMapping,
    FileReport, FileVerifyReport, VerifySummary, ProjectMigrateSummary,
    internDeps, trimAscii, parsePackageJsonDeps, parseCargoTomlDeps
} from "./deps.cp";
import {
    DepMap, resolveBuiltinOrOfficial, locateLocalDepSource,
    rewriteImportSource, generateCapJson, generateMigrateMd
} from "./deps_resolve.cp";
import {
    RegistryIndex, PackageEcosystem, locateDefaultRegistryPath,
    checkRegistryBeforeImport
} from "./registry.cp";
import {
    ProjectCallSiteIndex, isJsFilePath, preprocessJsToTypedTs
} from "./js_infer.cp";
import { transpileTsToCp } from "./ts.cp";
import { transpileRustToCp } from "./rs.cp";

export {
    SourceLang, DepTierKind, DepTier, ResolvedTier, DepMapping,
    FileReport, FileVerifyReport, VerifySummary, ProjectMigrateSummary
} from "./deps.cp";
export {
    DepMap, resolveBuiltinOrOfficial, locateLocalDepSource,
    rewriteImportSource, generateCapJson, generateMigrateMd
} from "./deps_resolve.cp";
export {
    RegistryIndex, PackageEcosystem, locateDefaultRegistryPath,
    checkRegistryBeforeImport
} from "./registry.cp";

/// Alias matching `MigrateLang` (`Ts`, `Js`, `Rs`).
pub type MigrateLang = SourceLang;

// ============================================================================
// Core Options, Reports & Verification Result Types
// ============================================================================

pub struct MigrateOptions {
    pub lang: MigrateLang = MigrateLang.Ts,
    pub src_dir: []const u8 = "",
    pub out_dir: []const u8 = "",
    pub recursive_deps: bool = true,
    pub max_depth: usize = 3,
    pub verify: bool = false,
    pub include_tests: bool = false,
    /// Optional explicit path to `packages/registry.json` (defaults to `locateDefaultRegistryPath`).
    pub registry_path: ([]const u8)? = null,
}

/// Complete project migration report combining `ProjectMigrateSummary` and optional `VerifySummary`.
pub struct MigrateReport {
    pub ok: bool = true,
    pub error_msg: OwnedBytes,
    pub summary: ProjectMigrateSummary,
    pub has_verify: bool = false,
    pub verify: VerifySummary,

    pub static fn init(
        alloc: std.mem.Allocator,
        project_name: []const u8,
        version: []const u8,
        lang: MigrateLang,
        src_dir: []const u8,
        out_dir: []const u8,
    ): RaiiColError!MigrateReport {
        return MigrateReport{
            ok: true,
            error_msg: OwnedBytes.init(alloc),
            summary: ProjectMigrateSummary.init(alloc, project_name, version, lang, src_dir, out_dir)?,
            has_verify: false,
            verify: VerifySummary.init(alloc),
        };
    }

    pub static fn fail(
        alloc: std.mem.Allocator,
        lang: MigrateLang,
        src_dir: []const u8,
        out_dir: []const u8,
        msg: []const u8,
    ): RaiiColError!MigrateReport {
        return MigrateReport{
            ok: false,
            error_msg: OwnedBytes.fromSlice(alloc, msg)?,
            summary: ProjectMigrateSummary.init(alloc, "", "0.1.0", lang, src_dir, out_dir)?,
            has_verify: false,
            verify: VerifySummary.init(alloc),
        };
    }

    ~init() {
        _.error_msg.~init();
        _.summary.~init();
        _.verify.~init();
    }
}

pub struct ParseCheckResult {
    pub parse_ok: bool = true,
    pub has_err: bool = false,
    pub err_brief: OwnedBytes,

    ~init() {
        _.err_brief.~init();
    }
}

pub struct SingleVerifyResult {
    pub ok: bool = true,
    pub error_msg: OwnedBytes,
    pub cp_rel_path: OwnedBytes,
    pub clean: bool = true,
    pub initial_errors: usize = 0,
    pub remaining_errors: usize = 0,
    pub fixes_applied: usize = 0,
    pub has_first_error: bool = false,
    pub first_error: OwnedBytes,
    pub cp_lines: usize = 0,
    pub parse_ok: bool = true,
    pub has_parse_err: bool = false,
    pub parse_err: OwnedBytes,

    ~init() {
        _.error_msg.~init();
        _.cp_rel_path.~init();
        _.first_error.~init();
        _.parse_err.~init();
    }
}

struct RawNpmDep {
    name: StrSlice = StrSlice{},
    version: StrSlice = StrSlice{},
    is_dev: bool = false,
}

struct RawNpmDepList {
    items: ManagedVec<RawNpmDep>,
    pool: OwnedBytes,

    static fn init(alloc: std.mem.Allocator): RawNpmDepList {
        return RawNpmDepList{
            items: ManagedVec<RawNpmDep>.init(alloc),
            pool: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.items.~init();
        _.pool.~init();
    }

    fn text(sl: StrSlice): []const u8 {
        return sl.slice(_.pool.asSlice());
    }

    fn push(*_, name: []const u8, ver: []const u8, is_dev: bool): RaiiColError!void {
        _.items.push(RawNpmDep{
            name: internDeps(&_.pool, name)?,
            version: internDeps(&_.pool, ver)?,
            is_dev: is_dev,
        })?;
    }
}

// ============================================================================
// String, Path & Bare Import Extraction Helpers
// ============================================================================

/// Sanitize a package name (e.g. `@scope/pkg`) into a safe directory name (`scope__pkg`).
pub fn sanitizePkgDirName(alloc: std.mem.Allocator, name: []const u8): RaiiColError!OwnedBytes {
    let s = trimAscii(name);
    while (s.len > 0 && s[0] == '@') {
        s = s[1..];
    }
    let out = OwnedBytes.init(alloc);
    out.reserve(s.len + 4)?;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        if (b == '/') {
            out.appendSlice("__")?;
        } else if (b == ' ') {
            out.appendByte('_')?;
        } else {
            out.appendByte(b)?;
        }
    }
    return out;
}

/// Normalize a raw JS/TS module specifier to its base npm package name,
/// returning `null` for relative paths, URLs, or `cap:` stdlib imports.
pub fn normalizeBareNpmSpecifier(alloc: std.mem.Allocator, spec: []const u8): RaiiColError!OwnedBytes? {
    const s = trimAscii(spec);
    if (s.len == 0
        || s[0] == '.'
        || s[0] == '/'
        || std.mem.startsWith(u8, s, "cap:")
        || std.mem.startsWith(u8, s, "http:")
        || std.mem.startsWith(u8, s, "https:")
        || std.mem.startsWith(u8, s, "data:")
        || std.mem.startsWith(u8, s, "file:"))
    {
        return null;
    }
    if (std.mem.startsWith(u8, s, "node:") || std.mem.startsWith(u8, s, "bun:")) {
        return OwnedBytes.fromSlice(alloc, s)?;
    }
    if (s[0] == '@') {
        const first_slash = std.mem.indexOfScalar(u8, s, '/') ?? return null;
        const scope = s[0..first_slash];
        const rest = s[first_slash + 1 ..];
        const second_slash = std.mem.indexOfScalar(u8, rest, '/') ?? rest.len;
        const pkg = rest[0..second_slash];
        if (scope.len <= 1 || pkg.len == 0) return null;
        let out = OwnedBytes.init(alloc);
        out.appendSlice(scope)?;
        out.appendByte('/')?;
        out.appendSlice(pkg)?;
        return out;
    }
    const base_end = std.mem.indexOfScalar(u8, s, '/') ?? s.len;
    const base = s[0..base_end];
    if (base.len == 0 || std.mem.indexOfScalar(u8, base, ' ') != null) {
        return null;
    }
    return OwnedBytes.fromSlice(alloc, base)?;
}

fn extractLeadingQuoted(s: []const u8): ([]const u8)? {
    if (s.len < 2) return null;
    const q = s[0];
    if (q != '"' && q != '\'') return null;
    const end_rel = std.mem.indexOfScalar(u8, s[1..], q) ?? return null;
    return s[1 .. 1 + end_rel];
}

fn trimLeadingWs(s: []const u8): []const u8 {
    let i: usize = 0;
    while (i < s.len && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) : (i += 1) {}
    return s[i..];
}

/// Extract bare third-party npm package names from JS/TS `import ... from "..."`,
/// `export ... from "..."`, `require("...")`, and dynamic `import("...")` statements.
pub fn extractBareNpmImportsFromSource(alloc: std.mem.Allocator, source: []const u8): RaiiColError!StringList {
    let found = StringList.init(alloc);
    let seen = ManagedStringMap<bool>.init(alloc);

    let ls: usize = 0;
    let i: usize = 0;
    while (i <= source.len) : (i += 1) {
        if (i < source.len && source[i] != '\n') continue;
        const line = trimAscii(source[ls..i]);
        ls = i + 1;
        if (line.len == 0
            || std.mem.startsWith(u8, line, "//")
            || std.mem.startsWith(u8, line, "*")
            || std.mem.startsWith(u8, line, "/*"))
        {
            continue;
        }

        // 1. `import ... from "pkg"` / `export ... from "pkg"`
        if ((std.mem.startsWith(u8, line, "import ") || std.mem.startsWith(u8, line, "export "))
            && std.mem.indexOf(u8, line, " from ") != null)
        {
            if (pos := std.mem.lastIndexOf(u8, line, " from ")) {
                const after = trimAscii(line[pos + 6 ..]);
                if (spec := extractLeadingQuoted(after)) {
                    if (pkg := normalizeBareNpmSpecifier(alloc, spec)?) {
                        if (!seen.contains(pkg.asSlice())) {
                            seen.put(pkg.asSlice(), true)?;
                            found.push(pkg.asSlice())?;
                        }
                    }
                }
            }
        } else if (std.mem.startsWith(u8, line, "import ")) {
            // Side-effect `import "pkg";`
            const after = trimAscii(line[7..]);
            if (spec := extractLeadingQuoted(after)) {
                if (pkg := normalizeBareNpmSpecifier(alloc, spec)?) {
                    if (!seen.contains(pkg.asSlice())) {
                        seen.put(pkg.asSlice(), true)?;
                        found.push(pkg.asSlice())?;
                    }
                }
            }
        }

        // 2. `require("pkg")` / `import("pkg")` anywhere on the line
        const needles: [2]([]const u8) = ["require(", "import("];
        let ni: usize = 0;
        while (ni < needles.len) : (ni += 1) {
            const needle = needles[ni];
            let search_from: usize = 0;
            while (search_from < line.len) {
                const rel = std.mem.indexOf(u8, line[search_from..], needle) ?? break;
                const start = search_from + rel + needle.len;
                if (spec := extractLeadingQuoted(trimLeadingWs(line[start..]))) {
                    if (pkg := normalizeBareNpmSpecifier(alloc, spec)?) {
                        if (!seen.contains(pkg.asSlice())) {
                            seen.put(pkg.asSlice(), true)?;
                            found.push(pkg.asSlice())?;
                        }
                    }
                }
                search_from = start;
            }
        }
    }
    return found;
}

fn pathExtension(path: []const u8): []const u8 {
    const fname = pathFileName(path);
    if (fname.len == 0) return "";
    let i = fname.len;
    while (i > 0) {
        i -= 1;
        if (fname[i] == '.') {
            if (i == 0) return "";
            return fname[i + 1 ..];
        }
    }
    return "";
}

pub fn isSourceFile(lang: MigrateLang, path: []const u8, include_tests: bool): bool {
    const ext = pathExtension(path);
    const fname = pathFileName(path);
    switch (lang) {
        .Ts, .Js => {
            const valid_ext = std.mem.eql(u8, ext, "ts")
                || std.mem.eql(u8, ext, "tsx")
                || std.mem.eql(u8, ext, "mts")
                || std.mem.eql(u8, ext, "js")
                || std.mem.eql(u8, ext, "mjs")
                || std.mem.eql(u8, ext, "cjs");
            if (!valid_ext
                || std.mem.endsWith(u8, fname, ".d.ts")
                || std.mem.endsWith(u8, fname, ".d.mts")
                || std.mem.endsWith(u8, fname, ".d.cts"))
            {
                return false;
            }
            if (!include_tests
                && (std.mem.endsWith(u8, fname, ".test.ts")
                    || std.mem.endsWith(u8, fname, ".spec.ts")
                    || std.mem.endsWith(u8, fname, ".test.tsx")
                    || std.mem.endsWith(u8, fname, ".spec.tsx")
                    || std.mem.endsWith(u8, fname, ".test.js")
                    || std.mem.endsWith(u8, fname, ".spec.js")
                    || std.mem.endsWith(u8, fname, ".test.mjs")
                    || std.mem.endsWith(u8, fname, ".spec.mjs")
                    || std.mem.endsWith(u8, fname, ".test.cjs")
                    || std.mem.endsWith(u8, fname, ".spec.cjs")))
            {
                return false;
            }
            return true;
        },
        .Rs => return std.mem.eql(u8, ext, "rs") && !std.mem.eql(u8, fname, "build.rs"),
    }
}

pub fn shouldSkipDir(name: []const u8, include_tests: bool): bool {
    if (!include_tests
        && (std.mem.eql(u8, name, "test")
            || std.mem.eql(u8, name, "tests")
            || std.mem.eql(u8, name, "__tests__")))
    {
        return true;
    }
    return std.mem.eql(u8, name, "node_modules")
        || std.mem.eql(u8, name, "target")
        || std.mem.eql(u8, name, ".git")
        || std.mem.eql(u8, name, ".cap")
        || std.mem.eql(u8, name, "dist")
        || std.mem.eql(u8, name, "build")
        || std.mem.eql(u8, name, "benches")
        || std.mem.eql(u8, name, "examples")
        || std.mem.eql(u8, name, "docs")
        || std.mem.eql(u8, name, ".github");
}

fn sortStringListLex(list: *StringList) {
    const p = list.pool.asSlice();
    let sl = list.items.asMutSlice();
    let i: usize = 1;
    while (i < sl.len) : (i += 1) {
        const key = sl[i];
        const key_s = key.slice(p);
        let j = i;
        while (j > 0 && std.mem.order(u8, sl[j - 1].slice(p), key_s) == .gt) {
            sl[j] = sl[j - 1];
            j -= 1;
        }
        sl[j] = key;
    }
}

fn stripRootPrefix(root: []const u8, full: []const u8): []const u8 {
    let r = root;
    while (r.len > 1 && r[r.len - 1] == '/') {
        r = r[0 .. r.len - 1];
    }
    if (std.mem.startsWith(u8, full, r)) {
        let rem = full[r.len..];
        while (rem.len > 0 && rem[0] == '/') {
            rem = rem[1..];
        }
        return rem;
    }
    return full;
}

/// Recursively walk `cur` under `root`, collecting sorted relative source file paths.
pub fn collectSourceFiles(
    alloc: std.mem.Allocator,
    lang: MigrateLang,
    root: []const u8,
    cur: []const u8,
    include_tests: bool,
    acc: *StringList,
): RaiiColError!void {
    const io = std.Io.Threaded.global_single_threaded.io();
    let dir = std.Io.Dir.openDir(.cwd(), io, cur, .{ .iterate = true }) catch return;
    defer dir.close(io);

    let names = StringList.init(alloc);
    let it = dir.iterate();
    while (entry := it.next(io) catch null) {
        names.push(entry.name)?;
    }
    sortStringListLex(&names);

    let i: usize = 0;
    while (i < names.count()) : (i += 1) {
        const ename = names.get(i);
        const full = joinPaths(alloc, cur, ename)?;
        const full_s = full.asSlice();
        if (isDirPath(full_s)) {
            if (shouldSkipDir(ename, include_tests)) continue;
            collectSourceFiles(alloc, lang, root, full_s, include_tests, acc)?;
        } else if (isSourceFile(lang, full_s, include_tests)) {
            const rel = stripRootPrefix(root, full_s);
            if (rel.len > 0) {
                acc.push(rel)?;
            }
        }
    }
}

fn ensureDirAll(alloc: std.mem.Allocator, dir_path: []const u8): RaiiColError!void {
    if (dir_path.len == 0 || std.mem.eql(u8, dir_path, ".") || std.mem.eql(u8, dir_path, "/")) {
        return;
    }
    if (exists(dir_path)) return;
    const par = pathParent(dir_path);
    if (par.len > 0 && !std.mem.eql(u8, par, dir_path) && !exists(par)) {
        ensureDirAll(alloc, par)?;
    }
    mkdir(dir_path);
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

fn replaceExtWithCp(alloc: std.mem.Allocator, rel_path: []const u8): RaiiColError!OwnedBytes {
    const par = pathParent(rel_path);
    const fname = pathFileName(rel_path);
    let stem = fname;
    let i = fname.len;
    while (i > 0) {
        i -= 1;
        if (fname[i] == '.') {
            if (i > 0) stem = fname[0..i];
            break;
        }
    }
    let out = OwnedBytes.init(alloc);
    if (par.len > 0) {
        out.appendSlice(par)?;
        if (!std.mem.endsWith(u8, par, "/")) out.appendByte('/')?;
    }
    out.appendSlice(stem)?;
    out.appendSlice(".cp")?;
    return out;
}

fn firstLineTruncated(alloc: std.mem.Allocator, raw: []const u8, max_bytes: usize): RaiiColError!OwnedBytes {
    const nl = std.mem.indexOfScalar(u8, raw, '\n') ?? raw.len;
    const line = raw[0..nl];
    const cut = if (line.len > max_bytes) max_bytes else line.len;
    return OwnedBytes.fromSlice(alloc, line[0..cut]);
}

// ============================================================================
// Post-Transpile Import Specifier Rewriting via 3-Tier `DepMap`
// ============================================================================

/// Rewrite `import ... from "<spec>"` and `export ... from "<spec>"` lines in transpiled
/// CP source using the project's 3-tier `DepMap` (`cap:*`, `@cap/*`, `cap_modules/<pkg>/src/index.cp`).
pub fn rewriteCpImportsWithDepMap(
    alloc: std.mem.Allocator,
    lang: MigrateLang,
    cp_code: []const u8,
    dep_map: &DepMap,
): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    out.reserve(cp_code.len + 64)?;

    let ls: usize = 0;
    let i: usize = 0;
    while (i <= cp_code.len) : (i += 1) {
        if (i < cp_code.len && cp_code[i] != '\n') continue;
        const has_nl = (i < cp_code.len && cp_code[i] == '\n');
        const raw_line = cp_code[ls..i];
        ls = i + 1;

        const trimmed = trimLeadingWs(raw_line);
        let rewritten = false;

        if (std.mem.startsWith(u8, trimmed, "import ") || std.mem.startsWith(u8, trimmed, "export ")) {
            if (from_pos := std.mem.lastIndexOf(u8, raw_line, " from ")) {
                const after_from = raw_line[from_pos + 6 ..];
                let q_off: usize = 0;
                while (q_off < after_from.len && (after_from[q_off] == ' ' || after_from[q_off] == '\t')) : (q_off += 1) {}
                if (q_off < after_from.len && (after_from[q_off] == '"' || after_from[q_off] == '\'')) {
                    const qch = after_from[q_off];
                    const spec_start_rel = q_off + 1;
                    if (end_rel := std.mem.indexOfScalar(u8, after_from[spec_start_rel..], qch)) {
                        const raw_spec = after_from[spec_start_rel .. spec_start_rel + end_rel];
                        const mapped = rewriteImportSource(alloc, lang, raw_spec, dep_map)?;
                        const abs_spec_start = from_pos + 6 + spec_start_rel;
                        const abs_spec_end = abs_spec_start + end_rel;
                        out.appendSlice(raw_line[0..abs_spec_start])?;
                        out.appendSlice(mapped.asSlice())?;
                        out.appendSlice(raw_line[abs_spec_end..])?;
                        rewritten = true;
                    }
                }
            } else if (std.mem.startsWith(u8, trimmed, "import ")) {
                const lead_len = raw_line.len - trimmed.len;
                const after_imp = trimmed[7..];
                let q_off: usize = 0;
                while (q_off < after_imp.len && (after_imp[q_off] == ' ' || after_imp[q_off] == '\t')) : (q_off += 1) {}
                if (q_off < after_imp.len && (after_imp[q_off] == '"' || after_imp[q_off] == '\'')) {
                    const qch = after_imp[q_off];
                    const spec_start_rel = q_off + 1;
                    if (end_rel := std.mem.indexOfScalar(u8, after_imp[spec_start_rel..], qch)) {
                        const raw_spec = after_imp[spec_start_rel .. spec_start_rel + end_rel];
                        const mapped = rewriteImportSource(alloc, lang, raw_spec, dep_map)?;
                        const abs_spec_start = lead_len + 7 + spec_start_rel;
                        const abs_spec_end = abs_spec_start + end_rel;
                        out.appendSlice(raw_line[0..abs_spec_start])?;
                        out.appendSlice(mapped.asSlice())?;
                        out.appendSlice(raw_line[abs_spec_end..])?;
                        rewritten = true;
                    }
                }
            }
        }

        if (!rewritten) {
            out.appendSlice(raw_line)?;
        }
        if (has_nl) out.appendByte('\n')?;
    }
    return out;
}

// ============================================================================
// In-Process `cpc_cp` Verification & Self-Healing Auto-Fix (`--verify`)
// ============================================================================

/// Fast syntax parse check using `cpc_cp`'s own `lexer` + `parser`.
pub fn checkCpParse(alloc: std.mem.Allocator, cp_code: []const u8): RaiiColError!ParseCheckResult {
    const lex_out = tokenize(alloc, cp_code)?;
    let ast_pool = AstPool.init(alloc);
    let diags = DiagnosticBag.init(alloc);
    let parser = Parser.init(
        alloc, cp_code, lex_out.tokens.asSlice(),
        lex_out.string_pool.asSlice(), &ast_pool, &diags, activeLimits(),
    );
    * = parseModuleWithRecovery(&parser)?;
    if (!diags.hasErrors()) {
        return ParseCheckResult{
            parse_ok: true,
            has_err: false,
            err_brief: OwnedBytes.init(alloc),
        };
    }
    const dpool = diags.pool.asSlice();
    const first = diags.items.items[0];
    let raw_msg = OwnedBytes.init(alloc);
    raw_msg.appendFmt("[{s}] {s}", .{ first.codeText(dpool), first.messageText(dpool) })?;
    const brief = firstLineTruncated(alloc, raw_msg.asSlice(), 120)?;
    return ParseCheckResult{
        parse_ok: false,
        has_err: true,
        err_brief: move brief,
    };
}

/// Full syntax + semantic diagnostic collection using `cpc_cp`'s `lexer` + `parser` + `sema`.
pub fn collectCpDiagnostics(alloc: std.mem.Allocator, cp_code: []const u8): RaiiColError!DiagnosticBag {
    const lex_out = tokenize(alloc, cp_code)?;
    let ast_pool = AstPool.init(alloc);
    let diags = DiagnosticBag.init(alloc);
    let parser = Parser.init(
        alloc, cp_code, lex_out.tokens.asSlice(),
        lex_out.string_pool.asSlice(), &ast_pool, &diags, activeLimits(),
    );
    let module = parseModuleWithRecovery(&parser)?;
    * = analyzeModule(alloc, cp_code, &ast_pool, &module, &diags, false)?;
    diags.markCascades(cp_code);
    return diags;
}

/// Verify a single emitted `.cp` file with `cpc_cp` lexer+parser+sema and iteratively apply
/// mechanical `DiagnosticBag.applyFixes` repairs in-place (up to 3 rounds).
pub fn verifyAndAutofixCpFile(
    alloc: std.mem.Allocator,
    abs_path: []const u8,
    cp_rel_path: []const u8,
): RaiiColError!SingleVerifyResult {
    const raw_opt = readFileOwned(alloc, abs_path);
    if (raw_opt == null) {
        let em = OwnedBytes.init(alloc);
        em.appendFmt("Failed to read {s} for verification", .{abs_path})?;
        return SingleVerifyResult{
            ok: false,
            error_msg: move em,
            cp_rel_path: OwnedBytes.fromSlice(alloc, cp_rel_path)?,
            clean: false,
            initial_errors: 0,
            remaining_errors: 0,
            fixes_applied: 0,
            has_first_error: false,
            first_error: OwnedBytes.init(alloc),
            cp_lines: 0,
            parse_ok: false,
            has_parse_err: false,
            parse_err: OwnedBytes.init(alloc),
        };
    }

    let code_buf = OwnedBytes.fromSlice(alloc, raw_opt.?.asSlice())?;
    let diags = collectCpDiagnostics(alloc, code_buf.asSlice())?;
    const initial_errors = diags.count();
    let fixes_applied: usize = 0;

    if (!diags.isEmpty()) {
        let round: usize = 0;
        let fixed_buf = OwnedBytes.init(alloc);
        while (round < 3) : (round += 1) {
            const applied = diags.applyFixes(code_buf.asSlice(), &fixed_buf)?;
            if (applied == 0 || std.mem.eql(u8, fixed_buf.asSlice(), code_buf.asSlice())) {
                break;
            }
            fixes_applied += applied;
            code_buf.clear();
            code_buf.appendSlice(fixed_buf.asSlice())?;
            diags.~init();
            diags = collectCpDiagnostics(alloc, code_buf.asSlice())?;
            if (diags.isEmpty()) break;
        }
        if (fixes_applied > 0) {
            writeFileSync(abs_path, code_buf.asSlice());
        }
    }

    const remaining_errors = diags.count();
    const clean = (remaining_errors == 0);
    let has_first_err = false;
    let first_err = OwnedBytes.init(alloc);
    if (!diags.isEmpty()) {
        const dpool = diags.pool.asSlice();
        const d0 = diags.items.items[0];
        let raw_fe = OwnedBytes.init(alloc);
        raw_fe.appendFmt("[{s}] {s}", .{ d0.codeText(dpool), d0.messageText(dpool) })?;
        const trunc = firstLineTruncated(alloc, raw_fe.asSlice(), 120)?;
        first_err.appendSlice(trunc.asSlice())?;
        has_first_err = true;
    }

    const cp_lines = countLines(code_buf.asSlice());
    const pchk = checkCpParse(alloc, code_buf.asSlice())?;

    return SingleVerifyResult{
        ok: true,
        error_msg: OwnedBytes.init(alloc),
        cp_rel_path: OwnedBytes.fromSlice(alloc, cp_rel_path)?,
        clean: clean,
        initial_errors: initial_errors,
        remaining_errors: remaining_errors,
        fixes_applied: fixes_applied,
        has_first_error: has_first_err,
        first_error: move first_err,
        cp_lines: cp_lines,
        parse_ok: pchk.parse_ok,
        has_parse_err: pchk.has_err,
        parse_err: OwnedBytes.fromSlice(alloc, pchk.err_brief.asSlice())?,
    };
}

/// Run the `--verify` self-healing loop over every migrated `.cp` file in `summary`,
/// synchronizing each `FileReport`'s `cp_lines`, `parse_ok`, and `parse_err`.
pub fn verifyMigratedFiles(
    alloc: std.mem.Allocator,
    out_dir: []const u8,
    summary: *ProjectMigrateSummary,
): RaiiColError!VerifySummary {
    let vsum = VerifySummary.init(alloc);
    let i: usize = 0;
    while (i < summary.files.len) : (i += 1) {
        const rel_path = OwnedBytes.fromSlice(alloc, summary.text(summary.files.items[i].cp_rel_path))?;
        const abs_path = joinPaths(alloc, out_dir, rel_path.asSlice())?;
        const res = verifyAndAutofixCpFile(alloc, abs_path.asSlice(), rel_path.asSlice())?;

        summary.files.items[i].cp_lines = res.cp_lines;
        summary.files.items[i].parse_ok = res.parse_ok;
        summary.files.items[i].has_parse_err = res.has_parse_err;
        if (res.has_parse_err) {
            summary.files.items[i].parse_err = internDeps(&summary.pool, res.parse_err.asSlice())?;
        } else {
            summary.files.items[i].parse_err = StrSlice{};
        }

        if (res.clean) vsum.clean_files += 1;
        if (res.fixes_applied > 0) {
            vsum.auto_fixed_files += 1;
            vsum.total_fixes_applied += res.fixes_applied;
        }

        const rel_sl = internDeps(&vsum.pool, res.cp_rel_path.asSlice())?;
        const fe_sl = if (res.has_first_error) internDeps(&vsum.pool, res.first_error.asSlice())? else StrSlice{};
        vsum.file_results.push(FileVerifyReport{
            cp_rel_path: rel_sl,
            clean: res.clean,
            initial_errors: res.initial_errors,
            remaining_errors: res.remaining_errors,
            fixes_applied: res.fixes_applied,
            has_first_error: res.has_first_error,
            first_error: fe_sl,
        })?;
    }
    vsum.total_files = vsum.file_results.len;
    return vsum;
}

// ============================================================================
// Recursive 3-Tier Project Migration Engine
// ============================================================================

fn recordResolvedDep(
    summary: *ProjectMigrateSummary,
    dep_map: *DepMap,
    orig_name: []const u8,
    orig_version: []const u8,
    is_dev: bool,
    kind: DepTierKind,
    primary: []const u8,
    secondary: []const u8,
    detail: []const u8,
    file_count: usize,
): RaiiColError!void {
    dep_map.put(orig_name, kind, primary, secondary, detail, file_count)?;
    summary.addDep(orig_name, orig_version, is_dev, kind, primary, secondary, detail, file_count)?;
}

fn migrateProjectRecursive(
    alloc: std.mem.Allocator,
    lang: MigrateLang,
    src_dir: []const u8,
    out_dir: []const u8,
    root_cap_modules_dir: []const u8,
    recursive_deps: bool,
    depth: usize,
    max_depth: usize,
    verify: bool,
    include_tests: bool,
    registry_path_opt: ([]const u8)?,
    visited: *ManagedStringMap<bool>,
): RaiiColError!MigrateReport {
    if (!pathExists(src_dir)) {
        let em = OwnedBytes.init(alloc);
        em.appendFmt("Source path does not exist: {s}", .{src_dir})?;
        return MigrateReport.fail(alloc, lang, src_dir, out_dir, em.asSlice());
    }

    const is_single_file = isFilePath(src_dir);
    const explicit_out_file = is_single_file && std.mem.endsWith(u8, out_dir, ".cp");

    let effective_out_dir = OwnedBytes.init(alloc);
    if (explicit_out_file) {
        const par = pathParent(out_dir);
        effective_out_dir.appendSlice(if (par.len > 0) par else ".")?;
    } else {
        effective_out_dir.appendSlice(out_dir)?;
    }

    let manifest_dir = OwnedBytes.init(alloc);
    if (is_single_file) {
        const par = pathParent(src_dir);
        manifest_dir.appendSlice(if (par.len > 0) par else ".")?;
    } else {
        manifest_dir.appendSlice(src_dir)?;
    }

    ensureDirAll(alloc, effective_out_dir.asSlice())?;

    // Load global registry index once for Tier 1/2 zero-download deduplication
    const default_reg_path = locateDefaultRegistryPath(alloc)?;
    const reg_path = registry_path_opt ?? default_reg_path.asSlice();
    const global_reg = RegistryIndex.loadFromFile(alloc, reg_path)?;

    // 1. Parse manifest & build 3-tier dependency map
    let dep_map = DepMap.init(alloc);
    let report = MigrateReport.init(alloc, "", "0.1.0", lang, src_dir, effective_out_dir.asSlice())?;

    switch (lang) {
        .Ts, .Js => {
            const parsed = parsePackageJsonDeps(alloc, manifest_dir.asSlice())?;
            report.summary.project_name.clear();
            report.summary.project_name.appendSlice(parsed.name.asSlice())?;
            report.summary.version.clear();
            report.summary.version.appendSlice(parsed.version.asSlice())?;

            let raw_deps = RawNpmDepList.init(alloc);
            let seen_dep_names = ManagedStringMap<bool>.init(alloc);

            let pi: usize = 0;
            while (pi < parsed.deps.len) : (pi += 1) {
                const d = parsed.deps.items[pi];
                const dn = parsed.text(d.name);
                const dv = parsed.text(d.version);
                if (!seen_dep_names.contains(dn)) {
                    seen_dep_names.put(dn, true)?;
                    raw_deps.push(dn, dv, d.is_dev)?;
                }
            }

            // Scan source files for bare npm imports (essential for standalone single-file migrations)
            if (is_single_file) {
                if (src_content := readFileOwned(alloc, src_dir)) {
                    const bare = extractBareNpmImportsFromSource(alloc, src_content.asSlice())?;
                    let bi: usize = 0;
                    while (bi < bare.count()) : (bi += 1) {
                        const pkg = bare.get(bi);
                        if (!seen_dep_names.contains(pkg)) {
                            seen_dep_names.put(pkg, true)?;
                            raw_deps.push(pkg, "latest", false)?;
                        }
                    }
                }
            } else {
                let scan_files = StringList.init(alloc);
                const sub_src = joinPaths(alloc, src_dir, "src")?;
                const scan_root = if (isDirPath(sub_src.asSlice()) && !include_tests) sub_src.asSlice() else src_dir;
                collectSourceFiles(alloc, lang, src_dir, scan_root, include_tests, &scan_files)?;
                let si: usize = 0;
                while (si < scan_files.count()) : (si += 1) {
                    const abs_f = joinPaths(alloc, src_dir, scan_files.get(si))?;
                    if (src_content := readFileOwned(alloc, abs_f.asSlice())) {
                        const bare = extractBareNpmImportsFromSource(alloc, src_content.asSlice())?;
                        let bi: usize = 0;
                        while (bi < bare.count()) : (bi += 1) {
                            const pkg = bare.get(bi);
                            if (!seen_dep_names.contains(pkg)) {
                                seen_dep_names.put(pkg, true)?;
                                raw_deps.push(pkg, "latest", false)?;
                            }
                        }
                    }
                }
            }

            let di: usize = 0;
            while (di < raw_deps.items.len) : (di += 1) {
                const dep_rec = raw_deps.items.items[di];
                const dname = raw_deps.text(dep_rec.name);
                const dver = raw_deps.text(dep_rec.version);
                const is_dev = dep_rec.is_dev;

                if (t := resolveBuiltinOrOfficial(alloc, lang, dname)?) {
                    recordResolvedDep(
                        &report.summary, &dep_map, dname, dver, is_dev,
                        t.kind, t.primary.asSlice(), t.secondary.asSlice(), t.detail.asSlice(), t.file_count,
                    )?;
                } else if (existing := global_reg.lookup(dname)) {
                    const target_s = global_reg.text(existing.cp_target);
                    const kind_s = global_reg.text(existing.kind);
                    if (std.mem.eql(u8, kind_s, "stdlib")) {
                        let rsn = OwnedBytes.init(alloc);
                        rsn.appendFmt("命中全局注册表内置标准库 ({s})", .{target_s})?;
                        recordResolvedDep(
                            &report.summary, &dep_map, dname, dver, is_dev,
                            DepTierKind.Builtin, target_s, "", rsn.asSlice(), 0,
                        )?;
                    } else {
                        let rsn = OwnedBytes.init(alloc);
                        rsn.appendFmt("命中 packages/registry.json 已有生态包 ({s})，零下载直接复用", .{target_s})?;
                        recordResolvedDep(
                            &report.summary, &dep_map, dname, dver, is_dev,
                            DepTierKind.OfficialPkg, target_s, dver, rsn.asSlice(), 0,
                        )?;
                    }
                } else if (!is_dev && recursive_deps && depth < max_depth) {
                    if (local_dep_src := locateLocalDepSource(alloc, lang, manifest_dir.asSlice(), dname, null)?) {
                        const safe_name = sanitizePkgDirName(alloc, dname)?;
                        const dep_out = joinPaths(alloc, root_cap_modules_dir, safe_name.asSlice())?;
                        let out_rel = OwnedBytes.init(alloc);
                        out_rel.appendFmt("cap_modules/{s}", .{safe_name.asSlice()})?;

                        if (!visited.contains(dname)) {
                            visited.put(dname, true)?;
                            const sub = migrateProjectRecursive(
                                alloc, lang, local_dep_src.asSlice(), dep_out.asSlice(),
                                root_cap_modules_dir, recursive_deps, depth + 1, max_depth,
                                verify, false, registry_path_opt, visited,
                            )?;
                            if (sub.ok) {
                                * = report.summary.converted_dep_pkgs.pushUnique(dname)?;
                                recordResolvedDep(
                                    &report.summary, &dep_map, dname, dver, is_dev,
                                    DepTierKind.RecursiveConverted,
                                    safe_name.asSlice(), out_rel.asSlice(),
                                    local_dep_src.asSlice(), sub.summary.files.len,
                                )?;
                            } else {
                                let rsn = OwnedBytes.init(alloc);
                                rsn.appendFmt("递归转换失败: {s}", .{sub.error_msg.asSlice()})?;
                                recordResolvedDep(
                                    &report.summary, &dep_map, dname, dver, is_dev,
                                    DepTierKind.PendingManual, "", "", rsn.asSlice(), 0,
                                )?;
                            }
                        } else {
                            recordResolvedDep(
                                &report.summary, &dep_map, dname, dver, is_dev,
                                DepTierKind.RecursiveConverted,
                                safe_name.asSlice(), out_rel.asSlice(),
                                local_dep_src.asSlice(), 0,
                            )?;
                        }
                    } else {
                        const lookup_res = checkRegistryBeforeImport(alloc, reg_path, dname)?;
                        if (lookup_res.already_existed) {
                            const is_std = std.mem.eql(u8, lookup_res.kind.asSlice(), "stdlib");
                            recordResolvedDep(
                                &report.summary, &dep_map, dname, dver, is_dev,
                                if (is_std) DepTierKind.Builtin else DepTierKind.OfficialPkg,
                                lookup_res.cp_target.asSlice(),
                                if (is_std) "" else dver,
                                "命中注册表去重索引",
                                0,
                            )?;
                        } else {
                            let rsn = OwnedBytes.init(alloc);
                            rsn.appendFmt("本地无 node_modules 且未在 registry.json 命中 '{s}'；可运行 `cap from -npm {s}` 吸收", .{ dname, dname })?;
                            recordResolvedDep(
                                &report.summary, &dep_map, dname, dver, is_dev,
                                DepTierKind.PendingManual, "", "", rsn.asSlice(), 0,
                            )?;
                        }
                    }
                } else {
                    const rsn: []const u8 = if (is_dev)
                        "开发期依赖（已由 cap fmt/lint/test/build 工具链替代或按需忽略）"
                    else
                        "超过递归深度或禁用依赖转换";
                    recordResolvedDep(
                        &report.summary, &dep_map, dname, dver, is_dev,
                        DepTierKind.PendingManual, "", "", rsn, 0,
                    )?;
                }
            }
        },
        .Rs => {
            const manifest = parseCargoTomlDeps(alloc, manifest_dir.asSlice())?;
            report.summary.project_name.clear();
            report.summary.project_name.appendSlice(manifest.project_name.asSlice())?;
            report.summary.version.clear();
            report.summary.version.appendSlice(manifest.version.asSlice())?;

            let di: usize = 0;
            while (di < manifest.deps.len) : (di += 1) {
                const dep_rec = manifest.deps.items[di];
                const dname = manifest.text(dep_rec.name);
                const dver = manifest.text(dep_rec.version);
                const is_dev = dep_rec.is_dev;
                const explicit_path: ([]const u8)? = if (dep_rec.has_path) manifest.text(dep_rec.path) else null;

                if (t := resolveBuiltinOrOfficial(alloc, lang, dname)?) {
                    recordResolvedDep(
                        &report.summary, &dep_map, dname, dver, is_dev,
                        t.kind, t.primary.asSlice(), t.secondary.asSlice(), t.detail.asSlice(), t.file_count,
                    )?;
                } else if (existing := global_reg.lookup(dname)) {
                    const target_s = global_reg.text(existing.cp_target);
                    const kind_s = global_reg.text(existing.kind);
                    if (std.mem.eql(u8, kind_s, "stdlib")) {
                        let rsn = OwnedBytes.init(alloc);
                        rsn.appendFmt("命中全局注册表内置标准库 ({s})", .{target_s})?;
                        recordResolvedDep(
                            &report.summary, &dep_map, dname, dver, is_dev,
                            DepTierKind.Builtin, target_s, "", rsn.asSlice(), 0,
                        )?;
                    } else {
                        let rsn = OwnedBytes.init(alloc);
                        rsn.appendFmt("命中 packages/registry.json 已有生态包 ({s})，零下载直接复用", .{target_s})?;
                        recordResolvedDep(
                            &report.summary, &dep_map, dname, dver, is_dev,
                            DepTierKind.OfficialPkg, target_s, dver, rsn.asSlice(), 0,
                        )?;
                    }
                } else if (!is_dev && recursive_deps && depth < max_depth) {
                    if (local_dep_src := locateLocalDepSource(alloc, lang, manifest_dir.asSlice(), dname, explicit_path)?) {
                        const safe_name = sanitizePkgDirName(alloc, dname)?;
                        const dep_out = joinPaths(alloc, root_cap_modules_dir, safe_name.asSlice())?;
                        let out_rel = OwnedBytes.init(alloc);
                        out_rel.appendFmt("cap_modules/{s}", .{safe_name.asSlice()})?;

                        if (!visited.contains(dname)) {
                            visited.put(dname, true)?;
                            const sub = migrateProjectRecursive(
                                alloc, lang, local_dep_src.asSlice(), dep_out.asSlice(),
                                root_cap_modules_dir, recursive_deps, depth + 1, max_depth,
                                verify, false, registry_path_opt, visited,
                            )?;
                            if (sub.ok) {
                                * = report.summary.converted_dep_pkgs.pushUnique(dname)?;
                                recordResolvedDep(
                                    &report.summary, &dep_map, dname, dver, is_dev,
                                    DepTierKind.RecursiveConverted,
                                    safe_name.asSlice(), out_rel.asSlice(),
                                    local_dep_src.asSlice(), sub.summary.files.len,
                                )?;
                            } else {
                                let rsn = OwnedBytes.init(alloc);
                                rsn.appendFmt("递归转换失败: {s}", .{sub.error_msg.asSlice()})?;
                                recordResolvedDep(
                                    &report.summary, &dep_map, dname, dver, is_dev,
                                    DepTierKind.PendingManual, "", "", rsn.asSlice(), 0,
                                )?;
                            }
                        } else {
                            recordResolvedDep(
                                &report.summary, &dep_map, dname, dver, is_dev,
                                DepTierKind.RecursiveConverted,
                                safe_name.asSlice(), out_rel.asSlice(),
                                local_dep_src.asSlice(), 0,
                            )?;
                        }
                    } else {
                        recordResolvedDep(
                            &report.summary, &dep_map, dname, dver, is_dev,
                            DepTierKind.PendingManual, "", "",
                            "未在本地 workspace/vendor/cargo 缓存找到源码；执行 `cargo vendor` 后重跑 `cap from -rs` 可自动递归转换",
                            0,
                        )?;
                    }
                } else {
                    const rsn: []const u8 = if (is_dev)
                        "开发/测试依赖（已由 cap test 工具链替代）"
                    else
                        "超过递归深度或禁用依赖转换";
                    recordResolvedDep(
                        &report.summary, &dep_map, dname, dver, is_dev,
                        DepTierKind.PendingManual, "", "", rsn, 0,
                    )?;
                }
            }
        },
    }

    // 2. Collect and transpile all source files preserving directory layout
    if (is_single_file) {
        const src_opt = readFileOwned(alloc, src_dir);
        if (src_opt == null) {
            let em = OwnedBytes.init(alloc);
            em.appendFmt("Failed to read {s}", .{src_dir})?;
            return MigrateReport.fail(alloc, lang, src_dir, out_dir, em.asSlice());
        }
        const source = src_opt.?.asSlice();
        const orig_lines = countLines(source);
        const fname = pathFileName(src_dir);
        const rel_str = if (fname.len > 0) fname else "index.ts";

        let cp_rel = OwnedBytes.init(alloc);
        if (explicit_out_file) {
            const ofn = pathFileName(out_dir);
            cp_rel.appendSlice(if (ofn.len > 0) ofn else "output.cp")?;
        } else {
            const r = replaceExtWithCp(alloc, rel_str)?;
            cp_rel.appendSlice(r.asSlice())?;
        }

        let cp_code = OwnedBytes.init(alloc);
        let todo_count: usize = 0;
        let notes_list = StringList.init(alloc);

        switch (lang) {
            .Ts, .Js => {
                let call_sites = ProjectCallSiteIndex.init(alloc);
                let eff_buf = OwnedBytes.init(alloc);
                if (lang == MigrateLang.Js || isJsFilePath(rel_str)) {
                    call_sites.collectFromSource(source)?;
                    const prep = preprocessJsToTypedTs(alloc, source, src_dir, &call_sites)?;
                    if (note := prep.stats.summaryNote(alloc)?) {
                        notes_list.push(note.asSlice())?;
                    }
                    eff_buf.appendSlice(prep.typed_ts.asSlice())?;
                } else {
                    eff_buf.appendSlice(source)?;
                }
                const res = transpileTsToCp(alloc, eff_buf.asSlice(), rel_str)?;
                const rw = rewriteCpImportsWithDepMap(alloc, lang, res.cp_code.asSlice(), &dep_map)?;
                cp_code.appendSlice(rw.asSlice())?;
                todo_count = res.todo_count;
                let ni: usize = 0;
                while (ni < res.opt_notes.count()) : (ni += 1) {
                    notes_list.push(res.opt_notes.get(ni))?;
                }
            },
            .Rs => {
                const res = transpileRustToCp(alloc, source, rel_str)?;
                const rw = rewriteCpImportsWithDepMap(alloc, lang, res.cp_code.asSlice(), &dep_map)?;
                cp_code.appendSlice(rw.asSlice())?;
                todo_count = res.todo_count;
                let ni: usize = 0;
                while (ni < res.opt_notes.count()) : (ni += 1) {
                    notes_list.push(res.opt_notes.get(ni))?;
                }
            },
        }

        const cp_lines = countLines(cp_code.asSlice());
        const pchk = checkCpParse(alloc, cp_code.asSlice())?;
        const abs_out = joinPaths(alloc, effective_out_dir.asSlice(), cp_rel.asSlice())?;
        const par = pathParent(abs_out.asSlice());
        if (par.len > 0) ensureDirAll(alloc, par)?;
        writeFileSync(abs_out.asSlice(), cp_code.asSlice());

        let note_slices = ManagedVec<[]const u8>.init(alloc);
        let nk: usize = 0;
        while (nk < notes_list.count()) : (nk += 1) {
            note_slices.push(notes_list.get(nk))?;
        }
        const pe_opt: ([]const u8)? = if (pchk.has_err) pchk.err_brief.asSlice() else null;
        report.summary.addFileReport(
            rel_str, cp_rel.asSlice(), orig_lines, cp_lines,
            pchk.parse_ok, pe_opt, todo_count, note_slices.asSlice(),
        )?;
    } else {
        let rel_files = StringList.init(alloc);
        const sub_src = joinPaths(alloc, src_dir, "src")?;
        const scan_root = if (isDirPath(sub_src.asSlice()) && !include_tests) sub_src.asSlice() else src_dir;
        collectSourceFiles(alloc, lang, src_dir, scan_root, include_tests, &rel_files)?;

        // Pre-pass: collect cross-file TS & JS call-site argument types for TS <-> JS propagation
        let call_sites = ProjectCallSiteIndex.init(alloc);
        if (lang == MigrateLang.Ts || lang == MigrateLang.Js) {
            let ci: usize = 0;
            while (ci < rel_files.count()) : (ci += 1) {
                const abs_src = joinPaths(alloc, src_dir, rel_files.get(ci))?;
                if (s := readFileOwned(alloc, abs_src.asSlice())) {
                    call_sites.collectFromSource(s.asSlice())?;
                }
            }
        }

        let fi: usize = 0;
        while (fi < rel_files.count()) : (fi += 1) {
            const rel_str = rel_files.get(fi);
            const abs_src = joinPaths(alloc, src_dir, rel_str)?;
            const src_opt = readFileOwned(alloc, abs_src.asSlice());
            if (src_opt == null) continue;
            const source = src_opt.?.asSlice();
            const orig_lines = countLines(source);
            const cp_rel = replaceExtWithCp(alloc, rel_str)?;

            let cp_code = OwnedBytes.init(alloc);
            let todo_count: usize = 0;
            let notes_list = StringList.init(alloc);

            switch (lang) {
                .Ts, .Js => {
                    let eff_buf = OwnedBytes.init(alloc);
                    if (lang == MigrateLang.Js || isJsFilePath(rel_str)) {
                        const prep = preprocessJsToTypedTs(alloc, source, abs_src.asSlice(), &call_sites)?;
                        if (note := prep.stats.summaryNote(alloc)?) {
                            notes_list.push(note.asSlice())?;
                        }
                        eff_buf.appendSlice(prep.typed_ts.asSlice())?;
                    } else {
                        eff_buf.appendSlice(source)?;
                    }
                    const res = transpileTsToCp(alloc, eff_buf.asSlice(), rel_str)?;
                    const rw = rewriteCpImportsWithDepMap(alloc, lang, res.cp_code.asSlice(), &dep_map)?;
                    cp_code.appendSlice(rw.asSlice())?;
                    todo_count = res.todo_count;
                    let ni: usize = 0;
                    while (ni < res.opt_notes.count()) : (ni += 1) {
                        notes_list.push(res.opt_notes.get(ni))?;
                    }
                },
                .Rs => {
                    const res = transpileRustToCp(alloc, source, rel_str)?;
                    const rw = rewriteCpImportsWithDepMap(alloc, lang, res.cp_code.asSlice(), &dep_map)?;
                    cp_code.appendSlice(rw.asSlice())?;
                    todo_count = res.todo_count;
                    let ni: usize = 0;
                    while (ni < res.opt_notes.count()) : (ni += 1) {
                        notes_list.push(res.opt_notes.get(ni))?;
                    }
                },
            }

            const cp_lines = countLines(cp_code.asSlice());
            const pchk = checkCpParse(alloc, cp_code.asSlice())?;
            const abs_out = joinPaths(alloc, effective_out_dir.asSlice(), cp_rel.asSlice())?;
            const par = pathParent(abs_out.asSlice());
            if (par.len > 0) ensureDirAll(alloc, par)?;
            writeFileSync(abs_out.asSlice(), cp_code.asSlice());

            let note_slices = ManagedVec<[]const u8>.init(alloc);
            let nk: usize = 0;
            while (nk < notes_list.count()) : (nk += 1) {
                note_slices.push(notes_list.get(nk))?;
            }
            const pe_opt: ([]const u8)? = if (pchk.has_err) pchk.err_brief.asSlice() else null;
            report.summary.addFileReport(
                rel_str, cp_rel.asSlice(), orig_lines, cp_lines,
                pchk.parse_ok, pe_opt, todo_count, note_slices.asSlice(),
            )?;
        }
    }

    // Optional `--verify` self-healing pass using `cpc_cp`'s own lexer+parser+sema
    if (verify) {
        const vsum = verifyMigratedFiles(alloc, effective_out_dir.asSlice(), &report.summary)?;
        report.verify.~init();
        report.verify = move vsum;
        report.has_verify = true;
    }

    // 3. Emit standalone `cap.json` and `migrate.md`
    const cap_json = generateCapJson(alloc, &report.summary)?;
    const cap_json_path = joinPaths(alloc, effective_out_dir.asSlice(), "cap.json")?;
    writeFileSync(cap_json_path.asSlice(), cap_json.asSlice());

    const migrate_md = generateMigrateMd(alloc, &report.summary)?;
    const migrate_md_path = joinPaths(alloc, effective_out_dir.asSlice(), "migrate.md")?;
    writeFileSync(migrate_md_path.asSlice(), migrate_md.asSlice());

    return report;
}

/// Top-level entry point for `cap from -ts/-js/-rs` project or single-file migration.
pub fn runMigrate(alloc: std.mem.Allocator, opts: MigrateOptions): RaiiColError!MigrateReport {
    let cap_modules_dir = OwnedBytes.init(alloc);
    if (isFilePath(opts.src_dir) && std.mem.endsWith(u8, opts.out_dir, ".cp")) {
        const par = pathParent(opts.out_dir);
        const base = if (par.len > 0) par else ".";
        const cm = joinPaths(alloc, base, "cap_modules")?;
        cap_modules_dir.appendSlice(cm.asSlice())?;
    } else {
        const cm = joinPaths(alloc, opts.out_dir, "cap_modules")?;
        cap_modules_dir.appendSlice(cm.asSlice())?;
    }

    let visited = ManagedStringMap<bool>.init(alloc);
    return migrateProjectRecursive(
        alloc,
        opts.lang,
        opts.src_dir,
        opts.out_dir,
        cap_modules_dir.asSlice(),
        opts.recursive_deps,
        0,
        opts.max_depth,
        opts.verify,
        opts.include_tests,
        opts.registry_path,
        &visited,
    );
}
