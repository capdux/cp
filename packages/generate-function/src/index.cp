// Source: npm/generate-function@2.3.1 (https://github.com/mafintosh/generate-function, MIT) | Upstream LOC: 181 -> CP LOC: 210 (116.0%)
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const RESERVED: [50]string = [
    "do", "if", "in", "for", "let", "new", "try", "var", "case", "else",
    "enum", "eval", "null", "this", "true", "void", "with", "await", "break", "catch",
    "class", "const", "false", "super", "throw", "while", "yield", "delete", "export", "import",
    "public", "return", "static", "switch", "typeof", "default", "extends", "finally", "package", "private",
    "continue", "debugger", "function", "arguments", "interface", "protected", "implements", "instanceof", "NaN", "undefined",
];

pub fn isReserved(name: string): bool {
    for (kw of RESERVED) { if (std.mem.eql(u8, kw, name)) return true; }
    return false;
}

fn isIdentStart(c: u8): bool { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '$'; }
fn isIdentPart(c: u8): bool { return isIdentStart(c) || (c >= '0' && c <= '9'); }

pub fn isProperty(name: string): bool {
    if (name.len == 0 || !isIdentStart(name[0])) return false;
    let i: usize = 1;
    while (i < name.len) { if (!isIdentPart(name[i])) return false; i += 1; }
    return true;
}

pub fn isVariable(name: string): bool { return isProperty(name) && !isReserved(name); }

pub union(enum) FormatArg { Str: string, Int: i64, Float: f64, Bool: bool, Json: string }

pub fn formatJsonString(alloc: std.mem.Allocator, s: string): ![]u8 {
    let out = OwnedBytes.init(alloc);
    try out.appendByte('"');
    const hex = "0123456789abcdef";
    for (c of s) {
        if (c == '"') try out.appendSlice("\\\"")
        else if (c == '\\') try out.appendSlice("\\\\")
        else if (c == '\n') try out.appendSlice("\\n")
        else if (c == '\r') try out.appendSlice("\\r")
        else if (c == '\t') try out.appendSlice("\\t")
        else if (c < 0x20) {
            try out.appendSlice("\\u00");
            try out.appendByte(hex[@as(usize, c >> 4)]);
            try out.appendByte(hex[@as(usize, c & 0x0f)]);
        } else try out.appendByte(c);
    }
    try out.appendByte('"');
    return try out.toOwnedSlice();
}

fn appendFormatArg(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), arg: FormatArg, spec: u8): !void {
    switch (arg) {
        .Str => |s| {
            if (spec == 'o' || spec == 'j') { const q = try formatJsonString(alloc, s); defer unsafe { alloc.free(q); } try out.appendSlice(alloc, q); }
            else try out.appendSlice(alloc, s);
        },
        .Int => |v| { const t = try std.fmt.allocPrint(alloc, "{d}", .{v}); defer unsafe { alloc.free(t); } try out.appendSlice(alloc, t); },
        .Float => |v| { const t = try std.fmt.allocPrint(alloc, "{d}", .{v}); defer unsafe { alloc.free(t); } try out.appendSlice(alloc, t); },
        .Bool => |b| try out.appendSlice(alloc, if (b) "true" else "false"),
        .Json => |raw| try out.appendSlice(alloc, raw),
    }
}

pub fn utilFormat(alloc: std.mem.Allocator, fmt: string, args: []const FormatArg): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let arg_idx: usize = 0;
    let i: usize = 0;
    while (i < fmt.len) {
        if (fmt[i] == '%' && i + 1 < fmt.len) {
            const spec = fmt[i + 1];
            if (spec == '%') { try out.append(alloc, '%'); i += 2; continue; }
            if (arg_idx < args.len && (spec == 's' || spec == 'd' || spec == 'o' || spec == 'j')) {
                try appendFormatArg(alloc, &out, args[arg_idx], spec);
                arg_idx += 1; i += 2; continue;
            }
        }
        try out.append(alloc, fmt[i]);
        i += 1;
    }
    while (arg_idx < args.len) {
        try out.append(alloc, ' ');
        try appendFormatArg(alloc, &out, args[arg_idx], 's');
        arg_idx += 1;
    }
    return try out.toOwnedSlice(alloc);
}

pub struct VarCounter { pub name: []u8, pub count: usize }
pub struct ScopeEntry { pub key: []u8, pub value: []u8 }

pub struct GenFun {
    pub alloc: std.mem.Allocator,
    pub lines: std.ArrayListUnmanaged([]u8),
    pub indent: i32,
    pub vars: std.ArrayListUnmanaged(VarCounter),
    pub scope: std.ArrayListUnmanaged(ScopeEntry),

    pub static fn init(alloc: std.mem.Allocator): GenFun { return GenFun { alloc: alloc, lines: .empty, indent: 0, vars: .empty, scope: .empty }; }
    pub static fn initWithLine(alloc: std.mem.Allocator, first_line: string): !GenFun {
        let g = GenFun.init(alloc); errdefer g.deinit(); try g.line(first_line); return g;
    }
    pub fn deinit(*_) {
        for (ln of _.lines.items) unsafe { _.alloc.free(ln); }
        _.lines.deinit(_.alloc);
        for (vc of _.vars.items) unsafe { _.alloc.free(vc.name); }
        _.vars.deinit(_.alloc);
        for (se of _.scope.items) { unsafe { _.alloc.free(se.key); } unsafe { _.alloc.free(se.value); } }
        _.scope.deinit(_.alloc);
    }

