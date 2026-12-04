// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml_parser::debug`, `toml_edit::parser::debug`, & `toml::de::parser::debug` (token/event/CST/DOM tree printers & parse profiler).

const std = @import("std");
import { Source } from "./source.cp";
import { VecErrorSink } from "./error.cp";
import { Token, TokenKind, Lexer } from "./lexer.cp";
import { TomlEvent, EventKind, VecEventReceiver, Parser } from "./parser.cp";
import { EditValue, EditArray, EditInlineTable } from "./edit_value.cp";
import { EditItem, EditTable, EditArrayOfTables } from "./edit_table.cp";
import { DocumentMut } from "./edit_document.cp";
import { TomlValue, TomlTable } from "./map.cp";
import { DeValue, DeTable } from "./de_value.cp";

/// Compile-time feature gate for TOML parser/CST/DOM debug printers and metrics.
const FEATURE_TOML_DEBUG: bool = true;

/// Formats every lexed `Token` in `input` as a readable diagnostic trace (`toml_parser::debug`).
@cfg(FEATURE_TOML_DEBUG)
pub fn dumpTokens(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let source = Source.new(input);
    let lex = Lexer.new(source);
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);

    let idx: usize = 0;
    while (true) {
        let tok_opt = lex.nextToken();
        if (tok := tok_opt) {
            let line = try std.fmt.allocPrint(
                allocator,
                "{d:4}: {s} [{d}..{d}] {s}\n",
                .{ idx, tok.kind.description(), tok.span.start, tok.span.end, tok.rawSlice(source) },
            );
            defer allocator.free(line);
            try out.appendSlice(allocator, line);
            idx += 1;
        } else {
            break;
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Formats the full `toml_parser` event stream for `input` with indentation for nested containers.
@cfg(FEATURE_TOML_DEBUG)
pub fn dumpEvents(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let source = Source.new(input);
    let events = VecEventReceiver.init(allocator);
    defer events.deinit();
    let errors = VecErrorSink.init(allocator);
    defer errors.deinit();

    try Parser.parseDocument(allocator, source, &events, &errors);

    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);
    let depth: usize = 0;
    let evs = events.items();
    let i: usize = 0;
    while (i < evs.len) {
        let ev = evs[i];
        if (ev.kind == .ArrayClose or ev.kind == .InlineTableClose
            or ev.kind == .StdTableClose or ev.kind == .ArrayTableClose) {
            if (depth > 0) {
                depth -= 1;
            }
        }
        try writeIndent(allocator, &out, depth);
        let slice_str: []const u8 = "";
        if (raw := source.getSpan(ev.span)) {
            slice_str = raw.asStr();
        }
        let line = try std.fmt.allocPrint(
            allocator,
            "{s} [{d}..{d}] `{s}`\n",
            .{ ev.kind.description(), ev.span.start, ev.span.end, slice_str },
        );
        defer allocator.free(line);
        try out.appendSlice(allocator, line);

        if (ev.kind == .ArrayOpen or ev.kind == .InlineTableOpen
            or ev.kind == .StdTableOpen or ev.kind == .ArrayTableOpen) {
            depth += 1;
        }
        i += 1;
    }
    if (errors.errorCount() > 0) {
        let hdr = try std.fmt.allocPrint(allocator, "--- {d} parse error(s) ---\n", .{errors.errorCount()});
        defer allocator.free(hdr);
        try out.appendSlice(allocator, hdr);
        let ei: usize = 0;
        let errs = errors.items();
        while (ei < errs.len) {
            try errs[ei].writeRendered(allocator, source, &out);
            ei += 1;
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Pretty-prints a `DocumentMut` CST tree structure (including implicit/dotted flags and value types).
@cfg(FEATURE_TOML_DEBUG)
pub fn dumpDocumentTree(allocator: std.mem.Allocator, doc: *const DocumentMut): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "DocumentMut\n");
    try dumpEditTable(allocator, &doc.root, 1, &out);
    return try out.toOwnedSlice(allocator);
}

fn dumpEditTable(
    allocator: std.mem.Allocator,
    tbl: *const EditTable,
    depth: usize,
    out: *std.ArrayListUnmanaged(u8),
): !void {
    let i: usize = 0;
    while (i < tbl.entries.items.len) {
        let e = &tbl.entries.items[i];
        try writeIndent(allocator, out, depth);
        let hdr = try std.fmt.allocPrint(allocator, "Key({s}) => ", .{e.key.key});
        defer allocator.free(hdr);
        try out.appendSlice(allocator, hdr);
        try dumpEditItem(allocator, &e.item, depth, out);
        i += 1;
    }
}

fn dumpEditItem(
    allocator: std.mem.Allocator,
    item: *const EditItem,
    depth: usize,
    out: *std.ArrayListUnmanaged(u8),
): !void {
    switch (item.kind) {
        .None => try out.appendSlice(allocator, "None\n"),
        .Value => try dumpEditValue(allocator, &item.value_val, depth, out),
        .Table => {
            let line = try std.fmt.allocPrint(
                allocator,
                "Table(implicit={}, dotted={}, len={d})\n",
                .{ item.table_val.implicit, item.table_val.dotted, item.table_val.len() },
            );
            defer allocator.free(line);
            try out.appendSlice(allocator, line);
            try dumpEditTable(allocator, &item.table_val, depth + 1, out);
        },
        .ArrayOfTables => {
            let line = try std.fmt.allocPrint(
                allocator,
                "ArrayOfTables(len={d})\n",
                .{item.aot_val.len()},
            );
            defer allocator.free(line);
            try out.appendSlice(allocator, line);
            let k: usize = 0;
            while (k < item.aot_val.values.items.len) {
                try writeIndent(allocator, out, depth + 1);
                let el_hdr = try std.fmt.allocPrint(allocator, "[{d}] Table\n", .{k});
                defer allocator.free(el_hdr);
                try out.appendSlice(allocator, el_hdr);
                try dumpEditTable(allocator, &item.aot_val.values.items[k], depth + 2, out);
                k += 1;
            }
        },
    }
}

fn dumpEditValue(
    allocator: std.mem.Allocator,
    val: *const EditValue,
    depth: usize,
    out: *std.ArrayListUnmanaged(u8),
): !void {
    switch (val.kind) {
        .String => {
            let s = try std.fmt.allocPrint(allocator, "String(\"{s}\")\n", .{val.str_val.value});
            defer allocator.free(s);
            try out.appendSlice(allocator, s);
        },
        .Integer => {
            let s = try std.fmt.allocPrint(allocator, "Integer({d})\n", .{val.int_val.value});
            defer allocator.free(s);
            try out.appendSlice(allocator, s);
        },
        .Float => {
            let s = try std.fmt.allocPrint(allocator, "Float({d})\n", .{val.float_val.value});
            defer allocator.free(s);
            try out.appendSlice(allocator, s);
        },
        .Boolean => {
            let s = try std.fmt.allocPrint(allocator, "Boolean({})\n", .{val.bool_val.value});
            defer allocator.free(s);
            try out.appendSlice(allocator, s);
        },
        .Datetime => {
            let dt = try val.datetime_val.value.toTomlString(allocator);
            defer allocator.free(dt);
            let s = try std.fmt.allocPrint(allocator, "Datetime({s})\n", .{dt});
            defer allocator.free(s);
            try out.appendSlice(allocator, s);
        },
        .Array => {
            let hdr = try std.fmt.allocPrint(allocator, "Array(len={d})\n", .{val.array_val.len()});
            defer allocator.free(hdr);
            try out.appendSlice(allocator, hdr);
            let i: usize = 0;
            while (i < val.array_val.values.items.len) {
                try writeIndent(allocator, out, depth + 1);
                try dumpEditValue(allocator, &val.array_val.values.items[i], depth + 1, out);
                i += 1;
            }
        },
        .InlineTable => {
            let hdr = try std.fmt.allocPrint(allocator, "InlineTable(len={d})\n", .{val.inline_table_val.len()});
            defer allocator.free(hdr);
            try out.appendSlice(allocator, hdr);
            let i: usize = 0;
            while (i < val.inline_table_val.entries.items.len) {
                let e = &val.inline_table_val.entries.items[i];
                try writeIndent(allocator, out, depth + 1);
                let kh = try std.fmt.allocPrint(allocator, "{s} = ", .{e.key.key});
                defer allocator.free(kh);
                try out.appendSlice(allocator, kh);
                try dumpEditValue(allocator, &e.value, depth + 1, out);
                i += 1;
            }
        },
    }
}

/// Pretty-prints a span-preserving `DeTable` IR tree (`toml::de::parser::debug`).
@cfg(FEATURE_TOML_DEBUG)
pub fn dumpDeTableTree(allocator: std.mem.Allocator, tbl: *const DeTable): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "DeTable\n");
    try dumpDeTableRec(allocator, tbl, 1, &out);
    return try out.toOwnedSlice(allocator);
}

