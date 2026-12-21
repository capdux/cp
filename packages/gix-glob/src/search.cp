// packages/gix-glob/src/search.cp
const std = @import("std");
import { Pattern, Case, eqIgnoreAsciiCase, startsWith } from "./pattern.cp";

pub struct Mapping<T> {
    pub pattern: Pattern,
    pub value: T,
    pub sequence_number: usize,
    pub static fn init(pattern: Pattern, value: T, sequence_number: usize): Mapping<T> {
        return Mapping<T> { pattern: pattern, value: value, sequence_number: sequence_number };
    }
    pub fn deinit(*_) { _.pattern.deinit(); }
}

pub struct StrippedPath {
    pub path: []const u8,
    pub basename_pos: usize?,
}

pub fn stripBaseHandleRecomputeBasenamePos(base: []const u8, relative_path: []const u8, basename_pos: usize?, case: Case): StrippedPath? {
    if (case == Case.Sensitive) {
        if (!startsWith(relative_path, base)) return null;
    } else {
        if (relative_path.len < base.len || !eqIgnoreAsciiCase(relative_path[0..base.len], base)) return null;
    }
    let new_basename_pos: usize? = null;
    if (pos := basename_pos) {
        if (pos > base.len) {
            const adj = pos - base.len;
            if (adj != 0) new_basename_pos = adj;
        }
    }
    return StrippedPath { path: relative_path[base.len..], basename_pos: new_basename_pos };
}

pub fn pathParent(path: []const u8): ([]const u8)? {
    if (path.len == 0) return null;
    let end = path.len;
    while (end > 1 && (path[end - 1] == '/' || path[end - 1] == '\\')) end -= 1;
    let i = end;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/' || path[i] == '\\') return if (i == 0) path[0..1] else path[0..i];
    }
    return "";
}

pub fn pathStripPrefix(parent: []const u8, root: []const u8): ([]const u8)? {
    if (root.len == 0) return parent;
    let clean_root = root;
    while (clean_root.len > 0 && (clean_root[clean_root.len - 1] == '/' || clean_root[clean_root.len - 1] == '\\')) {
        clean_root = clean_root[0..clean_root.len - 1];
    }
    if (clean_root.len == 0) return if (parent.len > 0 && (parent[0] == '/' || parent[0] == '\\')) parent[1..] else null;
    if (!startsWith(parent, clean_root)) return null;
    if (parent.len == clean_root.len) return "";
    if (parent[clean_root.len] == '/' || parent[clean_root.len] == '\\') return parent[clean_root.len + 1..];
    return null;
}

pub type IgnoreMapping = Mapping<u8>;

pub struct DefaultIgnoreParser {
    pub dummy: u8,
    pub static fn init(): DefaultIgnoreParser { return DefaultIgnoreParser { dummy: 0 }; }
    pub fn bytesToPatterns(alloc: std.mem.Allocator, bytes: []const u8, _source: []const u8): !std.ArrayListUnmanaged(IgnoreMapping) {
        let out: std.ArrayListUnmanaged(IgnoreMapping) = .empty;
        errdefer { for (k of 0..out.items.len) out.items[k].deinit(); out.deinit(alloc); }
        let start: usize = 0;
        let line_no: usize = 1;
        let i: usize = 0;
        while (i <= bytes.len) {
            if (i == bytes.len || bytes[i] == '\n') {
                let end = i;
                if (end > start && bytes[end - 1] == '\r') end -= 1;
                const line = bytes[start..end];
                if (line.len > 0 && line[0] != '#') {
                    if (pat := try Pattern.fromBytesOwned(alloc, line)) try out.append(alloc, Mapping<u8>.init(pat, 0, line_no));
                }
                start = i + 1;
                line_no += 1;
            }
            i += 1;
        }
        return out;
    }
}

pub struct SearchList<T> {
    pub patterns: std.ArrayListUnmanaged(Mapping<T>),
    pub source: ([]u8)?,
    pub base: ([]u8)?,
    alloc: std.mem.Allocator,

    pub static fn initEmpty(alloc: std.mem.Allocator): SearchList<T> {
        return SearchList<T> { patterns: .empty, source: null, base: null, alloc: alloc };
    }

    pub fn deinit(*_) {
        for (i of 0.._.patterns.items.len) _.patterns.items[i].deinit();
        _.patterns.deinit(_.alloc);
        if (s := _.source) { unsafe { _.alloc.free(s); } _.source = null; }
        if (b := _.base) { unsafe { _.alloc.free(b); } _.base = null; }
    }

    pub static fn fromParsed(alloc: std.mem.Allocator, patterns: std.ArrayListUnmanaged(Mapping<T>), source_file: []const u8, root: ([]const u8)?): !SearchList<T> {
        let base_buf: ([]u8)? = null;
        if (r := root) {
            const parent = pathParent(source_file) ?? return error.InvalidInput;
            if (rel := pathStripPrefix(parent, r)) {
                if (rel.len > 0) {
                    let b = try unsafe { alloc.alloc(u8, rel.len + 1) };
                    for (idx of 0..rel.len) b[idx] = if (rel[idx] == '\\') '/' else rel[idx];
                    b[rel.len] = '/';
                    base_buf = b;
                }
            }
        }
        errdefer if (b := base_buf) unsafe { alloc.free(b); }
        return SearchList<T> { patterns: patterns, source: try unsafe { alloc.dupe(u8, source_file) }, base: base_buf, alloc: alloc };
    }

    pub fn stripBase(relative_path: []const u8, basename_pos: usize?, case: Case): StrippedPath? {
        if (b := _.base) return stripBaseHandleRecomputeBasenamePos(b, relative_path, basename_pos, case);
        return StrippedPath { path: relative_path, basename_pos: basename_pos };
    }
}

pub fn searchListFromBytes(alloc: std.mem.Allocator, bytes: []const u8, source_file: []const u8, root: ([]const u8)?): !SearchList<u8> {
    const parser = DefaultIgnoreParser.init();
    const patterns = try parser.bytesToPatterns(alloc, bytes, source_file);
    return SearchList<u8>.fromParsed(alloc, patterns, source_file, root);
}
