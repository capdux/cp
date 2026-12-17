// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml_edit::parser` (`EditDocumentBuilder`, `parseDocument`, `parseDocumentMut`, `parseEditValue`, `parseEditKey`).

const std = @import("std");
import { TomlSpan } from "./spanned.cp";
import { Source, SourceSpan } from "./source.cp";
import { ParseError, VecErrorSink, TomlError } from "./error.cp";
import { TomlEvent, EventKind, VecEventReceiver, Parser } from "./parser.cp";
import { BufferStringBuilder, decodeKey } from "./decoder_string.cp";
import { decodeScalar } from "./decoder_scalar.cp";
import {
    RawString,
    Decor,
    FormattedInt,
    FormattedFloat,
    FormattedBool,
    FormattedString,
    FormattedDatetime,
} from "./edit_repr.cp";
import { Key } from "./edit_key.cp";
import { EditValue, EditArray, EditInlineTable } from "./edit_value.cp";
import { EditItem, EditTable, EditArrayOfTables } from "./edit_table.cp";
import { ImDocument, DocumentMut } from "./edit_document.cp";

/// Compile-time feature gate for `toml_edit` CST parser.
const FEATURE_TOML_EDIT_PARSER: bool = true;

/// Result wrapper for `parseImDocument`.
pub struct ImDocumentParseResult {
    pub is_ok: bool = false,
    pub doc: ImDocument = ImDocument{},
    pub err: TomlError = TomlError{},

    pub static fn ok(doc: ImDocument): ImDocumentParseResult {
        return ImDocumentParseResult{ is_ok: true, doc: doc };
    }

    pub static fn failure(err: TomlError): ImDocumentParseResult {
        return ImDocumentParseResult{ is_ok: false, err: err };
    }
}

/// Result wrapper for `parseDocumentMut`.
pub struct DocumentMutParseResult {
    pub is_ok: bool = false,
    pub doc: DocumentMut = DocumentMut{},
    pub err: TomlError = TomlError{},

    pub static fn ok(doc: DocumentMut): DocumentMutParseResult {
        return DocumentMutParseResult{ is_ok: true, doc: doc };
    }

    pub static fn failure(err: TomlError): DocumentMutParseResult {
        return DocumentMutParseResult{ is_ok: false, err: err };
    }
}

/// Result wrapper for standalone `parseEditValue`.
pub struct EditValueParseResult {
    pub is_ok: bool = false,
    pub value: EditValue = EditValue{},
    pub err: TomlError = TomlError{},

    pub static fn ok(value: EditValue): EditValueParseResult {
        return EditValueParseResult{ is_ok: true, value: value };
    }

    pub static fn failure(err: TomlError): EditValueParseResult {
        return EditValueParseResult{ is_ok: false, err: err };
    }
}

/// Parses a complete TOML source string into an immutable lossless `ImDocument`.
pub fn parseImDocument(allocator: std.mem.Allocator, input: []const u8): !ImDocumentParseResult {
    let source = Source.new(input);
    let events = VecEventReceiver.init(allocator);
    defer events.deinit();
    let errors = VecErrorSink.init(allocator);
    defer errors.deinit();

    try Parser.parseDocument(allocator, source, &events, &errors);
    if (first := errors.first()) {
        return ImDocumentParseResult.failure(TomlError.fromParseError(first, source));
    }

    let builder = EditDocumentBuilder.init(allocator, source, events.items());
    defer builder.deinit();

    let build_err = try builder.build();
    if (e := build_err) {
        return ImDocumentParseResult.failure(e);
    }

    let doc = ImDocument{
        root: builder.root,
        trailing: builder.trailing,
        raw: input,
        span: TomlSpan.new(0, input.len),
    };
    builder.root = EditTable.new();
    return ImDocumentParseResult.ok(doc);
}

/// Parses a complete TOML source string into a mutable lossless `DocumentMut`.
pub fn parseDocumentMut(allocator: std.mem.Allocator, input: []const u8): !DocumentMutParseResult {
    let res = try parseImDocument(allocator, input);
    if (!res.is_ok) {
        return DocumentMutParseResult.failure(res.err);
    }
    let im = res.doc;
    return DocumentMutParseResult.ok(im.intoMut());
}

