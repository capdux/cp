// jju/src/document.cp — Comment- and formatting-preserving JSON / JSON5 document updater
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isDigit, strEq } from "cap:ascii";
import { Token, TokenType, ParseOptions, ParseMode, tokenize } from "./parse.cp";
import { StringifyOptions, stringify, stringifyKey } from "./stringify.cp";
import { analyzeTokens } from "./analyze.cp";

pub const DocumentError = error{
    InvalidPath,
    OutOfBounds,
    InvalidTarget,
    CannotRemoveRoot,
    InternalError,
    OutOfMemory,
};

struct IndentStyle {
    sep1: std.ArrayList(Token);
    sep2: std.ArrayList(Token);
    suffix: std.ArrayList(Token);
    prefix: std.ArrayList(Token);
    newline: std.ArrayList(Token);

    pub static fn init(): IndentStyle {
        return IndentStyle{
            sep1: std.ArrayList(Token).empty,
            sep2: std.ArrayList(Token).empty,
            suffix: std.ArrayList(Token).empty,
            prefix: std.ArrayList(Token).empty,
            newline: std.ArrayList(Token).empty,
        };
    }
}

fn isContainer(v: std.json.Value): bool {
    return v == .object || v == .array;
}

fn isWsToken(kind: TokenType): bool {
    return kind == .whitespace || kind == .newline || kind == .comment;
}

fn isAllDigits(s: string): bool {
    if (s.len == 0) return false;
    for (b of s) {
        if (!isDigit(b)) return false;
    }
    return true;
}

fn jsonEqual(a: std.json.Value, b: std.json.Value): bool {
    if (@as(std.meta.Tag(std.json.Value), a) != @as(std.meta.Tag(std.json.Value), b)) return false;
    switch (a) {
        .null => return true,
        .bool => |av| return av == b.bool,
        .integer => |av| return av == b.integer,
        .float => |av| return av == b.float,
        .number_string => |av| return strEq(av, b.number_string),
        .string => |av| return strEq(av, b.string),
        else => return false,
    }
}

fn cloneJson(allocator: std.mem.Allocator, val: std.json.Value): std.mem.Allocator.Error!std.json.Value {
    switch (val) {
        .null => return std.json.Value.null,
        .bool => |b| return std.json.Value{ .bool = b },
        .integer => |n| return std.json.Value{ .integer = n },
        .float => |f| return std.json.Value{ .float = f },
        .number_string => |s| return std.json.Value{ .number_string = try unsafe { allocator.dupe(u8, s) } },
        .string => |s| return std.json.Value{ .string = try unsafe { allocator.dupe(u8, s) } },
        .array => |arr| {
            let out = std.json.Array.init(allocator);
            for (elem of arr.items) try out.append(try cloneJson(allocator, elem));
            return std.json.Value{ .array = out };
        },
        .object => |obj| {
            let out: std.json.ObjectMap = .empty;
            let it = obj.iterator();
            while (entry := it.next()) {
                try out.put(allocator, try unsafe { allocator.dupe(u8, entry.key_ptr.*) }, try cloneJson(allocator, entry.value_ptr.*));
            }
            return std.json.Value{ .object = out };
        },
    }
}

fn splitDotPath(allocator: std.mem.Allocator, path_str: string): ![]string {
    if (path_str.len == 0) return try unsafe { allocator.alloc(string, 0) };
    let parts = std.ArrayList(string).empty;
    let it = std.mem.splitScalar(u8, path_str, '.');
    while (part := it.next()) {
        try parts.append(allocator, try unsafe { allocator.dupe(u8, part) });
    }
    return try parts.toOwnedSlice(allocator);
}

fn findFirstNonWs(tokens: []const Token, begin: usize, end: usize): usize? {
    if (tokens.len == 0 || begin > end || end >= tokens.len) return null;
    let i = begin;
    while (i <= end) : (i += 1) {
        if (!isWsToken(tokens[i].kind)) return i;
    }
    return null;
}

fn findLastNonWs(tokens: []const Token, begin: usize, end: usize): usize? {
    if (tokens.len == 0 || begin > end || end >= tokens.len) return null;
    let i = end;
    while (true) {
        if (!isWsToken(tokens[i].kind)) return i;
        if (i == begin) break;
        i -= 1;
    }
    return null;
}

struct TokenSpan {
    begin: usize;
    end: usize;
}

