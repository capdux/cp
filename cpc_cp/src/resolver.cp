// cpc_cp/src/resolver.cp
// 1:1 lossless port of cpc/src/resolver.rs:
// Module & package resolution (`cap:*` via lib/cap.json & lib/<mod>, relative `./`/`../`,
// `cap_modules/` & `packages/` with `@cap`/`@web`/`@agent` and `_` <-> `-` normalization),
// `findCapCoreFile`, `extractTopLevelZigPubNames`, and cycle-safe import graph collector.
// 100% Safe CP + Strict-RAII (0 manual allocators, 0 `std.fs.cwd()`).

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { exists, isDirectory } from "cap:fs";
import { Span, NO_NODE } from "./span.cp";
import { StrSlice, DiagnosticBag } from "./diagnostic.cp";
import { tokenize } from "./lexer.cp";
import { activeLimits } from "./limits.cp";
import {
    IdRange,
    Module, ModuleItem, ImportStmt, ExportStmt,
    Stmt, Pattern, Expr, ExprId, Lit
} from "./ast.cp";
import { AstPool } from "./ast_pool.cp";
import { Parser } from "./parser/state.cp";
import { parseModuleWithRecovery } from "./parser/decl.cp";
import { collectModuleReferencedIdents } from "./ast_visitor.cp";

// ============================================================================
// Compact RAII String List & Helpers
// ============================================================================

pub struct StringList {
    pub items: ManagedVec<StrSlice>,
    pub pool: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): StringList {
        return StringList{
            items: ManagedVec<StrSlice>.init(alloc),
            pool: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.items.~init();
        _.pool.~init();
    }

    pub fn count(): usize { return _.items.len; }
    pub fn isEmpty(): bool { return _.items.len == 0; }
    pub fn get(idx: usize): []const u8 { return if (idx < _.items.len) _.items.items[idx].slice(_.pool.asSlice()) else &.{}; }

    pub fn contains(needle: []const u8): bool {
        const pool_bytes = _.pool.asSlice();
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.items.items[i].slice(pool_bytes), needle)) return true;
        }
        return false;
    }

    pub fn push(*_, s: []const u8): RaiiColError!void { _.items.push(internSlice(&_.pool, s)?)?; }

    pub fn pushUnique(*_, s: []const u8): RaiiColError!bool {
        if (_.contains(s)) return false;
        _.push(s)?;
        return true;
    }

    pub fn clear(*_) { _.items.clear(); _.pool.clear(); }
}

fn internSlice(pool: *OwnedBytes, s: []const u8): RaiiColError!StrSlice {
    if (s.len == 0) return StrSlice{ start: 0, len: 0 };
    const start = pool.len as u32;
    pool.appendSlice(s)?;
    return StrSlice{ start: start, len: s.len as u32 };
}

fn isIdentStart(b: u8): bool { return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || b == '_'; }
fn isIdentChar(b: u8): bool { return isIdentStart(b) || (b >= '0' && b <= '9'); }
fn isAsciiSpace(b: u8): bool { return b == ' ' || b == '\t' || b == '\r' || b == '\n'; }

fn trimAsciiStart(s: []const u8): []const u8 {
    let i: usize = 0;
    while (i < s.len && isAsciiSpace(s[i])) : (i += 1) {}
    return s[i..];
}

fn trimAscii(s: []const u8): []const u8 {
    const t = trimAsciiStart(s);
    let end = t.len;
    while (end > 0 && isAsciiSpace(t[end - 1])) : (end -= 1) {}
    return t[0..end];
}

pub fn pathExists(path: []const u8): bool {
    if (path.len == 0) return false;
    const io = std.Io.Threaded.global_single_threaded.io();
    * = std.Io.Dir.statFile(.cwd(), io, path, .{}) catch return false;
    return true;
}

pub fn isFilePath(path: []const u8): bool {
    if (path.len == 0) return false;
    const io = std.Io.Threaded.global_single_threaded.io();
    const st = std.Io.Dir.statFile(.cwd(), io, path, .{}) catch return false;
    return st.kind == .file;
}

pub fn isDirPath(path: []const u8): bool {
    if (path.len == 0) return false;
    const io = std.Io.Threaded.global_single_threaded.io();
    const st = std.Io.Dir.statFile(.cwd(), io, path, .{}) catch return false;
    return st.kind == .directory;
}

pub fn readFileOwned(alloc: std.mem.Allocator, path: []const u8): OwnedBytes? {
    if (path.len == 0) return null;
    const io = std.Io.Threaded.global_single_threaded.io();
    const f = std.Io.Dir.openFile(.cwd(), io, path, .{}) catch return null;
    defer f.close(io);
    const st = f.stat(io) catch return null;
    const size = st.size as usize;
    let out = OwnedBytes.init(alloc);
    if (size == 0) return out;
    out.reserve(size) catch return null;
    out.len = size;
    out.items = out.buf[0..size];
    const n = f.readPositionalAll(io, out.items, 0) catch return null;
    out.truncate(n);
    return out;
}

pub fn pathParent(path: []const u8): []const u8 {
    let end = path.len;
    while (end > 1 && path[end - 1] == '/') : (end -= 1) {}
    if (end == 0) return "";
    if (end == 1 && path[0] == '/') return "";
    let i = end;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/') {
            if (i == 0) return "/";
            return path[0..i];
        }
    }
    return "";
}

pub fn pathFileName(path: []const u8): []const u8 {
    let end = path.len;
    while (end > 1 && path[end - 1] == '/') : (end -= 1) {}
    if (end == 0) return "";
    if (end == 1 && path[0] == '/') return "";
    let i = end;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/') {
            return path[i + 1 .. end];
        }
    }
    return path[0..end];
}

pub fn pathFileStem(path: []const u8): []const u8 {
    const name = pathFileName(path);
    if (name.len == 0) return "";
    let i = name.len;
    while (i > 0) {
        i -= 1;
        if (name[i] == '.') {
            if (i == 0) return name;
            return name[0..i];
        }
    }
    return name;
}

pub fn joinPaths(alloc: std.mem.Allocator, base: []const u8, child: []const u8): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    if (child.len > 0 && child[0] == '/') {
        out.appendSlice(child)?;
        return out;
    }
    if (base.len == 0 || std.mem.eql(u8, base, ".")) {
        out.appendSlice(child)?;
        return out;
    }
    out.appendSlice(base)?;
    if (child.len == 0) return out;
    if (!std.mem.endsWith(u8, base, "/")) {
        out.appendByte('/')?;
    }
    out.appendSlice(child)?;
    return out;
}