/// Alias matching `toml_edit::Document::parse`.
pub fn parseDocument(allocator: std.mem.Allocator, input: []const u8): !DocumentMutParseResult {
    return try parseDocumentMut(allocator, input);
}

/// Parses a standalone TOML value (scalar, array, or inline table) into an `EditValue`.
pub fn parseEditValue(allocator: std.mem.Allocator, input: []const u8): !EditValueParseResult {
    let source = Source.new(input);
    let events = VecEventReceiver.init(allocator);
    defer events.deinit();
    let errors = VecErrorSink.init(allocator);
    defer errors.deinit();

    try Parser.parseValueOnly(allocator, source, &events, &errors);
    if (first := errors.first()) {
        return EditValueParseResult.failure(TomlError.fromParseError(first, source));
    }

    let builder = EditDocumentBuilder.init(allocator, source, events.items());
    defer builder.deinit();

    let val_opt = try builder.parseValueAtCursor();
    if (e := builder.fatal_err) {
        return EditValueParseResult.failure(e);
    }
    if (v := val_opt) {
        return EditValueParseResult.ok(v);
    }
    return EditValueParseResult.failure(TomlError.custom("expected TOML value"));
}

/// Event-stream-to-CST builder mirroring `toml_edit::parser::document::parse_document`.
pub struct EditDocumentBuilder {
    /// Allocator for owned keys and CST containers.
    pub allocator: std.mem.Allocator,
    /// Original TOML `Source`.
    pub source: Source,
    /// Parser event stream.
    pub events: []const TomlEvent,
    /// Current cursor into `events`.
    pub cursor: usize = 0,
    /// Last processed event (for diagnostics/recovery).
    pub last_event: TomlEvent = TomlEvent{},
    /// Root table being constructed.
    pub root: EditTable = EditTable{},
    /// Trailing document whitespace/comments.
    pub trailing: RawString = RawString{},
    /// Current active table header path (`[a.b]` or `[[a.b]]`).
    pub current_table_path: std.ArrayListUnmanaged(Key) = .{},
    /// Whether the current active table is an array-of-tables element.
    pub current_is_aot: bool = false,
    /// Reusable string decode buffer.
    pub scratch: BufferStringBuilder,
    /// Error sink for scalar/key decoding.
    pub decode_errors: VecErrorSink,
    /// First fatal semantic error (e.g., duplicate key, redefining table).
    pub fatal_err: TomlError? = null,
    /// Monotonic table declaration counter for `doc_position`.
    pub table_order_counter: isize = 0,

    /// Initializes a new `EditDocumentBuilder`.
    pub static fn init(allocator: std.mem.Allocator, source: Source, events: []const TomlEvent): EditDocumentBuilder {
        return EditDocumentBuilder{
            allocator: allocator,
            source: source,
            events: events,
            cursor: 0,
            root: EditTable.new(),
            trailing: RawString.empty(),
            current_table_path: .{},
            current_is_aot: false,
            scratch: BufferStringBuilder.init(allocator),
            decode_errors: VecErrorSink.init(allocator),
            fatal_err: null,
            table_order_counter: 0,
        };
    }

    /// Releases builder scratch state (does not free `root` if moved out).
    pub fn deinit(*_) {
        _.current_table_path.deinit(_.allocator);
        _.scratch.deinit();
        _.decode_errors.deinit();
        _.root.deinit(_.allocator);
    }

