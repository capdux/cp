const std = @import("std");
import { AstNode, Comment, SourcePos } from "./ast.cp";

pub struct SourceMapMapping {
    gen_line: u32;
    gen_column: u32;
    orig_line: u32;
    orig_column: u32;
    name: []const u8;
}

/// Optional source map recorder hook compatible with astring's `options.sourceMap`.
pub struct SourceMapBuffer {
    alloc: std.mem.Allocator;
    mappings: std.ArrayList(SourceMapMapping);

    pub static fn init(alloc: std.mem.Allocator): SourceMapBuffer {
        return SourceMapBuffer { alloc: alloc, mappings: .empty };
    }

    pub fn deinit(*_) {
        _.mappings.deinit(_.alloc);
    }

    pub fn addMapping(*_, mapping: SourceMapMapping): !void {
        try _.mappings.append(_.alloc, mapping);
    }

    pub fn count(): usize {
        return _.mappings.items.len;
    }
}

pub struct GenerateOptions {
    indent: []const u8 = "  ";
    line_end: []const u8 = "\n";
    starting_indent_level: usize = 0;
    comments: bool = false;
    source_map: (*SourceMapBuffer)? = null;
}

/// Code generation state tracking output buffer, indentation, comments, and source map positions.
pub struct State {
    alloc: std.mem.Allocator;
    output: std.ArrayList(u8);
    indent: []const u8;
    line_end: []const u8;
    indent_level: usize;
    write_comments: bool;
    source_map: (*SourceMapBuffer)?;
    line: u32;
    column: u32;

    pub static fn init(alloc: std.mem.Allocator, opts: GenerateOptions): State {
        return State {
            alloc: alloc,
            output: .empty,
            indent: opts.indent,
            line_end: opts.line_end,
            indent_level: opts.starting_indent_level,
            write_comments: opts.comments,
            source_map: opts.source_map,
            line: 1,
            column: 0,
        };
    }

    pub fn deinit(*_) {
        _.output.deinit(_.alloc);
    }

    pub fn toOwnedSlice(*_): ![]u8 {
        return _.output.toOwnedSlice(_.alloc);
    }

    pub fn write(*_, text: []const u8): !void {
        try _.output.appendSlice(_.alloc, text);
        if (_.source_map != null) {
            _.advanceCursor(text);
        }
    }

    pub fn writeMapped(*_, text: []const u8, node: *const AstNode): !void {
        if (sm := _.source_map) {
            if (loc := node.loc) {
                try sm.addMapping(SourceMapMapping {
                    gen_line: _.line,
                    gen_column: _.column,
                    orig_line: loc.line,
                    orig_column: loc.column,
                    name: node.name,
                });
            }
        }
        try _.write(text);
    }

    fn advanceCursor(*_, text: []const u8) {
        let i: usize = 0;
        while (i < text.len) {
            if (text[i] == '\n') {
                _.line += 1;
                _.column = 0;
            } else if (text[i] != '\r') {
                _.column += 1;
            }
            i += 1;
        }
    }

    pub fn writeByte(*_, b: u8): !void {
        try _.output.append(_.alloc, b);
        if (_.source_map != null) {
            if (b == '\n') {
                _.line += 1;
                _.column = 0;
            } else if (b != '\r') {
                _.column += 1;
            }
        }
    }

    pub fn writeIndent(*_): !void {
        for (i of 0.._.indent_level) {
            * = i;
            try _.write(_.indent);
        }
    }

    pub fn writeIndentLevel(*_, level: usize): !void {
        for (i of 0..level) {
            * = i;
            try _.write(_.indent);
        }
    }

    pub fn writeLineEnd(*_): !void {
        try _.write(_.line_end);
    }

    /// Reindents multiline block comments or template chunks with the current indentation.
    pub fn writeReindented(*_, text: []const u8, level: usize): !void {
        let start: usize = 0;
        let i: usize = 0;
        let first = true;
        while (i <= text.len) {
            const is_end = i == text.len;
            const is_nl = !is_end && (text[i] == '\n' || text[i] == '\r');
            if (is_end || is_nl) {
                const seg = text[start..i];
                if (!first) {
                    try _.writeLineEnd();
                    try _.writeIndentLevel(level);
                    try _.write(std.mem.trimLeft(u8, seg, " \t"));
                } else {
                    try _.write(seg);
                    first = false;
                }
                if (!is_end && text[i] == '\r' && i + 1 < text.len && text[i + 1] == '\n') {
                    i += 2;
                } else {
                    i += 1;
                }
                start = i;
            } else {
                i += 1;
            }
        }
    }

    /// Formats leading or trailing Line/Block comments at the given indentation level.
    pub fn formatComments(*_, comments: []const Comment, level: usize): !void {
        for (c of comments) {
            try _.writeIndentLevel(level);
            if (c.kind == .Line) {
                try _.write("//");
                try _.write(std.mem.trimRight(u8, c.value, " \t\r\n"));
                try _.writeLineEnd();
            } else {
                try _.write("/*");
                try _.writeReindented(c.value, level);
                try _.write("*/");
                try _.writeLineEnd();
            }
        }
    }

    /// Writes a JSON/JS double-quoted escaped string literal.
    pub fn writeQuotedString(*_, s: []const u8): !void {
        try _.writeByte('"');
        for (b of s) {
            switch (b) {
                '"' => try _.write("\\\""),
                '\\' => try _.write("\\\\"),
                '\n' => try _.write("\\n"),
                '\r' => try _.write("\\r"),
                '\t' => try _.write("\\t"),
                0x08 => try _.write("\\b"),
                0x0C => try _.write("\\f"),
                else => {
                    if (b < 0x20) {
                        let hex_buf: [6]u8 = undefined;
                        const hex = std.fmt.bufPrint(&hex_buf, "\\u00{x:0>2}", .{ b }) catch "\\u0000";
                        try _.write(hex);
                    } else {
                        try _.writeByte(b);
                    }
                },
            }
        }
        try _.writeByte('"');
    }
}
