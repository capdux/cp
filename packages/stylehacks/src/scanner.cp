// CSS selector tokenizer and legacy browser hack scanner, ported from stylehacks (MIT).
const std = @import("std");
import { isSpace, isAlnum, eqIgnoreCase } from "cap:ascii";

pub enum SelectorHackKind {
    star_html,
    html_first_child,
    html_comment_body,
    body_empty,
}

pub enum CssTokKind {
    whitespace,
    comment,
    ident,
    string_tok,
    delim,
    colon,
    comma,
    open_paren,
    close_paren,
    open_square,
    close_square,
    open_curly,
    close_curly,
    function_tok,
}

pub struct CssTok {
    kind: CssTokKind,
    raw: []const u8,
    start: usize,
    end: usize,
}

pub struct SelectorAlternative {
    source: []const u8,
    tokens: []CssTok,
}

pub struct SelectorHackScan {
    allocator: std.mem.Allocator,
    star_html: std.ArrayList([]const u8),
    html_first_child: std.ArrayList([]const u8),
    html_comment_body: std.ArrayList([]const u8),
    body_empty: std.ArrayList([]const u8),

    pub static fn init(allocator: std.mem.Allocator): SelectorHackScan {
        return SelectorHackScan{
            allocator: allocator,
            star_html: std.ArrayList([]const u8).empty,
            html_first_child: std.ArrayList([]const u8).empty,
            html_comment_body: std.ArrayList([]const u8).empty,
            body_empty: std.ArrayList([]const u8).empty,
        };
    }

    pub fn deinit(*_) {
        _.star_html.deinit(_.allocator);
        _.html_first_child.deinit(_.allocator);
        _.html_comment_body.deinit(_.allocator);
        _.body_empty.deinit(_.allocator);
    }

    pub fn get(kind: SelectorHackKind): []const []const u8 {
        return switch (kind) {
            .star_html => _.star_html.items,
            .html_first_child => _.html_first_child.items,
            .html_comment_body => _.html_comment_body.items,
            .body_empty => _.body_empty.items,
        };
    }
}

fn isIdentStart(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '-' || c >= 0x80;
}

fn isIdentChar(c: u8): bool {
    return isAlnum(c) || c == '_' || c == '-' || c >= 0x80;
}

fn isClosedString(val: []const u8): bool {
    if (val.len < 2) return false;
    const q = val[0];
    if (q != '"' && q != '\'') return false;
    if (val[val.len - 1] != q) return false;
    let backslashes: usize = 0;
    let idx: usize = val.len - 1;
    while (idx > 0) {
        idx -= 1;
        if (val[idx] == '\\') backslashes += 1 else break;
    }
    return (backslashes % 2) == 0;
}

