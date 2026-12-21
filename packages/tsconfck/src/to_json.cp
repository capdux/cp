const std = @import("std");
import { trim } from "cap:ascii";

fn isEscaped(s: []const u8, quote_pos: usize): bool {
    let count: usize = 0;
    let idx = quote_pos;
    while (idx > 0 && s[idx - 1] == '\\') {
        idx -= 1;
        count += 1;
    }
    return (count % 2) == 1;
}

fn isSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

pub fn stripBom(input: []const u8): []const u8 {
    if (input.len >= 3 && input[0] == 0xEF && input[1] == 0xBB && input[2] == 0xBF) {
        return input[3..];
    }
    return input;
}

fn appendStripped(out: *std.ArrayList(u8), allocator: std.mem.Allocator, segment: []const u8): !void {
    for (i of 0..segment.len) {
        const c = segment[i];
        if (isSpace(c)) {
            try out.append(allocator, c);
        } else {
            try out.append(allocator, ' ');
        }
    }
}

enum CommentMode {
    none,
    single,
    multi,
}

// Replace single-line (//) and multi-line (/* */) comments with whitespace while
// preserving newlines so line/column diagnostics stay accurate.
pub fn stripJsonComments(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    let inside_string = false;
    let mode = CommentMode.none;
    let offset: usize = 0;
    let idx: usize = 0;

    while (idx < input.len) {
        const cur = input[idx];
        const nxt: u8 = if (idx + 1 < input.len) input[idx + 1] else 0;

        if (mode == .none && cur == '"') {
            if (!isEscaped(input, idx)) {
                inside_string = !inside_string;
            }
        }

        if (inside_string) {
            idx += 1;
            continue;
        }

        if (mode == .none && cur == '/' && nxt == '/') {
            try out.appendSlice(allocator, input[offset..idx]);
            offset = idx;
            mode = .single;
            idx += 2;
            continue;
        } else if (mode == .single && cur == '\r' && nxt == '\n') {
            idx += 1;
            mode = .none;
            try appendStripped(&out, allocator, input[offset..idx]);
            offset = idx;
        } else if (mode == .single && cur == '\n') {
            mode = .none;
            try appendStripped(&out, allocator, input[offset..idx]);
            offset = idx;
        } else if (mode == .none && cur == '/' && nxt == '*') {
            try out.appendSlice(allocator, input[offset..idx]);
            offset = idx;
            mode = .multi;
            idx += 2;
            continue;
        } else if (mode == .multi && cur == '*' && nxt == '/') {
            idx += 1;
            mode = .none;
            try appendStripped(&out, allocator, input[offset..(idx + 1)]);
            offset = idx + 1;
        }

        idx += 1;
    }

    if (mode != .none) {
        try appendStripped(&out, allocator, input[offset..]);
    } else {
        try out.appendSlice(allocator, input[offset..]);
    }

    return try out.toOwnedSlice(allocator);
}

// Replace dangling trailing commas before '}' or ']' with a single space.
pub fn stripDanglingComma(allocator: std.mem.Allocator, pseudo_json: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    let inside_string = false;
    let offset: usize = 0;
    let dangling_pos: usize? = null;

    let i: usize = 0;
    while (i < pseudo_json.len) {
        const cur = pseudo_json[i];
        if (cur == '"') {
            if (!isEscaped(pseudo_json, i)) {
                inside_string = !inside_string;
            }
        }
        if (inside_string) {
            dangling_pos = null;
            i += 1;
            continue;
        }
        if (cur == ',') {
            dangling_pos = i;
            i += 1;
            continue;
        }
        if (pos := dangling_pos) {
            if (cur == '}' || cur == ']') {
                try out.appendSlice(allocator, pseudo_json[offset..pos]);
                try out.append(allocator, ' ');
                offset = pos + 1;
                dangling_pos = null;
            } else if (!isSpace(cur)) {
                dangling_pos = null;
            }
        }
        i += 1;
    }

    try out.appendSlice(allocator, pseudo_json[offset..]);
    return try out.toOwnedSlice(allocator);
}

// Convert tsconfig.json (with BOM, comments, trailing commas) into strict JSON.
// If only whitespace remains, returns "{}".
pub fn toJson(allocator: std.mem.Allocator, tsconfig_json: []const u8): ![]u8 {
    const no_bom = stripBom(tsconfig_json);
    const no_comments = try stripJsonComments(allocator, no_bom);
    defer { unsafe { allocator.free(no_comments); } }
    const stripped = try stripDanglingComma(allocator, no_comments);
    if (trim(stripped).len == 0) {
        unsafe { allocator.free(stripped); }
        return try unsafe { allocator.dupe(u8, "{}") };
    }
    return stripped;
}
