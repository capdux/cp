// cpc_cp/src/symgraph_query.cp
// 1:1 lossless port of cpc/src/symgraph.rs (Part 2: Queries & Rendering):
//   - `cpc map` (`queryMap`, `renderMapText`, `renderMapJson`, `--sig` wildcard matching)
//   - `cpc show <sym> [--callers] [--docs] [--expanded]` (`findSymbols`, `findCallers`, `queryShow`)
//   - `cpc affected` (`computeAffected`: reverse import graph + `lib/<mod>` -> `cap:<mod>` BFS closure)
// 100% Safe CP + Strict-RAII (0 manual allocators, 0 `std.fs.cwd()`).

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { exists, isDirectory } from "cap:fs";
import { StrSlice, appendJsonEscaped } from "./diagnostic.cp";
import {
    StringList,
    pathExists, isFilePath, isDirPath, readFileOwned, pathParent, pathFileName, joinPaths,
    canonicalizePath, normalizeLexicalPath
} from "./resolver.cp";
import {
    SymbolEntry, CallSite, FileIndex, SymbolIndex,
    displayRelPath, inferLibModuleFromPath
} from "./symgraph.cp";

// ============================================================================
// Directory Walker & Workspace SymbolIndex Builder
// ============================================================================

fn isSkipDir(name: []const u8): bool {
    return std.mem.eql(u8, name, ".git")
        || std.mem.eql(u8, name, ".cap")
        || std.mem.eql(u8, name, "target")
        || std.mem.eql(u8, name, "bin")
        || std.mem.eql(u8, name, "node_modules")
        || std.mem.eql(u8, name, "_ref")
        || std.mem.eql(u8, name, "temp")
        || std.mem.eql(u8, name, "tmp")
        || std.mem.eql(u8, name, "zig-out")
        || std.mem.eql(u8, name, ".zig-cache")
        || std.mem.eql(u8, name, "zig-cache")
        || std.mem.eql(u8, name, "cap_modules");
}

pub fn canonicalizeOrAbs(alloc: std.mem.Allocator, path: []const u8, base: ([]const u8)?): RaiiColError!OwnedBytes {
    let joined = OwnedBytes.init(alloc);
    if (path.len > 0 && path[0] == '/') {
        joined.appendSlice(path)?;
    } else if (b := base) {
        const cand = joinPaths(alloc, b, path)?;
        if (pathExists(cand.asSlice())) {
            joined.appendSlice(cand.asSlice())?;
        } else if (pathExists(path)) {
            joined.appendSlice(path)?;
        } else {
            joined.appendSlice(cand.asSlice())?;
        }
    } else {
        joined.appendSlice(path)?;
    }
    if (pathExists(joined.asSlice())) return canonicalizePath(alloc, joined.asSlice());
    return normalizeLexicalPath(alloc, joined.asSlice());
}

pub fn collectCpFiles(
    alloc: std.mem.Allocator,
    path: []const u8,
    seen: *ManagedStringMap<bool>,
    out: *StringList,
): RaiiColError!void {
    if (!pathExists(path)) return;
    if (!isDirPath(path)) {
        const fname = pathFileName(path);
        if (std.mem.endsWith(u8, fname, ".cp") && !std.mem.endsWith(u8, fname, ".d.cp")) {
            const canon = canonicalizeOrAbs(alloc, path, null)?;
            if (!seen.contains(canon.asSlice())) {
                seen.put(canon.asSlice(), true)?;
                out.push(canon.asSlice())?;
            }
        }
        return;
    }

    const io = std.Io.Threaded.global_single_threaded.io();
    let dir = std.Io.Dir.openDir(.cwd(), io, path, .{ .iterate = true }) catch return;
    defer dir.close(io);

    let child_names = StringList.init(alloc);
    let child_is_dir = ManagedVec<bool>.init(alloc);
    let it = dir.iterate();
    while (entry := it.next(io) catch null) {
        if (entry.kind == .directory && isSkipDir(entry.name)) continue;
        child_names.push(entry.name)?;
        child_is_dir.push(entry.kind == .directory)?;
    }

    let i: usize = 0;
    while (i < child_names.count()) : (i += 1) {
        const ename = child_names.get(i);
        const full = joinPaths(alloc, path, ename)?;
        if (child_is_dir.items[i]) {
            collectCpFiles(alloc, full.asSlice(), seen, out)?;
        } else if (std.mem.endsWith(u8, ename, ".cp") && !std.mem.endsWith(u8, ename, ".d.cp")) {
            const canon = canonicalizeOrAbs(alloc, full.asSlice(), null)?;
            if (!seen.contains(canon.asSlice())) {
                seen.put(canon.asSlice(), true)?;
                out.push(canon.asSlice())?;
            }
        }
    }
}

