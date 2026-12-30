// cpc_cp/src/migrate/deps.cp
// 1:1 lossless port of cpc/src/migrate/deps.rs (Part 1: Core Data Types,
// `package.json` Dependency Parser, and Lightweight TOML / `Cargo.toml` Parser
// with Workspace Inheritance).
// Companion Tier 1/2/3 resolution, import rewriting, `cap.json` & `migrate.md`
// generators live in `deps_resolve.cp`.
// 100% Safe CP + Strict-RAII (0 manual allocators, 0 `std.fs.cwd()`).

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { StrSlice } from "../diagnostic.cp";
import {
    StringList,
    isFilePath, pathParent, pathFileName, joinPaths, readFileOwned
} from "../resolver.cp";

// ============================================================================
// Core Source Language & Migration Summary Types
// ============================================================================

/// Source project language kind.
pub enum SourceLang: u8 {
    Ts,
    Js,
    Rs,

    pub fn displayName(): []const u8 {
        return switch (_) {
            .Ts => "TypeScript / JavaScript",
            .Js => "JavaScript / ESM / CJS",
            .Rs => "Rust",
        };
    }

    pub fn shortFlag(): []const u8 {
        return switch (_) {
            .Ts => "-ts",
            .Js => "-js",
            .Rs => "-rs",
        };
    }
}

/// Three-tier dependency classification kind.
pub enum DepTierKind: u8 {
    Builtin,
    OfficialPkg,
    RecursiveConverted,
    PendingManual,
}

/// Compact POD tier payload referencing `pool` via `StrSlice`.
pub struct DepTier {
    pub kind: DepTierKind = DepTierKind.PendingManual,
    /// `cap_mod` for Builtin, `pkg_name` for OfficialPkg / RecursiveConverted
    pub primary: StrSlice = StrSlice{},
    /// `version` for OfficialPkg, `out_rel_dir` for RecursiveConverted
    pub secondary: StrSlice = StrSlice{},
    /// `reason` for Builtin / OfficialPkg / PendingManual, `src_dir` for RecursiveConverted
    pub detail: StrSlice = StrSlice{},
    pub file_count: usize = 0,
}

/// Owned standalone tier result returned by `resolveBuiltinOrOfficial`.
pub struct ResolvedTier {
    pub kind: DepTierKind = DepTierKind.PendingManual,
    pub primary: OwnedBytes,
    pub secondary: OwnedBytes,
    pub detail: OwnedBytes,
    pub file_count: usize = 0,

    pub static fn makeBuiltin(alloc: std.mem.Allocator, cap_mod: []const u8, reason: []const u8): RaiiColError!ResolvedTier {
        return ResolvedTier{
            kind: DepTierKind.Builtin,
            primary: OwnedBytes.fromSlice(alloc, cap_mod)?,
            secondary: OwnedBytes.init(alloc),
            detail: OwnedBytes.fromSlice(alloc, reason)?,
            file_count: 0,
        };
    }

    pub static fn makeOfficial(
        alloc: std.mem.Allocator,
        pkg_name: []const u8,
        version: []const u8,
        reason: []const u8,
    ): RaiiColError!ResolvedTier {
        return ResolvedTier{
            kind: DepTierKind.OfficialPkg,
            primary: OwnedBytes.fromSlice(alloc, pkg_name)?,
            secondary: OwnedBytes.fromSlice(alloc, version)?,
            detail: OwnedBytes.fromSlice(alloc, reason)?,
            file_count: 0,
        };
    }

    pub static fn makeRecursive(
        alloc: std.mem.Allocator,
        pkg_name: []const u8,
        out_rel_dir: []const u8,
        src_dir: []const u8,
        file_count: usize,
    ): RaiiColError!ResolvedTier {
        return ResolvedTier{
            kind: DepTierKind.RecursiveConverted,
            primary: OwnedBytes.fromSlice(alloc, pkg_name)?,
            secondary: OwnedBytes.fromSlice(alloc, out_rel_dir)?,
            detail: OwnedBytes.fromSlice(alloc, src_dir)?,
            file_count: file_count,
        };
    }

    pub static fn makePending(alloc: std.mem.Allocator, reason: []const u8): RaiiColError!ResolvedTier {
        return ResolvedTier{
            kind: DepTierKind.PendingManual,
            primary: OwnedBytes.init(alloc),
            secondary: OwnedBytes.init(alloc),
            detail: OwnedBytes.fromSlice(alloc, reason)?,
            file_count: 0,
        };
    }

    ~init() {
        _.primary.~init();
        _.secondary.~init();
        _.detail.~init();
    }
}

/// Single dependency mapping record inside `ProjectMigrateSummary`.
pub struct DepMapping {
    pub orig_name: StrSlice = StrSlice{},
    pub orig_version: StrSlice = StrSlice{},
    pub is_dev: bool = false,
    pub tier: DepTier = DepTier{},
}

/// Per-file migration report record inside `ProjectMigrateSummary`.
pub struct FileReport {
    pub orig_rel_path: StrSlice = StrSlice{},
    pub cp_rel_path: StrSlice = StrSlice{},
    pub orig_lines: usize = 0,
    pub cp_lines: usize = 0,
    pub parse_ok: bool = true,
    pub has_parse_err: bool = false,
    pub parse_err: StrSlice = StrSlice{},
    pub todo_count: usize = 0,
    pub opt_start: u32 = 0,
    pub opt_len: u32 = 0,
}

/// Per-file `--verify` self-healing verification result.
pub struct FileVerifyReport {
    pub cp_rel_path: StrSlice = StrSlice{},
    pub clean: bool = true,
    pub initial_errors: usize = 0,
    pub remaining_errors: usize = 0,
    pub fixes_applied: usize = 0,
    pub has_first_error: bool = false,
    pub first_error: StrSlice = StrSlice{},
}