fn findElementInTokenList(element: string, lvl: usize, tokens: []const Token, begin: usize, end: usize): TokenSpan? {
    if (tokens.len == 0 || begin > end || end >= tokens.len) return null;
    let b = begin;
    while (b <= end) : (b += 1) {
        if (tokens[b].stack.len > lvl && strEq(tokens[b].stack[lvl], element)) break;
        if (b == end) return null;
    }
    let e = end;
    while (e >= b) {
        if (tokens[e].stack.len > lvl && strEq(tokens[e].stack[lvl], element)) break;
        if (e == b) return null;
        e -= 1;
    }
    return TokenSpan{ begin: b, end: e };
}

fn prependToken(allocator: std.mem.Allocator, list: *std.ArrayList(Token), tok: Token): !void {
    try list.insert(allocator, 0, tok);
}

fn detectIndentStyle(
    allocator: std.mem.Allocator,
    tokens: []const Token,
    is_array: bool,
    begin: usize,
    end_in: usize,
    level: usize,
): !IndentStyle {
    let result = IndentStyle.init();
    if (tokens.len == 0 || begin > end_in || end_in >= tokens.len) return result;

    if (tokens[end_in].kind == .separator && tokens[end_in].stack.len != level + 1 && !strEq(tokens[end_in].raw, ",")) {
        return result;
    }

    let end = end_in;
    if (tokens[end].kind == .separator) {
        if (end == 0) return result;
        end = findLastNonWs(tokens, begin, end - 1) orelse return result;
    }

    while (tokens[end].stack.len > level) {
        if (end == begin) return result;
        end -= 1;
    }

    if (!is_array) {
        while (isWsToken(tokens[end].kind)) {
            if (tokens[end].kind == .whitespace) {
                try prependToken(allocator, &result.sep2, tokens[end]);
            } else {
                return result;
            }
            if (end == begin) return result;
            end -= 1;
        }
        if (tokens[end].kind != .separator || !strEq(tokens[end].raw, ":")) return result;
        if (end == begin) return result;
        end -= 1;

        while (isWsToken(tokens[end].kind)) {
            if (tokens[end].kind == .whitespace) {
                try prependToken(allocator, &result.sep1, tokens[end]);
            } else {
                return result;
            }
            if (end == begin) return result;
            end -= 1;
        }
        if (tokens[end].kind != .key) return result;
        if (end == begin) return result;
        end -= 1;
    }

    while (isWsToken(tokens[end].kind)) {
        if (tokens[end].kind == .whitespace) {
            try prependToken(allocator, &result.prefix, tokens[end]);
        } else if (tokens[end].kind == .newline) {
            try prependToken(allocator, &result.newline, tokens[end]);
            return result;
        } else {
            return result;
        }
        if (end == begin) break;
        end -= 1;
    }
    return result;
}

fn valueToTokenList(
    allocator: std.mem.Allocator,
    value: std.json.Value,
    stack: []const string,
    base_opts: StringifyOptions,
    is_key: bool,
    indent: IndentStyle?,
): ![]Token {
    let prefix_str: string = "";
    if (ind := indent) {
        let pbuf = OwnedBytes.init(allocator);
        for (t of ind.prefix.items) try pbuf.appendSlice(t.raw);
        prefix_str = try pbuf.toOwnedSlice();
    }
    const opts = StringifyOptions{
        indent: base_opts.indent,
        quote: base_opts.quote,
        quote_keys: base_opts.quote_keys,
        no_trailing_comma: base_opts.no_trailing_comma,
        ascii: base_opts.ascii,
        mode: base_opts.mode,
        sort_keys: base_opts.sort_keys,
        sort_keys_fn: base_opts.sort_keys_fn,
        replacer_keys: base_opts.replacer_keys,
        prefix: prefix_str,
        stringify_key_only: is_key,
        split_min: 0,
        split_max: 0,
    };

    if (is_key && value == .string) {
        const ks = try stringifyKey(allocator, value.string, opts);
        let stack_copy = try unsafe { allocator.alloc(string, stack.len) };
        for (i of 0..stack.len) stack_copy[i] = try unsafe { allocator.dupe(u8, stack[i]) };
        let single = try unsafe { allocator.alloc(Token, 1) };
        single[0] = Token{ raw: ks, kind: .key, stack: stack_copy, value: value };
        return single;
    }

    const stringified = try stringify(allocator, value, opts);
    const tok_res = try tokenize(allocator, stringified, ParseOptions{
        mode: opts.mode,
        add_stack: stack,
    });
    return tok_res.tokens;
}

