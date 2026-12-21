// dtor::parse — Rust function item parser & destructor signature validator (src/parse.rs)
const std = @import("std");
import { ManagedVec } from "cap:col";

import { DtorError } from "./attrs.cp";

/// Rust item visibility parsed from `fn` declarations.
pub const Visibility = enum {
    Inherited,
    Public,
    PubCrate,
    PubSuper,
    PubIn,

    pub fn rustPrefix(): []const u8 {
        return switch (_) {
            .Inherited => "",
            .Public => "pub ",
            .PubCrate => "pub(crate) ",
            .PubSuper => "pub(super) ",
            .PubIn => "pub(in ...) ",
        };
    }
};

/// Parsed Rust `fn` item descriptor (`dtor::parse::ParsedFn`).
pub struct ParsedFn {
    pub visibility: Visibility = .Inherited,
    pub is_unsafe: bool = false,
    pub is_const: bool = false,
    pub is_async: bool = false,
    pub is_extern: bool = false,
    pub abi: ([]u8)? = null,
    pub name: []u8,
    pub has_generics: bool = false,
    pub param_count: usize = 0,
    pub return_type: ([]u8)? = null,
    pub body: []u8,
    pub outer_attrs: std.ArrayList([]u8),

    pub fn validateForDtor(): !void {
        if (_.is_async) return DtorError.AsyncNotAllowed;
        if (_.is_const) return DtorError.ConstNotAllowed;
        if (_.has_generics) return DtorError.GenericNotAllowed;
        if (_.param_count != 0) return DtorError.ParamsNotAllowed;
        if (rt := _.return_type) {
            const trimmed = std.mem.trim(u8, rt, " \t\r\n");
            if (trimmed.len > 0 and !std.mem.eql(u8, trimmed, "()")) {
                return DtorError.ReturnTypeNotAllowed;
            }
        }
    }

