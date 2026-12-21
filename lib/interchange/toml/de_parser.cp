// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml::de::parser::document` (`DeDocumentParser`, `DeDocumentParseResult`).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { TomlSpan } from "./spanned.cp";
import { Source } from "./source.cp";
import { VecErrorSink, TomlError } from "./error.cp";
import { TomlEvent, VecEventReceiver, Parser } from "./parser.cp";
import { BufferStringBuilder, decodeKey } from "./decoder_string.cp";
import { decodeScalar, IntegerRadix } from "./decoder_scalar.cp";
import { DeValue, DeTable } from "./de_value.cp";

/// Compile-time feature gate for `toml::de::parser` direct span-preserving IR parser.
const FEATURE_TOML_DE_PARSER: bool = true;

/// Result wrapper for `DeDocumentParser.parse`.
pub struct DeDocumentParseResult {
    pub is_ok: bool = false,
    pub root: DeTable = DeTable{},
    pub err: TomlError = TomlError{},

    pub static fn ok(root: DeTable): DeDocumentParseResult {
        return DeDocumentParseResult{ is_ok: true, root: root };
    }

    pub static fn failure(err: TomlError): DeDocumentParseResult {
        return DeDocumentParseResult{ is_ok: false, err: err };
    }
}

/// Key segment paired with its source span for direct `DeDocumentParser`.
@[Copy, Clone, PartialEq, Eq, Debug]
struct SpannedKeySeg {
    key: []const u8 = "",
    span: TomlSpan = TomlSpan{},
}

/// Direct event-stream-to-`DeTable` parser mirroring `crates/toml/src/de/parser/document.rs`.
pub struct DeDocumentParser {
    /// Allocator owning decoded keys and IR containers.
    pub allocator: std.mem.Allocator,
    /// Original TOML `Source`.
    pub source: Source,
    /// Event stream from `Parser`.
    pub events: []const TomlEvent,
    /// Current cursor in `events`.
    pub cursor: usize = 0,
    /// Root `DeTable`.
    pub root: DeTable = DeTable{},
    /// Active table header path.
    pub current_path: ManagedVec<SpannedKeySeg>,
    /// Reusable string decode buffer.
    pub scratch: BufferStringBuilder,
    /// Error sink for scalar/key decoding.
    pub decode_errors: VecErrorSink,
    /// First fatal semantic error.
    pub fatal_err: TomlError? = null,

    /// Initializes a `DeDocumentParser`.
    pub static fn init(allocator: std.mem.Allocator, source: Source, events: []const TomlEvent): DeDocumentParser {
        return DeDocumentParser{
            allocator: allocator,
            source: source,
            events: events,
            cursor: 0,
            root: DeTable.new(),
            current_path: ManagedVec<SpannedKeySeg>.init(allocator),
            scratch: BufferStringBuilder.init(allocator),
            decode_errors: VecErrorSink.init(allocator),
            fatal_err: null,
        };
    }

    /// Releases parser scratch state (and `root` if not moved out).
    pub fn deinit(*_) {
        _.current_path.deinit();
        _.scratch.deinit();
        _.decode_errors.deinit();
        _.root.deinit(_.allocator);
    }

    /// Parses a complete TOML document string directly into a `DeTable`.
    pub static fn parse(allocator: std.mem.Allocator, input: []const u8): !DeDocumentParseResult {
        let source = Source.new(input);
        let events = VecEventReceiver.init(allocator);
        defer events.deinit();
        let errors = VecErrorSink.init(allocator);
        defer errors.deinit();

        try Parser.parseDocument(allocator, source, &events, &errors);
        if (first := errors.first()) {
            return DeDocumentParseResult.failure(TomlError.fromParseError(first, source));
        }

        let dp = DeDocumentParser.init(allocator, source, events.items());
        defer dp.deinit();

        let err_opt = try dp.run();
        if (e := err_opt) {
            return DeDocumentParseResult.failure(e);
        }
        let result_root = dp.root;
        dp.root = DeTable.new();
        return DeDocumentParseResult.ok(result_root);
    }

