// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml_parser::debug`, `toml_edit::parser::debug`, & `toml::de::parser::debug` (token/event/CST/DOM tree printers & parse profiler).

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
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
    let out = OwnedBytes.init(allocator);
    errdefer out.deinit();

    let idx: usize = 0;
    while (true) {
        let tok_opt = lex.nextToken();
        if (tok := tok_opt) {
            out.appendFmt(
                "{d:4}: {s} [{d}..{d}] {s}\n",
                .{ idx, tok.kind.description(), tok.span.start, tok.span.end, tok.rawSlice(source) },
            ) catch return error.OutOfMemory;
            idx += 1;
        } else {
            break;
        }
    }
    return out.toOwnedSlice() catch return error.OutOfMemory;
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

    let out = OwnedBytes.init(allocator);
    errdefer out.deinit();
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
        try writeIndent(&out, depth);
        let slice_str: []const u8 = "";
        if (raw := source.getSpan(ev.span)) {
            slice_str = raw.asStr();
        }
        out.appendFmt(
            "{s} [{d}..{d}] `{s}`\n",
            .{ ev.kind.description(), ev.span.start, ev.span.end, slice_str },
        ) catch return error.OutOfMemory;

        if (ev.kind == .ArrayOpen or ev.kind == .InlineTableOpen
            or ev.kind == .StdTableOpen or ev.kind == .ArrayTableOpen) {
            depth += 1;
        }
        i += 1;
    }
    if (errors.errorCount() > 0) {
        out.appendFmt("--- {d} parse error(s) ---\n", .{errors.errorCount()}) catch return error.OutOfMemory;
        let ei: usize = 0;
        let errs = errors.items();
        while (ei < errs.len) {
            let rendered = try errs[ei].render(allocator, source);
            defer {
                unsafe {
                    allocator.free(rendered);
                }
            }
            out.appendSlice(rendered) catch return error.OutOfMemory;
            ei += 1;
        }
    }
    return out.toOwnedSlice() catch return error.OutOfMemory;
}

/// Pretty-prints a `DocumentMut` CST tree structure (including implicit/dotted flags and value types).
@cfg(FEATURE_TOML_DEBUG)
pub fn dumpDocumentTree(allocator: std.mem.Allocator, doc: *const DocumentMut): ![]u8 {
    let out = OwnedBytes.init(allocator);
    errdefer out.deinit();
    out.appendSlice("DocumentMut\n") catch return error.OutOfMemory;
    try dumpEditTable(allocator, &doc.root, 1, &out);
    return out.toOwnedSlice() catch return error.OutOfMemory;
}

fn dumpEditTable(
    allocator: std.mem.Allocator,
    tbl: *const EditTable,
    depth: usize,
    out: *OwnedBytes,
): !void {
    let i: usize = 0;
    while (i < tbl.entries.items.len) {
        let e = &tbl.entries.items[i];
        try writeIndent(out, depth);
        out.appendFmt("Key({s}) => ", .{e.key.key}) catch return error.OutOfMemory;
        try dumpEditItem(allocator, &e.item, depth, out);
        i += 1;
    }
}