    /// Consumes the event stream and constructs `_.root`. Returns a `TomlError` if semantic validation fails.
    pub fn build(*_): !TomlError? {
        let pending_trivia_start: usize? = null;
        let pending_trivia_end: usize = 0;

        while (_.cursor < _.events.len) {
            if (_.fatal_err != null) {
                return _.fatal_err;
            }
            let ev = _.events[_.cursor];

            if (ev.kind.isTrivia()) {
                if (pending_trivia_start == null) {
                    pending_trivia_start = ev.span.start;
                }
                pending_trivia_end = ev.span.end;
                _.cursor += 1;
                continue;
            }

            let prefix_raw: RawString? = null;
            if (ts := pending_trivia_start) {
                prefix_raw = RawString.spanned(TomlSpan.new(ts, pending_trivia_end));
                pending_trivia_start = null;
            }

            if (ev.kind == .StdTableOpen) {
                try _.handleTableHeader(false, prefix_raw);
                continue;
            }
            if (ev.kind == .ArrayTableOpen) {
                try _.handleTableHeader(true, prefix_raw);
                continue;
            }
            if (ev.kind == .SimpleKey) {
                try _.handleKeyVal(prefix_raw);
                continue;
            }

            _.cursor += 1;
        }

        if (ts := pending_trivia_start) {
            _.trailing = RawString.spanned(TomlSpan.new(ts, pending_trivia_end));
        }
        return _.fatal_err;
    }

    /// Processes a `[table]` or `[[array.of.tables]]` header event sequence.
    fn handleTableHeader(*_, is_aot: bool, prefix_raw: RawString?): !void {
        let open_span = _.events[_.cursor].span;
        _.cursor += 1; // consume StdTableOpen / ArrayTableOpen

        let path: std.ArrayListUnmanaged(Key) = .{};
        defer path.deinit(_.allocator);
        try _.collectKeyPath(&path);

        let close_span = open_span;
        if (_.cursor < _.events.len) {
            let ev = _.events[_.cursor];
            if (ev.kind == .StdTableClose or ev.kind == .ArrayTableClose) {
                close_span = ev.span;
                _.cursor += 1;
            }
        }

        let suffix_raw = _.consumeInlineTrailingTrivia();
        if (path.items.len == 0) {
            _.fatal_err = TomlError.new("empty table header", open_span.toTomlSpan());
            return;
        }

        _.current_table_path.clearRetainingCapacity();
        try _.current_table_path.appendSlice(_.allocator, path.items);
        _.current_is_aot = is_aot;

        let header_decor = Decor.fromRaw(prefix_raw, suffix_raw);
        let full_span = open_span.append(close_span).toTomlSpan();
        _.table_order_counter += 1;

        if (is_aot) {
            try _.ensureArrayOfTablesPath(path.items, header_decor, full_span);
        } else {
            try _.ensureStdTablePath(path.items, header_decor, full_span);
        }
    }

    /// Processes a `k1.k2 = value` key-value entry in the currently active table.
    fn handleKeyVal(*_, prefix_raw: RawString?): !void {
        let path: std.ArrayListUnmanaged(Key) = .{};
        defer path.deinit(_.allocator);
        try _.collectKeyPath(&path);

        if (path.items.len > 0 and prefix_raw != null) {
            path.items[0].leaf_decor.prefix = prefix_raw;
        }

        // Skip whitespace before `=`
        if (_.cursor < _.events.len and _.events[_.cursor].kind == .Whitespace) {
            if (path.items.len > 0) {
                let last = path.items.len - 1;
                path.items[last].leaf_decor.suffix = RawString.spanned(_.events[_.cursor].span.toTomlSpan());
            }
            _.cursor += 1;
        }
        if (_.cursor < _.events.len and _.events[_.cursor].kind == .KeyValSep) {
            _.cursor += 1;
        }

        let val_prefix = _.consumeHorizontalWs();
        let val_opt = try _.parseValueAtCursor();
        let val_suffix = _.consumeInlineTrailingTrivia();

        if (_.fatal_err != null) {
            return;
        }
        if (val := val_opt) {
            let mut_val = val;
            let d = mut_val.decorMut();
            if (vp := val_prefix) {
                d.prefix = vp;
            }
            if (vs := val_suffix) {
                d.suffix = vs;
            }
            let target_tbl = _.resolveCurrentTableMut();
            if (tbl := target_tbl) {
                try _.insertDottedValue(tbl, path.items, mut_val);
            }
        }
    }