    /// Executes the event-stream consumption loop.
    pub fn run(*_): !TomlError? {
        while (_.cursor < _.events.len) {
            if (_.fatal_err != null) {
                return _.fatal_err;
            }
            let ev = _.events[_.cursor];
            if (ev.kind.isTrivia()) {
                _.cursor += 1;
                continue;
            }
            if (ev.kind == .StdTableOpen) {
                try _.handleHeader(false);
                continue;
            }
            if (ev.kind == .ArrayTableOpen) {
                try _.handleHeader(true);
                continue;
            }
            if (ev.kind == .SimpleKey) {
                try _.handleKeyVal();
                continue;
            }
            _.cursor += 1;
        }
        return _.fatal_err;
    }

    /// Handles `[table]` and `[[array.of.tables]]` headers.
    fn handleHeader(*_, is_aot: bool): !void {
        let open_span = _.events[_.cursor].span;
        _.cursor += 1;

        let path = ManagedVec<SpannedKeySeg>.init(_.allocator);
        try _.readKeyPath(&path);

        let close_span = open_span;
        if (_.cursor < _.events.len) {
            let ev = _.events[_.cursor];
            if (ev.kind == .StdTableClose or ev.kind == .ArrayTableClose) {
                close_span = ev.span;
                _.cursor += 1;
            }
        }
        if (path.items.len == 0) {
            _.fatal_err = TomlError.new("empty table header", open_span.toTomlSpan());
            return;
        }

        _.current_path.clearRetainingCapacity();
        let pi: usize = 0;
        while (pi < path.items.len) {
            try _.current_path.push(path.items[pi]);
            pi += 1;
        }

        let full_span = open_span.append(close_span).toTomlSpan();
        if (is_aot) {
            try _.ensureAotPath(path.items, full_span);
        } else {
            try _.ensureStdPath(path.items, full_span);
        }
    }

    /// Handles a `key = value` statement in the active table.
    fn handleKeyVal(*_): !void {
        let path = ManagedVec<SpannedKeySeg>.init(_.allocator);
        try _.readKeyPath(&path);

        while (_.cursor < _.events.len and _.events[_.cursor].kind == .Whitespace) {
            _.cursor += 1;
        }
        if (_.cursor < _.events.len and _.events[_.cursor].kind == .KeyValSep) {
            _.cursor += 1;
        }
        let val_opt = try _.parseValue();
        if (_.fatal_err != null) {
            return;
        }
        if (val := val_opt) {
            if (tbl := _.resolveActiveTableMut()) {
                try _.insertDotted(tbl, path.items, val);
            }
        }
    }

    /// Reads a dotted key sequence from the event stream.
    fn readKeyPath(*_, out: *ManagedVec<SpannedKeySeg>): !void {
        while (_.cursor < _.events.len) {
            let ev = _.events[_.cursor];
            if (ev.kind == .Whitespace or ev.kind == .KeySep) {
                _.cursor += 1;
                continue;
            }
            if (ev.kind == .SimpleKey) {
                _.decode_errors.clear();
                let owned: []const u8 = "";
                if (raw := _.source.getEncoded(ev.span, ev.encoding)) {
                    decodeKey(raw, ev.span.start, &_.scratch, &_.decode_errors);
                    if (first := _.decode_errors.first()) {
                        _.fatal_err = TomlError.fromParseError(first, _.source);
                    }
                    owned = try unsafe { _.allocator.dupe(u8, _.scratch.asStr()) };
                }
                try out.push(SpannedKeySeg{ key: owned, span: ev.span.toTomlSpan() });
                _.cursor += 1;
                continue;
            }
            break;
        }
    }

