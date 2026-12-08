// Source: npm/degenerator@7.0.2 (https://github.com/TooTallNate/proxy-agents, MIT) | Upstream LOC: 290 -> CP LOC: 324 (111.7%)

import { isAlpha, isAlnum, isSpace, strEq, startsWith } from "cap:ascii";
const std = @import("std");

pub const SANDBOX_FUNCTION_PREFIX: string = "__degeneratorSandboxFunction:";

pub const DegeneratorError = error{
    InvalidNames,
    InvalidSandboxProperty,
    MissingReturnFunction,
    UnsupportedValue,
    OutOfMemory,
};

pub enum NameMatcherKind { Exact, Prefix, Contains, Suffix }

pub struct NameMatcher {
    pub kind: NameMatcherKind,
    pub pattern: string,

    pub static fn exact(name: string): NameMatcher { return NameMatcher{ kind: NameMatcherKind.Exact, pattern: name }; }
    pub static fn prefix(pat: string): NameMatcher { return NameMatcher{ kind: NameMatcherKind.Prefix, pattern: pat }; }
    pub static fn contains(pat: string): NameMatcher { return NameMatcher{ kind: NameMatcherKind.Contains, pattern: pat }; }
    pub static fn suffix(pat: string): NameMatcher { return NameMatcher{ kind: NameMatcherKind.Suffix, pattern: pat }; }

    pub fn matches(name: string): bool {
        if (_.kind == NameMatcherKind.Exact) { return strEq(name, _.pattern); }
        if (_.kind == NameMatcherKind.Prefix) { return startsWith(name, _.pattern); }
        if (_.kind == NameMatcherKind.Suffix) {
            return name.len >= _.pattern.len && strEq(name[(name.len - _.pattern.len)..name.len], _.pattern);
        }
        return std.mem.indexOf(u8, name, _.pattern) != null;
    }
}

pub fn checkName(name: string, matchers: []const NameMatcher): bool {
    for (i of 0..matchers.len) {
        if (matchers[i].matches(name)) { return true; }
    }
    return false;
}

enum TokenKind { Ident, Punct, Other }

struct Token {
    kind: TokenKind,
    start: usize,
    end: usize,
    text: string,
}

fn isIdentStart(c: u8): bool { return isAlpha(c) || c == '_' || c == '$'; }
fn isIdentPart(c: u8): bool { return isAlnum(c) || c == '_' || c == '$'; }

fn tokenizeJs(alloc: std.mem.Allocator, code: string): !std.ArrayListUnmanaged(Token) {
    let tokens: std.ArrayListUnmanaged(Token) = .empty;
    let i: usize = 0;
    while (i < code.len) {
        const c = code[i];
        if (isSpace(c)) { i += 1; continue; }
        if (c == '/' && i + 1 < code.len && code[i + 1] == '/') {
            i += 2;
            while (i < code.len && code[i] != '\n') { i += 1; }
            continue;
        }
        if (c == '/' && i + 1 < code.len && code[i + 1] == '*') {
            i += 2;
            while (i + 1 < code.len && !(code[i] == '*' && code[i + 1] == '/')) { i += 1; }
            i = if (i + 1 < code.len) i + 2 else code.len;
            continue;
        }
        if (c == '"' || c == '\'' || c == '`') {
            const start = i;
            i += 1;
            while (i < code.len) {
                if (code[i] == '\\' && i + 1 < code.len) { i += 2; continue; }
                if (code[i] == c) { i += 1; break; }
                i += 1;
            }
            try tokens.append(alloc, Token{ kind: TokenKind.Other, start: start, end: i, text: code[start..i] });
            continue;
        }
        if (isIdentStart(c)) {
            const start = i;
            i += 1;
            while (i < code.len && isIdentPart(code[i])) { i += 1; }
            try tokens.append(alloc, Token{ kind: TokenKind.Ident, start: start, end: i, text: code[start..i] });
            continue;
        }
        try tokens.append(alloc, Token{ kind: TokenKind.Punct, start: i, end: i + 1, text: code[i..(i + 1)] });
        i += 1;
    }
    return tokens;
}

struct FunctionSpan {
    kw_idx: usize,
    name: string,
    body_start: usize,
    body_end: usize,
    already_async: bool,
    make_async: bool,
}

fn findMatchingPair(tokens: []const Token, open_idx: usize, open_ch: string, close_ch: string): usize {
    let depth: usize = 0;
    let i = open_idx;
    while (i < tokens.len) {
        if (tokens[i].kind == TokenKind.Punct) {
            if (strEq(tokens[i].text, open_ch)) { depth += 1; }
            else if (strEq(tokens[i].text, close_ch)) {
                if (depth <= 1) { return i; }
                depth -= 1;
            }
        }
        i += 1;
    }
    return tokens.len;
}

struct CalleeInfo {
    name: string,
    start_pos: usize,
}