pub fn withExtension(alloc: std.mem.Allocator, base: []const u8, ext: []const u8): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    const parent = pathParent(base);
    const name = pathFileName(base);
    let stem = name;
    let i = name.len;
    while (i > 0) {
        i -= 1;
        if (name[i] == '.') {
            if (i > 0) stem = name[0..i];
            break;
        }
    }
    if (parent.len > 0) {
        out.appendSlice(parent)?;
        if (!std.mem.endsWith(u8, parent, "/")) {
            out.appendByte('/')?;
        }
    }
    out.appendSlice(stem)?;
    if (ext.len > 0) {
        out.appendByte('.')?;
        out.appendSlice(ext)?;
    }
    return out;
}

pub fn normalizeLexicalPath(alloc: std.mem.Allocator, path: []const u8): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    if (path.len == 0) return out;
    const is_abs = path[0] == '/';
    let seg_starts = ManagedVec<usize>.init(alloc);
    let seg_ends = ManagedVec<usize>.init(alloc);

    let i: usize = 0;
    while (i < path.len) {
        while (i < path.len && path[i] == '/') : (i += 1) {}
        if (i >= path.len) break;
        const start = i;
        while (i < path.len && path[i] != '/') : (i += 1) {}
        const seg = path[start..i];
        if (std.mem.eql(u8, seg, ".")) {
            continue;
        }
        if (std.mem.eql(u8, seg, "..")) {
            if (seg_starts.len > 0) {
                const prev_s = seg_starts.items[seg_starts.len - 1];
                const prev_e = seg_ends.items[seg_ends.len - 1];
                if (!std.mem.eql(u8, path[prev_s..prev_e], "..")) {
                    * = seg_starts.pop();
                    * = seg_ends.pop();
                    continue;
                }
            }
            if (!is_abs) {
                seg_starts.push(start)?;
                seg_ends.push(i)?;
            }
            continue;
        }
        seg_starts.push(start)?;
        seg_ends.push(i)?;
    }

    if (is_abs) {
        out.appendByte('/')?;
    }
    let k: usize = 0;
    while (k < seg_starts.len) : (k += 1) {
        if (k > 0) out.appendByte('/')?;
        out.appendSlice(path[seg_starts.items[k]..seg_ends.items[k]])?;
    }
    if (out.len == 0) {
        out.appendByte('.')?;
    }
    return out;
}

pub fn canonicalizePath(alloc: std.mem.Allocator, path: []const u8): RaiiColError!OwnedBytes {
    if (path.len > 0) {
        const io = std.Io.Threaded.global_single_threaded.io();
        let buf: [4096]u8 = [0; 4096];
        const n_opt: usize? = std.Io.Dir.realPathFile(.cwd(), io, path, &buf) catch null;
        if (n := n_opt) {
            return OwnedBytes.fromSlice(alloc, buf[0..n]);
        }
    }
    return normalizeLexicalPath(alloc, path);
}

// ============================================================================
// Lightweight JSON Extraction for `cap.json` (`main` and `lib.<k>.path`)
// ============================================================================

fn skipJsonWs(s: []const u8, pos: usize): usize {
    let i = pos;
    while (i < s.len && isAsciiSpace(s[i])) : (i += 1) {}
    return i;
}

fn parseJsonStringSpan(s: []const u8, start_quote: usize, out_val: *OwnedBytes): usize? {
    if (start_quote >= s.len || s[start_quote] != '"') return null;
    out_val.clear();
    let i = start_quote + 1;
    while (i < s.len) {
        const b = s[i];
        if (b == '\\' && i + 1 < s.len) {
            const nxt = s[i + 1];
            if (nxt == 'n') { out_val.appendByte('\n') catch return null; }
            else if (nxt == 'r') { out_val.appendByte('\r') catch return null; }
            else if (nxt == 't') { out_val.appendByte('\t') catch return null; }
            else { out_val.appendByte(nxt) catch return null; }
            i += 2;
            continue;
        }
        if (b == '"') {
            return i + 1;
        }
        out_val.appendByte(b) catch return null;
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
            if (s[i] == '\\' && i + 1 < s.len) {
                i += 2;
                continue;
            }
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
            if (s[i] == open_c) {
                depth += 1;
            } else if (s[i] == close_c) {
                depth -= 1;
            }
            i += 1;
        }
        return i;
    }
    while (i < s.len && s[i] != ',' && s[i] != '}' && s[i] != ']' && !isAsciiSpace(s[i])) : (i += 1) {}
    return i;
}

/// Find the raw value slice (start..end) for `key` in a JSON object slice `obj`.
fn jsonFindObjectFieldSpan(alloc: std.mem.Allocator, obj: []const u8, key: []const u8): ([]const u8)? {
    let i = skipJsonWs(obj, 0);
    if (i >= obj.len || obj[i] != '{') return null;
    i += 1;
    let key_buf = OwnedBytes.init(alloc);
    while (i < obj.len) {
        i = skipJsonWs(obj, i);
        if (i >= obj.len || obj[i] == '}') return null;
        if (obj[i] == ',') {
            i += 1;
            continue;
        }
        if (obj[i] != '"') return null;
        const after_key = parseJsonStringSpan(obj, i, &key_buf) ?? return null;
        i = skipJsonWs(obj, after_key);
        if (i >= obj.len || obj[i] != ':') return null;
        i = skipJsonWs(obj, i + 1);
        const val_start = i;
        const val_end = skipJsonValue(obj, val_start);
        if (std.mem.eql(u8, key_buf.asSlice(), key)) {
            return obj[val_start..val_end];
        }
        i = val_end;
    }
    return null;
}

fn jsonFindStringField(alloc: std.mem.Allocator, obj: []const u8, key: []const u8): RaiiColError!OwnedBytes? {
    if (val_slice := jsonFindObjectFieldSpan(alloc, obj, key)) {
        const trimmed = trimAsciiStart(val_slice);
        if (trimmed.len >= 2 && trimmed[0] == '"') {
            let out = OwnedBytes.init(alloc);
            if (parseJsonStringSpan(trimmed, 0, &out) != null) {
                return out;
            }
        }
    }
    return null;
}

// ============================================================================
// Core Classification & Cap Hub Helpers (resolver.rs lines 7-285)
// ============================================================================

pub fn isCapHubSource(source: []const u8): bool {
    return std.mem.eql(u8, source, "cap") || std.mem.eql(u8, source, "cap:core");
}

/// Returns true if `source` refers to an external package (e.g. `@cap/picohttp`, `foo`),
/// i.e. not a relative/absolute path, not `std`/`builtin`, not `cap:*`, not `cap` hub,
/// and not a direct `.cp`/`.zig` file reference.
pub fn isExternalPackageSource(source: []const u8): bool {
    if (source.len == 0
        || std.mem.eql(u8, source, "std")
        || std.mem.eql(u8, source, "builtin")
        || std.mem.startsWith(u8, source, "std/")
        || std.mem.startsWith(u8, source, "cap:")
        || isCapHubSource(source)
        || std.mem.startsWith(u8, source, "./")
        || std.mem.startsWith(u8, source, "../")
        || std.mem.startsWith(u8, source, "/")
        || std.mem.endsWith(u8, source, ".zig")
        || std.mem.endsWith(u8, source, ".cp"))
    {
        return false;
    }
    return true;
}