    /// Parses a scalar, array, or inline table `DeValue`.
    fn parseValue(*_): !DeValue? {
        while (_.cursor < _.events.len and _.events[_.cursor].kind == .Whitespace) {
            _.cursor += 1;
        }
        if (_.cursor >= _.events.len) {
            return null;
        }
        let ev = _.events[_.cursor];
        if (ev.kind == .Scalar) {
            _.cursor += 1;
            _.decode_errors.clear();
            if (raw := _.source.getEncoded(ev.span, ev.encoding)) {
                let decoded = decodeScalar(raw, ev.span.start, &_.scratch, &_.decode_errors);
                if (first := _.decode_errors.first()) {
                    _.fatal_err = TomlError.fromParseError(first, _.source);
                }
                let sp = ev.span.toTomlSpan();
                if (decoded.kind == .String) {
                    let owned = try unsafe { _.allocator.dupe(u8, decoded.str_val) };
                    return DeValue.fromString(owned, sp);
                }
                if (decoded.kind == .Boolean) {
                    return DeValue.fromBool(decoded.bool_val, sp);
                }
                if (decoded.kind == .Float) {
                    return DeValue.fromFloat(decoded.float_val, sp);
                }
                if (decoded.kind == .Datetime) {
                    return DeValue.fromDatetime(decoded.datetime_val, sp);
                }
                let rad: IntegerRadix = .Dec;
                if (r := decoded.kind.radix()) {
                    rad = r;
                }
                return DeValue.fromInt(decoded.int_val, rad, sp);
            }
            return DeValue.fromBool(false, ev.span.toTomlSpan());
        }
        if (ev.kind == .ArrayOpen) {
            let open_span = ev.span;
            _.cursor += 1;
            let arr = ManagedVec<DeValue>.init(_.allocator);
            let close_span = open_span;
            while (_.cursor < _.events.len) {
                let cur_ev = _.events[_.cursor];
                if (cur_ev.kind.isTrivia() or cur_ev.kind == .ValueSep) {
                    _.cursor += 1;
                    continue;
                }
                if (cur_ev.kind == .ArrayClose) {
                    close_span = cur_ev.span;
                    _.cursor += 1;
                    break;
                }
                if (elem := try _.parseValue()) {
                    try arr.push(elem);
                } else {
                    _.cursor += 1;
                }
            }
            return DeValue.fromArray(arr, open_span.append(close_span).toTomlSpan(), false);
        }
        if (ev.kind == .InlineTableOpen) {
            let open_span = ev.span;
            _.cursor += 1;
            let tbl = DeTable.new();
            tbl.is_inline = true;
            errdefer tbl.deinit(_.allocator);
            let close_span = open_span;
            while (_.cursor < _.events.len) {
                let cur_ev = _.events[_.cursor];
                if (cur_ev.kind.isTrivia() or cur_ev.kind == .ValueSep) {
                    _.cursor += 1;
                    continue;
                }
                if (cur_ev.kind == .InlineTableClose) {
                    close_span = cur_ev.span;
                    _.cursor += 1;
                    break;
                }
                if (cur_ev.kind == .SimpleKey) {
                    let kpath = ManagedVec<SpannedKeySeg>.init(_.allocator);
                    try _.readKeyPath(&kpath);
                    while (_.cursor < _.events.len and _.events[_.cursor].kind == .Whitespace) {
                        _.cursor += 1;
                    }
                    if (_.cursor < _.events.len and _.events[_.cursor].kind == .KeyValSep) {
                        _.cursor += 1;
                    }
                    if (v := try _.parseValue()) {
                        try _.insertDotted(&tbl, kpath.items, v);
                    }
                    continue;
                }
                _.cursor += 1;
            }
            let full = open_span.append(close_span).toTomlSpan();
            tbl.span = full;
            return DeValue.fromTable(tbl, full);
        }
        return null;
    }