pub fn sortStringList(list: *StringList) {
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

/// Build a complete `SymbolIndex` by walking all `.cp` files under `path`.
pub fn buildSymbolIndex(alloc: std.mem.Allocator, path: []const u8): RaiiColError!SymbolIndex {
    const abs_input = canonicalizeOrAbs(alloc, path, null)?;
    const abs_str = abs_input.asSlice();
    let root_str = abs_str;
    if (isFilePath(abs_str)) {
        const par = pathParent(abs_str);
        root_str = if (par.len > 0) par else ".";
    }

    let idx = SymbolIndex.init(alloc, root_str)?;
    if (!pathExists(abs_str)) return idx;

    let cp_files = StringList.init(alloc);
    let seen = ManagedStringMap<bool>.init(alloc);
    collectCpFiles(alloc, abs_str, &seen, &cp_files)?;
    sortStringList(&cp_files);

    let i: usize = 0;
    while (i < cp_files.count()) : (i += 1) {
        const fpath = cp_files.get(i);
        const src_opt = readFileOwned(alloc, fpath);
        if (src_buf := src_opt) {
            * = idx.indexFileSource(fpath, src_buf.asSlice())?;
        }
    }
    return idx;
}

// ============================================================================
// String & Wildcard Helpers
// ============================================================================

fn asciiLower(b: u8): u8 {
    if (b >= 'A' && b <= 'Z') return b + 32;
    return b;
}

fn eqlAsciiCi(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (asciiLower(a[i]) != asciiLower(b[i])) return false;
    }
    return true;
}

fn containsAsciiCi(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) : (i += 1) {
        let j: usize = 0;
        let ok = true;
        while (j < needle.len) : (j += 1) {
            if (asciiLower(haystack[i + j]) != asciiLower(needle[j])) {
                ok = false;
                break;
            }
        }
        if (ok) return true;
    }
    return false;
}

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) : (start += 1) {}
    let end = s.len;
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) : (end -= 1) {}
    return s[start..end];
}

/// Wildcard (`*`) and case-insensitive substring matching for `--sig`.
pub fn wildcardMatchCi(pattern: []const u8, text: []const u8): bool {
    if (std.mem.indexOfScalar(u8, pattern, '*') == null) {
        return containsAsciiCi(text, pattern);
    }
    let pi: usize = 0;
    let ti: usize = 0;
    let has_star = false;
    let star_pi: usize = 0;
    let star_ti: usize = 0;

    while (ti < text.len) {
        if (pi < pattern.len && asciiLower(pattern[pi]) == asciiLower(text[ti])) {
            pi += 1;
            ti += 1;
        } else if (pi < pattern.len && pattern[pi] == '*') {
            has_star = true;
            star_pi = pi;
            star_ti = ti;
            pi += 1;
        } else if (has_star) {
            pi = star_pi + 1;
            star_ti += 1;
            ti = star_ti;
        } else {
            return false;
        }
    }
    while (pi < pattern.len && pattern[pi] == '*') : (pi += 1) {}
    return pi == pattern.len;
}

fn firstDocLine(doc: []const u8): []const u8 {
    let start: usize = 0;
    let i: usize = 0;
    while (i <= doc.len) : (i += 1) {
        if (i == doc.len || doc[i] == '\n') {
            const line = trimAscii(doc[start..i]);
            if (line.len > 0) return line;
            start = i + 1;
        }
    }
    return "";
}

fn matchesSigPattern(index: &SymbolIndex, entry: SymbolEntry, pattern: []const u8): bool {
    return wildcardMatchCi(pattern, index.text(entry.name))
        || wildcardMatchCi(pattern, index.text(entry.signature))
        || wildcardMatchCi(pattern, index.text(entry.kind));
}

fn readLineRange(alloc: std.mem.Allocator, path: []const u8, start_line: usize, end_line: usize): RaiiColError!OwnedBytes? {
    const src_opt = readFileOwned(alloc, path);
    if (src_opt == null) return null;
    const src_buf = src_opt.?;
    const src = src_buf.asSlice();
    if (src.len == 0) return null;

    let out = OwnedBytes.init(alloc);
    const s = if (start_line > 0) start_line else 1;
    const e = if (end_line >= s) end_line else s;

    let cur_line: usize = 1;
    let line_start: usize = 0;
    let i: usize = 0;
    while (i <= src.len) : (i += 1) {
        if (i == src.len || src[i] == '\n') {
            let line_end = i;
            if (line_end > line_start && src[line_end - 1] == '\r') line_end -= 1;
            if (cur_line >= s && cur_line <= e) {
                if (out.len > 0) out.appendByte('\n')?;
                out.appendSlice(src[line_start..line_end])?;
            }
            if (cur_line >= e) break;
            cur_line += 1;
            line_start = i + 1;
        }
    }
    if (out.len == 0) return null;
    return out;
}

// ============================================================================
// `cpc map` Query & Rendering
// ============================================================================

pub struct MapFileEntry {
    pub file_idx: u32 = 0,
    pub sym_idx_start: u32 = 0,
    pub sym_idx_len: u32 = 0,
}