fn tokenizeSelector(allocator: std.mem.Allocator, src: []const u8): !(([]CssTok)?) {
    let toks = std.ArrayList(CssTok).empty;
    errdefer toks.deinit(allocator);

    let i: usize = 0;
    while (i < src.len) {
        const c = src[i];
        if (isSpace(c)) {
            const st = i;
            while (i < src.len && isSpace(src[i])) : (i += 1) {}
            try toks.append(allocator, CssTok{ kind: .whitespace, raw: src[st..i], start: st, end: i });
            continue;
        }
        if (c == '/' && i + 1 < src.len && src[i + 1] == '*') {
            const st = i;
            i += 2;
            let closed = false;
            while (i + 1 < src.len) : (i += 1) {
                if (src[i] == '*' && src[i + 1] == '/') {
                    i += 2;
                    closed = true;
                    break;
                }
            }
            if (!closed) {
                toks.deinit(allocator);
                return null;
            }
            try toks.append(allocator, CssTok{ kind: .comment, raw: src[st..i], start: st, end: i });
            continue;
        }
        if (c == '"' || c == '\'') {
            const st = i;
            const quote = c;
            i += 1;
            while (i < src.len) {
                if (src[i] == '\\' && i + 1 < src.len) {
                    i += 2;
                    continue;
                }
                if (src[i] == quote) {
                    i += 1;
                    break;
                }
                i += 1;
            }
            const raw = src[st..i];
            if (!isClosedString(raw)) {
                toks.deinit(allocator);
                return null;
            }
            try toks.append(allocator, CssTok{ kind: .string_tok, raw: raw, start: st, end: i });
            continue;
        }
        if (c == ',') {
            try toks.append(allocator, CssTok{ kind: .comma, raw: src[i..(i + 1)], start: i, end: i + 1 });
            i += 1;
            continue;
        }
        if (c == ':') {
            try toks.append(allocator, CssTok{ kind: .colon, raw: src[i..(i + 1)], start: i, end: i + 1 });
            i += 1;
            continue;
        }
        if (c == '(') {
            try toks.append(allocator, CssTok{ kind: .open_paren, raw: src[i..(i + 1)], start: i, end: i + 1 });
            i += 1;
            continue;
        }
        if (c == ')') {
            try toks.append(allocator, CssTok{ kind: .close_paren, raw: src[i..(i + 1)], start: i, end: i + 1 });
            i += 1;
            continue;
        }
        if (c == '[') {
            try toks.append(allocator, CssTok{ kind: .open_square, raw: src[i..(i + 1)], start: i, end: i + 1 });
            i += 1;
            continue;
        }
        if (c == ']') {
            try toks.append(allocator, CssTok{ kind: .close_square, raw: src[i..(i + 1)], start: i, end: i + 1 });
            i += 1;
            continue;
        }
        if (c == '{') {
            try toks.append(allocator, CssTok{ kind: .open_curly, raw: src[i..(i + 1)], start: i, end: i + 1 });
            i += 1;
            continue;
        }
        if (c == '}') {
            try toks.append(allocator, CssTok{ kind: .close_curly, raw: src[i..(i + 1)], start: i, end: i + 1 });
            i += 1;
            continue;
        }
        if (isIdentStart(c)) {
            const st = i;
            while (i < src.len && isIdentChar(src[i])) : (i += 1) {}
            if (i < src.len && src[i] == '(') {
                i += 1;
                try toks.append(allocator, CssTok{ kind: .function_tok, raw: src[st..i], start: st, end: i });
            } else {
                try toks.append(allocator, CssTok{ kind: .ident, raw: src[st..i], start: st, end: i });
            }
            continue;
        }
        try toks.append(allocator, CssTok{ kind: .delim, raw: src[i..(i + 1)], start: i, end: i + 1 });
        i += 1;
    }

    return try toks.toOwnedSlice(allocator);
}

fn expectedClosing(k: CssTokKind): CssTokKind? {
    return switch (k) {
        .function_tok, .open_paren => .close_paren,
        .open_square => .close_square,
        .open_curly => .close_curly,
        else => null,
    };
}

fn isClosingKind(k: CssTokKind): bool {
    return k == .close_paren || k == .close_square || k == .close_curly;
}

fn isWsTok(tokens: []const CssTok, idx: usize): bool {
    return idx < tokens.len && tokens[idx].kind == .whitespace;
}

fn isCommentTok(tokens: []const CssTok, idx: usize): bool {
    return idx < tokens.len && tokens[idx].kind == .comment;
}

fn isCombWsTok(tokens: []const CssTok, idx: usize): bool {
    return isWsTok(tokens, idx) || isCommentTok(tokens, idx);
}

fn isIdentTok(tokens: []const CssTok, idx: usize, expected: []const u8): bool {
    return idx < tokens.len && tokens[idx].kind == .ident && eqIgnoreCase(tokens[idx].raw, expected);
}

fn isDelimTok(tokens: []const CssTok, idx: usize, expected: []const u8): bool {
    if (idx >= tokens.len) return false;
    const k = tokens[idx].kind;
    return (k == .delim || k == .colon) && std.mem.eql(u8, tokens[idx].raw, expected);
}

fn hasTrailingContent(tokens: []const CssTok, start_idx: usize): bool {
    let cursor = start_idx;
    while (cursor < tokens.len) : (cursor += 1) {
        if (!isWsTok(tokens, cursor) && !isCommentTok(tokens, cursor)) return true;
    }
    return false;
}

fn matchStarHtml(tokens: []const CssTok): bool {
    let idx: usize = 0;
    while (isWsTok(tokens, idx)) : (idx += 1) {}
    if (!isDelimTok(tokens, idx, "*")) return false;
    idx += 1;
    if (!isWsTok(tokens, idx)) return false;
    idx += 1;
    if (!isIdentTok(tokens, idx, "html")) return false;
    idx += 1;
    if (!isWsTok(tokens, idx)) return false;
    idx += 1;
    return hasTrailingContent(tokens, idx);
}

fn matchPseudo(tokens: []const CssTok, elem: []const u8, pseudo: []const u8): bool {
    let idx: usize = 0;
    while (isWsTok(tokens, idx)) : (idx += 1) {}
    if (!isIdentTok(tokens, idx, elem)) return false;
    idx += 1;
    if (!isDelimTok(tokens, idx, ":")) return false;
    idx += 1;
    if (!isIdentTok(tokens, idx, pseudo)) return false;
    idx += 1;
    if (!isWsTok(tokens, idx)) return false;
    idx += 1;
    return hasTrailingContent(tokens, idx);
}