/// Returns true if at least one binding imported by `imp` is referenced in `referenced`,
/// or if `imp` is a side-effect-only import (`import "<pkg>"`).
pub fn isImportUsed(
    pool: &AstPool,
    source: []const u8,
    imp: ImportStmt,
    referenced: &ManagedStringMap<bool>,
): bool {
    if (imp.default_specifier == null && imp.specifiers.isEmpty()) {
        return true;
    }
    if (def := imp.default_specifier) {
        if (referenced.contains(pool.identText(source, def))) {
            return true;
        }
    }
    const spec_ids = pool.getIdSlice(imp.specifiers);
    let i: usize = 0;
    while (i < spec_ids.len) : (i += 1) {
        const sp = pool.getImportSpec(spec_ids[i]);
        if (referenced.contains(pool.identText(source, sp.local))) {
            return true;
        }
    }
    return false;
}

pub fn findLibFile(
    alloc: std.mem.Allocator,
    rel_path: []const u8,
    include_paths: []const ([]const u8),
): RaiiColError!OwnedBytes? {
    let dirs = StringList.init(alloc);
    let i: usize = 0;
    while (i < include_paths.len) : (i += 1) {
        dirs.push(include_paths[i])?;
    }
    dirs.push("/data/dev/cp/lib")?;
    dirs.push("lib")?;
    dirs.push("/root/.cap/lib")?;

    let d: usize = 0;
    while (d < dirs.count()) : (d += 1) {
        const dir = dirs.get(d);
        let base = dir;
        if (isFilePath(dir) && std.mem.eql(u8, pathFileName(dir), "cap.json")) {
            const par = pathParent(dir);
            base = if (par.len > 0) par else ".";
        }
        const cand = joinPaths(alloc, base, rel_path)?;
        if (isFilePath(cand.asSlice())) {
            return canonicalizePath(alloc, cand.asSlice())?;
        }
    }
    return null;
}

pub fn findCapCoreFile(
    alloc: std.mem.Allocator,
    include_paths: []const ([]const u8),
): RaiiColError!OwnedBytes? {
    return findLibFile(alloc, "_cap/core.cp", include_paths);
}

pub fn resolveCapHubTarget(alloc: std.mem.Allocator, ns: []const u8): RaiiColError!OwnedBytes? {
    if (ns.len == 0 || ns[0] == '_') return null;
    let i: usize = 0;
    while (i < ns.len) : (i += 1) {
        if (!isIdentChar(ns[i])) return null;
    }

    const empty_inc: [0]([]const u8) = .{};
    let dir_index = OwnedBytes.init(alloc);
    dir_index.appendSlice(ns)?;
    dir_index.appendSlice("/index.cp")?;
    const found_dir = findLibFile(alloc, dir_index.asSlice(), &empty_inc)?;
    if (found_dir != null) {
        return dir_index;
    }

    let flat_file = OwnedBytes.init(alloc);
    flat_file.appendSlice(ns)?;
    flat_file.appendSlice(".cp")?;
    const found_flat = findLibFile(alloc, flat_file.asSlice(), &empty_inc)?;
    if (found_flat != null) {
        return flat_file;
    }

    let aliased: ([]const u8)? = null;
    if (std.mem.eql(u8, ns, "strings") || std.mem.eql(u8, ns, "string")) { aliased = "string/index.cp"; }
    else if (std.mem.eql(u8, ns, "paths")) { aliased = "path/index.cp"; }
    else if (std.mem.eql(u8, ns, "bits")) { aliased = "meta/bits.cp"; }
    else if (std.mem.eql(u8, ns, "pkg") || std.mem.eql(u8, ns, "install")) { aliased = "pkg/index.cp"; }
    else if (std.mem.eql(u8, ns, "Semver")) { aliased = "semver/index.cp"; }
    else if (std.mem.eql(u8, ns, "col") || std.mem.eql(u8, ns, "collections") || std.mem.eql(u8, ns, "bit_set")) { aliased = "col/index.cp"; }
    else if (std.mem.eql(u8, ns, "encoding") || std.mem.eql(u8, ns, "base64")) { aliased = "encoding/index.cp"; }
    else if (std.mem.eql(u8, ns, "hash")) { aliased = "hash/index.cp"; }
    else if (std.mem.eql(u8, ns, "fs")) { aliased = "fs.cp"; }
    else if (std.mem.eql(u8, ns, "test")) { aliased = "test.cp"; }
    if (target := aliased) return OwnedBytes.fromSlice(alloc, target)?;
    return null;
}

pub fn isAtImportCapHub(pool: &AstPool, source: []const u8, expr_id: ExprId): bool {
    if (expr_id == NO_NODE) return false;
    const node = pool.getExpr(expr_id);
    switch (node) {
        .Builtin => |b| {
            const bname = pool.strSlice(source, b.name);
            if (std.mem.eql(u8, bname, "@import") && b.args.len == 1) {
                const arg_ids = pool.getIdSlice(b.args);
                const arg = pool.getExpr(arg_ids[0]);
                switch (arg) {
                    .Lit => |lit| {
                        switch (lit) {
                            .Str => |sref| {
                                return isCapHubSource(pool.strSlice(source, sref));
                            },
                            else => return false,
                        }
                    },
                    else => return false,
                }
            }
        },
        else => {},
    }
    return false;
}

pub struct CapHubAliases {
    pub uses_cap_hub: bool = false,
    pub aliases: StringList,
    pub named_specs: StringList,

    pub static fn init(alloc: std.mem.Allocator): CapHubAliases {
        return CapHubAliases{
            uses_cap_hub: false,
            aliases: StringList.init(alloc),
            named_specs: StringList.init(alloc),
        };
    }

    ~init() {
        _.aliases.~init();
        _.named_specs.~init();
    }
}