    fn pushRaw(*_, str: string): !void {
        const n: usize = if (_.indent > 0) @as(usize, @intCast(_.indent)) * 2 else 0;
        let buf = try unsafe { _.alloc.alloc(u8, n + str.len) };
        @memset(buf[0..n], ' ');
        @memcpy(buf[n..], str);
        try _.lines.append(_.alloc, buf);
    }

    pub fn pushLine(*_, ln: string): !void {
        const trimmed = std.mem.trim(u8, ln, " \t\r");
        const first_end = trimmed.len > 0 && (trimmed[0] == '}' || trimmed[0] == ']');
        const last_start = ln.len > 0 && (ln[ln.len - 1] == '{' || ln[ln.len - 1] == '[');
        if (first_end) _.indent -= 1;
        try _.pushRaw(ln);
        if (last_start) _.indent += 1;
    }

    pub fn line(*_, src: string): !void {
        if (src.len == 0) return;
        if (std.mem.indexOfScalar(u8, src, '\n') != null) {
            let it = std.mem.splitScalar(u8, std.mem.trim(u8, src, " \t\r\n"), '\n');
            while (part := it.next()) try _.pushLine(std.mem.trim(u8, part, " \t\r"));
        } else try _.pushLine(src);
    }

    pub fn lineFmt(*_, fmt: string, args: []const FormatArg): !void {
        if (fmt.len == 0) return;
        const f = try utilFormat(_.alloc, fmt, args); defer unsafe { _.alloc.free(f); } try _.pushLine(f);
    }

    pub fn sym(*_, name: string?): ![]u8 {
        let base: string = "tmp";
        if (n := name) { if (n.len > 0 && isVariable(n)) base = n; }
        let i: usize = 0;
        while (i < _.vars.items.len) {
            if (std.mem.eql(u8, _.vars.items[i].name, base)) {
                const idx = _.vars.items[i].count;
                _.vars.items[i].count += 1;
                return if (idx == 0) try unsafe { _.alloc.dupe(u8, base) } else try std.fmt.allocPrint(_.alloc, "{s}{d}", .{ base, idx });
            }
            i += 1;
        }
        try _.vars.append(_.alloc, VarCounter { name: try unsafe { _.alloc.dupe(u8, base) }, count: 1 });
        return try unsafe { _.alloc.dupe(u8, base) };
    }

    pub fn property(*_, obj: string, name: string): ![]u8 {
        if (isProperty(name)) return if (obj.len > 0) try std.fmt.allocPrint(_.alloc, "{s}.{s}", .{ obj, name }) else try unsafe { _.alloc.dupe(u8, name) };
        const q = try formatJsonString(_.alloc, name);
        defer { unsafe { _.alloc.free(q); } }
        return if (obj.len > 0) try std.fmt.allocPrint(_.alloc, "{s}[{s}]", .{ obj, q }) else try unsafe { _.alloc.dupe(u8, q) };
    }
    pub fn propertyOnly(*_, name: string): ![]u8 { return try _.property("", name); }

    pub fn setScope(*_, key: string, value: string): !void {
        let i: usize = 0;
        while (i < _.scope.items.len) {
            if (std.mem.eql(u8, _.scope.items[i].key, key)) {
                unsafe { _.alloc.free(_.scope.items[i].value); }
                _.scope.items[i].value = try unsafe { _.alloc.dupe(u8, value) };
                return;
            }
            i += 1;
        }
        const k = try unsafe { _.alloc.dupe(u8, key) }; errdefer unsafe { _.alloc.free(k); }
        const v = try unsafe { _.alloc.dupe(u8, value) };
        try _.scope.append(_.alloc, ScopeEntry { key: k, value: v });
    }

    pub fn toString(&_): []u8 {
        let out = OwnedBytes.init(_.alloc); errdefer out.deinit();
        let i: usize = 0;
        while (i < _.lines.items.len) {
            if (i > 0) out.appendByte('\n') catch @panic("OOM");
            out.appendSlice(_.lines.items[i]) catch @panic("OOM");
            i += 1;
        }
        return out.toOwnedSlice() catch @panic("OOM");
    }

    pub fn toFunctionSource(*_, extra_keys: []const string): ![]u8 {
        const body = _.toString(); defer unsafe { _.alloc.free(body); }
        let params = OwnedBytes.init(_.alloc); defer params.deinit();
        let first = true;
        for (k of extra_keys) {
            if (!first) try params.appendSlice(", ");
            try params.appendSlice(k); first = false;
        }
        for (se of _.scope.items) {
            let exists = false;
            for (k of extra_keys) { if (std.mem.eql(u8, k, se.key)) { exists = true; break; } }
            if (!exists) {
                if (!first) try params.appendSlice(", ");
                try params.appendSlice(se.key); first = false;
            }
        }
        return try std.fmt.allocPrint(_.alloc, "(function({s}) {{ return ({s}); }})", .{ params.items, body });
    }
}

pub fn genfun(alloc: std.mem.Allocator): GenFun { return GenFun.init(alloc); }
pub fn genfunWithLine(alloc: std.mem.Allocator, first_line: string): !GenFun { return try GenFun.initWithLine(alloc, first_line); }