fn matchHtmlFirstChild(tokens: []const CssTok): bool {
    return matchPseudo(tokens, "html", "first-child");
}

fn matchBodyEmpty(tokens: []const CssTok): bool {
    return matchPseudo(tokens, "body", "empty");
}

fn matchHtmlCommentBody(tokens: []const CssTok): bool {
    let idx: usize = 0;
    while (isCombWsTok(tokens, idx)) : (idx += 1) {}
    if (!isIdentTok(tokens, idx, "html")) return false;
    idx += 1;
    while (isCombWsTok(tokens, idx)) : (idx += 1) {}
    if (!isDelimTok(tokens, idx, ">") && !isDelimTok(tokens, idx, "~")) return false;
    idx += 1;
    while (isWsTok(tokens, idx)) : (idx += 1) {}
    if (!isCommentTok(tokens, idx)) return false;
    idx += 1;
    if (!isWsTok(tokens, idx)) return false;
    idx += 1;
    while (isCombWsTok(tokens, idx)) : (idx += 1) {}
    if (!isIdentTok(tokens, idx, "body")) return false;
    idx += 1;
    if (!isWsTok(tokens, idx)) return false;
    idx += 1;
    return hasTrailingContent(tokens, idx);
}

pub fn scanSelectorHacks(allocator: std.mem.Allocator, source: []const u8): !SelectorHackScan {
    let scan = SelectorHackScan.init(allocator);
    errdefer scan.deinit();

    const maybe_toks = try tokenizeSelector(allocator, source);
    if (maybe_toks == null) return scan;
    const all_toks = maybe_toks.?;
    defer allocator.free(all_toks);

    let stack = std.ArrayList(CssTokKind).empty;
    defer stack.deinit(allocator);

    let seg_start_tok: usize = 0;
    let seg_start_byte: usize = 0;

    for (i of 0..all_toks.len) {
        const tok = all_toks[i];
        if (exp := expectedClosing(tok.kind)) {
            try stack.append(allocator, exp);
        } else if (isClosingKind(tok.kind)) {
            if (stack.items.len == 0 || stack.items[stack.items.len - 1] != tok.kind) {
                scan.star_html.clearRetainingCapacity();
                scan.html_first_child.clearRetainingCapacity();
                scan.html_comment_body.clearRetainingCapacity();
                scan.body_empty.clearRetainingCapacity();
                return scan;
            }
            * = stack.pop();
        } else if (tok.kind == .comma && stack.items.len == 0) {
            const seg_toks = all_toks[seg_start_tok..i];
            const seg_src = source[seg_start_byte..tok.start];
            if (matchStarHtml(seg_toks)) try scan.star_html.append(allocator, seg_src);
            if (matchHtmlFirstChild(seg_toks)) try scan.html_first_child.append(allocator, seg_src);
            if (matchHtmlCommentBody(seg_toks)) try scan.html_comment_body.append(allocator, seg_src);
            if (matchBodyEmpty(seg_toks)) try scan.body_empty.append(allocator, seg_src);
            seg_start_tok = i + 1;
            seg_start_byte = tok.end;
        }
    }

    if (stack.items.len != 0) {
        scan.star_html.clearRetainingCapacity();
        scan.html_first_child.clearRetainingCapacity();
        scan.html_comment_body.clearRetainingCapacity();
        scan.body_empty.clearRetainingCapacity();
        return scan;
    }

    const tail_toks = all_toks[seg_start_tok..all_toks.len];
    const tail_src = source[seg_start_byte..source.len];
    if (matchStarHtml(tail_toks)) try scan.star_html.append(allocator, tail_src);
    if (matchHtmlFirstChild(tail_toks)) try scan.html_first_child.append(allocator, tail_src);
    if (matchHtmlCommentBody(tail_toks)) try scan.html_comment_body.append(allocator, tail_src);
    if (matchBodyEmpty(tail_toks)) try scan.body_empty.append(allocator, tail_src);

    return scan;
}

pub fn findSelectorHacks(allocator: std.mem.Allocator, source: []const u8, kind: SelectorHackKind): ![][]const u8 {
    let scan = try scanSelectorHacks(allocator, source);
    defer scan.deinit();
    const items = scan.get(kind);
    return allocator.dupe([]const u8, items);
}