    /// Inserts a dotted key-value into `tbl`, rejecting duplicates and inline-table extensions.
    fn insertDotted(*_, tbl: *DeTable, path: []const SpannedKeySeg, value: DeValue): !void {
        if (path.len == 0) {
            return;
        }
        let cur: *DeTable = tbl;
        let i: usize = 0;
        while (i + 1 < path.len) {
            let seg = path[i];
            if (existing := cur.getMut(seg.key)) {
                if (existing.kind == .Table) {
                    if (existing.table_val.is_inline) {
                        _.fatal_err = TomlError.new("cannot extend inline table with dotted key", seg.span);
                        return;
                    }
                    cur = &existing.table_val;
                } else {
                    _.fatal_err = TomlError.new("cannot extend non-table with dotted key", seg.span);
                    return;
                }
            } else {
                let sub = DeTable.new();
                sub.implicit = true;
                sub.dotted = true;
                sub.span = seg.span;
                try cur.pushEntry(_.allocator, seg.key, seg.span, DeValue.fromTable(sub, seg.span));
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
            _.fatal_err = TomlError.new("duplicate key", leaf.span);
            return;
        }
        try cur.pushEntry(_.allocator, leaf.key, leaf.span, value);
    }

    /// Ensures a `[a.b]` standard table path exists.
    fn ensureStdPath(*_, path: []const SpannedKeySeg, header_span: TomlSpan): !void {
        const alloc = _.allocator;
        let pending_err: TomlError? = null;
        {
            let cur: *DeTable = *_.root;
            let i: usize = 0;
            let done = false;
            while (i + 1 < path.len and !done) {
                let seg = path[i];
                if (existing := cur.getMut(seg.key)) {
                    if (existing.kind == .Table) {
                        if (existing.table_val.is_inline) {
                            pending_err = TomlError.new("cannot extend inline table", seg.span);
                            done = true;
                        } else {
                            cur = &existing.table_val;
                        }
                    } else if (existing.kind == .Array and existing.is_aot_array and existing.array_val.items.len > 0) {
                        let last_idx = existing.array_val.items.len - 1;
                        cur = &existing.array_val.items[last_idx].table_val;
                    } else {
                        pending_err = TomlError.new("cannot redefine non-table as table", seg.span);
                        done = true;
                    }
                } else {
                    let imp = DeTable.new();
                    imp.implicit = true;
                    imp.span = seg.span;
                    try cur.pushEntry(alloc, seg.key, seg.span, DeValue.fromTable(imp, seg.span));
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
                    if (existing.kind == .Table and existing.table_val.implicit and !existing.table_val.dotted) {
                        existing.table_val.implicit = false;
                        existing.table_val.span = header_span;
                    } else {
                        pending_err = TomlError.new("duplicate table header", header_span);
                    }
                } else {
                    let tbl = DeTable.new();
                    tbl.span = header_span;
                    try cur.pushEntry(alloc, leaf.key, leaf.span, DeValue.fromTable(tbl, header_span));
                }
            }
        }
        if (e := pending_err) {
            _.fatal_err = e;
        }
    }

    /// Ensures an `[[a.b]]` array-of-tables entry is appended.
    fn ensureAotPath(*_, path: []const SpannedKeySeg, header_span: TomlSpan): !void {
        const alloc = _.allocator;
        let pending_err: TomlError? = null;
        {
            let cur: *DeTable = *_.root;
            let i: usize = 0;
            let done = false;
            while (i + 1 < path.len and !done) {
                let seg = path[i];
                if (existing := cur.getMut(seg.key)) {
                    if (existing.kind == .Table) {
                        cur = &existing.table_val;
                    } else if (existing.kind == .Array and existing.is_aot_array and existing.array_val.items.len > 0) {
                        let last_idx = existing.array_val.items.len - 1;
                        cur = &existing.array_val.items[last_idx].table_val;
                    } else {
                        pending_err = TomlError.new("cannot redefine non-table in array-of-tables path", seg.span);
                        done = true;
                    }
                } else {
                    let imp = DeTable.new();
                    imp.implicit = true;
                    imp.span = seg.span;
                    try cur.pushEntry(alloc, seg.key, seg.span, DeValue.fromTable(imp, seg.span));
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
                let elem = DeTable.new();
                elem.is_aot_element = true;
                elem.span = header_span;
                let elem_val = DeValue.fromTable(elem, header_span);

                if (existing := cur.getMut(leaf.key)) {
                    if (existing.kind == .Array and existing.is_aot_array) {
                        if (existing.array_val.buf.len == 0) {
                            existing.array_val.alloc = alloc;
                        }
                        try existing.array_val.push(elem_val);
                    } else {
                        elem_val.deinit(alloc);
                        pending_err = TomlError.new("cannot redefine non-array-of-tables as array of tables", header_span);
                    }
                } else {
                    let arr = ManagedVec<DeValue>.init(alloc);
                    try arr.push(elem_val);
                    try cur.pushEntry(alloc, leaf.key, leaf.span, DeValue.fromArray(arr, header_span, true));
                }
            }
        }
        if (e := pending_err) {
            _.fatal_err = e;
        }
    }

    /// Resolves `_.current_path` to the active `*DeTable`.
    fn resolveActiveTableMut(*_): (*DeTable)? {
        let cur: *DeTable = *_.root;
        let i: usize = 0;
        while (i < _.current_path.items.len) {
            let seg = _.current_path.items[i];
            if (existing := cur.getMut(seg.key)) {
                if (existing.kind == .Table) {
                    cur = &existing.table_val;
                } else if (existing.kind == .Array and existing.is_aot_array and existing.array_val.items.len > 0) {
                    let last_idx = existing.array_val.items.len - 1;
                    cur = &existing.array_val.items[last_idx].table_val;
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
}
