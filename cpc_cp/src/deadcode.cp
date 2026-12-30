// cpc_cp/src/deadcode.cp
// 1:1 lossless port of cpc/src/deadcode.rs:
// Static dead-code audit for unused exported symbols (`pub fn`, `pub struct`, `pub enum`, `pub const`).

import std from "std";
import { OwnedBytes, ManagedVec, ManagedStringMap, RaiiColError } from "cap:col";
import { StrSlice } from "./diagnostic.cp";

pub struct ExportedDecl {
    pub file: StrSlice = StrSlice{},
    pub file_idx: usize = 0,
    pub line: usize = 0,
    pub kind: []const u8 = "",
    pub name: StrSlice = StrSlice{},

    pub fn fileText(pool: []const u8): []const u8 {
        return _.file.slice(pool);
    }

    pub fn nameText(pool: []const u8): []const u8 {
        return _.name.slice(pool);
    }
}

pub struct DeadcodeReport {
    pub files_scanned: usize = 0,
    pub symbols_checked: usize = 0,
    pub unused: ManagedVec<ExportedDecl>,
    pub pool: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): DeadcodeReport {
        return DeadcodeReport{
            files_scanned: 0,
            symbols_checked: 0,
            unused: ManagedVec<ExportedDecl>.init(alloc),
            pool: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.unused.~init();
        _.pool.~init();
    }

    pub fn unusedCount(): usize {
        return _.unused.len;
    }

    pub fn isClean(): bool {
        return _.unused.len == 0;
    }

    pub fn formatReport(out: *OwnedBytes): RaiiColError!void {
        const pool = _.pool.asSlice();
        let i: usize = 0;
        while (i < _.unused.len) : (i += 1) {
            const item = _.unused.items[i];
            out.appendFmt("{s}:{d}: unused pub {s} {s}\n", .{
                item.fileText(pool),
                item.line,
                item.kind,
                item.nameText(pool),
            })?;
        }
        out.appendFmt(
            "deadcode: {d} unused exported symbol(s) (checked {d} symbols across {d} files)\n",
            .{ _.unused.len, _.symbols_checked, _.files_scanned },
        )?;
    }
}

pub struct MemorySourceFile {
    pub path: []const u8 = "",
    pub source: []const u8 = "",
}

fn internStr(pool: *OwnedBytes, s: []const u8): RaiiColError!StrSlice {
    if (s.len == 0) return StrSlice{ start: 0, len: 0 };
    const start = pool.len as u32;
    pool.appendSlice(s)?;
    return StrSlice{ start: start, len: s.len as u32 };
}

fn isSkipDir(name: []const u8): bool {
    return std.mem.eql(u8, name, ".git")
        || std.mem.eql(u8, name, ".cap")
        || std.mem.eql(u8, name, ".zig-cache")
        || std.mem.eql(u8, name, "zig-cache")
        || std.mem.eql(u8, name, "node_modules")
        || std.mem.eql(u8, name, "target")
        || std.mem.eql(u8, name, "bin")
        || std.mem.eql(u8, name, "vendor");
}

fn isIdentStart(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || b == '_';
}

fn isIdentContinue(b: u8): bool {
    return isIdentStart(b) || (b >= '0' && b <= '9');
}

fn isAsciiSpace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\r' || b == '\n';
}

/// Strips comments (`// ...`, `/* ... */`) and string/char/template literals while
/// preserving exact newline positions so 1-based line numbers remain identical.
pub fn stripCommentsAndStrings(alloc: std.mem.Allocator, src: []const u8): RaiiColError!OwnedBytes {
    let out = OwnedBytes.init(alloc);
    out.reserve(src.len)?;
    let i: usize = 0;
    let in_block_comment = false;

    while (i < src.len) {
        const b = src[i];
        if (in_block_comment) {
            if (b == '*' && i + 1 < src.len && src[i + 1] == '/') {
                in_block_comment = false;
                out.appendSlice("  ")?;
                i += 2;
            } else if (b == '\n') {
                out.appendByte('\n')?;
                i += 1;
            } else {
                out.appendByte(' ')?;
                i += 1;
            }
            continue;
        }

        // Line comment
        if (b == '/' && i + 1 < src.len && src[i + 1] == '/') {
            while (i < src.len && src[i] != '\n') : (i += 1) {
                out.appendByte(' ')?;
            }
            continue;
        }

        // Block comment
        if (b == '/' && i + 1 < src.len && src[i + 1] == '*') {
            in_block_comment = true;
            out.appendSlice("  ")?;
            i += 2;
            continue;
        }

        // String / char / template literals
        if (b == '"' || b == '\'' || b == '`') {
            const quote = b;
            out.appendByte(' ')?;
            i += 1;
            while (i < src.len) {
                const c = src[i];
                if (c == '\\' && i + 1 < src.len) {
                    out.appendByte(' ')?;
                    if (src[i + 1] == '\n') {
                        out.appendByte('\n')?;
                    } else {
                        out.appendByte(' ')?;
                    }
                    i += 2;
                    continue;
                }
                if (c == quote) {
                    out.appendByte(' ')?;
                    i += 1;
                    break;
                }
                if (c == '\n') {
                    out.appendByte('\n')?;
                } else {
                    out.appendByte(' ')?;
                }
                i += 1;
            }
            continue;
        }

        // Normal code bytes (ASCII or UTF-8 multi-byte preserved verbatim)
        out.appendByte(b)?;
        i += 1;
    }

    return out;
}

