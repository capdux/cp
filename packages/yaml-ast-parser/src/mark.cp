// Source position Mark and YAMLException, ported from yaml-ast-parser (Apache-2.0).
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub fn repeatChar(allocator: std.mem.Allocator, ch: u8, count: usize): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, count) };
    for (i of 0..count) out[i] = ch;
    return out;
}

fn isMarkLineBreak(c: u8): bool {
    return c == 0 || c == '\r' || c == '\n';
}

pub class Mark {
    name: []const u8,
    buffer: []const u8,
    position: usize,
    line: usize,
    column: usize,
    file_path: ([]const u8)?,
    to_line_end: bool,

    pub static fn init(name: []const u8, buffer: []const u8, position: usize, line: usize, column: usize): Mark {
        return Mark{
            name: name,
            buffer: buffer,
            position: position,
            line: line,
            column: column,
            file_path: null,
            to_line_end: false,
        };
    }

    pub fn getSnippet(allocator: std.mem.Allocator, indent_in: usize, max_length_in: usize): !(([]u8)?) {
        if (_.buffer.len == 0) return null;
        const indent: usize = if (indent_in == 0) 4 else indent_in;
        const max_length: usize = if (max_length_in == 0) 75 else max_length_in;
        const half: usize = if (max_length >= 2) (max_length / 2 - 1) else 1;
        const pos: usize = if (_.position <= _.buffer.len) _.position else _.buffer.len;

        let head: []const u8 = "";
        let start: usize = pos;
        while (start > 0 && !isMarkLineBreak(_.buffer[start - 1])) {
            start -= 1;
            if (pos - start > half) {
                head = " ... ";
                if (start + 5 <= pos) start += 5;
                break;
            }
        }

        let tail: []const u8 = "";
        let end: usize = pos;
        while (end < _.buffer.len && !isMarkLineBreak(_.buffer[end])) {
            end += 1;
            if (end - pos > half) {
                tail = " ... ";
                if (end >= 5 && end - 5 >= pos) end -= 5;
                break;
            }
        }

        const snippet = _.buffer[start..end];
        const pad1 = try repeatChar(allocator, ' ', indent);
        defer { unsafe { allocator.free(pad1); } }
        const caret_col = indent + (pos - start) + head.len;
        const pad2 = try repeatChar(allocator, ' ', caret_col);
        defer { unsafe { allocator.free(pad2); } }

        return try std.fmt.allocPrint(allocator, "{s}{s}{s}{s}\n{s}^", .{ pad1, head, snippet, tail, pad2 });
    }

    pub fn toString(allocator: std.mem.Allocator, compact: bool): ![]u8 {
        let out = OwnedBytes.init(allocator);

        if (_.name.len > 0) {
            try out.appendSlice("in \"");
            try out.appendSlice(_.name);
            try out.appendSlice("\" ");
        }
        const loc = try std.fmt.allocPrint(allocator, "at line {d}, column {d}", .{ _.line + 1, _.column + 1 });
        defer { unsafe { allocator.free(loc); } }
        try out.appendSlice(loc);

        if (!compact) {
            if (snip := try _.getSnippet(allocator, 4, 75)) {
                defer { unsafe { allocator.free(snip); } }
                try out.appendSlice(":\n");
                try out.appendSlice(snip);
            }
        }
        return out.toOwnedSlice();
    }
}

pub class YAMLException {
    name: []const u8,
    reason: []const u8,
    mark: Mark?,
    is_warning: bool,

    pub static fn init(reason: []const u8, mark: Mark?, is_warning: bool): YAMLException {
        return YAMLException{
            name: "YAMLException",
            reason: reason,
            mark: mark,
            is_warning: is_warning,
        };
    }

    pub fn toString(allocator: std.mem.Allocator, compact: bool): ![]u8 {
        let out = OwnedBytes.init(allocator);
        try out.appendSlice(_.name);
        try out.appendSlice(": ");
        if (_.reason.len > 0) {
            try out.appendSlice(_.reason);
        } else {
            try out.appendSlice("(unknown reason)");
        }
        if (m := _.mark) {
            const loc = try m.toString(allocator, compact);
            defer { unsafe { allocator.free(loc); } }
            try out.appendSlice(" ");
            try out.appendSlice(loc);
        }
        return out.toOwnedSlice();
    }
}
