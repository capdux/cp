// Canonical GraphQL AST formatting utilities matching upstream `graphql_parser::format`.

const std = @import("std");
import { Value, Type, Directive, Argument } from "./common.cp";

/// Formatting style options matching upstream `graphql_parser::Style`.
pub struct Style {
    indent_width: usize = 2;

    pub static fn defaultStyle(): Style {
        return .{ .indent_width = 2 };
    }

    pub static fn withIndent(spaces: usize): Style {
        return .{ .indent_width = spaces };
    }
}

/// Indented buffered writer for canonical GraphQL pretty-printing.
pub struct Formatter {
    allocator: std.mem.Allocator;
    buf: std.ArrayList(u8);
    style: Style;
    indent: usize = 0;

    pub static fn init(allocator: std.mem.Allocator, style: Style): Formatter {
        return .{
            .allocator = allocator,
            .buf = std.ArrayList(u8).empty,
            .style = style,
            .indent = 0,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    pub fn toOwnedSlice(*_): ([]u8)! {
        return _.buf.toOwnedSlice(_.allocator);
    }

    pub fn writeStr(*_, s: []const u8): (void)! {
        try _.buf.appendSlice(_.allocator, s);
    }

    pub fn writeByte(*_, b: u8): (void)! {
        try _.buf.append(_.allocator, b);
    }

    pub fn writeIndent(*_): (void)! {
        const spaces = _.indent * _.style.indent_width;
        for (idx of 0..spaces) {
            * = idx;
            try _.buf.append(_.allocator, ' ');
        }
    }

    pub fn startLine(*_): (void)! {
        try _.writeIndent();
    }

    pub fn endLine(*_): (void)! {
        try _.writeByte('\n');
    }

    pub fn startBlock(*_): (void)! {
        try _.writeStr("{\n");
        _.indent += 1;
    }

    pub fn endBlock(*_): (void)! {
        if (_.indent > 0) _.indent -= 1;
        try _.writeIndent();
        try _.writeStr("}\n");
    }

    pub fn margin(*_): (void)! {
        if (_.buf.items.len > 0) {
            try _.writeByte('\n');
        }
    }

    /// Writes a GraphQL quoted string literal with proper escape sequences.
    pub fn writeQuotedString(*_, s: []const u8): (void)! {
        try _.writeByte('"');
        for (c of s) {
            switch (c) {
                '"' => try _.writeStr("\\\""),
                '\\' => try _.writeStr("\\\\"),
                '\n' => try _.writeStr("\\n"),
                '\r' => try _.writeStr("\\r"),
                '\t' => try _.writeStr("\\t"),
                0x08 => try _.writeStr("\\b"),
                0x0C => try _.writeStr("\\f"),
                else => {
                    if (c < 0x20) {
                        let tmp: [8]u8 = undefined;
                        const esc = std.fmt.bufPrint(&tmp, "\\u{x:0>4}", .{c}) catch "\\u0000";
                        try _.writeStr(esc);
                    } else {
                        try _.writeByte(c);
                    }
                },
            }
        }
        try _.writeByte('"');
    }

    /// Writes a description string (uses block string for multi-line descriptions).
    pub fn writeDescription(*_, desc: ([]const u8)?): (void)! {
        const text = desc orelse return;
        const multiline = std.mem.indexOfScalar(u8, text, '\n') != null;
        if (multiline) {
            try _.startLine();
            try _.writeStr("\"\"\"\n");
            let it = std.mem.splitScalar(u8, text, '\n');
            while (line := it.next()) {
                if (line.len > 0) {
                    try _.startLine();
                    try _.writeStr(line);
                }
                try _.endLine();
            }
            try _.startLine();
            try _.writeStr("\"\"\"\n");
        } else {
            try _.startLine();
            try _.writeQuotedString(text);
            try _.endLine();
        }
    }

    /// Formats a GraphQL `Type` (`Name`, `[T]`, `T!`).
    pub fn formatType(*_, ty: Type): (void)! {
        switch (ty) {
            .NamedType => |name| try _.writeStr(name),
            .ListType => |inner| {
                try _.writeByte('[');
                try _.formatType(inner[0]);
                try _.writeByte(']');
            },
            .NonNullType => |inner| {
                try _.formatType(inner[0]);
                try _.writeByte('!');
            },
        }
    }

    /// Formats a GraphQL `Value`.
    pub fn formatValue(*_, val: Value): (void)! {
        switch (val) {
            .Variable => |name| {
                try _.writeByte('$');
                try _.writeStr(name);
            },
            .Int => |num| {
                let tmp: [32]u8 = undefined;
                const s = std.fmt.bufPrint(&tmp, "{d}", .{num.val}) catch "0";
                try _.writeStr(s);
            },
            .Float => |fv| {
                let tmp: [64]u8 = undefined;
                const s = std.fmt.bufPrint(&tmp, "{d}", .{fv}) catch "0.0";
                try _.writeStr(s);
            },
            .String => |s| try _.writeQuotedString(s),
            .Boolean => |b| try _.writeStr(if (b) "true" else "false"),
            .Null => try _.writeStr("null"),
            .Enum => |e| try _.writeStr(e),
            .List => |items| {
                try _.writeByte('[');
                for (i of 0..items.len) {
                    if (i > 0) try _.writeStr(", ");
                    try _.formatValue(items[i]);
                }
                try _.writeByte(']');
            },
            .Object => |fields| {
                try _.writeByte('{');
                for (i of 0..fields.len) {
                    if (i > 0) try _.writeStr(", ");
                    try _.writeStr(fields[i].name);
                    try _.writeStr(": ");
                    try _.formatValue(fields[i].value);
                }
                try _.writeByte('}');
            },
        }
    }

    /// Formats a list of arguments `(a: 1, b: 2)`.
    pub fn formatArguments(*_, args: []const Argument): (void)! {
        if (args.len == 0) return;
        try _.writeByte('(');
        for (i of 0..args.len) {
            if (i > 0) try _.writeStr(", ");
            try _.writeStr(args[i].name);
            try _.writeStr(": ");
            try _.formatValue(args[i].value);
        }
        try _.writeByte(')');
    }

    /// Formats a list of directives ` @dir1(a: 1) @dir2`.
    pub fn formatDirectives(*_, dirs: []const Directive): (void)! {
        for (d of dirs) {
            try _.writeStr(" @");
            try _.writeStr(d.name);
            try _.formatArguments(d.arguments);
        }
    }
}