fn dumpDeTableRec(
    allocator: std.mem.Allocator,
    tbl: *const DeTable,
    depth: usize,
    out: *std.ArrayListUnmanaged(u8),
): !void {
    let i: usize = 0;
    while (i < tbl.entries.items.len) {
        let e = &tbl.entries.items[i];
        try writeIndent(allocator, out, depth);
        let kh = try std.fmt.allocPrint(
            allocator,
            "{s} [{d}..{d}] => ",
            .{ e.key, e.key_span.start, e.key_span.end },
        );
        defer allocator.free(kh);
        try out.appendSlice(allocator, kh);
        try dumpDeValueRec(allocator, &e.value, depth, out);
        i += 1;
    }
}

fn dumpDeValueRec(
    allocator: std.mem.Allocator,
    val: *const DeValue,
    depth: usize,
    out: *std.ArrayListUnmanaged(u8),
): !void {
    let line = try std.fmt.allocPrint(
        allocator,
        "{s} [{d}..{d}]\n",
        .{ val.typeName(), val.span.start, val.span.end },
    );
    defer allocator.free(line);
    try out.appendSlice(allocator, line);
    if (val.kind == .Table) {
        try dumpDeTableRec(allocator, &val.table_val, depth + 1, out);
    } else if (val.kind == .Array) {
        let i: usize = 0;
        while (i < val.array_val.items.len) {
            try writeIndent(allocator, out, depth + 1);
            try dumpDeValueRec(allocator, &val.array_val.items[i], depth + 1, out);
            i += 1;
        }
    }
}

