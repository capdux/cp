const std = @import("std");

pub fn isWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

pub fn isIdentStart(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '$' || c >= 0x80;
}

pub fn isIdentPart(c: u8): bool {
    return isIdentStart(c) || (c >= '0' && c <= '9');
}

pub fn skipLineComment(code: []const u8, start: usize): usize {
    let i = start + 2;
    while (i < code.len && code[i] != '\n') i += 1;
    return i;
}

pub fn skipBlockComment(code: []const u8, start: usize): usize {
    let i = start + 2;
    while (i + 1 < code.len) {
        if (code[i] == '*' && code[i + 1] == '/') return i + 2;
        i += 1;
    }
    return code.len;
}

pub fn skipStringLiteral(code: []const u8, start: usize): usize {
    const quote = code[start];
    let i = start + 1;
    while (i < code.len) {
        if (code[i] == '\\') {
            i += 2;
            continue;
        }
        if (code[i] == quote) return i + 1;
        i += 1;
    }
    return code.len;
}

pub fn skipWsAndComments(code: []const u8, start: usize): usize {
    let i = start;
    while (i < code.len) {
        if (isWs(code[i])) {
            i += 1;
        } else if (i + 1 < code.len && code[i] == '/' && code[i + 1] == '/') {
            i = skipLineComment(code, i);
        } else if (i + 1 < code.len && code[i] == '/' && code[i + 1] == '*') {
            i = skipBlockComment(code, i);
        } else {
            break;
        }
    }
    return i;
}

pub fn stripComments(alloc: std.mem.Allocator, code: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < code.len) {
        const c = code[i];
        if (c == '\'' || c == '"' || c == '`') {
            const end = skipStringLiteral(code, i);
            try out.appendSlice(alloc, code[i..end]);
            i = end;
        } else if (i + 1 < code.len && c == '/' && code[i + 1] == '/') {
            const end = skipLineComment(code, i);
            i = end;
        } else if (i + 1 < code.len && c == '/' && code[i + 1] == '*') {
            const end = skipBlockComment(code, i);
            try out.append(alloc, ' ');
            i = end;
        } else {
            try out.append(alloc, c);
            i += 1;
        }
    }
    return try out.toOwnedSlice(alloc);
}

pub struct SpanSlice {
    pub text: []const u8,
    pub start: usize,
    pub end: usize,
}

pub fn readIdent(code: []const u8, start: usize): SpanSlice? {
    if (start >= code.len || !isIdentStart(code[start])) return null;
    let i = start + 1;
    while (i < code.len && isIdentPart(code[i])) i += 1;
    return SpanSlice { text: code[start..i], start: start, end: i };
}

pub fn readQuotedString(code: []const u8, start: usize): SpanSlice? {
    if (start >= code.len) return null;
    const q = code[start];
    if (q != '\'' && q != '"') return null;
    const end = skipStringLiteral(code, start);
    if (end <= start + 1 || code[end - 1] != q) return null;
    return SpanSlice { text: code[start + 1..end - 1], start: start, end: end };
}

pub fn matchKeywordAt(code: []const u8, pos: usize, kw: []const u8): bool {
    if (pos + kw.len > code.len) return false;
    if (!std.mem.eql(u8, code[pos..pos + kw.len], kw)) return false;
    if (pos > 0 && isIdentPart(code[pos - 1])) return false;
    if (pos + kw.len < code.len && isIdentPart(code[pos + kw.len])) return false;
    return true;
}

pub fn isStatementBoundaryBefore(code: []const u8, pos: usize): bool {
    if (pos == 0) return true;
    let i = pos;
    while (i > 0) {
        i -= 1;
        const c = code[i];
        if (c == ' ' || c == '\t') continue;
        return c == '\n' || c == '\r' || c == ';' || c == '}' || c == '{';
    }
    return true;
}

pub fn findMatchingDelim(code: []const u8, open_pos: usize, open_ch: u8, close_ch: u8): usize? {
    if (open_pos >= code.len || code[open_pos] != open_ch) return null;
    let depth: usize = 1;
    let i = open_pos + 1;
    while (i < code.len && depth > 0) {
        const c = code[i];
        if (c == '\'' || c == '"' || c == '`') {
            i = skipStringLiteral(code, i);
            continue;
        }
        if (i + 1 < code.len && c == '/' && code[i + 1] == '/') {
            i = skipLineComment(code, i);
            continue;
        }
        if (i + 1 < code.len && c == '/' && code[i + 1] == '*') {
            i = skipBlockComment(code, i);
            continue;
        }
        if (c == open_ch) {
            depth += 1;
        } else if (c == close_ch) {
            depth -= 1;
            if (depth == 0) return i;
        }
        i += 1;
    }
    return null;
}