fn checkCanBePlaced(key: string, target: std.json.Value, is_unset: bool): DocumentError!void {
    if (!isContainer(target)) return DocumentError.InvalidTarget;
    if (target == .array) {
        if (!isAllDigits(key)) return DocumentError.InvalidPath;
        const idx = std.fmt.parseInt(usize, key, 10) catch return DocumentError.InvalidPath;
        if (target.array.items.len < idx || (is_unset && target.array.items.len == idx)) {
            return DocumentError.OutOfBounds;
        }
        if (is_unset && target.array.items.len != idx + 1) {
            return DocumentError.OutOfBounds;
        }
    }
}

struct DataUpdateResult {
    new_key: bool;
    parent_is_array: bool;
}

fn applyDataUpdate(
    alloc: std.mem.Allocator,
    root: *std.json.Value,
    path: []const string,
    value_opt: std.json.Value?,
): !DataUpdateResult {
    if (path.len == 0) {
        const v = value_opt orelse return DocumentError.CannotRemoveRoot;
        root.* = try cloneJson(alloc, v);
        return DataUpdateResult{ new_key: false, parent_is_array: false };
    }
    let cur: *std.json.Value = root;
    for (i of 0..(path.len - 1)) {
        try checkCanBePlaced(path[i], cur.*, false);
        if (cur.* == .object) {
            cur = cur.object.getPtr(path[i]) orelse return DocumentError.InvalidTarget;
        } else {
            const idx = std.fmt.parseInt(usize, path[i], 10) catch return DocumentError.InvalidPath;
            cur = &cur.array.items[idx];
        }
    }
    const last_key = path[path.len - 1];
    try checkCanBePlaced(last_key, cur.*, value_opt == null);
    const parent_is_array = cur.* == .array;
    let new_key = false;

    if (cur.* == .array) {
        const idx = std.fmt.parseInt(usize, last_key, 10) catch return DocumentError.InvalidPath;
        new_key = idx >= cur.array.items.len;
        if (v := value_opt) {
            const cloned = try cloneJson(alloc, v);
            if (new_key) {
                try cur.array.append(cloned);
            } else {
                cur.array.items[idx] = cloned;
            }
        } else {
            * = cur.array.pop();
        }
    } else {
        new_key = !cur.object.contains(last_key);
        if (v := value_opt) {
            try cur.object.put(alloc, try unsafe { alloc.dupe(u8, last_key) }, try cloneJson(alloc, v));
        } else {
            * = cur.object.orderedRemove(last_key);
        }
    }
    return DataUpdateResult{ new_key: new_key, parent_is_array: parent_is_array };
}

pub struct Document {
    arena: std.heap.ArenaAllocator;
    tokens: std.ArrayList(Token);
    data: std.json.Value;
    stringify_opts: StringifyOptions;
    parse_opts: ParseOptions;

    pub static fn init(backing: std.mem.Allocator, text: string, parse_opts: ParseOptions): !Document {
        let arena = std.heap.ArenaAllocator.init(backing);
        errdefer arena.deinit();
        const alloc = arena.allocator();

        const tok_res = try tokenize(alloc, text, parse_opts);
        let tok_list = std.ArrayList(Token).empty;
        try tok_list.appendSlice(alloc, tok_res.tokens);

        const stats = try analyzeTokens(alloc, tok_res.tokens);
        let s_opts = StringifyOptions{
            mode: parse_opts.mode,
            indent: if (stats.indent.len > 0) stats.indent else null,
            quote: stats.quote,
            quote_keys: stats.quote_keys,
            no_trailing_comma: !stats.has_trailing_comma,
        };
        if (parse_opts.legacy) s_opts.mode = .json;

        return Document{
            arena: arena,
            tokens: tok_list,
            data: tok_res.data,
            stringify_opts: s_opts,
            parse_opts: parse_opts,
        };
    }

    pub fn deinit(*_) {
        _.arena.deinit();
    }

    fn getRecursive(node: std.json.Value, rest: string): std.json.Value? {
        if (rest.len == 0) return node;
        const dot = std.mem.indexOfScalar(u8, rest, '.');
        const seg = if (d := dot) rest[0..d] else rest;
        const tail = if (d := dot) rest[d + 1 ..] else "";
        let next: std.json.Value = undefined;
        if (node == .object) {
            next = node.object.get(seg) orelse return null;
        } else if (node == .array) {
            if (!isAllDigits(seg)) return null;
            const idx = std.fmt.parseInt(usize, seg, 10) catch return null;
            if (idx >= node.array.items.len) return null;
            next = node.array.items[idx];
        } else {
            return null;
        }
        return if (dot != null) _.getRecursive(next, tail) else next;
    }