pub struct ParsedDecl {
    pub kind: []const u8 = "",
    pub name: []const u8 = "",
}

fn nextWsToken(s: []const u8, pos: *usize): ([]const u8)? {
    let i = pos.*;
    while (i < s.len && isAsciiSpace(s[i])) : (i += 1) {}
    if (i >= s.len) {
        pos.* = i;
        return null;
    }
    const start = i;
    while (i < s.len && !isAsciiSpace(s[i])) : (i += 1) {}
    pos.* = i;
    return s[start..i];
}

/// Parses a `pub [async|extern|inline|comptime|export]* (fn|struct|enum|const) <name>` line.
pub fn parseExportedDecl(line: []const u8): ParsedDecl? {
    let pos: usize = 0;
    while (pos < line.len && isAsciiSpace(line[pos])) : (pos += 1) {}
    if (!std.mem.startsWith(u8, line[pos..], "pub")) return null;
    pos += 3;
    if (pos >= line.len || !isAsciiSpace(line[pos])) return null;

    let kw = nextWsToken(line, &pos) orelse return null;
    while (std.mem.eql(u8, kw, "async") || std.mem.eql(u8, kw, "extern")
        || std.mem.eql(u8, kw, "inline") || std.mem.eql(u8, kw, "comptime")
        || std.mem.eql(u8, kw, "export"))
    {
        kw = nextWsToken(line, &pos) orelse return null;
    }

    let kind: []const u8 = "";
    if (std.mem.eql(u8, kw, "fn")) {
        kind = "fn";
    } else if (std.mem.eql(u8, kw, "struct")) {
        kind = "struct";
    } else if (std.mem.eql(u8, kw, "enum")) {
        kind = "enum";
    } else if (std.mem.eql(u8, kw, "const")) {
        kind = "const";
    } else {
        return null;
    }

    const raw_name = nextWsToken(line, &pos) orelse return null;
    if (raw_name.len == 0 || !isIdentStart(raw_name[0])) return null;
    let end: usize = 1;
    while (end < raw_name.len && isIdentContinue(raw_name[end])) : (end += 1) {}
    const name = raw_name[0..end];

    if (std.mem.eql(u8, name, "main") || std.mem.eql(u8, name, "init")
        || std.mem.startsWith(u8, name, "__cp_"))
    {
        return null;
    }
    return ParsedDecl{ kind: kind, name: name };
}

fn readFileInto(path: []const u8, out: *OwnedBytes): bool {
    out.clear();
    const io = std.Io.Threaded.global_single_threaded.io();
    const f = std.Io.Dir.openFile(.cwd(), io, path, .{}) catch return false;
    defer f.close(io);
    const st = f.stat(io) catch return false;
    const size = st.size as usize;
    if (size == 0) return true;
    out.reserve(size) catch return false;
    out.len = size;
    out.items = out.buf[0..size];
    const n = f.readPositionalAll(io, out.items, 0) catch {
        out.clear();
        return false;
    };
    out.truncate(n);
    return true;
}