fn extractCalleeName(tokens: []const Token, call_paren_idx: usize, buf: []u8): CalleeInfo? {
    if (call_paren_idx == 0) { return null; }
    const prev = tokens[call_paren_idx - 1];
    if (prev.kind != TokenKind.Ident) { return null; }
    if (strEq(prev.text, "if") || strEq(prev.text, "for") || strEq(prev.text, "while") ||
        strEq(prev.text, "switch") || strEq(prev.text, "catch") || strEq(prev.text, "function") ||
        strEq(prev.text, "return") || strEq(prev.text, "typeof")) {
        return null;
    }
    if (call_paren_idx >= 3 && tokens[call_paren_idx - 2].kind == TokenKind.Punct &&
        strEq(tokens[call_paren_idx - 2].text, ".") && tokens[call_paren_idx - 3].kind == TokenKind.Ident) {
        const obj = tokens[call_paren_idx - 3];
        const total = obj.text.len + 1 + prev.text.len;
        if (total <= buf.len) {
            @memcpy(buf[0..obj.text.len], obj.text);
            buf[obj.text.len] = '.';
            @memcpy(buf[(obj.text.len + 1)..total], prev.text);
            return CalleeInfo{ name: buf[0..total], start_pos: obj.start };
        }
    }
    return CalleeInfo{ name: prev.text, start_pos: prev.start };
}

fn isPrecededByAwait(tokens: []const Token, call_paren_idx: usize): bool {
    let check_idx = call_paren_idx - 1;
    if (call_paren_idx >= 3 && tokens[call_paren_idx - 2].kind == TokenKind.Punct && strEq(tokens[call_paren_idx - 2].text, ".")) {
        check_idx = call_paren_idx - 3;
    }
    return check_idx > 0 && tokens[check_idx - 1].kind == TokenKind.Ident && strEq(tokens[check_idx - 1].text, "await");
}

fn isFunctionHeader(tokens: []const Token, call_paren_idx: usize): bool {
    return call_paren_idx >= 2 && tokens[call_paren_idx - 2].kind == TokenKind.Ident && strEq(tokens[call_paren_idx - 2].text, "function");
}

struct InsertEdit {
    pos: usize,
    text: string,
}

