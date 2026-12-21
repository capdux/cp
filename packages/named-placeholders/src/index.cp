// Source: npm/named-placeholders@1.1.6 (https://github.com/mysqljs/named-placeholders, MIT) | Upstream LOC: 179 -> CP LOC: 210 (117.3%)
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

pub struct Param { key: []const u8, value: []const u8 }
pub struct CompilerConfig { placeholder: []const u8 = "?", cache_size: usize = 100, enable_cache: bool = true }
struct ParamMatch { index: usize, end: usize, name: ([]const u8)? }
struct CachedTree { sql: []const u8, tokens: [][]const u8 }

pub struct ParseResult {
    parts: [][]const u8,
    tokens: [][]const u8,
    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.parts); }
        for (i of 0.._.tokens.len) unsafe { alloc.free(_.tokens[i]); }
        unsafe { alloc.free(_.tokens); }
    }
}

pub struct CompileResult {
    sql: []const u8,
    values: [][]const u8,
    pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.sql); } unsafe { alloc.free(_.values); } }
}

fn isAlpha(c: u8): bool { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
fn isDigit(c: u8): bool { return c >= '0' && c <= '9'; }

fn findNextParam(query: []const u8, start_pos: usize): ParamMatch? {
    let i = start_pos;
    while (i < query.len) : (i += 1) {
        if (query[i] == '?') return ParamMatch { index: i, end: i + 1, name: null };
        if (query[i] == ':' && i + 1 < query.len) {
            const nxt = query[i + 1];
            if (isDigit(nxt)) {
                let j = i + 2;
                while (j < query.len && isDigit(query[j])) j += 1;
                return ParamMatch { index: i, end: j, name: query[(i + 1)..j] };
            }
            if (isAlpha(nxt)) {
                let j = i + 2;
                while (j < query.len && (isAlpha(query[j]) || isDigit(query[j]) || query[j] == '_')) j += 1;
                return ParamMatch { index: i, end: j, name: query[(i + 1)..j] };
            }
        }
    }
    return null;
}

pub fn parse(alloc: std.mem.Allocator, query: []const u8): !ParseResult {
    let parts: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer parts.deinit(alloc);
    let tokens: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer { for (i of 0..tokens.items.len) unsafe { alloc.free(tokens.items[i]); } tokens.deinit(alloc); }

    let curpos: usize = 0;
    let start: usize = 0;
    let last_end: usize = 0;
    let in_quote = false;
    let escape = false;
    let qchr: u8 = 0;
    let qcnt: usize = 0;
    while (m := findNextParam(query, curpos)) {
        let i = curpos;
        while (i < m.index) : (i += 1) {
            const chr = query[i];
            if (chr == '\\') { escape = !escape; }
            else if (escape) { escape = false; }
            else if (in_quote && chr == qchr) {
                if (i + 1 < query.len && query[i + 1] == qchr) { i += 1; continue; }
                in_quote = false;
            } else if (!in_quote && (chr == '"' || chr == '\'')) {
                in_quote = true;
                qchr = chr;
            }
        }
        if (!in_quote) {
            try parts.append(alloc, query[start..m.index]);
            if (nm := m.name) {
                try tokens.append(alloc, try unsafe { alloc.dupe(u8, nm) });
            } else {
                try tokens.append(alloc, try std.fmt.allocPrint(alloc, "{d}", .{qcnt}));
                qcnt += 1;
            }
            start = m.end;
            last_end = start;
        }
        curpos = m.end;
    }

    if (tokens.items.len > 0) {
        if (curpos < query.len) try parts.append(alloc, query[last_end..]);
        return ParseResult { parts: try parts.toOwnedSlice(alloc), tokens: try tokens.toOwnedSlice(alloc) };
    }
    try parts.append(alloc, query);
    return ParseResult { parts: try parts.toOwnedSlice(alloc), tokens: try tokens.toOwnedSlice(alloc) };
}
fn noTrailingColon(s: []const u8): []const u8 {
    return if (s.len > 0 && s[s.len - 1] == ':') s[0..(s.len - 1)] else s;
}
fn joinTree(alloc: std.mem.Allocator, parsed: ParseResult, placeholder: []const u8): ![]const u8 {
    if (parsed.tokens.len == 0) return try unsafe { alloc.dupe(u8, parsed.parts[0]) };
    let buf = OwnedBytes.init(alloc);
    try buf.appendSlice(noTrailingColon(parsed.parts[0]));
    for (i of 1..parsed.parts.len) {
        const prev = parsed.parts[i - 1];
        if (prev.len > 0 && prev[prev.len - 1] == ':') try buf.appendSlice(placeholder);
        try buf.appendSlice(placeholder);
        try buf.appendSlice(noTrailingColon(parsed.parts[i]));
    }
    const last = parsed.parts[parsed.parts.len - 1];
    if (parsed.parts.len == parsed.tokens.len) {
        if (last.len > 0 && last[last.len - 1] == ':') try buf.appendSlice(placeholder);
        try buf.appendSlice(placeholder);
    }
    return try buf.toOwnedSlice();
}

fn lookupParam(params: []const Param, key: []const u8): []const u8 {
    for (i of 0..params.len) { if (std.mem.eql(u8, params[i].key, key)) return params[i].value; }
    return "";
}

fn toArrayParams(alloc: std.mem.Allocator, sql: []const u8, tokens: []const []const u8, params: ([]const Param)?): !CompileResult {
    const out_sql = try unsafe { alloc.dupe(u8, sql) };
    errdefer { unsafe { alloc.free(out_sql); } }
    if (tokens.len == 0) return CompileResult { sql: out_sql, values: try unsafe { alloc.alloc([]const u8, 0) } };
    const p = params orelse return error.MissingParameters;
    let values = try unsafe { alloc.alloc([]const u8, tokens.len) };
    for (i of 0..tokens.len) values[i] = lookupParam(p, tokens[i]);
    return CompileResult { sql: out_sql, values: values };
}
pub struct Compiler {
    alloc: std.mem.Allocator,
    placeholder: []const u8,
    cache_size: usize,
    enable_cache: bool,
    cache: std.StringHashMapUnmanaged(CachedTree),

    pub static fn init(alloc: std.mem.Allocator, config: CompilerConfig): Compiler {
        return Compiler {
            alloc: alloc,
            placeholder: if (config.placeholder.len > 0) config.placeholder else "?",
            cache_size: config.cache_size,
            enable_cache: config.enable_cache,
            cache: .{},
        };
    }

    pub fn deinit(*_) {
        let it = _.cache.iterator();
        while (entry := it.next()) {
            unsafe { _.alloc.free(entry.key_ptr.*); }
            unsafe { _.alloc.free(entry.value_ptr.sql); }
            for (i of 0..entry.value_ptr.tokens.len) unsafe { _.alloc.free(entry.value_ptr.tokens[i]); }
            unsafe { _.alloc.free(entry.value_ptr.tokens); }
        }
        _.cache.deinit(_.alloc);
    }
    pub fn compile(*_, alloc: std.mem.Allocator, query: []const u8, params: ([]const Param)?): !CompileResult {
        if (_.enable_cache) {
            if (cached := _.cache.get(query)) return try toArrayParams(alloc, cached.sql, cached.tokens, params);
        }
        let parsed = try parse(_.alloc, query);
        defer { unsafe { _.alloc.free(parsed.parts); } }
        const joined = try joinTree(_.alloc, parsed, _.placeholder);
        const res = try toArrayParams(alloc, joined, parsed.tokens, params);
        if (_.enable_cache && _.cache_size > 0 && _.cache.count() < _.cache_size) {
            try _.cache.put(_.alloc, try unsafe { _.alloc.dupe(u8, query) }, CachedTree { sql: joined, tokens: parsed.tokens });
        } else {
            unsafe { _.alloc.free(joined); }
            for (i of 0..parsed.tokens.len) unsafe { _.alloc.free(parsed.tokens[i]); }
            unsafe { _.alloc.free(parsed.tokens); }
        }
        return res;
    }
}

pub fn toNumbered(alloc: std.mem.Allocator, query: []const u8, params: []const Param): !CompileResult {
    let parsed = try parse(alloc, query);
    defer parsed.deinit(alloc);
    if (parsed.tokens.len == 0) {
        return CompileResult { sql: try unsafe { alloc.dupe(u8, parsed.parts[0]) }, values: try unsafe { alloc.alloc([]const u8, 0) } };
    }
    let p_indexes: std.StringHashMapUnmanaged(usize) = .{};
    defer p_indexes.deinit(alloc);
    let var_names = ManagedVec<[]const u8>.init(alloc);
    let qs = OwnedBytes.init(alloc);
    for (i of 0..parsed.parts.len) {
        try qs.appendSlice(parsed.parts[i]);
        if (i < parsed.tokens.len) {
            const tok = parsed.tokens[i];
            let var_idx: usize = 0;
            if (ex := p_indexes.get(tok)) {
                var_idx = ex;
            } else {
                var_idx = var_names.items.len + 1;
                try p_indexes.put(alloc, tok, var_idx);
                try var_names.push(tok);
            }
            const num = try std.fmt.allocPrint(alloc, "${d}", .{var_idx});
            defer { unsafe { alloc.free(num); } }
            try qs.appendSlice(num);
        }
    }
    let values = try unsafe { alloc.alloc([]const u8, var_names.items.len) };
    for (i of 0..var_names.items.len) values[i] = lookupParam(params, var_names.items[i]);
    return CompileResult { sql: try qs.toOwnedSlice(), values: values };
}