fn collectCpFilesRecursive(
    alloc: std.mem.Allocator,
    path: []const u8,
    seen: *ManagedStringMap<bool>,
    path_pool: *OwnedBytes,
    out_paths: *ManagedVec<StrSlice>,
): RaiiColError!void {
    const io = std.Io.Threaded.global_single_threaded.io();
    const st = std.Io.Dir.statFile(.cwd(), io, path, .{}) catch return;
    if (st.kind == .file) {
        if (std.mem.endsWith(u8, path, ".cp") && !std.mem.endsWith(u8, path, ".d.cp")) {
            if (!seen.contains(path)) {
                seen.put(path, true)?;
                out_paths.push(internStr(path_pool, path)?)?;
            }
        }
        return;
    }
    if (st.kind != .directory) return;

    let dir = std.Io.Dir.openDir(.cwd(), io, path, .{ .iterate = true }) catch return;
    defer dir.close(io);

    // Collect child names in this directory first so nested recursion doesn't alias iterator buffer
    let child_pool = OwnedBytes.init(alloc);
    let child_names = ManagedVec<StrSlice>.init(alloc);
    let child_is_dir = ManagedVec<bool>.init(alloc);

    let it = dir.iterate();
    while (entry := it.next(io) catch null) {
        if (entry.kind == .directory && isSkipDir(entry.name)) {
            continue;
        }
        child_names.push(internStr(&child_pool, entry.name)?)?;
        child_is_dir.push(entry.kind == .directory)?;
    }

    let joined = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < child_names.len) : (i += 1) {
        const ename = child_names.items[i].slice(child_pool.asSlice());
        joined.clear();
        if (path.len > 0 && !std.mem.eql(u8, path, ".")) {
            joined.appendSlice(path)?;
            if (!std.mem.endsWith(u8, path, "/")) {
                joined.appendByte('/')?;
            }
        }
        joined.appendSlice(ename)?;
        if (child_is_dir.items[i]) {
            collectCpFilesRecursive(alloc, joined.asSlice(), seen, path_pool, out_paths)?;
        } else if (std.mem.endsWith(u8, ename, ".cp") && !std.mem.endsWith(u8, ename, ".d.cp")) {
            const full = joined.asSlice();
            if (!seen.contains(full)) {
                seen.put(full, true)?;
                out_paths.push(internStr(path_pool, full)?)?;
            }
        }
    }
}

fn sortPathSlices(pool: []const u8, slices: []StrSlice) {
    // Simple deterministic insertion sort (typical repo file counts are small-to-medium)
    let i: usize = 1;
    while (i < slices.len) : (i += 1) {
        const key = slices[i];
        const key_s = key.slice(pool);
        let j = i;
        while (j > 0 && std.mem.order(u8, slices[j - 1].slice(pool), key_s) == .gt) {
            slices[j] = slices[j - 1];
            j -= 1;
        }
        slices[j] = key;
    }
}

fn scanSingleSource(
    alloc: std.mem.Allocator,
    file_idx: usize,
    file_path: []const u8,
    src: []const u8,
    decl_pool: *OwnedBytes,
    decls: *ManagedVec<ExportedDecl>,
    total_counts: *ManagedStringMap<usize>,
    line_counts: *ManagedStringMap<usize>,
    line_key_buf: *OwnedBytes,
): RaiiColError!void {
    const cleaned = stripCommentsAndStrings(alloc, src)?;
    const text = cleaned.asSlice();
    const file_ref = internStr(decl_pool, file_path)?;

    let line_no: usize = 1;
    let line_start: usize = 0;
    let idx: usize = 0;
    while (idx <= text.len) : (idx += 1) {
        if (idx == text.len || text[idx] == '\n') {
            let line_end = idx;
            if (line_end > line_start && text[line_end - 1] == '\r') {
                line_end -= 1;
            }
            const line = text[line_start..line_end];

            if (pd := parseExportedDecl(line)) {
                const name_ref = internStr(decl_pool, pd.name)?;
                decls.push(ExportedDecl{
                    file: file_ref,
                    file_idx: file_idx,
                    line: line_no,
                    kind: pd.kind,
                    name: name_ref,
                })?;
            }

            // Extract identifiers on this line
            let j: usize = 0;
            while (j < line.len) {
                if (isIdentStart(line[j])) {
                    const id_start = j;
                    j += 1;
                    while (j < line.len && isIdentContinue(line[j])) : (j += 1) {}
                    const ident = line[id_start..j];

                    const prev_total = total_counts.get(ident) orelse 0;
                    total_counts.put(ident, prev_total + 1)?;

                    line_key_buf.clear();
                    line_key_buf.appendFmt("{d}:{d}:{s}", .{ file_idx, line_no, ident })?;
                    const lkey = line_key_buf.asSlice();
                    const prev_line = line_counts.get(lkey) orelse 0;
                    line_counts.put(lkey, prev_line + 1)?;
                } else {
                    j += 1;
                }
            }

            line_no += 1;
            line_start = idx + 1;
        }
    }
}

