// protocol-buffers-schema/src/tokenize.cp — 1:1 port of tokenize.js
const std = @import("std");

import { ManagedVec } from "cap:col";

fn isPunct(c: u8): bool {
    return c == ';' || c == ',' || c == '{' || c == '}' || c == '(' || c == ')' ||
        c == '=' || c == ':' || c == '[' || c == ']' || c == '<' || c == '>';
}

fn isSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

pub fn tokenize(alloc: std.mem.Allocator, input: []const u8): ![][]u8 {
    let raw = ManagedVec<[]u8>.init(alloc);
    errdefer {
        for (t of raw.items) unsafe { alloc.free(t); }
        raw.deinit();
    }

    let i: usize = 0;
    while (i < input.len) {
        const c = input[i];

        if (isSpace(c)) {
            i += 1;
            continue;
        }

        // Single-line comment // ...
        if (c == '/' && i + 1 < input.len && input[i + 1] == '/') {
            i += 2;
            while (i < input.len && input[i] != '\n') i += 1;
            continue;
        }

        // Block comment start/end tokens /* and */
        if (c == '/' && i + 1 < input.len && input[i + 1] == '*') {
            try raw.push(try unsafe { alloc.dupe(u8, "/*") });
            i += 2;
            continue;
        }
        if (c == '*' && i + 1 < input.len && input[i + 1] == '/') {
            try raw.push(try unsafe { alloc.dupe(u8, "*/") });
            i += 2;
            continue;
        }

        // Quoted string literals ("..." or '...') with backslash escapes, single-line
        if (c == '"' || c == '\'') {
            const quote = c;
            const start = i;
            i += 1;
            let closed = false;
            while (i < input.len && input[i] != '\n') {
                if (input[i] == '\\' && i + 1 < input.len && input[i + 1] != '\n') {
                    i += 2;
                    continue;
                }
                if (input[i] == quote) {
                    i += 1;
                    closed = true;
                    break;
                }
                i += 1;
            }
            if (closed) {
                try raw.push(try unsafe { alloc.dupe(u8, input[start..i]) });
                continue;
            }
            // Unclosed quote on this line: emit quote char and rewind to start + 1
            try raw.push(try unsafe { alloc.dupe(u8, input[start .. start + 1]) });
            i = start + 1;
            continue;
        }

        // Single-char punctuation
        if (isPunct(c)) {
            try raw.push(try unsafe { alloc.dupe(u8, input[i .. i + 1]) });
            i += 1;
            continue;
        }

        // Regular identifier/number/dotted token
        const start = i;
        while (i < input.len) {
            const ch = input[i];
            if (isSpace(ch) || isPunct(ch) || ch == '"' || ch == '\'') break;
            if (ch == '/' && i + 1 < input.len && (input[i + 1] == '/' || input[i + 1] == '*')) break;
            if (ch == '*' && i + 1 < input.len && input[i + 1] == '/') break;
            i += 1;
        }
        try raw.push(try unsafe { alloc.dupe(u8, input[start..i]) });
    }

    // Filter out multiline /* ... */ comment blocks
    let out: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        for (t of out.items) unsafe { alloc.free(t); }
        out.deinit(alloc);
    }
    let inside = false;
    for (tok of raw.items) {
        if (std.mem.eql(u8, tok, "/*")) {
            inside = true;
            unsafe { alloc.free(tok); }
            continue;
        }
        if (std.mem.eql(u8, tok, "*/")) {
            inside = false;
            unsafe { alloc.free(tok); }
            continue;
        }
        if (inside) {
            unsafe { alloc.free(tok); }
            continue;
        }
        try out.append(alloc, tok);
    }
    raw.deinit(alloc);
    return out.toOwnedSlice(alloc);
}

pub fn freeTokens(alloc: std.mem.Allocator, tokens: [][]u8) {
    for (t of tokens) unsafe { alloc.free(t); }
    unsafe { alloc.free(tokens); }
}