pub struct MapQueryResult {
    pub files: ManagedVec<MapFileEntry>,
    pub sym_indices: ManagedVec<u32>,
    pub total_files: usize = 0,
    pub total_symbols: usize = 0,

    pub static fn init(alloc: std.mem.Allocator): MapQueryResult {
        return MapQueryResult{
            files: ManagedVec<MapFileEntry>.init(alloc),
            sym_indices: ManagedVec<u32>.init(alloc),
            total_files: 0,
            total_symbols: 0,
        };
    }

    ~init() {
        _.files.~init();
        _.sym_indices.~init();
    }
}

pub fn queryMap(
    alloc: std.mem.Allocator,
    index: &SymbolIndex,
    sig_filter: ([]const u8)?,
): RaiiColError!MapQueryResult {
    let out = MapQueryResult.init(alloc);
    let fi: usize = 0;
    while (fi < index.files.len) : (fi += 1) {
        const f = index.files.items[fi];
        const start_in_out = out.sym_indices.len as u32;
        let k: usize = 0;
        while (k < (f.sym_len as usize)) : (k += 1) {
            const sym_idx = (f.sym_start as usize) + k;
            const sym = index.symbols.items[sym_idx];
            let keep = true;
            if (pat := sig_filter) {
                keep = matchesSigPattern(index, sym, pat);
            }
            if (keep) {
                out.sym_indices.push(sym_idx as u32)?;
            }
        }
        const matched_len = (out.sym_indices.len as u32) - start_in_out;
        if (sig_filter != null && matched_len == 0) continue;
        out.total_symbols += matched_len as usize;
        out.files.push(MapFileEntry{
            file_idx: fi as u32,
            sym_idx_start: start_in_out,
            sym_idx_len: matched_len,
        })?;
    }
    out.total_files = out.files.len;
    return out;
}

fn appendLineColPadded4(out: *OwnedBytes, line: usize): RaiiColError!void {
    out.appendFmt("L{d}", .{line})?;
    if (line < 10) { out.appendSlice("   ")?; }
    else if (line < 100) { out.appendSlice("  ")?; }
    else if (line < 1000) { out.appendSlice(" ")?; }
}

pub fn renderMapText(
    index: &SymbolIndex,
    res: &MapQueryResult,
    docs: bool,
    out: *OwnedBytes,
): RaiiColError!void {
    let i: usize = 0;
    while (i < res.files.len) : (i += 1) {
        const mf = res.files.items[i];
        const f = index.files.items[mf.file_idx as usize];
        out.appendFmt("{s} ({d} symbols)\n", .{ index.text(f.path), mf.sym_idx_len })?;
        let k: usize = 0;
        while (k < (mf.sym_idx_len as usize)) : (k += 1) {
            const sym = index.symbols.items[res.sym_indices.items[(mf.sym_idx_start as usize) + k] as usize];
            out.appendSlice(if (sym.has_owner) "    " else "  ")?;
            appendLineColPadded4(out, sym.line)?;
            out.appendByte(' ')?;
            out.appendSlice(index.text(sym.signature))?;
            if (docs && sym.has_doc) {
                const first = firstDocLine(index.text(sym.doc));
                if (first.len > 0) {
                    out.appendSlice("  // ")?;
                    out.appendSlice(first)?;
                }
            }
            out.appendByte('\n')?;
        }
    }
    out.appendFmt("\nSummary: {d} files, {d} symbols\n", .{ res.total_files, res.total_symbols })?;
}

fn appendSymbolJson(index: &SymbolIndex, sym: SymbolEntry, include_doc: bool, out: *OwnedBytes): RaiiColError!void {
    out.appendSlice("{\"name\":")?;
    appendJsonEscaped(out, index.text(sym.name))?;
    out.appendSlice(",\"short_name\":")?;
    appendJsonEscaped(out, index.text(sym.short_name))?;
    if (sym.has_owner) {
        out.appendSlice(",\"owner\":")?;
        appendJsonEscaped(out, index.text(sym.owner))?;
    }
    out.appendSlice(",\"kind\":")?;
    appendJsonEscaped(out, index.text(sym.kind))?;
    out.appendFmt(",\"is_pub\":{s},\"file\":", .{if (sym.is_pub) "true" else "false"})?;
    appendJsonEscaped(out, index.text(sym.file))?;
    out.appendFmt(",\"line\":{d},\"end_line\":{d},\"signature\":", .{ sym.line, sym.end_line })?;
    appendJsonEscaped(out, index.text(sym.signature))?;
    if (include_doc && sym.has_doc) {
        out.appendSlice(",\"doc\":")?;
        appendJsonEscaped(out, index.text(sym.doc))?;
    }
    out.appendByte('}')?;
}