/// Summary metrics collected by `profileDocumentParse`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TomlParseProfile {
    /// Total input bytes.
    pub input_bytes: usize = 0,
    /// Total lexed tokens.
    pub token_count: usize = 0,
    /// Total emitted parser events.
    pub event_count: usize = 0,
    /// Total recovered parse errors.
    pub error_count: usize = 0,
    /// Total `[table]` and `[[aot]]` headers.
    pub header_count: usize = 0,
    /// Total `key = value` assignments.
    pub keyval_count: usize = 0,
    /// Total scalar tokens.
    pub scalar_count: usize = 0,
}

/// Profiles lexing and event-stream parsing of `input` without allocating a full DOM.
@cfg(FEATURE_TOML_DEBUG)
pub fn profileDocumentParse(allocator: std.mem.Allocator, input: []const u8): !TomlParseProfile {
    let source = Source.new(input);
    let tokens: std.ArrayListUnmanaged(Token) = .{};
    defer tokens.deinit(allocator);
    let lex = Lexer.new(source);
    try lex.collectAll(allocator, &tokens);

    let events = VecEventReceiver.init(allocator);
    defer events.deinit();
    let errors = VecErrorSink.init(allocator);
    defer errors.deinit();

    let p = Parser.new(tokens.items, &events, &errors);
    p.parseDocumentStream();

    let prof = TomlParseProfile{
        input_bytes: input.len,
        token_count: tokens.items.len,
        event_count: events.eventCount(),
        error_count: errors.errorCount(),
    };

    let evs = events.items();
    let i: usize = 0;
    while (i < evs.len) {
        let k = evs[i].kind;
        if (k == .StdTableOpen or k == .ArrayTableOpen) {
            prof.header_count += 1;
        } else if (k == .KeyValSep) {
            prof.keyval_count += 1;
        } else if (k == .Scalar) {
            prof.scalar_count += 1;
        }
        i += 1;
    }
    return prof;
}

fn writeIndent(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), depth: usize): !void {
    let i: usize = 0;
    while (i < depth) {
        try out.appendSlice(allocator, "  ");
        i += 1;
    }
}