fn dumpEditItem(
    allocator: std.mem.Allocator,
    item: *const EditItem,
    depth: usize,
    out: *OwnedBytes,
): !void {
    switch (item.kind) {
        .None => out.appendSlice("None\n") catch return error.OutOfMemory,
        .Value => try dumpEditValue(allocator, &item.value_val, depth, out),
        .Table => {
            out.appendFmt(
                "Table(implicit={}, dotted={}, len={d})\n",
                .{ item.table_val.implicit, item.table_val.dotted, item.table_val.len() },
            ) catch return error.OutOfMemory;
            try dumpEditTable(allocator, &item.table_val, depth + 1, out);
        },
        .ArrayOfTables => {
            out.appendFmt(
                "ArrayOfTables(len={d})\n",
                .{item.aot_val.len()},
            ) catch return error.OutOfMemory;
            let k: usize = 0;
            while (k < item.aot_val.values.items.len) {
                try writeIndent(out, depth + 1);
                out.appendFmt("[{d}] Table\n", .{k}) catch return error.OutOfMemory;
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
    out: *OwnedBytes,
): !void {
    switch (val.kind) {
        .String => {
            out.appendFmt("String(\"{s}\")\n", .{val.str_val.value}) catch return error.OutOfMemory;
        },
        .Integer => {
            out.appendFmt("Integer({d})\n", .{val.int_val.value}) catch return error.OutOfMemory;
        },
        .Float => {
            out.appendFmt("Float({d})\n", .{val.float_val.value}) catch return error.OutOfMemory;
        },
        .Boolean => {
            out.appendFmt("Boolean({})\n", .{val.bool_val.value}) catch return error.OutOfMemory;
        },
        .Datetime => {
            let dt = try val.datetime_val.value.toTomlString(allocator);
            defer {
                unsafe {
                    allocator.free(dt);
                }
            }
            out.appendFmt("Datetime({s})\n", .{dt}) catch return error.OutOfMemory;
        },
        .Array => {
            out.appendFmt("Array(len={d})\n", .{val.array_val.len()}) catch return error.OutOfMemory;
            let i: usize = 0;
            while (i < val.array_val.values.items.len) {
                try writeIndent(out, depth + 1);
                try dumpEditValue(allocator, &val.array_val.values.items[i], depth + 1, out);
                i += 1;
            }
        },
        .InlineTable => {
            out.appendFmt("InlineTable(len={d})\n", .{val.inline_table_val.len()}) catch return error.OutOfMemory;
            let i: usize = 0;
            while (i < val.inline_table_val.entries.items.len) {
                let e = &val.inline_table_val.entries.items[i];
                try writeIndent(out, depth + 1);
                out.appendFmt("{s} = ", .{e.key.key}) catch return error.OutOfMemory;
                try dumpEditValue(allocator, &e.value, depth + 1, out);
                i += 1;
            }
        },
    }
}

/// Pretty-prints a span-preserving `DeTable` IR tree (`toml::de::parser::debug`).
@cfg(FEATURE_TOML_DEBUG)
pub fn dumpDeTableTree(allocator: std.mem.Allocator, tbl: *const DeTable): ![]u8 {
    let out = OwnedBytes.init(allocator);
    errdefer out.deinit();
    out.appendSlice("DeTable\n") catch return error.OutOfMemory;
    try dumpDeTableRec(tbl, 1, &out);
    return out.toOwnedSlice() catch return error.OutOfMemory;
}

fn dumpDeTableRec(
    tbl: *const DeTable,
    depth: usize,
    out: *OwnedBytes,
): !void {
    let i: usize = 0;
    while (i < tbl.entries.items.len) {
        let e = &tbl.entries.items[i];
        try writeIndent(out, depth);
        out.appendFmt(
            "{s} [{d}..{d}] => ",
            .{ e.key, e.key_span.start, e.key_span.end },
        ) catch return error.OutOfMemory;
        try dumpDeValueRec(&e.value, depth, out);
        i += 1;
    }
}

fn dumpDeValueRec(
    val: *const DeValue,
    depth: usize,
    out: *OwnedBytes,
): !void {
    out.appendFmt(
        "{s} [{d}..{d}]\n",
        .{ val.typeName(), val.span.start, val.span.end },
    ) catch return error.OutOfMemory;
    if (val.kind == .Table) {
        try dumpDeTableRec(&val.table_val, depth + 1, out);
    } else if (val.kind == .Array) {
        let i: usize = 0;
        while (i < val.array_val.items.len) {
            try writeIndent(out, depth + 1);
            try dumpDeValueRec(&val.array_val.items[i], depth + 1, out);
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
    let tokens = ManagedVec<Token>.init(allocator);
    defer tokens.deinit();
    let lex = Lexer.new(source);
    while (tok := lex.nextToken()) {
        tokens.push(tok) catch return error.OutOfMemory;
    }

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

fn writeIndent(out: *OwnedBytes, depth: usize): !void {
    let i: usize = 0;
    while (i < depth) {
        out.appendSlice("  ") catch return error.OutOfMemory;
        i += 1;
    }
}