pub fn renderMapJson(
    index: &SymbolIndex,
    res: &MapQueryResult,
    docs: bool,
    out: *OwnedBytes,
): RaiiColError!void {
    out.appendSlice("{\"root\":")?;
    appendJsonEscaped(out, index.root.asSlice())?;
    out.appendFmt(",\"total_files\":{d},\"total_symbols\":{d},\"files\":[", .{ res.total_files, res.total_symbols })?;
    let i: usize = 0;
    while (i < res.files.len) : (i += 1) {
        if (i > 0) out.appendByte(',')?;
        const mf = res.files.items[i];
        const f = index.files.items[mf.file_idx as usize];
        out.appendSlice("{\"path\":")?;
        appendJsonEscaped(out, index.text(f.path))?;
        out.appendSlice(",\"symbols\":[")?;
        let k: usize = 0;
        while (k < (mf.sym_idx_len as usize)) : (k += 1) {
            if (k > 0) out.appendByte(',')?;
            const sym = index.symbols.items[res.sym_indices.items[(mf.sym_idx_start as usize) + k] as usize];
            appendSymbolJson(index, sym, docs, out)?;
        }
        out.appendSlice("]}")?;
    }
    out.appendSlice("]}")?;
}

// ============================================================================
// `cpc show <sym> [--callers] [--docs] [--expanded]`
// ============================================================================

fn entryMatchesFileFilter(alloc: std.mem.Allocator, entry_file: []const u8, filter: ([]const u8)?): RaiiColError!bool {
    const ff = filter ?? return true;
    if (std.mem.eql(u8, entry_file, ff)) return true;
    if (std.mem.endsWith(u8, entry_file, ff)) return true;
    if (std.mem.indexOf(u8, entry_file, ff) != null) return true;
    let with_cp = OwnedBytes.init(alloc);
    with_cp.appendSlice(ff)?;
    with_cp.appendSlice(".cp")?;
    return std.mem.endsWith(u8, entry_file, with_cp.asSlice());
}

/// 3-pass symbol search (exact full name -> exact short_name -> case-insensitive),
/// supporting optional `file::sym` prefix filter.
pub fn findSymbols(
    alloc: std.mem.Allocator,
    index: &SymbolIndex,
    query: []const u8,
): RaiiColError!ManagedVec<u32> {
    let file_filter: ([]const u8)? = null;
    let sym_query = trimAscii(query);
    if (sep := std.mem.indexOf(u8, query, "::")) {
        file_filter = trimAscii(query[0..sep]);
        sym_query = trimAscii(query[sep + 2 ..]);
    }

    // Pass 1: exact match on full name (`Type.method` or `foo`)
    let exact = ManagedVec<u32>.init(alloc);
    let i: usize = 0;
    while (i < index.symbols.len) : (i += 1) {
        const s = index.symbols.items[i];
        if (entryMatchesFileFilter(alloc, index.text(s.file), file_filter)?
            && std.mem.eql(u8, index.text(s.name), sym_query))
        {
            exact.push(i as u32)?;
        }
    }
    if (exact.len > 0) return exact;

    // Pass 2: exact match on short_name
    let by_short = ManagedVec<u32>.init(alloc);
    i = 0;
    while (i < index.symbols.len) : (i += 1) {
        const s = index.symbols.items[i];
        if (entryMatchesFileFilter(alloc, index.text(s.file), file_filter)?
            && std.mem.eql(u8, index.text(s.short_name), sym_query))
        {
            by_short.push(i as u32)?;
        }
    }
    if (by_short.len > 0) return by_short;

    // Pass 3: case-insensitive fallback
    let ci = ManagedVec<u32>.init(alloc);
    i = 0;
    while (i < index.symbols.len) : (i += 1) {
        const s = index.symbols.items[i];
        if (entryMatchesFileFilter(alloc, index.text(s.file), file_filter)?
            && (eqlAsciiCi(index.text(s.name), sym_query) || eqlAsciiCi(index.text(s.short_name), sym_query)))
        {
            ci.push(i as u32)?;
        }
    }
    return ci;
}