    /// Collects a sequence of `SimpleKey` / `KeySep` events into `path`.
    fn collectKeyPath(*_, path: *std.ArrayListUnmanaged(Key)): !void {
        let pending_ws: RawString? = null;
        while (_.cursor < _.events.len) {
            let ev = _.events[_.cursor];
            if (ev.kind == .Whitespace) {
                pending_ws = RawString.spanned(ev.span.toTomlSpan());
                _.cursor += 1;
                continue;
            }
            if (ev.kind == .SimpleKey) {
                let k = try _.decodeKeyEvent(ev, pending_ws);
                pending_ws = null;
                try path.append(_.allocator, k);
                _.cursor += 1;
                continue;
            }
            if (ev.kind == .KeySep) {
                if (path.items.len > 0 and pending_ws != null) {
                    path.items[path.items.len - 1].dotted_decor.suffix = pending_ws;
                }
                pending_ws = null;
                _.cursor += 1;
                continue;
            }
            break;
        }
    }

    /// Decodes a single `SimpleKey` event into an owned `Key`.
    fn decodeKeyEvent(*_, ev: TomlEvent, prefix_ws: RawString?): !Key {
        _.decode_errors.clear();
        let owned: []const u8 = "";
        if (raw := _.source.getEncoded(ev.span, ev.encoding)) {
            decodeKey(raw, ev.span.start, &_.scratch, &_.decode_errors);
            if (first := _.decode_errors.first()) {
                _.fatal_err = TomlError.fromParseError(first, _.source);
            }
            owned = try _.allocator.dupe(u8, _.scratch.asStr());
        }
        return Key{
            key: owned,
            repr: RawString.spanned(ev.span.toTomlSpan()),
            leaf_decor: Decor.fromRaw(prefix_ws, null),
            dotted_decor: Decor.fromRaw(prefix_ws, null),
        };
    }

    /// Parses an `EditValue` (scalar, array, or inline table) starting at `_.cursor`.
    pub fn parseValueAtCursor(*_): !EditValue? {
        while (_.cursor < _.events.len and _.events[_.cursor].kind == .Whitespace) {
            _.cursor += 1;
        }
        if (_.cursor >= _.events.len) {
            return null;
        }
        let ev = _.events[_.cursor];
        if (ev.kind == .Scalar) {
            _.cursor += 1;
            return try _.decodeScalarEvent(ev);
        }
        if (ev.kind == .ArrayOpen) {
            return try _.parseArrayValue();
        }
        if (ev.kind == .InlineTableOpen) {
            return try _.parseInlineTableValue();
        }
        return null;
    }

    /// Decodes a `Scalar` event into a formatted `EditValue`.
    fn decodeScalarEvent(*_, ev: TomlEvent): !EditValue {
        _.decode_errors.clear();
        let raw_opt = _.source.getEncoded(ev.span, ev.encoding);
        if (raw := raw_opt) {
            let decoded = decodeScalar(raw, ev.span.start, &_.scratch, &_.decode_errors);
            if (first := _.decode_errors.first()) {
                _.fatal_err = TomlError.fromParseError(first, _.source);
            }
            let repr = RawString.spanned(ev.span.toTomlSpan());
            if (decoded.kind == .String) {
                let owned = try _.allocator.dupe(u8, decoded.str_val);
                return EditValue.fromFormattedString(FormattedString.withRepr(owned, repr, Decor.empty()));
            }
            if (decoded.kind == .Boolean) {
                return EditValue.fromFormattedBool(FormattedBool.withRepr(decoded.bool_val, repr, Decor.empty()));
            }
            if (decoded.kind == .Float) {
                return EditValue.fromFormattedFloat(FormattedFloat.withRepr(decoded.float_val, repr, Decor.empty()));
            }
            if (decoded.kind == .Datetime) {
                return EditValue.fromFormattedDatetime(FormattedDatetime.withRepr(decoded.datetime_val, repr, Decor.empty()));
            }
            return EditValue.fromFormattedInt(FormattedInt.withRepr(decoded.int_val, repr, Decor.empty()));
        }
        return EditValue.fromBool(false);
    }