    pub fn get(path_str: string): std.json.Value? {
        return _.getRecursive(_.data, path_str);
    }

    pub fn has(path_str: string): bool {
        return _.get(path_str) != null;
    }

    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        for (tok of _.tokens.items) {
            try out.appendSlice(tok.raw);
        }
        return try out.toOwnedSlice();
    }

    pub fn setPath(*_, path: []const string, value_opt: std.json.Value?): !void {
        const alloc = _.arena.allocator();
        const upd = try applyDataUpdate(alloc, &_.data, path, value_opt);
        const new_key = upd.new_key;
        const parent_is_array = upd.parent_is_array;

        if (_.tokens.items.len == 0) {
            try _.tokens.append(alloc, Token{ raw: "", kind: .literal, stack: try unsafe { alloc.alloc(string, 0) }, value: null });
        }

        const first_tok = findFirstNonWs(_.tokens.items, 0, _.tokens.items.len - 1) orelse 0;
        const last_tok = findLastNonWs(_.tokens.items, 0, _.tokens.items.len - 1) orelse (_.tokens.items.len - 1);
        let span = TokenSpan{ begin: first_tok, end: last_tok };

        if (path.len > 1) {
            for (i of 0..(path.len - 1)) {
                span = findElementInTokenList(path[i], i, _.tokens.items, span.begin, span.end) orelse return DocumentError.InternalError;
            }
        }

        let new_tokens = std.ArrayList(Token).empty;
        if (path.len == 0) {
            const list = try valueToTokenList(alloc, value_opt.?, path, _.stringify_opts, false, null);
            try new_tokens.appendSlice(alloc, list);
        } else if (!new_key) {
            const lvl = path.len - 1;
            const pos_old = span;
            const found = findElementInTokenList(path[lvl], lvl, _.tokens.items, span.begin, span.end);
            if (value_opt == null && found != null) {
                span = found.?;
                if (!parent_is_array) {
                    const colon_pos = findLastNonWs(_.tokens.items, pos_old.begin, span.begin - 1) orelse return DocumentError.InternalError;
                    span.begin = colon_pos;
                    const key_pos = findLastNonWs(_.tokens.items, pos_old.begin, span.begin - 1) orelse return DocumentError.InternalError;
                    span.begin = key_pos;
                }
                const prev_sep = findLastNonWs(_.tokens.items, pos_old.begin, span.begin - 1) orelse return DocumentError.InternalError;
                if (strEq(_.tokens.items[prev_sep].raw, ",")) {
                    span.begin = prev_sep;
                } else if (span.end + 1 <= pos_old.end) {
                    if (next_sep := findFirstNonWs(_.tokens.items, span.end + 1, pos_old.end)) {
                        if (strEq(_.tokens.items[next_sep].raw, ",")) span.end = next_sep;
                    }
                }
            } else if (found != null) {
                span = found.?;
                const ind = if (span.end > 0) try detectIndentStyle(alloc, _.tokens.items, parent_is_array, pos_old.begin, span.end - 1, lvl) else IndentStyle.init();
                const list = try valueToTokenList(alloc, value_opt.?, path, _.stringify_opts, false, ind);
                try new_tokens.appendSlice(alloc, list);
            }
        } else {
            const lvl = path.len - 1;
            const path_parent = path[0..lvl];
            const pos2 = findLastNonWs(_.tokens.items, span.begin + 1, span.end - 1) orelse span.begin;
            const ind = try detectIndentStyle(alloc, _.tokens.items, parent_is_array, span.begin + 1, pos2, lvl);
            const val_toks = try valueToTokenList(alloc, value_opt.?, path, _.stringify_opts, false, ind);

            let parent_stack = try unsafe { alloc.alloc(string, path_parent.len) };
            for (k of 0..path_parent.len) parent_stack[k] = try unsafe { alloc.dupe(u8, path_parent[k]) };

            const prev_is_same_sep = _.tokens.items[pos2].kind == .separator && _.tokens.items[pos2].stack.len == lvl;
            const prev_is_comma = prev_is_same_sep && strEq(_.tokens.items[pos2].raw, ",");
            if (!prev_is_same_sep) {
                try new_tokens.append(alloc, Token{ raw: ",", kind: .separator, stack: parent_stack });
            }
            try new_tokens.appendSlice(alloc, ind.newline.items);
            try new_tokens.appendSlice(alloc, ind.prefix.items);
            if (!parent_is_array) {
                const key_toks = try valueToTokenList(alloc, std.json.Value{ .string = path[lvl] }, path_parent, _.stringify_opts, true, null);
                try new_tokens.appendSlice(alloc, key_toks);
                try new_tokens.appendSlice(alloc, ind.sep1.items);
                try new_tokens.append(alloc, Token{ raw: ":", kind: .separator, stack: parent_stack });
                try new_tokens.appendSlice(alloc, ind.sep2.items);
            }
            try new_tokens.appendSlice(alloc, val_toks);
            if (prev_is_comma) {
                try new_tokens.append(alloc, Token{ raw: ",", kind: .separator, stack: parent_stack });
            }
            try new_tokens.appendSlice(alloc, ind.suffix.items);

            span.begin = pos2 + 1;
            span.end = pos2;
        }

        const remove_count: usize = if (span.end >= span.begin) (span.end - span.begin + 1) else 0;
        try _.tokens.replaceRange(alloc, span.begin, remove_count, new_tokens.items);
    }

    pub fn set(*_, path_str: string, value: std.json.Value): !void {
        const parts = try splitDotPath(_.arena.allocator(), path_str);
        try _.setPath(parts, value);
    }

    pub fn unset(*_, path_str: string): !void {
        const parts = try splitDotPath(_.arena.allocator(), path_str);
        try _.setPath(parts, null);
    }

    fn diffAndApply(*_, path: *std.ArrayList(string), old_data: std.json.Value?, new_data: std.json.Value?): anyerror!void {
        const alloc = _.arena.allocator();
        if (old_data == null && new_data == null) return;
        if (old_data == null || new_data == null) {
            try _.setPath(path.items, new_data);
            return;
        }
        const ov = old_data.?;
        const nv = new_data.?;
        if (!isContainer(ov) || !isContainer(nv)) {
            if (!jsonEqual(ov, nv)) try _.setPath(path.items, nv);
            return;
        }
        if ((ov == .array) != (nv == .array)) {
            try _.setPath(path.items, nv);
            return;
        }
        if (nv == .array) {
            const old_len = ov.array.items.len;
            const new_len = nv.array.items.len;
            if (new_len > old_len) {
                for (i of 0..new_len) {
                    const idx_s = try std.fmt.allocPrint(alloc, "{d}", .{i});
                    try path.append(alloc, idx_s);
                    const o_elem: std.json.Value? = if (i < old_len) ov.array.items[i] else null;
                    try _.diffAndApply(path, o_elem, nv.array.items[i]);
                    * = path.pop();
                }
            } else {
                let i: usize = old_len;
                while (i > 0) {
                    i -= 1;
                    const idx_s = try std.fmt.allocPrint(alloc, "{d}", .{i});
                    try path.append(alloc, idx_s);
                    const n_elem: std.json.Value? = if (i < new_len) nv.array.items[i] else null;
                    try _.diffAndApply(path, ov.array.items[i], n_elem);
                    * = path.pop();
                }
            }
        } else {
            let nit = nv.object.iterator();
            while (entry := nit.next()) {
                try path.append(alloc, entry.key_ptr.*);
                try _.diffAndApply(path, ov.object.get(entry.key_ptr.*), entry.value_ptr.*);
                * = path.pop();
            }
            let old_keys = std.ArrayList(string).empty;
            for (ok of ov.object.keys()) {
                if (!nv.object.contains(ok)) try old_keys.append(alloc, try unsafe { alloc.dupe(u8, ok) });
            }
            for (ok of old_keys.items) {
                try path.append(alloc, ok);
                try _.diffAndApply(path, ov.object.get(ok), null);
                * = path.pop();
            }
        }
    }

    pub fn update(*_, new_value: std.json.Value): !void {
        const snapshot = try cloneJson(_.arena.allocator(), _.data);
        let path = std.ArrayList(string).empty;
        try _.diffAndApply(&path, snapshot, new_value);
    }
}

pub fn update(allocator: std.mem.Allocator, source: string, new_value: std.json.Value, options: ParseOptions): ![]u8 {
    let doc = try Document.init(allocator, source, options);
    defer doc.deinit();
    try doc.update(new_value);
    return try doc.toString(allocator);
}