/// Find all cross-file call sites and references to `target_sym_idx`, deduplicated & sorted.
pub fn findCallers(
    alloc: std.mem.Allocator,
    index: &SymbolIndex,
    target_sym_idx: u32,
): RaiiColError!ManagedVec<u32> {
    let out = ManagedVec<u32>.init(alloc);
    if ((target_sym_idx as usize) >= index.symbols.len) return out;
    const target = index.symbols.items[target_sym_idx as usize];
    const tgt_file_path = index.text(target.file_path);
    const tgt_name = index.text(target.name);
    const tgt_short = index.text(target.short_name);
    const tgt_kind = index.text(target.kind);
    const tgt_owner = if (target.has_owner) index.text(target.owner) else "";

    let seen = ManagedStringMap<bool>.init(alloc);
    let dedup_key = OwnedBytes.init(alloc);
    let dot_owner = OwnedBytes.init(alloc);
    let owner_dot = OwnedBytes.init(alloc);
    if (target.has_owner) {
        dot_owner.appendByte('.')?;
        dot_owner.appendSlice(tgt_owner)?;
        owner_dot.appendSlice(tgt_owner)?;
        owner_dot.appendByte('.')?;
    }

    let r: usize = 0;
    while (r < index.references.len) : (r += 1) {
        const cs = index.references.items[r];
        const cs_fp = index.text(cs.file_path);
        // Exclude self-definition identifier on declaration line (non-call)
        if (std.mem.eql(u8, cs_fp, tgt_file_path) && cs.line == target.line && !cs.is_call) {
            continue;
        }

        const cs_sym = index.text(cs.symbol);
        let matched = false;
        if (target.has_owner) {
            if (std.mem.eql(u8, cs_sym, tgt_short)) {
                if (cs.has_qualifier) {
                    const q = index.text(cs.qualifier);
                    matched = std.mem.eql(u8, q, tgt_owner)
                        || std.mem.endsWith(u8, q, dot_owner.asSlice())
                        || cs.is_call;
                } else if (cs.is_call && cs.has_caller) {
                    const caller_s = index.text(cs.caller);
                    matched = std.mem.eql(u8, caller_s, tgt_owner)
                        || std.mem.startsWith(u8, caller_s, owner_dot.asSlice());
                }
            }
        } else {
            if (std.mem.eql(u8, cs_sym, tgt_name)) {
                if (cs.has_qualifier) {
                    matched = cs.is_call || !std.mem.eql(u8, tgt_kind, "fn");
                } else {
                    matched = true;
                }
            }
        }

        if (matched) {
            dedup_key.clear();
            dedup_key.appendFmt("{s}:{d}:{d}", .{ cs_fp, cs.line, cs.col })?;
            if (!seen.contains(dedup_key.asSlice())) {
                seen.put(dedup_key.asSlice(), true)?;
                out.push(r as u32)?;
            }
        }
    }

    // Deterministic sort by (file, line, col)
    let a: usize = 1;
    while (a < out.len) : (a += 1) {
        const key_idx = out.items[a];
        const key_cs = index.references.items[key_idx as usize];
        const key_f = index.text(key_cs.file);
        let j = a;
        while (j > 0) {
            const prev_cs = index.references.items[out.items[j - 1] as usize];
            const prev_f = index.text(prev_cs.file);
            const ord = std.mem.order(u8, prev_f, key_f);
            const gt = (ord == .gt)
                || (ord == .eq && prev_cs.line > key_cs.line)
                || (ord == .eq && prev_cs.line == key_cs.line && prev_cs.col > key_cs.col);
            if (!gt) break;
            out.items[j] = out.items[j - 1];
            j -= 1;
        }
        out.items[j] = key_idx;
    }

    return out;
}

pub struct ShowMatchEntry {
    pub sym_idx: u32 = 0,
    pub has_body: bool = false,
    pub body: StrSlice = StrSlice{},
    pub has_callers: bool = false,
    pub caller_start: u32 = 0,
    pub caller_len: u32 = 0,
}

pub struct ShowQueryResult {
    pub query: OwnedBytes,
    pub matches: ManagedVec<ShowMatchEntry>,
    pub caller_indices: ManagedVec<u32>,
    pub body_pool: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator, q: []const u8): RaiiColError!ShowQueryResult {
        return ShowQueryResult{
            query: OwnedBytes.fromSlice(alloc, q)?,
            matches: ManagedVec<ShowMatchEntry>.init(alloc),
            caller_indices: ManagedVec<u32>.init(alloc),
            body_pool: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.query.~init();
        _.matches.~init();
        _.caller_indices.~init();
        _.body_pool.~init();
    }

    pub fn matchCount(): usize {
        return _.matches.len;
    }
}

pub fn queryShow(
    alloc: std.mem.Allocator,
    index: &SymbolIndex,
    symbol: []const u8,
    callers: bool,
    expanded: bool,
): RaiiColError!ShowQueryResult {
    let out = ShowQueryResult.init(alloc, symbol)?;
    const matched = findSymbols(alloc, index, symbol)?;

    let i: usize = 0;
    while (i < matched.len) : (i += 1) {
        const sidx = matched.items[i];
        const sym = index.symbols.items[sidx as usize];

        let has_body = false;
        let body_sl = StrSlice{};
        if (expanded) {
            const b_opt = readLineRange(alloc, index.text(sym.file_path), sym.line, sym.end_line)?;
            if (b := b_opt) {
                const st = out.body_pool.len as u32;
                out.body_pool.appendSlice(b.asSlice())?;
                body_sl = StrSlice{ start: st, len: b.len as u32 };
                has_body = true;
            }
        }

        let caller_start: u32 = out.caller_indices.len as u32;
        let caller_len: u32 = 0;
        if (callers) {
            const cs = findCallers(alloc, index, sidx)?;
            out.caller_indices.appendSlice(cs.asSlice())?;
            caller_len = cs.len as u32;
        }

        out.matches.push(ShowMatchEntry{
            sym_idx: sidx,
            has_body: has_body,
            body: body_sl,
            has_callers: callers,
            caller_start: caller_start,
            caller_len: caller_len,
        })?;
    }
    return out;
}

