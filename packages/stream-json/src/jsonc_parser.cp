import { isSpace, isDigit } from "cap:ascii";
import { TokenName, Token, DEFAULT_MAX_DEPTH } from "./tokens.cp";
import { Parser, ParserOptions } from "./parser.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub struct JsoncOptions {
    pub stream_comments: bool = false,
    pub allow_trailing_commas: bool = true,
    pub json_streaming: bool = false,
    pub max_depth: usize = DEFAULT_MAX_DEPTH,
}

pub struct JsoncPreprocessResult {
    pub clean_json: []u8,
    pub comments: []Token,
}

pub fn stripJsoncCommentsAndTrailingCommas(alloc: std.mem.Allocator, src: []const u8, opts: JsoncOptions): !JsoncPreprocessResult {
    let out = OwnedBytes.init(alloc);
    let comments: std.ArrayList(Token) = .empty;
    let i: usize = 0;
    let line: usize = 1;
    let in_str = false;

    while (i < src.len) {
        const c = src[i];
        if (c == '\n') line += 1;

        if (in_str) {
            try out.appendByte(c);
            if (c == '\\' and i + 1 < src.len) {
                i += 1;
                if (src[i] == '\n') line += 1;
                try out.appendByte(src[i]);
            } else if (c == '"') {
                in_str = false;
            }
            i += 1;
            continue;
        }

        if (c == '"') {
            in_str = true;
            try out.appendByte(c);
            i += 1;
            continue;
        }

        if (c == '/' and i + 1 < src.len and src[i + 1] == '/') {
            const start = i + 2;
            i += 2;
            while (i < src.len and src[i] != '\n') i += 1;
            if (opts.stream_comments) {
                try comments.append(alloc, Token{
                    .name = TokenName.comment,
                    .value = try unsafe { alloc.dupe(u8, src[start..i]) },
                    .line = line,
                    .offset = start,
                });
            }
            continue;
        }

        if (c == '/' and i + 1 < src.len and src[i + 1] == '*') {
            const start = i + 2;
            const start_line = line;
            i += 2;
            let closed = false;
            while (i + 1 < src.len) {
                if (src[i] == '\n') line += 1;
                if (src[i] == '*' and src[i + 1] == '/') {
                    closed = true;
                    break;
                }
                i += 1;
            }
            if (!closed) return error.UnterminatedBlockComment;
            if (opts.stream_comments) {
                try comments.append(alloc, Token{
                    .name = TokenName.comment,
                    .value = try unsafe { alloc.dupe(u8, src[start..i]) },
                    .line = start_line,
                    .offset = start,
                });
            }
            i += 2;
            try out.appendByte(' ');
            continue;
        }

        try out.appendByte(c);
        i += 1;
    }

    if (!opts.allow_trailing_commas) {
        return JsoncPreprocessResult{
            .clean_json = try out.toOwnedSlice(),
            .comments = try comments.toOwnedSlice(alloc),
        };
    }

    // Second pass: remove trailing commas before '}' or ']' outside strings
    let final_buf = OwnedBytes.init(alloc);
    const mid = out.items;
    let k: usize = 0;
    in_str = false;
    while (k < mid.len) {
        const ch = mid[k];
        if (in_str) {
            try final_buf.appendByte(ch);
            if (ch == '\\' and k + 1 < mid.len) {
                k += 1;
                try final_buf.appendByte(mid[k]);
            } else if (ch == '"') {
                in_str = false;
            }
            k += 1;
            continue;
        }
        if (ch == '"') {
            in_str = true;
            try final_buf.appendByte(ch);
            k += 1;
            continue;
        }
        if (ch == ',') {
            let look = k + 1;
            while (look < mid.len and isSpace(mid[look])) look += 1;
            if (look < mid.len and (mid[look] == '}' or mid[look] == ']')) {
                k += 1;
                continue;
            }
        }
        try final_buf.appendByte(ch);
        k += 1;
    }
    out.deinit();

    return JsoncPreprocessResult{
        .clean_json = try final_buf.toOwnedSlice(),
        .comments = try comments.toOwnedSlice(alloc),
    };
}

pub struct JsoncParser {
    pub options: JsoncOptions,
    pub buffer: std.ArrayList(u8),

    pub static fn init(opts: JsoncOptions): JsoncParser {
        return JsoncParser{
            .options = opts,
            .buffer = .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buffer.deinit(alloc);
    }

    pub fn write(*_, alloc: std.mem.Allocator, chunk: []const u8): !void {
        try _.buffer.appendSlice(alloc, chunk);
    }

    pub fn end(*_, alloc: std.mem.Allocator, out: *std.ArrayList(Token)): !void {
        const pre = try stripJsoncCommentsAndTrailingCommas(alloc, _.buffer.items, _.options);
        defer { unsafe { alloc.free(pre.clean_json); } }
        if (_.options.stream_comments) {
            for (cm of pre.comments) try out.append(alloc, cm);
        }
        unsafe { alloc.free(pre.comments); }

        let p = Parser.init(ParserOptions{
            .json_streaming = _.options.json_streaming,
            .max_depth = _.options.max_depth,
        });
        defer p.deinit(alloc);
        try p.write(alloc, pre.clean_json, out);
        try p.end(alloc, out);
    }
}

pub struct JsonlParser {
    pub inner: Parser,

    pub static fn init(max_depth: usize): JsonlParser {
        return JsonlParser{
            .inner = Parser.init(ParserOptions{
                .json_streaming = true,
                .max_depth = max_depth,
            }),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.inner.deinit(alloc);
    }

    pub fn write(*_, alloc: std.mem.Allocator, chunk: []const u8, out: *std.ArrayList(Token)): !void {
        try _.inner.write(alloc, chunk, out);
    }

    pub fn end(*_, alloc: std.mem.Allocator, out: *std.ArrayList(Token)): !void {
        try _.inner.end(alloc, out);
    }
}