pub fn extractCapHubAliases(
    alloc: std.mem.Allocator,
    pool: &AstPool,
    source: []const u8,
    module: Module,
): RaiiColError!CapHubAliases {
    let out = CapHubAliases.init(alloc);
    const item_ids = pool.getIdSlice(module.body);
    let i: usize = 0;
    while (i < item_ids.len) : (i += 1) {
        const item = pool.getItem(item_ids[i]);
        switch (item) {
            .Import => |imp_id| {
                const imp = pool.getImport(imp_id);
                const src = pool.strSlice(source, imp.source);
                if (isCapHubSource(src)) {
                    out.uses_cap_hub = true;
                    if (def := imp.default_specifier) {
                        * = out.aliases.pushUnique(pool.identText(source, def))?;
                    }
                    const specs = pool.getIdSlice(imp.specifiers);
                    let k: usize = 0;
                    while (k < specs.len) : (k += 1) {
                        const sp = pool.getImportSpec(specs[k]);
                        * = out.named_specs.pushUnique(pool.identText(source, sp.imported))?;
                    }
                }
            },
            .Stmt => |stmt_id| {
                const st = pool.getStmt(stmt_id);
                switch (st) {
                    .Var => |vid| {
                        const vd = pool.getVarDecl(vid);
                        if (vd.init_expr != NO_NODE && isAtImportCapHub(pool, source, vd.init_expr)) {
                            out.uses_cap_hub = true;
                            if (vd.pat != NO_NODE) {
                                const pat = pool.getPattern(vd.pat);
                                switch (pat) {
                                    .Ident => |id| {
                                        * = out.aliases.pushUnique(pool.identText(source, id))?;
                                    },
                                    else => {},
                                }
                            }
                        }
                    },
                    else => {},
                }
            },
            else => {},
        }
    }
    return out;
}

pub fn scanCapHubMembers(
    alloc: std.mem.Allocator,
    source: []const u8,
    aliases: &StringList,
): RaiiColError!ManagedStringMap<bool> {
    let members = ManagedStringMap<bool>.init(alloc);
    if (aliases.isEmpty()) return members;

    const len = source.len;
    let i: usize = 0;
    while (i < len) {
        const b = source[i];
        // Line comment //
        if (b == '/' && i + 1 < len && source[i + 1] == '/') {
            i += 2;
            while (i < len && source[i] != '\n') : (i += 1) {}
            continue;
        }
        // Block comment /* ... */
        if (b == '/' && i + 1 < len && source[i + 1] == '*') {
            i += 2;
            while (i + 1 < len && !(source[i] == '*' && source[i + 1] == '/')) : (i += 1) {}
            i = if (i + 2 < len) (i + 2) else len;
            continue;
        }
        // String / template / char literals
        if (b == '"' || b == '`' || b == '\'') {
            const q = b;
            i += 1;
            while (i < len) {
                if (source[i] == '\\' && i + 1 < len) {
                    i += 2;
                    continue;
                }
                if (source[i] == q) {
                    i += 1;
                    break;
                }
                i += 1;
            }
            continue;
        }

        if (isIdentStart(b)) {
            const prev_is_ident_or_dot = i > 0 && (isIdentChar(source[i - 1]) || source[i - 1] == '.');
            const start = i;
            i += 1;
            while (i < len && isIdentChar(source[i])) : (i += 1) {}
            if (!prev_is_ident_or_dot) {
                const ident = source[start..i];
                if (aliases.contains(ident)) {
                    let j = i;
                    while (j < len && isAsciiSpace(source[j])) : (j += 1) {}
                    if (j < len && source[j] == '.') {
                        j += 1;
                        while (j < len && isAsciiSpace(source[j])) : (j += 1) {}
                        if (j < len && isIdentStart(source[j])) {
                            const m_start = j;
                            j += 1;
                            while (j < len && isIdentChar(source[j])) : (j += 1) {}
                            const member = source[m_start..j];
                            const target_opt = resolveCapHubTarget(alloc, member)?;
                            if (target_opt != null) {
                                members.put(member, true)?;
                            }
                        }
                    }
                }
            }
            continue;
        }
        i += 1;
    }
    return members;
}

// ============================================================================
// Top-Level Zig `pub` Name Extractor (resolver.rs lines 295-356)
// ============================================================================

fn stripPrefix(s: []const u8, prefix: []const u8): ([]const u8)? {
    if (std.mem.startsWith(u8, s, prefix)) {
        return s[prefix.len..];
    }
    return null;
}

pub fn extractTopLevelZigPubNames(alloc: std.mem.Allocator, zig_code: []const u8): RaiiColError!StringList {
    let out = StringList.init(alloc);
    let brace_depth: usize = 0;

    let line_start: usize = 0;
    let idx: usize = 0;
    while (idx <= zig_code.len) : (idx += 1) {
        if (idx == zig_code.len || zig_code[idx] == '\n') {
            let line_end = idx;
            if (line_end > line_start && zig_code[line_end - 1] == '\r') {
                line_end -= 1;
            }
            const line = zig_code[line_start..line_end];
            const trimmed = trimAsciiStart(line);

            if (brace_depth == 0) {
                if (after_pub := stripPrefix(trimmed, "pub ")) {
                    const stripped = trimAsciiStart(after_pub);
                    let rest_opt: ([]const u8)? = stripPrefix(stripped, "const ");
                    if (rest_opt == null) rest_opt = stripPrefix(stripped, "var ");
                    if (rest_opt == null) rest_opt = stripPrefix(stripped, "inline fn ");
                    if (rest_opt == null) rest_opt = stripPrefix(stripped, "noinline fn ");
                    if (rest_opt == null) rest_opt = stripPrefix(stripped, "fn ");
                    if (rest_opt == null) rest_opt = stripPrefix(stripped, "extern fn ");
                    if (rest_opt == null) rest_opt = stripPrefix(stripped, "extern \"c\" fn ");
                    if (rest := rest_opt) {
                        let k: usize = 0;
                        while (k < rest.len) : (k += 1) {
                            const c = rest[k];
                            if (c == ' ' || c == ':' || c == '=' || c == '(' || c == '<') break;
                        }
                        const name = trimAscii(rest[0..k]);
                        if (name.len > 0) {
                            * = out.pushUnique(name)?;
                        }
                    }
                }
            }

            // Update brace_depth across the line skipping // comments and "..." / '...' literals
            let i: usize = 0;
            while (i < line.len) {
                const b = line[i];
                if (b == '/' && i + 1 < line.len && line[i + 1] == '/') break;
                if (b == '"' || b == '\'') {
                    const q = b;
                    i += 1;
                    while (i < line.len) {
                        if (line[i] == '\\' && i + 1 < line.len) {
                            i += 2;
                            continue;
                        }
                        if (line[i] == q) {
                            i += 1;
                            break;
                        }
                        i += 1;
                    }
                    continue;
                }
                if (b == '{') {
                    brace_depth += 1;
                } else if (b == '}') {
                    if (brace_depth > 0) brace_depth -= 1;
                }
                i += 1;
            }

            line_start = idx + 1;
        }
    }
    return out;
}

// ============================================================================
// File, Directory, Manifest & External Package Resolution
// ============================================================================