pub fn renderShowText(
    index: &SymbolIndex,
    res: &ShowQueryResult,
    docs: bool,
    expanded: bool,
    out: *OwnedBytes,
): RaiiColError!void {
    if (res.matches.len == 0) {
        out.appendFmt("No symbol matching '{s}' found under {s}\n", .{ res.query.asSlice(), index.root.asSlice() })?;
        return;
    }

    let i: usize = 0;
    while (i < res.matches.len) : (i += 1) {
        if (i > 0) out.appendSlice("---\n")?;
        const m = res.matches.items[i];
        const sym = index.symbols.items[m.sym_idx as usize];
        out.appendFmt("{s}  [{s}:{d}]\n", .{ index.text(sym.signature), index.text(sym.file), sym.line })?;

        if (docs && sym.has_doc) {
            out.appendSlice("Docs:\n")?;
            const dtxt = index.text(sym.doc);
            let ls: usize = 0;
            let p: usize = 0;
            while (p <= dtxt.len) : (p += 1) {
                if (p == dtxt.len || dtxt[p] == '\n') {
                    out.appendSlice("  ")?;
                    out.appendSlice(dtxt[ls..p])?;
                    out.appendByte('\n')?;
                    ls = p + 1;
                }
            }
        }

        if (expanded && m.has_body) {
            out.appendSlice("Body:\n")?;
            const btxt = m.body.slice(res.body_pool.asSlice());
            let ls: usize = 0;
            let off: usize = 0;
            let p: usize = 0;
            while (p <= btxt.len) : (p += 1) {
                if (p == btxt.len || btxt[p] == '\n') {
                    out.appendFmt("  {d} | {s}\n", .{ sym.line + off, btxt[ls..p] })?;
                    off += 1;
                    ls = p + 1;
                }
            }
        }

        if (m.has_callers) {
            out.appendFmt("Callers ({d}):\n", .{m.caller_len})?;
            let k: usize = 0;
            while (k < (m.caller_len as usize)) : (k += 1) {
                const cs = index.references.items[res.caller_indices.items[(m.caller_start as usize) + k] as usize];
                const ctx_s: []const u8 = if (cs.has_caller) index.text(cs.caller) else "<top-level>";
                out.appendFmt("  {s}:{d} (in {s})  {s}\n", .{
                    index.text(cs.file),
                    cs.line,
                    ctx_s,
                    index.text(cs.snippet),
                })?;
            }
        }
    }
}

pub fn renderShowJson(
    index: &SymbolIndex,
    res: &ShowQueryResult,
    docs: bool,
    out: *OwnedBytes,
): RaiiColError!void {
    out.appendSlice("{\"query\":")?;
    appendJsonEscaped(out, res.query.asSlice())?;
    out.appendSlice(",\"matches\":[")?;
    let i: usize = 0;
    while (i < res.matches.len) : (i += 1) {
        if (i > 0) out.appendByte(',')?;
        const m = res.matches.items[i];
        const sym = index.symbols.items[m.sym_idx as usize];
        out.appendSlice("{\"symbol\":")?;
        appendSymbolJson(index, sym, docs, out)?;
        if (m.has_body) {
            out.appendSlice(",\"body\":")?;
            appendJsonEscaped(out, m.body.slice(res.body_pool.asSlice()))?;
        }
        if (m.has_callers) {
            out.appendSlice(",\"callers\":[")?;
            let k: usize = 0;
            while (k < (m.caller_len as usize)) : (k += 1) {
                if (k > 0) out.appendByte(',')?;
                const cs = index.references.items[res.caller_indices.items[(m.caller_start as usize) + k] as usize];
                out.appendSlice("{\"symbol\":")?;
                appendJsonEscaped(out, index.text(cs.symbol))?;
                if (cs.has_qualifier) {
                    out.appendSlice(",\"qualifier\":")?;
                    appendJsonEscaped(out, index.text(cs.qualifier))?;
                }
                if (cs.has_caller) {
                    out.appendSlice(",\"caller\":")?;
                    appendJsonEscaped(out, index.text(cs.caller))?;
                }
                out.appendSlice(",\"file\":")?;
                appendJsonEscaped(out, index.text(cs.file))?;
                out.appendFmt(",\"line\":{d},\"col\":{d},\"is_call\":{s},\"snippet\":", .{
                    cs.line,
                    cs.col,
                    if (cs.is_call) "true" else "false",
                })?;
                appendJsonEscaped(out, index.text(cs.snippet))?;
                out.appendByte('}')?;
            }
            out.appendByte(']')?;
        }
        out.appendByte('}')?;
    }
    out.appendSlice("]}")?;
}