    /// Parses an `[ ... ]` array event sequence into `EditValue.Array`.
    fn parseArrayValue(*_): !EditValue {
        let open_span = _.events[_.cursor].span;
        _.cursor += 1;
        let arr = EditArray.new();
        errdefer arr.deinit(_.allocator);

        let pending_start: usize? = null;
        let pending_end: usize = 0;
        let saw_comma_after_last = false;
        let close_span = open_span;

        while (_.cursor < _.events.len) {
            let ev = _.events[_.cursor];
            if (ev.kind.isTrivia()) {
                if (pending_start == null) {
                    pending_start = ev.span.start;
                }
                pending_end = ev.span.end;
                _.cursor += 1;
                continue;
            }
            if (ev.kind == .ArrayClose) {
                close_span = ev.span;
                if (ps := pending_start) {
                    arr.trailing = RawString.spanned(TomlSpan.new(ps, pending_end));
                }
                arr.trailing_comma = saw_comma_after_last;
                _.cursor += 1;
                break;
            }
            if (ev.kind == .ValueSep) {
                if (arr.values.items.len > 0 and pending_start != null) {
                    if (ps := pending_start) {
                        let last_val = &arr.values.items[arr.values.items.len - 1];
                        last_val.decorMut().suffix = RawString.spanned(TomlSpan.new(ps, pending_end));
                    }
                    pending_start = null;
                }
                saw_comma_after_last = true;
                _.cursor += 1;
                continue;
            }

            let elem_opt = try _.parseValueAtCursor();
            if (elem := elem_opt) {
                let mut_elem = elem;
                if (ps := pending_start) {
                    mut_elem.decorMut().prefix = RawString.spanned(TomlSpan.new(ps, pending_end));
                    pending_start = null;
                }
                try arr.push(_.allocator, mut_elem);
                saw_comma_after_last = false;
            } else {
                _.cursor += 1;
            }
        }
        arr.span = open_span.append(close_span).toTomlSpan();
        return EditValue.fromArray(arr);
    }

    /// Parses an `{ ... }` inline table event sequence into `EditValue.InlineTable`.
    fn parseInlineTableValue(*_): !EditValue {
        let open_span = _.events[_.cursor].span;
        _.cursor += 1;
        let tbl = EditInlineTable.new();
        errdefer tbl.deinit(_.allocator);

        let pending_start: usize? = null;
        let pending_end: usize = 0;
        let saw_comma = false;
        let close_span = open_span;

        while (_.cursor < _.events.len) {
            let ev = _.events[_.cursor];
            if (ev.kind.isTrivia()) {
                if (pending_start == null) {
                    pending_start = ev.span.start;
                }
                pending_end = ev.span.end;
                _.cursor += 1;
                continue;
            }
            if (ev.kind == .InlineTableClose) {
                close_span = ev.span;
                if (ps := pending_start) {
                    tbl.preamble = RawString.spanned(TomlSpan.new(ps, pending_end));
                }
                tbl.trailing_comma = saw_comma;
                _.cursor += 1;
                break;
            }
            if (ev.kind == .ValueSep) {
                saw_comma = true;
                pending_start = null;
                _.cursor += 1;
                continue;
            }
            if (ev.kind == .SimpleKey) {
                let key_path: std.ArrayListUnmanaged(Key) = .{};
                defer key_path.deinit(_.allocator);
                try _.collectKeyPath(&key_path);
                if (key_path.items.len > 0) {
                    if (ps := pending_start) {
                        key_path.items[0].leaf_decor.prefix = RawString.spanned(TomlSpan.new(ps, pending_end));
                        pending_start = null;
                    }
                }
                if (_.cursor < _.events.len and _.events[_.cursor].kind == .Whitespace) {
                    _.cursor += 1;
                }
                if (_.cursor < _.events.len and _.events[_.cursor].kind == .KeyValSep) {
                    _.cursor += 1;
                }
                let val_opt = try _.parseValueAtCursor();
                if (v := val_opt) {
                    try _.insertInlineDottedValue(&tbl, key_path.items, v);
                    saw_comma = false;
                }
                continue;
            }
            _.cursor += 1;
        }
        tbl.span = open_span.append(close_span).toTomlSpan();
        return EditValue.fromInlineTable(tbl);
    }