pub fn resolveFileOrDir(alloc: std.mem.Allocator, base: []const u8): RaiiColError!OwnedBytes? {
    if (isDirPath(base)) {
        // 1. Pre-compiled types in bin/<name>.d.cp
        const dir_name = pathFileName(base);
        if (dir_name.len > 0) {
            let bin_rel = OwnedBytes.init(alloc);
            bin_rel.appendSlice("bin/")?;
            bin_rel.appendSlice(dir_name)?;
            bin_rel.appendSlice(".d.cp")?;
            const bin_dcp = joinPaths(alloc, base, bin_rel.asSlice())?;
            if (pathExists(bin_dcp.asSlice())) {
                return bin_dcp;
            }
        }

        // 2. Directory defaults (prefer .cp over .d.cp)
        const defaults: [4]([]const u8) = ["index.cp", "index.d.cp", "main.cp", "main.d.cp"];
        let i: usize = 0;
        while (i < defaults.len) : (i += 1) {
            const p = joinPaths(alloc, base, defaults[i])?;
            if (pathExists(p.asSlice())) return p;
        }

        // 3. cap.json "main"
        const cap_json = joinPaths(alloc, base, "cap.json")?;
        if (pathExists(cap_json.asSlice())) {
            const content_opt = readFileOwned(alloc, cap_json.asSlice());
            if (content := content_opt) {
                const main_opt = jsonFindStringField(alloc, content.asSlice(), "main")?;
                if (main_file := main_opt) {
                    const m_parent = pathParent(main_file.asSlice());
                    const m_stem = pathFileStem(main_file.asSlice());
                    const m_dir = joinPaths(alloc, base, m_parent)?;
                    const m_base = joinPaths(alloc, m_dir.asSlice(), m_stem)?;
                    const cp = withExtension(alloc, m_base.asSlice(), "cp")?;
                    if (pathExists(cp.asSlice())) return cp;
                    const dcp = withExtension(alloc, m_base.asSlice(), "d.cp")?;
                    if (pathExists(dcp.asSlice())) return dcp;
                }
            }
        }

        // 3b. Fallback to src/index.cp or src/index.d.cp
        const src_defaults: [2]([]const u8) = ["src/index.cp", "src/index.d.cp"];
        let j: usize = 0;
        while (j < src_defaults.len) : (j += 1) {
            const p = joinPaths(alloc, base, src_defaults[j])?;
            if (pathExists(p.asSlice())) return p;
        }
    }

    // Direct existing file check (e.g. already ends with .cp or .d.cp or .zig)
    if (isFilePath(base)) {
        return OwnedBytes.fromSlice(alloc, base)?;
    }

    // 4. <base>.cp
    const cp_file = withExtension(alloc, base, "cp")?;
    if (pathExists(cp_file.asSlice())) return cp_file;

    // 5. <base>.d.cp
    const dcp_file = withExtension(alloc, base, "d.cp")?;
    if (pathExists(dcp_file.asSlice())) return dcp_file;

    return null;
}

pub fn resolveCapFromManifest(
    alloc: std.mem.Allocator,
    search_source: []const u8,
    include_paths: []const ([]const u8),
): RaiiColError!OwnedBytes? {
    let check_dirs = StringList.init(alloc);
    let i: usize = 0;
    while (i < include_paths.len) : (i += 1) {
        check_dirs.push(include_paths[i])?;
    }
    check_dirs.push("/data/dev/cp/lib")?;
    check_dirs.push("lib")?;
    check_dirs.push("/root/.cap/lib")?;

    let d: usize = 0;
    while (d < check_dirs.count()) : (d += 1) {
        const dir = check_dirs.get(d);
        let manifest_path = OwnedBytes.init(alloc);
        if (isFilePath(dir) && std.mem.eql(u8, pathFileName(dir), "cap.json")) {
            manifest_path.appendSlice(dir)?;
        } else {
            const joined = joinPaths(alloc, dir, "cap.json")?;
            manifest_path.appendSlice(joined.asSlice())?;
        }

        if (!pathExists(manifest_path.asSlice())) continue;
        const base_dir_raw = pathParent(manifest_path.asSlice());
        const base_dir: []const u8 = if (base_dir_raw.len > 0) base_dir_raw else ".";

        const content_opt = readFileOwned(alloc, manifest_path.asSlice());
        if (content := content_opt) {
            if (lib_obj := jsonFindObjectFieldSpan(alloc, content.asSlice(), "lib")) {
                if (entry_obj := jsonFindObjectFieldSpan(alloc, lib_obj, search_source)) {
                    const pv_opt = jsonFindStringField(alloc, entry_obj, "path")?;
                    if (path_val := pv_opt) {
                        const target = joinPaths(alloc, base_dir, path_val.asSlice())?;
                        if (isFilePath(target.asSlice())) {
                            return target;
                        }
                        const cp_target = withExtension(alloc, target.asSlice(), "cp")?;
                        if (isFilePath(cp_target.asSlice())) {
                            return cp_target;
                        }
                        if (isDirPath(target.asSlice())) {
                            const checks: [4]([]const u8) = ["index.cp", "index.d.cp", "main.cp", "main.d.cp"];
                            let k: usize = 0;
                            while (k < checks.len) : (k += 1) {
                                const ck = joinPaths(alloc, target.asSlice(), checks[k])?;
                                if (isFilePath(ck.asSlice())) return ck;
                            }
                            const dir_name = pathFileName(target.asSlice());
                            if (dir_name.len > 0) {
                                let same_cp_name = OwnedBytes.init(alloc);
                                same_cp_name.appendSlice(dir_name)?;
                                same_cp_name.appendSlice(".cp")?;
                                const ck_cp = joinPaths(alloc, target.asSlice(), same_cp_name.asSlice())?;
                                if (isFilePath(ck_cp.asSlice())) return ck_cp;

                                let same_dcp_name = OwnedBytes.init(alloc);
                                same_dcp_name.appendSlice(dir_name)?;
                                same_dcp_name.appendSlice(".d.cp")?;
                                const ck_dcp = joinPaths(alloc, target.asSlice(), same_dcp_name.asSlice())?;
                                if (isFilePath(ck_dcp.asSlice())) return ck_dcp;
                            }
                        }
                    }
                }
            }
        }
    }
    return null;
}