fn finalizeReport(
    alloc: std.mem.Allocator,
    files_scanned: usize,
    decl_pool: []const u8,
    decls: []const ExportedDecl,
    total_counts: &ManagedStringMap<usize>,
    line_counts: &ManagedStringMap<usize>,
): RaiiColError!DeadcodeReport {
    let report = DeadcodeReport.init(alloc);
    report.files_scanned = files_scanned;
    report.symbols_checked = decls.len;

    let key_buf = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < decls.len) : (i += 1) {
        const d = decls[i];
        const name = d.nameText(decl_pool);
        const total = total_counts.get(name) orelse 0;

        key_buf.clear();
        key_buf.appendFmt("{d}:{d}:{s}", .{ d.file_idx, d.line, name })?;
        const on_decl_line = line_counts.get(key_buf.asSlice()) orelse 0;

        const refs = if (total > on_decl_line) (total - on_decl_line) else 0;
        if (refs == 0) {
            const f_copy = internStr(&report.pool, d.fileText(decl_pool))?;
            const n_copy = internStr(&report.pool, name)?;
            report.unused.push(ExportedDecl{
                file: f_copy,
                file_idx: d.file_idx,
                line: d.line,
                kind: d.kind,
                name: n_copy,
            })?;
        }
    }
    return report;
}

/// Runs dead-code analysis across an in-memory set of `.cp` source files.
pub fn analyzeDeadcodeInMemory(
    alloc: std.mem.Allocator,
    files: []const MemorySourceFile,
): RaiiColError!DeadcodeReport {
    let decl_pool = OwnedBytes.init(alloc);
    let decls = ManagedVec<ExportedDecl>.init(alloc);
    let total_counts = ManagedStringMap<usize>.init(alloc);
    let line_counts = ManagedStringMap<usize>.init(alloc);
    let line_key_buf = OwnedBytes.init(alloc);

    let i: usize = 0;
    while (i < files.len) : (i += 1) {
        scanSingleSource(
            alloc,
            i,
            files[i].path,
            files[i].source,
            &decl_pool,
            &decls,
            &total_counts,
            &line_counts,
            &line_key_buf,
        )?;
    }

    return finalizeReport(
        alloc,
        files.len,
        decl_pool.asSlice(),
        decls.asSlice(),
        &total_counts,
        &line_counts,
    );
}

/// Runs dead-code analysis across filesystem paths (files or directories).
/// If `paths` is empty, scans `"."` recursively (1:1 parity with `cpc/src/deadcode.rs`).
pub fn analyzeDeadcode(
    alloc: std.mem.Allocator,
    paths: []const ([]const u8),
): RaiiColError!DeadcodeReport {
    let seen = ManagedStringMap<bool>.init(alloc);
    let path_pool = OwnedBytes.init(alloc);
    let file_paths = ManagedVec<StrSlice>.init(alloc);

    if (paths.len == 0) {
        collectCpFilesRecursive(alloc, ".", &seen, &path_pool, &file_paths)?;
    } else {
        let i: usize = 0;
        while (i < paths.len) : (i += 1) {
            collectCpFilesRecursive(alloc, paths[i], &seen, &path_pool, &file_paths)?;
        }
    }

    sortPathSlices(path_pool.asSlice(), file_paths.asMutSlice());

    let decl_pool = OwnedBytes.init(alloc);
    let decls = ManagedVec<ExportedDecl>.init(alloc);
    let total_counts = ManagedStringMap<usize>.init(alloc);
    let line_counts = ManagedStringMap<usize>.init(alloc);
    let line_key_buf = OwnedBytes.init(alloc);

    let src_buf = OwnedBytes.init(alloc);
    let fi: usize = 0;
    while (fi < file_paths.len) : (fi += 1) {
        const fpath = file_paths.items[fi].slice(path_pool.asSlice());
        if (readFileInto(fpath, &src_buf)) {
            scanSingleSource(
                alloc,
                fi,
                fpath,
                src_buf.asSlice(),
                &decl_pool,
                &decls,
                &total_counts,
                &line_counts,
                &line_key_buf,
            )?;
        }
    }

    return finalizeReport(
        alloc,
        file_paths.len,
        decl_pool.asSlice(),
        decls.asSlice(),
        &total_counts,
        &line_counts,
    );
}