/// Project-level `--verify` summary.
pub struct VerifySummary {
    pub total_files: usize = 0,
    pub clean_files: usize = 0,
    pub auto_fixed_files: usize = 0,
    pub total_fixes_applied: usize = 0,
    pub file_results: ManagedVec<FileVerifyReport>,
    pub pool: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): VerifySummary {
        return VerifySummary{
            total_files: 0,
            clean_files: 0,
            auto_fixed_files: 0,
            total_fixes_applied: 0,
            file_results: ManagedVec<FileVerifyReport>.init(alloc),
            pool: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.file_results.~init();
        _.pool.~init();
    }

    /// Format standard one-line report: `verified: X/Y clean, Z auto-fixed`
    pub fn formatLine(alloc: std.mem.Allocator): RaiiColError!OwnedBytes {
        let out = OwnedBytes.init(alloc);
        out.appendFmt("verified: {d}/{d} clean, {d} auto-fixed", .{
            _.clean_files,
            _.total_files,
            _.auto_fixed_files,
        })?;
        return out;
    }
}

/// Arena-backed project migration summary used to generate `cap.json` and `migrate.md`.
pub struct ProjectMigrateSummary {
    pub alloc: std.mem.Allocator,
    pub project_name: OwnedBytes,
    pub version: OwnedBytes,
    pub lang: SourceLang = SourceLang.Ts,
    pub src_dir: OwnedBytes,
    pub out_dir: OwnedBytes,
    pub deps: ManagedVec<DepMapping>,
    pub files: ManagedVec<FileReport>,
    pub opt_notes: ManagedVec<StrSlice>,
    pub converted_dep_pkgs: StringList,
    pub pool: OwnedBytes,

    pub static fn init(
        alloc: std.mem.Allocator,
        project_name: []const u8,
        version: []const u8,
        lang: SourceLang,
        src_dir: []const u8,
        out_dir: []const u8,
    ): RaiiColError!ProjectMigrateSummary {
        return ProjectMigrateSummary{
            alloc: alloc,
            project_name: OwnedBytes.fromSlice(alloc, project_name)?,
            version: OwnedBytes.fromSlice(alloc, version)?,
            lang: lang,
            src_dir: OwnedBytes.fromSlice(alloc, src_dir)?,
            out_dir: OwnedBytes.fromSlice(alloc, out_dir)?,
            deps: ManagedVec<DepMapping>.init(alloc),
            files: ManagedVec<FileReport>.init(alloc),
            opt_notes: ManagedVec<StrSlice>.init(alloc),
            converted_dep_pkgs: StringList.init(alloc),
            pool: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.project_name.~init();
        _.version.~init();
        _.src_dir.~init();
        _.out_dir.~init();
        _.deps.~init();
        _.files.~init();
        _.opt_notes.~init();
        _.converted_dep_pkgs.~init();
        _.pool.~init();
    }

    pub fn text(sl: StrSlice): []const u8 {
        return sl.slice(_.pool.asSlice());
    }

    pub fn addDep(
        *_,
        orig_name: []const u8,
        orig_version: []const u8,
        is_dev: bool,
        kind: DepTierKind,
        primary: []const u8,
        secondary: []const u8,
        detail: []const u8,
        file_count: usize,
    ): RaiiColError!void {
        const tier = DepTier{
            kind: kind,
            primary: internDeps(&_.pool, primary)?,
            secondary: internDeps(&_.pool, secondary)?,
            detail: internDeps(&_.pool, detail)?,
            file_count: file_count,
        };
        _.deps.push(DepMapping{
            orig_name: internDeps(&_.pool, orig_name)?,
            orig_version: internDeps(&_.pool, orig_version)?,
            is_dev: is_dev,
            tier: tier,
        })?;
    }

    pub fn addFileReport(
        *_,
        orig_rel_path: []const u8,
        cp_rel_path: []const u8,
        orig_lines: usize,
        cp_lines: usize,
        parse_ok: bool,
        parse_err: ([]const u8)?,
        todo_count: usize,
        notes: []const ([]const u8),
    ): RaiiColError!void {
        const opt_start = _.opt_notes.len as u32;
        let i: usize = 0;
        while (i < notes.len) : (i += 1) {
            _.opt_notes.push(internDeps(&_.pool, notes[i])?)?;
        }
        let has_err = false;
        let err_sl = StrSlice{};
        if (pe := parse_err) {
            has_err = true;
            err_sl = internDeps(&_.pool, pe)?;
        }
        _.files.push(FileReport{
            orig_rel_path: internDeps(&_.pool, orig_rel_path)?,
            cp_rel_path: internDeps(&_.pool, cp_rel_path)?,
            orig_lines: orig_lines,
            cp_lines: cp_lines,
            parse_ok: parse_ok,
            has_parse_err: has_err,
            parse_err: err_sl,
            todo_count: todo_count,
            opt_start: opt_start,
            opt_len: notes.len as u32,
        })?;
    }
}

pub fn internDeps(pool: *OwnedBytes, s: []const u8): RaiiColError!StrSlice {
    if (s.len == 0) return StrSlice{ start: 0, len: 0 };
    const start = pool.len as u32;
    pool.appendSlice(s)?;
    return StrSlice{ start: start, len: s.len as u32 };
}

fn isAsciiSpace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\r' || b == '\n';
}