fn normalizeCapBuiltinName(raw: []const u8): []const u8 {
    if (std.mem.eql(u8, raw, "col") || std.mem.eql(u8, raw, "collections")) return "col";
    if (std.mem.eql(u8, raw, "event") || std.mem.eql(u8, raw, "events") || std.mem.eql(u8, raw, "event_loop")) return "event";
    if (std.mem.eql(u8, raw, "shell") || std.mem.eql(u8, raw, "sh")) return "shell";
    if (std.mem.eql(u8, raw, "image") || std.mem.eql(u8, raw, "img") || std.mem.eql(u8, raw, "png")) return "image";
    if (std.mem.eql(u8, raw, "blob") || std.mem.eql(u8, raw, "file")) return "blob";
    if (std.mem.eql(u8, raw, "watcher") || std.mem.eql(u8, raw, "watch")) return "watcher";
    if (std.mem.eql(u8, raw, "redis") || std.mem.eql(u8, raw, "valkey")) return "redis";
    if (std.mem.eql(u8, raw, "pack") || std.mem.eql(u8, raw, "compress")) return "pack";
    if (std.mem.eql(u8, raw, "sys") || std.mem.eql(u8, raw, "system")) return "sys";
    if (std.mem.eql(u8, raw, "bigint") || std.mem.eql(u8, raw, "big_int")) return "bigint";
    return raw;
}

fn appendReplacedChar(out: *OwnedBytes, s: []const u8, from_c: u8, to_c: u8): RaiiColError!void {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        out.appendByte(if (s[i] == from_c) to_c else s[i])?;
    }
}

fn appendReplacedSubstr(out: *OwnedBytes, s: []const u8, needle: []const u8, rep: []const u8): RaiiColError!void {
    let pos: usize = 0;
    while (pos < s.len) {
        if (rel := std.mem.indexOf(u8, s[pos..], needle)) {
            out.appendSlice(s[pos .. pos + rel])?;
            out.appendSlice(rep)?;
            pos += rel + needle.len;
        } else {
            out.appendSlice(s[pos..])?;
            break;
        }
    }
}

pub fn externalPackageCandidates(alloc: std.mem.Allocator, source: []const u8): RaiiColError!StringList {
    let out = StringList.init(alloc);
    * = out.pushUnique(source)?;

    let tmp = OwnedBytes.init(alloc);
    if (rest_after_at := stripPrefix(source, "@")) {
        if (slash1 := std.mem.indexOfScalar(u8, rest_after_at, '/')) {
            const scope = source[0 .. 1 + slash1];
            const after_scope = rest_after_at[slash1 + 1 ..];
            let pkg = after_scope;
            let tail: []const u8 = "";
            if (idx := std.mem.indexOfScalar(u8, after_scope, '/')) {
                pkg = after_scope[0..idx];
                tail = after_scope[idx..];
            }
            if (std.mem.indexOfScalar(u8, pkg, '_') != null) {
                tmp.clear();
                tmp.appendSlice(scope)?;
                tmp.appendByte('/')?;
                appendReplacedChar(&tmp, pkg, '_', '-')?;
                tmp.appendSlice(tail)?;
                * = out.pushUnique(tmp.asSlice())?;
            }
            if (std.mem.indexOfScalar(u8, pkg, '-') != null) {
                tmp.clear();
                tmp.appendSlice(scope)?;
                tmp.appendByte('/')?;
                appendReplacedChar(&tmp, pkg, '-', '_')?;
                tmp.appendSlice(tail)?;
                * = out.pushUnique(tmp.asSlice())?;
            }
            if (tail.len > 0) {
                if (std.mem.indexOfScalar(u8, tail, '_') != null) {
                    tmp.clear();
                    tmp.appendSlice(scope)?;
                    tmp.appendByte('/')?;
                    tmp.appendSlice(pkg)?;
                    appendReplacedChar(&tmp, tail, '_', '-')?;
                    * = out.pushUnique(tmp.asSlice())?;
                }
                if (std.mem.indexOfScalar(u8, tail, '-') != null) {
                    tmp.clear();
                    tmp.appendSlice(scope)?;
                    tmp.appendByte('/')?;
                    tmp.appendSlice(pkg)?;
                    appendReplacedChar(&tmp, tail, '-', '_')?;
                    * = out.pushUnique(tmp.asSlice())?;
                }
            }
        }
    } else {
        let pkg = source;
        let tail: []const u8 = "";
        if (idx := std.mem.indexOfScalar(u8, source, '/')) {
            pkg = source[0..idx];
            tail = source[idx..];
        }
        if (std.mem.indexOfScalar(u8, pkg, '_') != null) {
            tmp.clear();
            appendReplacedChar(&tmp, pkg, '_', '-')?;
            tmp.appendSlice(tail)?;
            * = out.pushUnique(tmp.asSlice())?;
        }
        if (std.mem.indexOfScalar(u8, pkg, '-') != null) {
            tmp.clear();
            appendReplacedChar(&tmp, pkg, '-', '_')?;
            tmp.appendSlice(tail)?;
            * = out.pushUnique(tmp.asSlice())?;
        }
    }

    return out;
}

fn resolveExternalInRoot(
    alloc: std.mem.Allocator,
    root: []const u8,
    candidates: &StringList,
    is_scoped: bool,
): RaiiColError!OwnedBytes? {
    if (!isDirPath(root)) return null;
    let i: usize = 0;
    while (i < candidates.count()) : (i += 1) {
        const p = joinPaths(alloc, root, candidates.get(i))?;
        if (res := resolveFileOrDir(alloc, p.asSlice())?) {
            return res;
        }
    }
    if (!is_scoped) {
        const scopes: [3]([]const u8) = ["@cap", "@web", "@agent"];
        let s: usize = 0;
        while (s < scopes.len) : (s += 1) {
            const scope_dir = joinPaths(alloc, root, scopes[s])?;
            if (!isDirPath(scope_dir.asSlice())) continue;
            let k: usize = 0;
            while (k < candidates.count()) : (k += 1) {
                const p = joinPaths(alloc, scope_dir.asSlice(), candidates.get(k))?;
                if (res := resolveFileOrDir(alloc, p.asSlice())?) {
                    return res;
                }
            }
        }
    }
    return null;
}