    pub fn isValidDtorName(): bool {
        if (_.name.len == 0) return false;
        const c0 = _.name[0];
        if (!((c0 >= 'a' and c0 <= 'z') or (c0 >= 'A' and c0 <= 'Z') or c0 == '_')) return false;
        for (c of _.name) {
            const ok = (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9') or c == '_';
            if (!ok) return false;
        }
        return true;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (a := _.abi) unsafe { allocator.free(a); }
        unsafe { allocator.free(_.name); }
        if (rt := _.return_type) unsafe { allocator.free(rt); }
        unsafe { allocator.free(_.body); }
        for (oa of _.outer_attrs.items) unsafe { allocator.free(oa); }
        _.outer_attrs.deinit(allocator);
    }
}

fn isWs(c: u8): bool {
    return c == ' ' or c == '\t' or c == '\r' or c == '\n';
}

fn isIdentCh(c: u8): bool {
    return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9') or c == '_';
}

fn skipWs(src: []const u8, pos: usize): usize {
    let i = pos;
    while (i < src.len) {
        if (isWs(src[i])) {
            i += 1;
        } else if (i + 1 < src.len and src[i] == '/' and src[i + 1] == '/') {
            while (i < src.len and src[i] != '\n') i += 1;
        } else {
            break;
        }
    }
    return i;
}

fn readWord(src: []const u8, pos: usize): struct { word: []const u8, next: usize } {
    const start = skipWs(src, pos);
    let end = start;
    while (end < src.len and isIdentCh(src[end])) : (end += 1) {}
    return .{ .word = src[start..end], .next = end };
}

fn findMatchingDelim(src: []const u8, open_pos: usize, open_ch: u8, close_ch: u8): usize? {
    if (open_pos >= src.len or src[open_pos] != open_ch) return null;
    let depth: usize = 0;
    let in_str = false;
    let i = open_pos;
    while (i < src.len) : (i += 1) {
        const c = src[i];
        if (c == '"' and (i == 0 or src[i - 1] != '\\')) {
            in_str = !in_str;
            continue;
        }
        if (in_str) continue;
        if (c == open_ch) {
            depth += 1;
        } else if (c == close_ch) {
            depth -= 1;
            if (depth == 0) return i;
        }
    }
    return null;
}

/// Parse a Rust `fn` item source string into a `ParsedFn` descriptor.
pub fn parseFnItem(allocator: std.mem.Allocator, src: []const u8): !ParsedFn {
    let pos: usize = skipWs(src, 0);
    let outer_attrs = ManagedVec<[]u8>.init(allocator);
    errdefer {
        for (oa of outer_attrs.items) unsafe { allocator.free(oa); }
        outer_attrs.deinit();
    }

    // Collect leading outer attributes (`#[...]`)
    while (pos + 1 < src.len and src[pos] == '#' and src[pos + 1] == '[') {
        const close = findMatchingDelim(src, pos + 1, '[', ']') orelse return DtorError.InvalidFnSignature;
        try outer_attrs.push(try unsafe { allocator.dupe(u8, src[pos .. close + 1]) });
        pos = skipWs(src, close + 1);
    }

    let vis: Visibility = .Inherited;
    let is_unsafe = false;
    let is_const = false;
    let is_async = false;
    let is_extern = false;
    let abi_opt: ([]u8)? = null;
    errdefer if (a := abi_opt) unsafe { allocator.free(a); }

    // Parse qualifiers until `fn`
    while (pos < src.len) {
        const w = readWord(src, pos);
        if (w.word.len == 0) return DtorError.InvalidFnSignature;
        if (std.mem.eql(u8, w.word, "pub")) {
            pos = skipWs(src, w.next);
            if (pos < src.len and src[pos] == '(') {
                const close = findMatchingDelim(src, pos, '(', ')') orelse return DtorError.InvalidFnSignature;
                const inner = std.mem.trim(u8, src[pos + 1 .. close], " \t\r\n");
                if (std.mem.eql(u8, inner, "crate")) {
                    vis = .PubCrate;
                } else if (std.mem.eql(u8, inner, "super")) {
                    vis = .PubSuper;
                } else {
                    vis = .PubIn;
                }
                pos = skipWs(src, close + 1);
            } else {
                vis = .Public;
            }
        } else if (std.mem.eql(u8, w.word, "unsafe")) {
            is_unsafe = true;
            pos = skipWs(src, w.next);
        } else if (std.mem.eql(u8, w.word, "const")) {
            is_const = true;
            pos = skipWs(src, w.next);
        } else if (std.mem.eql(u8, w.word, "async")) {
            is_async = true;
            pos = skipWs(src, w.next);
        } else if (std.mem.eql(u8, w.word, "extern")) {
            is_extern = true;
            pos = skipWs(src, w.next);
            if (pos < src.len and src[pos] == '"') {
                let end_q = pos + 1;
                while (end_q < src.len and src[end_q] != '"') : (end_q += 1) {}
                if (end_q >= src.len) return DtorError.InvalidFnSignature;
                abi_opt = try unsafe { allocator.dupe(u8, src[pos + 1 .. end_q]) };
                pos = skipWs(src, end_q + 1);
            }
        } else if (std.mem.eql(u8, w.word, "fn")) {
            pos = skipWs(src, w.next);
            break;
        } else {
            return DtorError.InvalidFnSignature;
        }
    }

    // Function name
    const name_w = readWord(src, pos);
    if (name_w.word.len == 0) return DtorError.InvalidFnSignature;
    const fn_name = try unsafe { allocator.dupe(u8, name_w.word) };
    errdefer { unsafe { allocator.free(fn_name); } }
    pos = skipWs(src, name_w.next);

    // Optional generics `<...>`
    let has_generics = false;
    if (pos < src.len and src[pos] == '<') {
        const close_g = findMatchingDelim(src, pos, '<', '>') orelse return DtorError.InvalidFnSignature;
        has_generics = true;
        pos = skipWs(src, close_g + 1);
    }

    // Parameter list `(...)`
    if (pos >= src.len or src[pos] != '(') return DtorError.InvalidFnSignature;
    const close_p = findMatchingDelim(src, pos, '(', ')') orelse return DtorError.InvalidFnSignature;
    const params_inner = std.mem.trim(u8, src[pos + 1 .. close_p], " \t\r\n");
    let param_count: usize = 0;
    if (params_inner.len > 0) {
        param_count = 1;
        for (c of params_inner) {
            if (c == ',') param_count += 1;
        }
    }
    pos = skipWs(src, close_p + 1);

    // Optional return type `-> ...`
    let ret_opt: ([]u8)? = null;
    errdefer if (rt := ret_opt) unsafe { allocator.free(rt); }
    if (pos + 1 < src.len and src[pos] == '-' and src[pos + 1] == '>') {
        pos = skipWs(src, pos + 2);
        const rt_start = pos;
        while (pos < src.len and src[pos] != '{') : (pos += 1) {}
        ret_opt = try unsafe { allocator.dupe(u8, std.mem.trim(u8, src[rt_start..pos], " \t\r\n")) };
    }

    // Function body `{ ... }`
    pos = skipWs(src, pos);
    if (pos >= src.len or src[pos] != '{') return DtorError.InvalidFnSignature;
    const close_b = findMatchingDelim(src, pos, '{', '}') orelse return DtorError.InvalidFnSignature;
    const body = try unsafe { allocator.dupe(u8, src[pos .. close_b + 1]) };

    return .{
        .visibility = vis,
        .is_unsafe = is_unsafe,
        .is_const = is_const,
        .is_async = is_async,
        .is_extern = is_extern,
        .abi = abi_opt,
        .name = fn_name,
        .has_generics = has_generics,
        .param_count = param_count,
        .return_type = ret_opt,
        .body = body,
        .outer_attrs = outer_attrs,
    };
}