pub fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isAsciiSpace(s[start])) : (start += 1) {}
    let end = s.len;
    while (end > start && isAsciiSpace(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

fn trimAsciiStart(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isAsciiSpace(s[start])) : (start += 1) {}
    return s[start..];
}

// ============================================================================
// 1. package.json Dependency Parser (TypeScript / JavaScript)
// ============================================================================

pub struct ParsedPkgDep {
    pub name: StrSlice = StrSlice{},
    pub version: StrSlice = StrSlice{},
    pub is_dev: bool = false,
}

pub struct ParsedPackageJson {
    pub name: OwnedBytes,
    pub version: OwnedBytes,
    pub deps: ManagedVec<ParsedPkgDep>,
    pub pool: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, version: []const u8): RaiiColError!ParsedPackageJson {
        return ParsedPackageJson{
            name: OwnedBytes.fromSlice(alloc, name)?,
            version: OwnedBytes.fromSlice(alloc, version)?,
            deps: ManagedVec<ParsedPkgDep>.init(alloc),
            pool: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.name.~init();
        _.version.~init();
        _.deps.~init();
        _.pool.~init();
    }

    pub fn text(sl: StrSlice): []const u8 {
        return sl.slice(_.pool.asSlice());
    }
}

fn skipJsonWs(s: []const u8, pos: usize): usize {
    let i = pos;
    while (i < s.len && isAsciiSpace(s[i])) : (i += 1) {}
    return i;
}

fn parseJsonString(s: []const u8, start_q: usize, out: *OwnedBytes): usize? {
    if (start_q >= s.len || s[start_q] != '"') return null;
    out.clear();
    let i = start_q + 1;
    while (i < s.len) {
        const b = s[i];
        if (b == '\\' && i + 1 < s.len) {
            const nxt = s[i + 1];
            if (nxt == 'n') { out.appendByte('\n') catch return null; }
            else if (nxt == 'r') { out.appendByte('\r') catch return null; }
            else if (nxt == 't') { out.appendByte('\t') catch return null; }
            else { out.appendByte(nxt) catch return null; }
            i += 2;
            continue;
        }
        if (b == '"') return i + 1;
        out.appendByte(b) catch return null;
        i += 1;
    }
    return null;
}

fn skipJsonValue(s: []const u8, start: usize): usize {
    let i = skipJsonWs(s, start);
    if (i >= s.len) return s.len;
    const ch = s[i];
    if (ch == '"') {
        i += 1;
        while (i < s.len) {
            if (s[i] == '\\' && i + 1 < s.len) { i += 2; continue; }
            if (s[i] == '"') return i + 1;
            i += 1;
        }
        return s.len;
    }
    if (ch == '{' || ch == '[') {
        const open_c = ch;
        const close_c: u8 = if (ch == '{') '}' else ']';
        let depth: usize = 1;
        i += 1;
        while (i < s.len && depth > 0) {
            if (s[i] == '"') {
                i = skipJsonValue(s, i);
                continue;
            }
            if (s[i] == open_c) { depth += 1; }
            else if (s[i] == close_c) { depth -= 1; }
            i += 1;
        }
        return i;
    }
    while (i < s.len && s[i] != ',' && s[i] != '}' && s[i] != ']' && !isAsciiSpace(s[i])) : (i += 1) {}
    return i;
}

fn jsonFindField(alloc: std.mem.Allocator, obj: []const u8, target_key: []const u8): ([]const u8)? {
    let i = skipJsonWs(obj, 0);
    if (i >= obj.len || obj[i] != '{') return null;
    i += 1;
    let kbuf = OwnedBytes.init(alloc);
    while (i < obj.len) {
        i = skipJsonWs(obj, i);
        if (i >= obj.len || obj[i] == '}') return null;
        if (obj[i] == ',') { i += 1; continue; }
        if (obj[i] != '"') return null;
        const after_k = parseJsonString(obj, i, &kbuf) ?? return null;
        i = skipJsonWs(obj, after_k);
        if (i >= obj.len || obj[i] != ':') return null;
        i = skipJsonWs(obj, i + 1);
        const val_start = i;
        const val_end = skipJsonValue(obj, val_start);
        if (std.mem.eql(u8, kbuf.asSlice(), target_key)) {
            return obj[val_start..val_end];
        }
        i = val_end;
    }
    return null;
}

fn jsonReadStringField(alloc: std.mem.Allocator, obj: []const u8, key: []const u8): RaiiColError!OwnedBytes? {
    if (raw := jsonFindField(alloc, obj, key)) {
        const t = trimAsciiStart(raw);
        if (t.len >= 2 && t[0] == '"') {
            let out = OwnedBytes.init(alloc);
            if (parseJsonString(t, 0, &out) != null) return out;
        }
    }
    return null;
}

fn parseJsonDepObjectSection(
    alloc: std.mem.Allocator,
    obj_slice: []const u8,
    is_dev: bool,
    out: *ParsedPackageJson,
    seen_idx: *ManagedStringMap<usize>,
): RaiiColError!void {
    let i = skipJsonWs(obj_slice, 0);
    if (i >= obj_slice.len || obj_slice[i] != '{') return;
    i += 1;
    let kbuf = OwnedBytes.init(alloc);
    let vbuf = OwnedBytes.init(alloc);
    while (i < obj_slice.len) {
        i = skipJsonWs(obj_slice, i);
        if (i >= obj_slice.len || obj_slice[i] == '}') break;
        if (obj_slice[i] == ',') { i += 1; continue; }
        if (obj_slice[i] != '"') break;
        const after_k = parseJsonString(obj_slice, i, &kbuf) ?? break;
        i = skipJsonWs(obj_slice, after_k);
        if (i >= obj_slice.len || obj_slice[i] != ':') break;
        i = skipJsonWs(obj_slice, i + 1);
        const val_start = i;
        const val_end = skipJsonValue(obj_slice, val_start);
        const val_raw = trimAscii(obj_slice[val_start..val_end]);
        let ver_str: []const u8 = "*";
        if (val_raw.len >= 2 && val_raw[0] == '"') {
            if (parseJsonString(val_raw, 0, &vbuf) != null) {
                ver_str = trimAscii(vbuf.asSlice());
            }
        }
        const key_s = kbuf.asSlice();
        if (existing_idx := seen_idx.get(key_s)) {
            // Runtime dependency is not overwritten by devDependencies
            if (!out.deps.items[existing_idx].is_dev && is_dev) {
                i = val_end;
                continue;
            }
            out.deps.items[existing_idx].version = internDeps(&out.pool, ver_str)?;
            out.deps.items[existing_idx].is_dev = is_dev;
        } else {
            const idx = out.deps.len;
            seen_idx.put(key_s, idx)?;
            out.deps.push(ParsedPkgDep{
                name: internDeps(&out.pool, key_s)?,
                version: internDeps(&out.pool, ver_str)?,
                is_dev: is_dev,
            })?;
        }
        i = val_end;
    }
}

fn sortParsedPkgDeps(out: *ParsedPackageJson) {
    const p = out.pool.asSlice();
    let items = out.deps.asMutSlice();
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        const key_name = key.name.slice(p);
        let j = i;
        while (j > 0 && std.mem.order(u8, items[j - 1].name.slice(p), key_name) == .gt) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
}

/// Parse `package.json` text directly (testable without disk I/O).
pub fn parsePackageJsonStr(
    alloc: std.mem.Allocator,
    content: []const u8,
    fallback_name: []const u8,
): RaiiColError!ParsedPackageJson {
    let name_buf = OwnedBytes.fromSlice(alloc, fallback_name)?;
    let ver_buf = OwnedBytes.fromSlice(alloc, "0.1.0")?;

    if (n_opt := jsonReadStringField(alloc, content, "name")?) {
        const nt = trimAscii(n_opt.asSlice());
        if (nt.len > 0) {
            name_buf.clear();
            name_buf.appendSlice(nt)?;
        }
    }
    if (v_opt := jsonReadStringField(alloc, content, "version")?) {
        const vt = trimAscii(v_opt.asSlice());
        if (vt.len > 0) {
            ver_buf.clear();
            ver_buf.appendSlice(vt)?;
        }
    }

    let out = ParsedPackageJson.init(alloc, name_buf.asSlice(), ver_buf.asSlice())?;
    let seen = ManagedStringMap<usize>.init(alloc);

    if (sec := jsonFindField(alloc, content, "dependencies")) {
        parseJsonDepObjectSection(alloc, sec, false, &out, &seen)?;
    }
    if (sec := jsonFindField(alloc, content, "peerDependencies")) {
        parseJsonDepObjectSection(alloc, sec, false, &out, &seen)?;
    }
    if (sec := jsonFindField(alloc, content, "devDependencies")) {
        parseJsonDepObjectSection(alloc, sec, true, &out, &seen)?;
    }
    sortParsedPkgDeps(&out);
    return out;
}

/// Parse `src_dir/package.json` dependencies (runtime + peer + dev).
pub fn parsePackageJsonDeps(alloc: std.mem.Allocator, src_dir: []const u8): RaiiColError!ParsedPackageJson {
    const base_name = pathFileName(src_dir);
    const fb = if (base_name.len > 0) base_name else "migrated-ts-project";
    const pkg_path = joinPaths(alloc, src_dir, "package.json")?;
    const content_opt = readFileOwned(alloc, pkg_path.asSlice());
    if (content_buf := content_opt) {
        return parsePackageJsonStr(alloc, content_buf.asSlice(), fb);
    }
    return ParsedPackageJson.init(alloc, fb, "0.1.0");
}

// ============================================================================
// 2. Cargo.toml Lightweight Pure-CP Parser (Workspace + Path Inheritance)
// ============================================================================

pub struct CargoDepEntry {
    pub key: StrSlice = StrSlice{},
    pub has_package_alias: bool = false,
    pub package_alias: StrSlice = StrSlice{},
    pub has_version: bool = false,
    pub version: StrSlice = StrSlice{},
    pub has_path: bool = false,
    pub path: StrSlice = StrSlice{},
    pub workspace: bool = false,
    pub is_dev: bool = false,
}

pub struct ParsedCargoToml {
    pub has_pkg_name: bool = false,
    pub pkg_name: StrSlice = StrSlice{},
    pub has_pkg_version: bool = false,
    pub pkg_version: StrSlice = StrSlice{},
    pub pkg_version_workspace: bool = false,
    pub has_workspace_section: bool = false,
    pub has_ws_version: bool = false,
    pub ws_version: StrSlice = StrSlice{},
    pub ws_deps: ManagedVec<CargoDepEntry>,
    pub deps: ManagedVec<CargoDepEntry>,
    pub ws_dep_map: ManagedStringMap<usize>,
    pub dep_map: ManagedStringMap<usize>,
    pub pool: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): ParsedCargoToml {
        return ParsedCargoToml{
            ws_deps: ManagedVec<CargoDepEntry>.init(alloc),
            deps: ManagedVec<CargoDepEntry>.init(alloc),
            ws_dep_map: ManagedStringMap<usize>.init(alloc),
            dep_map: ManagedStringMap<usize>.init(alloc),
            pool: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.ws_deps.~init();
        _.deps.~init();
        _.ws_dep_map.~init();
        _.dep_map.~init();
        _.pool.~init();
    }

    pub fn text(sl: StrSlice): []const u8 {
        return sl.slice(_.pool.asSlice());
    }

    pub fn getDep(name: []const u8): CargoDepEntry? {
        if (idx := _.dep_map.get(name)) {
            return _.deps.items[idx];
        }
        return null;
    }

    pub fn getWsDep(name: []const u8): CargoDepEntry? {
        if (idx := _.ws_dep_map.get(name)) {
            return _.ws_deps.items[idx];
        }
        return null;
    }
}

pub struct ResolvedCargoDep {
    pub name: StrSlice = StrSlice{},
    pub version: StrSlice = StrSlice{},
    pub is_dev: bool = false,
    pub has_path: bool = false,
    pub path: StrSlice = StrSlice{},
}

pub struct ResolvedCargoManifest {
    pub project_name: OwnedBytes,
    pub version: OwnedBytes,
    pub deps: ManagedVec<ResolvedCargoDep>,
    pub pool: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, ver: []const u8): RaiiColError!ResolvedCargoManifest {
        return ResolvedCargoManifest{
            project_name: OwnedBytes.fromSlice(alloc, name)?,
            version: OwnedBytes.fromSlice(alloc, ver)?,
            deps: ManagedVec<ResolvedCargoDep>.init(alloc),
            pool: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.project_name.~init();
        _.version.~init();
        _.deps.~init();
        _.pool.~init();
    }

    pub fn text(sl: StrSlice): []const u8 {
        return sl.slice(_.pool.asSlice());
    }
}

enum TomlSectionKind: u8 {
    Other,
    Package,
    WorkspacePackage,
    Deps,
    DepSubtable,
    WorkspaceDeps,
    WorkspaceDepSubtable,
}

struct TomlSectionState {
    kind: TomlSectionKind = TomlSectionKind.Other,
    is_dev: bool = false,
    subtable_name: OwnedBytes,

    static fn init(alloc: std.mem.Allocator): TomlSectionState {
        return TomlSectionState{
            kind: TomlSectionKind.Other,
            is_dev: false,
            subtable_name: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.subtable_name.~init();
    }
}

fn stripTomlComment(line: []const u8): []const u8 {
    let in_double = false;
    let in_single = false;
    let i: usize = 0;
    while (i < line.len) {
        const b = line[i];
        if (in_double) {
            if (b == '\\') { i += 2; continue; }
            if (b == '"') in_double = false;
        } else if (in_single) {
            if (b == '\'') in_single = false;
        } else {
            if (b == '"') { in_double = true; }
            else if (b == '\'') { in_single = true; }
            else if (b == '#') { return line[0..i]; }
        }
        i += 1;
    }
    return line;
}

struct DelimDelta {
    brace: i32 = 0,
    bracket: i32 = 0,
}

fn countDelimitersOutsideQuotes(s: []const u8): DelimDelta {
    let in_double = false;
    let in_single = false;
    let d = DelimDelta{};
    let i: usize = 0;
    while (i < s.len) {
        const b = s[i];
        if (in_double) {
            if (b == '\\') { i += 2; continue; }
            if (b == '"') in_double = false;
        } else if (in_single) {
            if (b == '\'') in_single = false;
        } else {
            if (b == '"') { in_double = true; }
            else if (b == '\'') { in_single = true; }
            else if (b == '{') { d.brace += 1; }
            else if (b == '}') { d.brace -= 1; }
            else if (b == '[') { d.bracket += 1; }
            else if (b == ']') { d.bracket -= 1; }
        }
        i += 1;
    }
    return d;
}

fn collectLogicalTomlLines(alloc: std.mem.Allocator, input: []const u8): RaiiColError!StringList {
    let lines = StringList.init(alloc);
    let buf = OwnedBytes.init(alloc);
    let brace_depth: i32 = 0;
    let bracket_depth: i32 = 0;

    let ls: usize = 0;
    let i: usize = 0;
    while (i <= input.len) : (i += 1) {
        if (i == input.len || input[i] == '\n') {
            let le = i;
            if (le > ls && input[le - 1] == '\r') le -= 1;
            const clean = trimAscii(stripTomlComment(input[ls..le]));
            ls = i + 1;
            if (clean.len == 0 && buf.len == 0) continue;

            if (buf.len > 0) buf.appendByte(' ')?;
            buf.appendSlice(clean)?;

            const cur = buf.asSlice();
            const is_section = cur.len > 0 && cur[0] == '['
                && brace_depth == 0 && bracket_depth == 0
                && std.mem.indexOfScalar(u8, cur, '=') == null;
            if (!is_section) {
                const dd = countDelimitersOutsideQuotes(clean);
                brace_depth += dd.brace;
                bracket_depth += dd.bracket;
                if (brace_depth < 0) brace_depth = 0;
                if (bracket_depth < 0) bracket_depth = 0;
            }
            if (brace_depth == 0 && bracket_depth == 0) {
                lines.push(buf.asSlice())?;
                buf.clear();
            }
        }
    }
    if (trimAscii(buf.asSlice()).len > 0) {
        lines.push(buf.asSlice())?;
    }
    return lines;
}

struct KvPair {
    key: []const u8 = &.{},
    val: []const u8 = &.{},
}

fn splitTomlKv(line: []const u8): KvPair? {
    let in_double = false;
    let in_single = false;
    let i: usize = 0;
    while (i < line.len) {
        const b = line[i];
        if (in_double) {
            if (b == '\\') { i += 2; continue; }
            if (b == '"') in_double = false;
        } else if (in_single) {
            if (b == '\'') in_single = false;
        } else {
            if (b == '"') { in_double = true; }
            else if (b == '\'') { in_single = true; }
            else if (b == '=') {
                return KvPair{ key: line[0..i], val: line[i + 1 ..] };
            }
        }
        i += 1;
    }
    return null;
}

fn unquoteTomlKey(raw: []const u8): []const u8 {
    const s = trimAscii(raw);
    if (s.len >= 2 && ((s[0] == '"' && s[s.len - 1] == '"') || (s[0] == '\'' && s[s.len - 1] == '\''))) {
        return s[1 .. s.len - 1];
    }
    return s;
}

fn parseTomlString(alloc: std.mem.Allocator, val: []const u8): RaiiColError!OwnedBytes? {
    const s = trimAscii(val);
    if (s.len >= 2 && s[0] == '"' && s[s.len - 1] == '"') {
        const inner = s[1 .. s.len - 1];
        let out = OwnedBytes.init(alloc);
        let i: usize = 0;
        while (i < inner.len) {
            if (inner[i] == '\\' && i + 1 < inner.len) {
                const nxt = inner[i + 1];
                if (nxt == '"' || nxt == '\\') {
                    out.appendByte(nxt)?;
                    i += 2;
                    continue;
                }
            }
            out.appendByte(inner[i])?;
            i += 1;
        }
        return out;
    }
    if (s.len >= 2 && s[0] == '\'' && s[s.len - 1] == '\'') {
        return OwnedBytes.fromSlice(alloc, s[1 .. s.len - 1])?;
    }
    return null;
}

fn splitDottedDepKey(raw_key: []const u8): KvPair? {
    const t = trimAscii(raw_key);
    if (t.len > 0 && (t[0] == '"' || t[0] == '\'')) {
        const q = t[0];
        const rest = t[1..];
        const end = std.mem.indexOfScalar(u8, rest, q) ?? return null;
        const dep = rest[0..end];
        const after = trimAsciiStart(rest[end + 1 ..]);
        if (!std.mem.startsWith(u8, after, ".")) return null;
        const field = trimAscii(after[1..]);
        if (field.len == 0) return null;
        return KvPair{ key: dep, val: field };
    }
    const dot = std.mem.indexOfScalar(u8, t, '.') ?? return null;
    const dep = trimAscii(t[0..dot]);
    const field = trimAscii(t[dot + 1 ..]);
    if (dep.len == 0 || field.len == 0) return null;
    return KvPair{ key: dep, val: field };
}

fn classifyCargoSection(header: []const u8, state: *TomlSectionState): RaiiColError!void {
    state.subtable_name.clear();
    state.is_dev = false;
    if (std.mem.eql(u8, header, "package")) { state.kind = TomlSectionKind.Package; return; }
    if (std.mem.eql(u8, header, "workspace.package")) { state.kind = TomlSectionKind.WorkspacePackage; return; }
    if (std.mem.eql(u8, header, "dependencies")) { state.kind = TomlSectionKind.Deps; return; }
    if (std.mem.eql(u8, header, "dev-dependencies")) { state.kind = TomlSectionKind.Deps; state.is_dev = true; return; }
    if (std.mem.eql(u8, header, "workspace.dependencies")) { state.kind = TomlSectionKind.WorkspaceDeps; return; }

    if (std.mem.startsWith(u8, header, "dependencies.")) {
        state.kind = TomlSectionKind.DepSubtable;
        state.subtable_name.appendSlice(unquoteTomlKey(header["dependencies.".len..]))?;
        return;
    }
    if (std.mem.startsWith(u8, header, "dev-dependencies.")) {
        state.kind = TomlSectionKind.DepSubtable;
        state.is_dev = true;
        state.subtable_name.appendSlice(unquoteTomlKey(header["dev-dependencies.".len..]))?;
        return;
    }
    if (std.mem.startsWith(u8, header, "workspace.dependencies.")) {
        state.kind = TomlSectionKind.WorkspaceDepSubtable;
        state.subtable_name.appendSlice(unquoteTomlKey(header["workspace.dependencies.".len..]))?;
        return;
    }
    if (std.mem.startsWith(u8, header, "target.")) {
        if (std.mem.endsWith(u8, header, ".dependencies")) {
            state.kind = TomlSectionKind.Deps;
            return;
        }
        if (std.mem.endsWith(u8, header, ".dev-dependencies")) {
            state.kind = TomlSectionKind.Deps;
            state.is_dev = true;
            return;
        }
        if (idx := std.mem.lastIndexOf(u8, header, ".dependencies.")) {
            state.kind = TomlSectionKind.DepSubtable;
            state.subtable_name.appendSlice(unquoteTomlKey(header[idx + ".dependencies.".len ..]))?;
            return;
        }
        if (idx := std.mem.lastIndexOf(u8, header, ".dev-dependencies.")) {
            state.kind = TomlSectionKind.DepSubtable;
            state.is_dev = true;
            state.subtable_name.appendSlice(unquoteTomlKey(header[idx + ".dev-dependencies.".len ..]))?;
            return;
        }
    }
    state.kind = TomlSectionKind.Other;
}

fn applyDepField(
    alloc: std.mem.Allocator,
    pool: *OwnedBytes,
    entry: *CargoDepEntry,
    field: []const u8,
    val: []const u8,
): RaiiColError!void {
    const f = trimAscii(field);
    if (std.mem.eql(u8, f, "version")) {
        if (s := parseTomlString(alloc, val)?) {
            entry.has_version = true;
            entry.version = internDeps(pool, s.asSlice())?;
        }
    } else if (std.mem.eql(u8, f, "path")) {
        if (s := parseTomlString(alloc, val)?) {
            entry.has_path = true;
            entry.path = internDeps(pool, s.asSlice())?;
        }
    } else if (std.mem.eql(u8, f, "package")) {
        if (s := parseTomlString(alloc, val)?) {
            entry.has_package_alias = true;
            entry.package_alias = internDeps(pool, s.asSlice())?;
        }
    } else if (std.mem.eql(u8, f, "workspace")) {
        if (std.mem.eql(u8, trimAscii(val), "true")) {
            entry.workspace = true;
        }
    }
}

fn applyInlineTableToDep(
    alloc: std.mem.Allocator,
    pool: *OwnedBytes,
    entry: *CargoDepEntry,
    val: []const u8,
): RaiiColError!void {
    const t = trimAscii(val);
    const inner = if (t.len >= 2 && t[0] == '{' && t[t.len - 1] == '}') t[1 .. t.len - 1] else t;

    let start: usize = 0;
    let in_double = false;
    let in_single = false;
    let depth: i32 = 0;
    let i: usize = 0;
    while (i <= inner.len) : (i += 1) {
        let is_split = i == inner.len;
        if (i < inner.len) {
            const b = inner[i];
            if (in_double) {
                if (b == '\\' && i + 1 < inner.len) { i += 1; continue; }
                if (b == '"') in_double = false;
            } else if (in_single) {
                if (b == '\'') in_single = false;
            } else {
                if (b == '"') { in_double = true; }
                else if (b == '\'') { in_single = true; }
                else if (b == '{' || b == '[') { depth += 1; }
                else if (b == '}' || b == ']') { depth -= 1; }
                else if (b == ',' && depth == 0) { is_split = true; }
            }
        }
        if (is_split) {
            const part = trimAscii(inner[start..i]);
            if (kv := splitTomlKv(part)) {
                applyDepField(alloc, pool, entry, unquoteTomlKey(kv.key), trimAscii(kv.val))?;
            }
            start = i + 1;
        }
    }
}

fn inlineTableHasWorkspaceTrue(val: []const u8): bool {
    const t = trimAscii(val);
    const inner = if (t.len >= 2 && t[0] == '{' && t[t.len - 1] == '}') t[1 .. t.len - 1] else t;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= inner.len) : (i += 1) {
        if (i == inner.len || inner[i] == ',') {
            if (kv := splitTomlKv(trimAscii(inner[start..i]))) {
                if (std.mem.eql(u8, unquoteTomlKey(kv.key), "workspace")
                    && std.mem.eql(u8, trimAscii(kv.val), "true"))
                {
                    return true;
                }
            }
            start = i + 1;
        }
    }
    return false;
}

fn getOrInsertCargoDep(
    list: *ManagedVec<CargoDepEntry>,
    map: *ManagedStringMap<usize>,
    pool: *OwnedBytes,
    dep_key: []const u8,
    is_dev: bool,
): RaiiColError!usize {
    if (idx := map.get(dep_key)) {
        if (!is_dev) list.items[idx].is_dev = false;
        return idx;
    }
    const idx = list.len;
    map.put(dep_key, idx)?;
    list.push(CargoDepEntry{
        key: internDeps(pool, dep_key)?,
        is_dev: is_dev,
    })?;
    return idx;
}

fn insertCargoDepKv(
    alloc: std.mem.Allocator,
    list: *ManagedVec<CargoDepEntry>,
    map: *ManagedStringMap<usize>,
    pool: *OwnedBytes,
    raw_key: []const u8,
    val: []const u8,
    is_dev: bool,
): RaiiColError!void {
    if (dotted := splitDottedDepKey(raw_key)) {
        const idx = getOrInsertCargoDep(list, map, pool, dotted.key, is_dev)?;
        applyDepField(alloc, pool, &list.items[idx], dotted.val, val)?;
        return;
    }
    const dep_key = unquoteTomlKey(raw_key);
    const idx = getOrInsertCargoDep(list, map, pool, dep_key, is_dev)?;
    if (ver := parseTomlString(alloc, val)?) {
        list.items[idx].has_version = true;
        list.items[idx].version = internDeps(pool, ver.asSlice())?;
    } else if (val.len > 0 && val[0] == '{') {
        applyInlineTableToDep(alloc, pool, &list.items[idx], val)?;
    }
}

/// Parse a `Cargo.toml` string into `ParsedCargoToml`.
pub fn parseCargoTomlStr(alloc: std.mem.Allocator, input: []const u8): RaiiColError!ParsedCargoToml {
    let out = ParsedCargoToml.init(alloc);
    let sec = TomlSectionState.init(alloc);
    const lines = collectLogicalTomlLines(alloc, input)?;

    let i: usize = 0;
    while (i < lines.count()) : (i += 1) {
        const line = trimAscii(lines.get(i));
        if (line.len == 0) continue;

        if (line.len >= 2 && line[0] == '[' && line[line.len - 1] == ']' && !std.mem.startsWith(u8, line, "[[")) {
            const header = trimAscii(line[1 .. line.len - 1]);
            if (std.mem.eql(u8, header, "workspace") || std.mem.startsWith(u8, header, "workspace.")) {
                out.has_workspace_section = true;
            }
            classifyCargoSection(header, &sec)?;
            continue;
        }

        const kv = splitTomlKv(line) ?? continue;
        const key = trimAscii(kv.key);
        const val = trimAscii(kv.val);

        switch (sec.kind) {
            .Package => {
                if (std.mem.eql(u8, key, "name")) {
                    if (s := parseTomlString(alloc, val)?) {
                        out.has_pkg_name = true;
                        out.pkg_name = internDeps(&out.pool, s.asSlice())?;
                    }
                } else if (std.mem.eql(u8, key, "version")) {
                    if (s := parseTomlString(alloc, val)?) {
                        out.has_pkg_version = true;
                        out.pkg_version = internDeps(&out.pool, s.asSlice())?;
                    } else if (val.len > 0 && val[0] == '{') {
                        if (inlineTableHasWorkspaceTrue(val)) out.pkg_version_workspace = true;
                    }
                } else if (std.mem.eql(u8, key, "version.workspace")) {
                    if (std.mem.eql(u8, val, "true")) out.pkg_version_workspace = true;
                }
            },
            .WorkspacePackage => {
                if (std.mem.eql(u8, key, "version")) {
                    if (s := parseTomlString(alloc, val)?) {
                        out.has_ws_version = true;
                        out.ws_version = internDeps(&out.pool, s.asSlice())?;
                    }
                }
            },
            .Deps => {
                insertCargoDepKv(alloc, &out.deps, &out.dep_map, &out.pool, key, val, sec.is_dev)?;
            },
            .DepSubtable => {
                const idx = getOrInsertCargoDep(&out.deps, &out.dep_map, &out.pool, sec.subtable_name.asSlice(), sec.is_dev)?;
                applyDepField(alloc, &out.pool, &out.deps.items[idx], key, val)?;
            },
            .WorkspaceDeps => {
                insertCargoDepKv(alloc, &out.ws_deps, &out.ws_dep_map, &out.pool, key, val, false)?;
            },
            .WorkspaceDepSubtable => {
                const idx = getOrInsertCargoDep(&out.ws_deps, &out.ws_dep_map, &out.pool, sec.subtable_name.asSlice(), false)?;
                applyDepField(alloc, &out.pool, &out.ws_deps.items[idx], key, val)?;
            },
            .Other => {},
        }
    }

    return out;
}

struct WorkspaceCargoInfo {
    root: OwnedBytes,
    parsed: ParsedCargoToml,

    ~init() {
        _.root.~init();
        _.parsed.~init();
    }
}

fn findAndParseWorkspaceCargo(alloc: std.mem.Allocator, src_dir: []const u8): RaiiColError!WorkspaceCargoInfo? {
    let cur = pathParent(src_dir);
    let step: usize = 0;
    while (step < 6 && cur.len > 0) : (step += 1) {
        const cand = joinPaths(alloc, cur, "Cargo.toml")?;
        if (isFilePath(cand.asSlice())) {
            if (content_buf := readFileOwned(alloc, cand.asSlice())) {
                const parsed = parseCargoTomlStr(alloc, content_buf.asSlice())?;
                if (parsed.has_workspace_section) {
                    return WorkspaceCargoInfo{
                        root: OwnedBytes.fromSlice(alloc, cur)?,
                        parsed: move parsed,
                    };
                }
            }
        }
        const next = pathParent(cur);
        if (std.mem.eql(u8, next, cur)) break;
        cur = next;
    }
    return null;
}

/// Parse `src_dir/Cargo.toml` including workspace inheritance (`version.workspace`, `dep.workspace`).
pub fn parseCargoTomlDeps(alloc: std.mem.Allocator, src_dir: []const u8): RaiiColError!ResolvedCargoManifest {
    const base_name = pathFileName(src_dir);
    const fb_name = if (base_name.len > 0) base_name else "migrated-rs-project";
    const cargo_path = joinPaths(alloc, src_dir, "Cargo.toml")?;
    const content_opt = readFileOwned(alloc, cargo_path.asSlice());
    if (content_opt == null) {
        return ResolvedCargoManifest.init(alloc, fb_name, "0.1.0");
    }
    const content_buf = content_opt.?;
    const parsed = parseCargoTomlStr(alloc, content_buf.asSlice())?;

    let needs_ws = parsed.pkg_version_workspace;
    if (!needs_ws) {
        let k: usize = 0;
        while (k < parsed.deps.len) : (k += 1) {
            if (parsed.deps.items[k].workspace) { needs_ws = true; break; }
        }
    }
    const ws_opt = if (needs_ws) findAndParseWorkspaceCargo(alloc, src_dir)? else null;

    const proj_name = if (parsed.has_pkg_name) parsed.text(parsed.pkg_name) else fb_name;
    let proj_ver: []const u8 = "0.1.0";
    if (parsed.pkg_version_workspace) {
        if (ws := ws_opt) {
            if (ws.parsed.has_ws_version) {
                proj_ver = ws.parsed.text(ws.parsed.ws_version);
            } else if (parsed.has_pkg_version) {
                proj_ver = parsed.text(parsed.pkg_version);
            }
        } else if (parsed.has_pkg_version) {
            proj_ver = parsed.text(parsed.pkg_version);
        }
    } else if (parsed.has_pkg_version) {
        proj_ver = parsed.text(parsed.pkg_version);
    }

    let out = ResolvedCargoManifest.init(alloc, proj_name, proj_ver)?;
    let d_i: usize = 0;
    while (d_i < parsed.deps.len) : (d_i += 1) {
        const e = parsed.deps.items[d_i];
        const key_s = parsed.text(e.key);
        let dep_name = if (e.has_package_alias) parsed.text(e.package_alias) else key_s;
        let dep_ver = if (e.has_version) parsed.text(e.version) else "*";
        let has_path = e.has_path;
        let path_buf = OwnedBytes.init(alloc);
        if (e.has_path) path_buf.appendSlice(parsed.text(e.path))?;

        if (e.workspace) {
            if (ws := ws_opt) {
                if (wdep := ws.parsed.getWsDep(key_s)) {
                    if (wdep.has_package_alias) dep_name = ws.parsed.text(wdep.package_alias);
                    if (!e.has_version && wdep.has_version) dep_ver = ws.parsed.text(wdep.version);
                    if (!has_path && wdep.has_path) {
                        const rel_p = ws.parsed.text(wdep.path);
                        has_path = true;
                        path_buf.clear();
                        if (rel_p.len > 0 && rel_p[0] == '/') {
                            path_buf.appendSlice(rel_p)?;
                        } else {
                            const joined = joinPaths(alloc, ws.root.asSlice(), rel_p)?;
                            path_buf.appendSlice(joined.asSlice())?;
                        }
                    }
                }
            }
        }

        out.deps.push(ResolvedCargoDep{
            name: internDeps(&out.pool, dep_name)?,
            version: internDeps(&out.pool, dep_ver)?,
            is_dev: e.is_dev,
            has_path: has_path,
            path: if (has_path) internDeps(&out.pool, path_buf.asSlice())? else StrSlice{},
        })?;
    }

    // Sort deps deterministically by name (matching BTreeMap order)
    const p = out.pool.asSlice();
    let sl = out.deps.asMutSlice();
    let s: usize = 1;
    while (s < sl.len) : (s += 1) {
        const key_d = sl[s];
        const kn = key_d.name.slice(p);
        let j = s;
        while (j > 0 && std.mem.order(u8, sl[j - 1].name.slice(p), kn) == .gt) {
            sl[j] = sl[j - 1];
            j -= 1;
        }
        sl[j] = key_d;
    }

    return out;
}