pub fn resolveSourcePath(
    alloc: std.mem.Allocator,
    from_file: []const u8,
    source: []const u8,
    include_paths: []const ([]const u8),
): RaiiColError!OwnedBytes? {
    let search_source = source;
    let is_cap_builtin = false;

    if (stripped := stripPrefix(source, "cap:")) {
        search_source = normalizeCapBuiltinName(stripped);
        is_cap_builtin = true;
    } else if (stripped := stripPrefix(source, "std/")) {
        search_source = normalizeCapBuiltinName(stripped);
        is_cap_builtin = true;
    }

    if (is_cap_builtin) {
        if (res := resolveCapFromManifest(alloc, search_source, include_paths)?) {
            return res;
        }
        let i: usize = 0;
        while (i < include_paths.len) : (i += 1) {
            const p = joinPaths(alloc, include_paths[i], search_source)?;
            if (res := resolveFileOrDir(alloc, p.asSlice())?) {
                return res;
            }
        }
        const default_lib = joinPaths(alloc, "/data/dev/cp/lib", search_source)?;
        if (res := resolveFileOrDir(alloc, default_lib.asSlice())?) {
            return res;
        }
        return null;
    }

    const from_parent_raw = pathParent(from_file);
    const from_parent: []const u8 = if (from_parent_raw.len > 0) from_parent_raw else ".";

    if (std.mem.startsWith(u8, search_source, "./")
        || std.mem.startsWith(u8, search_source, "../")
        || std.mem.startsWith(u8, search_source, "/"))
    {
        const base_path = joinPaths(alloc, from_parent, search_source)?;
        if (res := resolveFileOrDir(alloc, base_path.asSlice())?) {
            return res;
        }

        // Legacy path remaps
        let r1 = OwnedBytes.init(alloc);
        appendReplacedSubstr(&r1, search_source, "lib/event_loop", "lib/event")?;
        let r2 = OwnedBytes.init(alloc);
        appendReplacedSubstr(&r2, r1.asSlice(), "lib/collections", "lib/col")?;
        let r3 = OwnedBytes.init(alloc);
        appendReplacedSubstr(&r3, r2.asSlice(), "lib/compress", "lib/pack")?;
        let r4 = OwnedBytes.init(alloc);
        appendReplacedSubstr(&r4, r3.asSlice(), "lib/events.cp", "lib/event/emitter.cp")?;
        if (!std.mem.eql(u8, r4.asSlice(), search_source)) {
            const remapped_base = joinPaths(alloc, from_parent, r4.asSlice())?;
            if (res := resolveFileOrDir(alloc, remapped_base.asSlice())?) {
                return res;
            }
        }

        let i: usize = 0;
        while (i < include_paths.len) : (i += 1) {
            const p = joinPaths(alloc, include_paths[i], search_source)?;
            if (res := resolveFileOrDir(alloc, p.asSlice())?) {
                return res;
            }
        }
        return null;
    }

    // External package resolution
    const candidates = externalPackageCandidates(alloc, search_source)?;
    const is_scoped = search_source.len > 0 && search_source[0] == '@';

    // 1. Walk upward for cap_modules/
    let cur_dir = from_parent;
    while (cur_dir.len > 0) {
        const dep_root = joinPaths(alloc, cur_dir, "cap_modules")?;
        if (res := resolveExternalInRoot(alloc, dep_root.asSlice(), &candidates, is_scoped)?) {
            return res;
        }
        const next_par = pathParent(cur_dir);
        if (next_par.len == 0 || std.mem.eql(u8, next_par, cur_dir)) break;
        cur_dir = next_par;
    }

    // 2. Global ~/.cap/global/cap_modules
    let home: []const u8 = "~";
    if (h_ptr := std.c.getenv("HOME")) {
        home = std.mem.span(h_ptr);
    }
    const global_root = joinPaths(alloc, home, ".cap/global/cap_modules")?;
    if (res := resolveExternalInRoot(alloc, global_root.asSlice(), &candidates, is_scoped)?) {
        return res;
    }

    // 3. include_paths & include_paths/cap_modules
    let i: usize = 0;
    while (i < include_paths.len) : (i += 1) {
        if (res := resolveExternalInRoot(alloc, include_paths[i], &candidates, is_scoped)?) {
            return res;
        }
        const inc_mod = joinPaths(alloc, include_paths[i], "cap_modules")?;
        if (res := resolveExternalInRoot(alloc, inc_mod.asSlice(), &candidates, is_scoped)?) {
            return res;
        }
    }

    // 4. Walk upward for packages/
    let pkg_dir = from_parent;
    while (pkg_dir.len > 0) {
        const pkg_root = joinPaths(alloc, pkg_dir, "packages")?;
        if (res := resolveExternalInRoot(alloc, pkg_root.asSlice(), &candidates, is_scoped)?) {
            return res;
        }
        const next_par = pathParent(pkg_dir);
        if (next_par.len == 0 || std.mem.eql(u8, next_par, pkg_dir)) break;
        pkg_dir = next_par;
    }

    // 5. Fallback /data/dev/cp/packages
    return resolveExternalInRoot(alloc, "/data/dev/cp/packages", &candidates, is_scoped);
}

// ============================================================================
// Cycle-Safe Import Graph Collector & CapHubResolution
// ============================================================================

pub struct ImportGraphEdge {
    pub from_idx: u32 = 0,
    pub to_idx: u32 = 0,
    pub raw_source: StrSlice = StrSlice{},
    pub is_reexport: bool = false,
}

pub struct CapHubMount {
    pub ns: StrSlice = StrSlice{},
    pub target_path: StrSlice = StrSlice{},
}

pub struct CapHubResolution {
    pub uses_cap_hub: bool = false,
    pub aliases: StringList,
    pub mounts: ManagedVec<CapHubMount>,
    pub used_packages: StringList,
    pub pool: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): CapHubResolution {
        return CapHubResolution{
            uses_cap_hub: false,
            aliases: StringList.init(alloc),
            mounts: ManagedVec<CapHubMount>.init(alloc),
            used_packages: StringList.init(alloc),
            pool: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.aliases.~init();
        _.mounts.~init();
        _.used_packages.~init();
        _.pool.~init();
    }

    pub fn addMount(*_, ns: []const u8, target_path: []const u8): RaiiColError!void {
        const pbytes = _.pool.asSlice();
        let i: usize = 0;
        while (i < _.mounts.len) : (i += 1) {
            if (std.mem.eql(u8, _.mounts.items[i].ns.slice(pbytes), ns)) {
                return;
            }
        }
        const ns_sl = internSlice(&_.pool, ns)?;
        const tp_sl = internSlice(&_.pool, target_path)?;
        _.mounts.push(CapHubMount{ ns: ns_sl, target_path: tp_sl })?;
    }
}

pub struct ResolvedGraph {
    pub files: StringList,
    pub edges: ManagedVec<ImportGraphEdge>,
    pub cap_hub: CapHubResolution,
    pub errors: OwnedBytes,
    pub pool: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): ResolvedGraph {
        return ResolvedGraph{
            files: StringList.init(alloc),
            edges: ManagedVec<ImportGraphEdge>.init(alloc),
            cap_hub: CapHubResolution.init(alloc),
            errors: OwnedBytes.init(alloc),
            pool: OwnedBytes.init(alloc),
        };
    }

    ~init() { _.files.~init(); _.edges.~init(); _.cap_hub.~init(); _.errors.~init(); _.pool.~init(); }
    pub fn hasErrors(): bool { return _.errors.len > 0; }
    pub fn fileCount(): usize { return _.files.count(); }
    pub fn edgeCount(): usize { return _.edges.len; }
}