// ============================================================================
// `cpc affected` — Reverse Import Graph + Transitive BFS Closure
// ============================================================================

pub struct AffectedReport {
    pub changed: StringList,
    pub affected_tests: StringList,
    pub skipped_tests: StringList,
    pub total_tests: usize = 0,

    pub static fn init(alloc: std.mem.Allocator): AffectedReport {
        return AffectedReport{
            changed: StringList.init(alloc),
            affected_tests: StringList.init(alloc),
            skipped_tests: StringList.init(alloc),
            total_tests: 0,
        };
    }

    ~init() {
        _.changed.~init();
        _.affected_tests.~init();
        _.skipped_tests.~init();
    }
}

fn isDefaultTestFile(path: []const u8, root: []const u8): bool {
    const name = pathFileName(path);
    if (std.mem.startsWith(u8, name, "test_") && std.mem.endsWith(u8, name, ".cp")) return true;
    if (std.mem.endsWith(u8, name, "_test.cp")) return true;
    const rel = displayRelPath(path, root);
    return std.mem.startsWith(u8, rel, "cap/test/") && std.mem.endsWith(u8, name, ".cp");
}

struct RevEdge {
    target_key: StrSlice = StrSlice{},
    importer: StrSlice = StrSlice{},
}

fn appendRevEdge(
    pool: *OwnedBytes,
    edges: *ManagedVec<RevEdge>,
    target: []const u8,
    importer: []const u8,
): RaiiColError!void {
    const t_st = pool.len as u32;
    pool.appendSlice(target)?;
    const i_st = pool.len as u32;
    pool.appendSlice(importer)?;
    edges.push(RevEdge{
        target_key: StrSlice{ start: t_st, len: target.len as u32 },
        importer: StrSlice{ start: i_st, len: importer.len as u32 },
    })?;
}