/// Compiles sync JavaScript code into JavaScript with `async`/`await` injected
/// for every function call matching `initial_names` (and transitively any callers).
pub fn degenerator(alloc: std.mem.Allocator, code: string, initial_names: []const NameMatcher): ![]u8 {
    let tokens = try tokenizeJs(alloc, code);
    defer tokens.deinit(alloc);

    let names: std.ArrayListUnmanaged(NameMatcher) = .empty;
    defer names.deinit(alloc);
    for (i of 0..initial_names.len) { try names.append(alloc, initial_names[i]); }

    let funcs: std.ArrayListUnmanaged(FunctionSpan) = .empty;
    defer funcs.deinit(alloc);
    for (ti of 0..tokens.items.len) {
        if (tokens.items[ti].kind == TokenKind.Ident && strEq(tokens.items[ti].text, "function")) {
            const already_async = ti > 0 && tokens.items[ti - 1].kind == TokenKind.Ident && strEq(tokens.items[ti - 1].text, "async");
            let name_str: string = "";
            let p_idx: usize = @intCast(ti + 1);
            if (p_idx < tokens.items.len && tokens.items[p_idx].kind == TokenKind.Ident) {
                name_str = tokens.items[p_idx].text;
                p_idx += 1;
            }
            if (p_idx < tokens.items.len && tokens.items[p_idx].kind == TokenKind.Punct && strEq(tokens.items[p_idx].text, "(")) {
                const close_p = findMatchingPair(tokens.items, p_idx, "(", ")");
                if (close_p + 1 < tokens.items.len && tokens.items[close_p + 1].kind == TokenKind.Punct && strEq(tokens.items[close_p + 1].text, "{")) {
                    const body_start = close_p + 1;
                    const body_end = findMatchingPair(tokens.items, body_start, "{", "}");
                    try funcs.append(alloc, FunctionSpan{
                        kw_idx: @intCast(ti), name: name_str, body_start: body_start, body_end: body_end,
                        already_async: already_async, make_async: false,
                    });
                }
            }
        }
    }

    // Pass 1: fixed-point alias propagation and transitive async marking
    let member_buf: [256]u8 = undefined;
    while (true) {
        const last_len = names.items.len;
        for (i of 0..tokens.items.len) {
            if (tokens.items[i].kind == TokenKind.Punct && strEq(tokens.items[i].text, "=") && i > 0 && i + 1 < tokens.items.len) {
                const lhs = tokens.items[i - 1];
                const rhs = tokens.items[i + 1];
                if (lhs.kind == TokenKind.Ident && rhs.kind == TokenKind.Ident && checkName(rhs.text, names.items) && !checkName(lhs.text, names.items)) {
                    try names.append(alloc, NameMatcher.exact(lhs.text));
                }
            }
        }
        for (fi of 0..funcs.items.len) {
            if (funcs.items[fi].name.len == 0) { continue; }
            let should_degen = false;
            let k: usize = funcs.items[fi].body_start + 1;
            while (k < funcs.items[fi].body_end && k < tokens.items.len) {
                if (tokens.items[k].kind == TokenKind.Punct && strEq(tokens.items[k].text, "(") && !isFunctionHeader(tokens.items, k)) {
                    if (callee := extractCalleeName(tokens.items, k, &member_buf)) {
                        if (checkName(callee.name, names.items)) { should_degen = true; break; }
                    }
                }
                k += 1;
            }
            if (should_degen) {
                funcs.items[fi].make_async = true;
                if (!checkName(funcs.items[fi].name, names.items)) {
                    try names.append(alloc, NameMatcher.exact(funcs.items[fi].name));
                }
            }
        }
        if (last_len == names.items.len) { break; }
    }

    // Pass 2: collect byte-offset insertions (`async ` and `await `)
    let inserts: std.ArrayListUnmanaged(InsertEdit) = .empty;
    defer inserts.deinit(alloc);
    for (fi of 0..funcs.items.len) {
        if (funcs.items[fi].make_async && !funcs.items[fi].already_async) {
            try inserts.append(alloc, InsertEdit{ pos: tokens.items[funcs.items[fi].kw_idx].start, text: "async " });
        }
    }
    for (k of 0..tokens.items.len) {
        const ku: usize = @intCast(k);
        if (tokens.items[ku].kind == TokenKind.Punct && strEq(tokens.items[ku].text, "(") && !isFunctionHeader(tokens.items, ku)) {
            if (callee := extractCalleeName(tokens.items, ku, &member_buf)) {
                if (checkName(callee.name, names.items) && !isPrecededByAwait(tokens.items, ku)) {
                    try inserts.append(alloc, InsertEdit{ pos: callee.start_pos, text: "await " });
                }
            }
        }
    }
    for (a of 0..inserts.items.len) {
        let b: usize = @intCast(a + 1);
        while (b < inserts.items.len) {
            if (inserts.items[b].pos < inserts.items[a].pos) {
                const tmp = inserts.items[a];
                inserts.items[a] = inserts.items[b];
                inserts.items[b] = tmp;
            }
            b += 1;
        }
    }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    let cursor: usize = 0;
    for (idx of 0..inserts.items.len) {
        const ins = inserts.items[idx];
        if (ins.pos > cursor) { try out.appendSlice(alloc, code[cursor..ins.pos]); }
        try out.appendSlice(alloc, ins.text);
        cursor = ins.pos;
    }
    if (cursor < code.len) { try out.appendSlice(alloc, code[cursor..code.len]); }
    return out.toOwnedSlice(alloc);
}

pub fn degeneratorStrings(alloc: std.mem.Allocator, code: string, names: []const string): ![]u8 {
    let matchers = try alloc.alloc(NameMatcher, names.len);
    defer alloc.free(matchers);
    for (i of 0..names.len) { matchers[i] = NameMatcher.exact(names[i]); }
    return degenerator(alloc, code, matchers);
}

pub struct CompileOptions {
    pub filename: string = "eval.js",
    pub names: []const NameMatcher = &.{},
    pub sandbox_names: []const string = &.{},
}

pub struct CompiledFunction {
    pub compiled: []u8,
    pub return_name: string,
    pub filename: string,
    pub sandbox_keys: [][]u8,

    pub fn toString(): string { return _.compiled; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.compiled);
        for (i of 0.._.sandbox_keys.len) { alloc.free(_.sandbox_keys[i]); }
        alloc.free(_.sandbox_keys);
    }
}

pub fn compile(alloc: std.mem.Allocator, code: string, return_name: string, opts: CompileOptions): !CompiledFunction {
    if (return_name.len == 0) { return DegeneratorError.MissingReturnFunction; }
    const compiled = try degenerator(alloc, code, opts.names);
    let keys = try alloc.alloc([]u8, opts.sandbox_names.len);
    for (i of 0..opts.sandbox_names.len) {
        const sname = opts.sandbox_names[i];
        let full = try alloc.alloc(u8, SANDBOX_FUNCTION_PREFIX.len + sname.len);
        @memcpy(full[0..SANDBOX_FUNCTION_PREFIX.len], SANDBOX_FUNCTION_PREFIX);
        @memcpy(full[SANDBOX_FUNCTION_PREFIX.len..full.len], sname);
        keys[i] = full;
    }
    return CompiledFunction{
        compiled: compiled,
        return_name: return_name,
        filename: opts.filename,
        sandbox_keys: keys,
    };
}