fn resolveGraphVisit(
    alloc: std.mem.Allocator,
    path: []const u8,
    include_paths: []const ([]const u8),
    processed: *ManagedStringMap<u32>,
    graph: *ResolvedGraph,
    track_cap_hub: bool,
    depth: usize,
): RaiiColError!u32 {
    const abs_buf = canonicalizePath(alloc, path)?;
    const abs_path = abs_buf.asSlice();

    if (existing_idx := processed.get(abs_path)) {
        return existing_idx;
    }

    const file_idx = graph.files.count() as u32;
    graph.files.push(abs_path)?;
    processed.put(abs_path, file_idx)?;

    if (depth >= 128) {
        graph.errors.appendFmt("import depth limit exceeded at {s}\n", .{abs_path})?;
        return file_idx;
    }

    const code_opt = readFileOwned(alloc, abs_path);
    if (code_opt == null) {
        graph.errors.appendFmt("failed to read file: {s}\n", .{abs_path})?;
        return file_idx;
    }
    const code_buf = code_opt.?;
    const code = code_buf.asSlice();

    const lex_out = tokenize(alloc, code)?;
    let pool = AstPool.init(alloc);
    let diags = DiagnosticBag.init(alloc);
    let parser = Parser.init(
        alloc,
        code,
        lex_out.tokens.asSlice(),
        lex_out.string_pool.asSlice(),
        &pool,
        &diags,
        activeLimits(),
    );
    const module = parseModuleWithRecovery(&parser)?;
    if (diags.hasErrors()) {
        diags.renderAll(code, abs_path, &graph.errors)?;
        return file_idx;
    }

    let referenced = ManagedStringMap<bool>.init(alloc);
    if (track_cap_hub) {
        const hub_aliases = extractCapHubAliases(alloc, &pool, code, module)?;
        if (hub_aliases.uses_cap_hub) {
            graph.cap_hub.uses_cap_hub = true;
            let a: usize = 0;
            while (a < hub_aliases.aliases.count()) : (a += 1) {
                * = graph.cap_hub.aliases.pushUnique(hub_aliases.aliases.get(a))?;
            }
            let members = scanCapHubMembers(alloc, code, &hub_aliases.aliases)?;
            let s: usize = 0;
            while (s < hub_aliases.named_specs.count()) : (s += 1) {
                const sp_name = hub_aliases.named_specs.get(s);
                const t_opt = resolveCapHubTarget(alloc, sp_name)?;
                if (t_opt != null) {
                    members.put(sp_name, true)?;
                }
            }
            let slot: usize = 0;
            while (slot < members.slotCount()) : (slot += 1) {
                if (members.isOccupied(slot)) {
                    const ns = members.keyAt(slot);
                    const rel_opt = resolveCapHubTarget(alloc, ns)?;
                    if (rel_cp := rel_opt) {
                        const sub_opt = findLibFile(alloc, rel_cp.asSlice(), include_paths)?;
                        if (sub_abs := sub_opt) {
                            graph.cap_hub.addMount(ns, sub_abs.asSlice())?;
                        }
                    }
                }
            }
        }
        const ref_map = collectModuleReferencedIdents(alloc, &pool, code, module)?;
        let rslot: usize = 0;
        while (rslot < ref_map.slotCount()) : (rslot += 1) {
            if (ref_map.isOccupied(rslot)) {
                referenced.put(ref_map.keyAt(rslot), true)?;
            }
        }
    }

    const item_ids = pool.getIdSlice(module.body);
    let i: usize = 0;
    while (i < item_ids.len) : (i += 1) {
        const item = pool.getItem(item_ids[i]);
        switch (item) {
            .Import => |imp_id| {
                const imp = pool.getImport(imp_id);
                const src = pool.strSlice(code, imp.source);
                if (isCapHubSource(src)) {
                    continue;
                }
                if (track_cap_hub && isExternalPackageSource(src)) {
                    if (!isImportUsed(&pool, code, imp, &referenced)) {
                        continue;
                    }
                    * = graph.cap_hub.used_packages.pushUnique(src)?;
                } else if (track_cap_hub && std.mem.startsWith(u8, src, "cap:") && isImportUsed(&pool, code, imp, &referenced)) {
                    * = graph.cap_hub.used_packages.pushUnique(src)?;
                }
                const res_opt = resolveSourcePath(alloc, abs_path, src, include_paths)?;
                if (resolved := res_opt) {
                    const to_idx = resolveGraphVisit(
                        alloc,
                        resolved.asSlice(),
                        include_paths,
                        processed,
                        graph,
                        track_cap_hub,
                        depth + 1,
                    )?;
                    const raw_sl = internSlice(&graph.pool, src)?;
                    graph.edges.push(ImportGraphEdge{
                        from_idx: file_idx,
                        to_idx: to_idx,
                        raw_source: raw_sl,
                        is_reexport: false,
                    })?;
                }
            },
            .Export => |exp_id| {
                const exp = pool.getExport(exp_id);
                if (src_ref := exp.source) {
                    const src = pool.strSlice(code, src_ref);
                    if (track_cap_hub && (isExternalPackageSource(src) || std.mem.startsWith(u8, src, "cap:"))) {
                        * = graph.cap_hub.used_packages.pushUnique(src)?;
                    }
                    const res_opt = resolveSourcePath(alloc, abs_path, src, include_paths)?;
                    if (resolved := res_opt) {
                        const to_idx = resolveGraphVisit(
                            alloc,
                            resolved.asSlice(),
                            include_paths,
                            processed,
                            graph,
                            track_cap_hub,
                            depth + 1,
                        )?;
                        const raw_sl = internSlice(&graph.pool, src)?;
                        graph.edges.push(ImportGraphEdge{
                            from_idx: file_idx,
                            to_idx: to_idx,
                            raw_source: raw_sl,
                            is_reexport: true,
                        })?;
                    }
                }
            },
            else => {},
        }
    }

    return file_idx;
}

/// Cycle-safe dependency collector (1:1 parity with `resolver.rs::resolve_dependencies`).
pub fn resolveDependencies(
    alloc: std.mem.Allocator,
    path: []const u8,
    include_paths: []const ([]const u8),
): RaiiColError!ResolvedGraph {
    let graph = ResolvedGraph.init(alloc);
    let processed = ManagedStringMap<u32>.init(alloc);
    * = resolveGraphVisit(alloc, path, include_paths, &processed, &graph, false, 0)?;
    return graph;
}

/// Cycle-safe import graph + cap-hub collector (1:1 parity with `resolver.rs::resolve_imports_with_cap_hub`).
pub fn resolveImportsWithCapHub(
    alloc: std.mem.Allocator,
    path: []const u8,
    include_paths: []const ([]const u8),
): RaiiColError!ResolvedGraph {
    let graph = ResolvedGraph.init(alloc);
    let processed = ManagedStringMap<u32>.init(alloc);
    * = resolveGraphVisit(alloc, path, include_paths, &processed, &graph, true, 0)?;
    return graph;
}
