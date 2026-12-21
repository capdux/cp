// jju/src/analyze.cp — Formatting & style analyzer for JSON / JSON5 token streams
const std = @import("std");
import { strEq } from "cap:ascii";
import { Token, TokenType, ParseOptions, tokenize } from "./parse.cp";

pub struct AnalyzeResult {
    has_whitespace: bool = false;
    has_comments: bool = false;
    has_newlines: bool = false;
    has_trailing_comma: bool = false;
    indent: []u8;
    newline: []u8;
    quote: u8 = '"';
    quote_keys: bool = true;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.indent); }
        unsafe { allocator.free(_.newline); }
    }
}

fn isAllSpaces(s: string): bool {
    if (s.len == 0) return false;
    for (b of s) {
        if (b != ' ') return false;
    }
    return true;
}

fn pickMostFrequent(map: *const std.StringHashMap(usize), fallback: string): string {
    let best_key = fallback;
    let best_count: usize = 0;
    let it = map.iterator();
    while (entry := it.next()) {
        if (entry.value_ptr.* > best_count) {
            best_count = entry.value_ptr.*;
            best_key = entry.key_ptr.*;
        }
    }
    return best_key;
}

pub fn analyzeTokens(allocator: std.mem.Allocator, tokens: []const Token): !AnalyzeResult {
    let has_whitespace = false;
    let has_comments = false;
    let has_newlines = false;
    let has_trailing_comma = false;
    let quote_keys = true;

    let indent_counts = std.StringHashMap(usize).init(allocator);
    defer {
        let it = indent_counts.keyIterator();
        while (k := it.next()) unsafe { allocator.free(k.*); }
        indent_counts.deinit();
    }
    let newline_counts = std.StringHashMap(usize).init(allocator);
    defer newline_counts.deinit();

    let single_quotes: usize = 0;
    let double_quotes: usize = 0;

    for (i of 0..tokens.len) {
        const tok = tokens[i];
        if (tok.kind == .newline) {
            has_newlines = true;
            const prev_nl = newline_counts.get(tok.raw) orelse 0;
            try newline_counts.put(tok.raw, prev_nl + 1);

            if (i + 1 < tokens.len && tokens[i + 1].kind == .whitespace) {
                const ws = tokens[i + 1];
                if (ws.raw.len > 0 && ws.raw[0] == '\t') {
                    const prev = indent_counts.get("\t") orelse 0;
                    if (prev == 0) {
                        try indent_counts.put(try unsafe { allocator.dupe(u8, "\t") }, 1);
                    } else {
                        try indent_counts.put("\t", prev + 1);
                    }
                } else if (isAllSpaces(ws.raw)) {
                    const ws_len = ws.raw.len;
                    const indent_lvl = ws.stack.len + 1;
                    if (ws_len % indent_lvl == 0) {
                        const unit_len = ws_len / indent_lvl;
                        let unit = try unsafe { allocator.alloc(u8, unit_len) };
                        @memset(unit, ' ');
                        if (prev := indent_counts.get(unit)) {
                            unsafe { allocator.free(unit); }
                            const existing = indent_counts.getKey(ws.raw[0..unit_len]).?;
                            try indent_counts.put(existing, prev + 1);
                        } else {
                            try indent_counts.put(unit, 1);
                        }
                    }
                }
            }
        } else if (tok.kind == .whitespace) {
            has_whitespace = true;
        } else if (tok.kind == .comment) {
            has_comments = true;
        } else if (tok.kind == .key) {
            if (tok.raw.len > 0 && tok.raw[0] != '"' && tok.raw[0] != '\'') {
                quote_keys = false;
            }
        }

        if ((tok.kind == .key || tok.kind == .literal) && tok.raw.len > 0) {
            if (tok.raw[0] == '"') double_quotes += 1;
            if (tok.raw[0] == '\'') single_quotes += 1;
        }

        if (tok.kind == .separator && strEq(tok.raw, ",")) {
            for (j of (i + 1)..tokens.len) {
                if (tokens[j].kind == .literal || tokens[j].kind == .key) break;
                if (tokens[j].kind == .separator) {
                    has_trailing_comma = true;
                    break;
                }
            }
        }
    }

    const best_indent = pickMostFrequent(&indent_counts, "");
    const best_nl = pickMostFrequent(&newline_counts, "\n");
    const best_quote: u8 = if (single_quotes > double_quotes) '\'' else '"';

    return AnalyzeResult{
        has_whitespace: has_whitespace,
        has_comments: has_comments,
        has_newlines: has_newlines,
        has_trailing_comma: has_trailing_comma,
        indent: try unsafe { allocator.dupe(u8, best_indent) },
        newline: try unsafe { allocator.dupe(u8, best_nl) },
        quote: best_quote,
        quote_keys: quote_keys,
    };
}

pub fn analyze(allocator: std.mem.Allocator, input: string, options: ParseOptions): !AnalyzeResult {
    let arena = std.heap.ArenaAllocator.init(allocator);
    defer arena.deinit();
    const res = try tokenize(arena.allocator(), input, options);
    return try analyzeTokens(allocator, res.tokens);
}