pub fn computeAffected(
    alloc: std.mem.Allocator,
    root: []const u8,
    changed: []const ([]const u8),
    tests: []const ([]const u8),
): RaiiColError!AffectedReport {
    let report = AffectedReport.init(alloc);
    const abs_root_buf = canonicalizeOrAbs(alloc, root, null)?;
    const abs_root = abs_root_buf.asSlice();

    // 1. Collect candidate test files (abs_paths[i], labels[i])
    let cand_abs = StringList.init(alloc);
    let cand_labels = StringList.init(alloc);
    let seen_tests = ManagedStringMap<bool>.init(alloc);

    if (tests.len == 0) {
        let all_files = StringList.init(alloc);
        let seen_all = ManagedStringMap<bool>.init(alloc);
        collectCpFiles(alloc, abs_root, &seen_all, &all_files)?;
        sortStringList(&all_files);
        let i: usize = 0;
        while (i < all_files.count()) : (i += 1) {
            const f = all_files.get(i);
            if (isDefaultTestFile(f, abs_root) && !seen_tests.contains(f)) {
                seen_tests.put(f, true)?;
                cand_abs.push(f)?;
                cand_labels.push(displayRelPath(f, abs_root))?;
            }
        }
    } else {
        let i: usize = 0;
        while (i < tests.len) : (i += 1) {
            const abs_t_buf = canonicalizeOrAbs(alloc, tests[i], abs_root)?;
            const abs_t = abs_t_buf.asSlice();
            if (isDirPath(abs_t)) {
                let dir_files = StringList.init(alloc);
                let seen_dir = ManagedStringMap<bool>.init(alloc);
                collectCpFiles(alloc, abs_t, &seen_dir, &dir_files)?;
                sortStringList(&dir_files);
                let j: usize = 0;
                while (j < dir_files.count()) : (j += 1) {
                    const f = dir_files.get(j);
                    if (!seen_tests.contains(f)) {
                        seen_tests.put(f, true)?;
                        cand_abs.push(f)?;
                        cand_labels.push(displayRelPath(f, abs_root))?;
                    }
                }
            } else if (!seen_tests.contains(abs_t)) {
                seen_tests.put(abs_t, true)?;
                cand_abs.push(abs_t)?;
                cand_labels.push(tests[i])?;
            }
        }
    }

    // 2. Demand-driven transitive import graph from candidate tests
    let worklist = StringList.init(alloc);
    let indexed_set = ManagedStringMap<bool>.init(alloc);
    let i_t: usize = 0;
    while (i_t < cand_abs.count()) : (i_t += 1) {
        const tf = cand_abs.get(i_t);
        if (!indexed_set.contains(tf)) {
            indexed_set.put(tf, true)?;
            worklist.push(tf)?;
        }
    }

    let rev_pool = OwnedBytes.init(alloc);
    let rev_imports = ManagedVec<RevEdge>.init(alloc);
    let cap_mod_importers = ManagedVec<RevEdge>.init(alloc);

    let sym_idx = SymbolIndex.init(alloc, abs_root)?;
    let w_head: usize = 0;
    while (w_head < worklist.count()) : (w_head += 1) {
        const fpath = worklist.get(w_head);
        const src_opt = readFileOwned(alloc, fpath);
        if (src_opt == null) continue;
        const src_buf = src_opt.?;
        const fi_id = sym_idx.indexFileSource(fpath, src_buf.asSlice())?;
        const fi = sym_idx.files.items[fi_id as usize];

        let k: usize = 0;
        while (k < (fi.imp_len as usize)) : (k += 1) {
            const edge = sym_idx.imports.items[(fi.imp_start as usize) + k];
            if (edge.has_cap_module) {
                appendRevEdge(&rev_pool, &cap_mod_importers, sym_idx.text(edge.cap_module), fpath)?;
            }
            if (edge.has_resolved) {
                const res_p = sym_idx.text(edge.resolved_path);
                appendRevEdge(&rev_pool, &rev_imports, res_p, fpath)?;
                if (!indexed_set.contains(res_p)) {
                    indexed_set.put(res_p, true)?;
                    worklist.push(res_p)?;
                }
            }
        }
    }

    // 3. Seed BFS with normalized changed files (+ cap:<mod> dependents for lib/<mod> changes)
    let affected_files = ManagedStringMap<bool>.init(alloc);
    let queue = StringList.init(alloc);
    const rp = rev_pool.asSlice();

    let ci: usize = 0;
    while (ci < changed.len) : (ci += 1) {
        const abs_ch_buf = canonicalizeOrAbs(alloc, changed[ci], abs_root)?;
        const abs_ch = abs_ch_buf.asSlice();
        report.changed.push(changed[ci])?;
        if (!affected_files.contains(abs_ch)) {
            affected_files.put(abs_ch, true)?;
            queue.push(abs_ch)?;
        }
        if (lib_mod := inferLibModuleFromPath(abs_ch)) {
            let e: usize = 0;
            while (e < cap_mod_importers.len) : (e += 1) {
                const re = cap_mod_importers.items[e];
                if (std.mem.eql(u8, re.target_key.slice(rp), lib_mod)) {
                    const imp = re.importer.slice(rp);
                    if (!affected_files.contains(imp)) {
                        affected_files.put(imp, true)?;
                        queue.push(imp)?;
                    }
                }
            }
        }
    }

    // 4. BFS transitive reverse propagation
    let q_head: usize = 0;
    while (q_head < queue.count()) : (q_head += 1) {
        const cur = queue.get(q_head);
        if (lib_mod := inferLibModuleFromPath(cur)) {
            let e: usize = 0;
            while (e < cap_mod_importers.len) : (e += 1) {
                const re = cap_mod_importers.items[e];
                if (std.mem.eql(u8, re.target_key.slice(rp), lib_mod)) {
                    const imp = re.importer.slice(rp);
                    if (!affected_files.contains(imp)) {
                        affected_files.put(imp, true)?;
                        queue.push(imp)?;
                    }
                }
            }
        }
        let e: usize = 0;
        while (e < rev_imports.len) : (e += 1) {
            const re = rev_imports.items[e];
            if (std.mem.eql(u8, re.target_key.slice(rp), cur)) {
                const dep = re.importer.slice(rp);
                if (!affected_files.contains(dep)) {
                    affected_files.put(dep, true)?;
                    queue.push(dep)?;
                }
            }
        }
    }

    // 5. Partition candidate tests into affected vs skipped
    report.total_tests = cand_abs.count();
    let ti: usize = 0;
    while (ti < cand_abs.count()) : (ti += 1) {
        if (affected_files.contains(cand_abs.get(ti))) {
            report.affected_tests.push(cand_labels.get(ti))?;
        } else {
            report.skipped_tests.push(cand_labels.get(ti))?;
        }
    }

    return report;
}

pub fn renderAffectedText(report: &AffectedReport, out: *OwnedBytes): RaiiColError!void {
    let i: usize = 0;
    while (i < report.affected_tests.count()) : (i += 1) {
        out.appendSlice(report.affected_tests.get(i))?;
        out.appendByte('\n')?;
    }
}

fn appendStringListJson(list: &StringList, out: *OwnedBytes): RaiiColError!void {
    out.appendByte('[')?;
    let i: usize = 0;
    while (i < list.count()) : (i += 1) {
        if (i > 0) out.appendByte(',')?;
        appendJsonEscaped(out, list.get(i))?;
    }
    out.appendByte(']')?;
}

pub fn renderAffectedJson(report: &AffectedReport, out: *OwnedBytes): RaiiColError!void {
    out.appendSlice("{\"changed\":")?;
    appendStringListJson(&report.changed, out)?;
    out.appendSlice(",\"affected_tests\":")?;
    appendStringListJson(&report.affected_tests, out)?;
    out.appendSlice(",\"skipped_tests\":")?;
    appendStringListJson(&report.skipped_tests, out)?;
    out.appendFmt(",\"total_tests\":{d}}}", .{report.total_tests})?;
}