    /// Inserts a dotted key-value into an `EditInlineTable`.
    fn insertInlineDottedValue(*_, tbl: *EditInlineTable, path: []const Key, value: EditValue): !void {
        if (path.len == 0) {
            return;
        }
        let cur: *EditInlineTable = tbl;
        let i: usize = 0;
        while (i + 1 < path.len) {
            let seg = path[i];
            if (existing := cur.getMut(seg.key)) {
                if (existing.kind != .InlineTable) {
                    _.fatal_err = TomlError.new("duplicate key or type conflict in inline table", seg.span());
                    return;
                }
                cur = &existing.inline_table_val;
            } else {
                let nested = EditInlineTable.new();
                nested.dotted = true;
                nested.implicit = true;
                * = try cur.insertFormatted(_.allocator, seg, EditValue.fromInlineTable(nested));
                if (inserted := cur.getMut(seg.key)) {
                    cur = &inserted.inline_table_val;
                } else {
                    return;
                }
            }
            i += 1;
        }
        let leaf = path[path.len - 1];
        if (cur.containsKey(leaf.key)) {
            _.fatal_err = TomlError.new("duplicate key in inline table", leaf.span());
            return;
        }
        * = try cur.insertFormatted(_.allocator, leaf, value);
    }

    /// Inserts a dotted key-value into an `EditTable`.
    fn insertDottedValue(*_, tbl: *EditTable, path: []const Key, value: EditValue): !void {
        if (path.len == 0) {
            return;
        }
        let cur: *EditTable = tbl;
        let i: usize = 0;
        while (i + 1 < path.len) {
            let seg = path[i];
            if (existing := cur.getMut(seg.key)) {
                if (existing.kind == .Table) {
                    cur = &existing.table_val;
                } else {
                    _.fatal_err = TomlError.new("cannot extend non-table key via dotted key", seg.span());
                    return;
                }
            } else {
                let sub = EditTable.newDotted();
                * = try cur.insertFormatted(_.allocator, seg, EditItem.fromTable(sub));
                if (inserted := cur.getMut(seg.key)) {
                    cur = &inserted.table_val;
                } else {
                    return;
                }
            }
            i += 1;
        }
        let leaf = path[path.len - 1];
        if (cur.containsKey(leaf.key)) {
            _.fatal_err = TomlError.new("duplicate key in table", leaf.span());
            return;
        }
        * = try cur.insertFormatted(_.allocator, leaf, EditItem.fromValue(value));
    }

    /// Ensures a `[a.b.c]` standard table exists at `path`, marking intermediate tables implicit.
    fn ensureStdTablePath(*_, path: []const Key, decor: Decor, span: TomlSpan): !void {
        const alloc = _.allocator;
        const order = _.table_order_counter;
        let pending_err: TomlError? = null;
        {
            let cur: *EditTable = *_.root;
            let i: usize = 0;
            let done = false;
            while (i + 1 < path.len and !done) {
                let seg = path[i];
                if (existing := cur.getMut(seg.key)) {
                    if (existing.kind == .Table) {
                        cur = &existing.table_val;
                    } else if (existing.kind == .ArrayOfTables) {
                        if (last := existing.aot_val.lastMut()) {
                            cur = last;
                        } else {
                            pending_err = TomlError.new("empty array of tables in path", seg.span());
                            done = true;
                        }
                    } else {
                        pending_err = TomlError.new("cannot redefine value as table", seg.span());
                        done = true;
                    }
                } else {
                    let imp = EditTable.newImplicit();
                    * = try cur.insertFormatted(alloc, seg, EditItem.fromTable(imp));
                    if (inserted := cur.getMut(seg.key)) {
                        cur = &inserted.table_val;
                    } else {
                        done = true;
                    }
                }
                i += 1;
            }
            if (!done) {
                let leaf = path[path.len - 1];
                if (existing := cur.getMut(leaf.key)) {
                    if (existing.kind == .Table and existing.table_val.implicit) {
                        existing.table_val.implicit = false;
                        existing.table_val.decor = decor;
                        existing.table_val.span = span;
                        existing.table_val.doc_position = order;
                    } else {
                        pending_err = TomlError.new("duplicate table definition", span);
                    }
                } else {
                    let tbl = EditTable.new();
                    tbl.decor = decor;
                    tbl.span = span;
                    tbl.doc_position = order;
                    * = try cur.insertFormatted(alloc, leaf, EditItem.fromTable(tbl));
                }
            }
        }
        if (e := pending_err) {
            _.fatal_err = e;
        }
    }

    /// Ensures an `[[a.b.c]]` array-of-tables entry is appended at `path`.
    fn ensureArrayOfTablesPath(*_, path: []const Key, decor: Decor, span: TomlSpan): !void {
        const alloc = _.allocator;
        const order = _.table_order_counter;
        let pending_err: TomlError? = null;
        {
            let cur: *EditTable = *_.root;
            let i: usize = 0;
            let done = false;
            while (i + 1 < path.len and !done) {
                let seg = path[i];
                if (existing := cur.getMut(seg.key)) {
                    if (existing.kind == .Table) {
                        cur = &existing.table_val;
                    } else if (existing.kind == .ArrayOfTables) {
                        if (last := existing.aot_val.lastMut()) {
                            cur = last;
                        } else {
                            pending_err = TomlError.new("empty array of tables in path", seg.span());
                            done = true;
                        }
                    } else {
                        pending_err = TomlError.new("cannot redefine value as array of tables", seg.span());
                        done = true;
                    }
                } else {
                    let imp = EditTable.newImplicit();
                    * = try cur.insertFormatted(alloc, seg, EditItem.fromTable(imp));
                    if (inserted := cur.getMut(seg.key)) {
                        cur = &inserted.table_val;
                    } else {
                        done = true;
                    }
                }
                i += 1;
            }
            if (!done) {
                let leaf = path[path.len - 1];
                let new_elem = EditTable.new();
                new_elem.decor = decor;
                new_elem.span = span;
                new_elem.doc_position = order;

                if (existing := cur.getMut(leaf.key)) {
                    if (existing.kind == .ArrayOfTables) {
                        try existing.aot_val.push(alloc, new_elem);
                    } else {
                        new_elem.deinit(alloc);
                        pending_err = TomlError.new("cannot redefine non-array-of-tables as array of tables", span);
                    }
                } else {
                    let aot = EditArrayOfTables.new();
                    aot.span = span;
                    try aot.push(alloc, new_elem);
                    * = try cur.insertFormatted(alloc, leaf, EditItem.fromArrayOfTables(aot));
                }
            }
        }
        if (e := pending_err) {
            _.fatal_err = e;
        }
    }

    /// Resolves `_.current_table_path` to a mutable `*EditTable` inside `_.root`.
    fn resolveCurrentTableMut(*_): (*EditTable)? {
        let cur: *EditTable = *_.root;
        let i: usize = 0;
        while (i < _.current_table_path.items.len) {
            let seg = _.current_table_path.items[i];
            if (existing := cur.getMut(seg.key)) {
                if (existing.kind == .Table) {
                    cur = &existing.table_val;
                } else if (existing.kind == .ArrayOfTables) {
                    if (last := existing.aot_val.lastMut()) {
                        cur = last;
                    } else {
                        return null;
                    }
                } else {
                    return null;
                }
            } else {
                return null;
            }
            i += 1;
        }
        return cur;
    }

    /// Consumes a single horizontal whitespace event if present.
    fn consumeHorizontalWs(*_): RawString? {
        if (_.cursor < _.events.len and _.events[_.cursor].kind == .Whitespace) {
            let sp = _.events[_.cursor].span.toTomlSpan();
            _.cursor += 1;
            return RawString.spanned(sp);
        }
        return null;
    }

    /// Consumes trailing horizontal whitespace and optional inline `# comment` up to (and consuming) the newline.
    fn consumeInlineTrailingTrivia(*_): RawString? {
        let start_opt: usize? = null;
        let end_pos: usize = 0;
        while (_.cursor < _.events.len) {
            let ev = _.events[_.cursor];
            if (ev.kind == .Whitespace or ev.kind == .Comment) {
                if (start_opt == null) {
                    start_opt = ev.span.start;
                }
                end_pos = ev.span.end;
                _.cursor += 1;
                continue;
            }
            if (ev.kind == .Newline) {
                _.cursor += 1;
                break;
            }
            break;
        }
        if (s := start_opt) {
            return RawString.spanned(TomlSpan.new(s, end_pos));
        }
        return null;
    }
}
