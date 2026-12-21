// IsleError types and diagnostic formatting for ISLE.
// Ported from `crates.io/cranelift-isle@0.138.1/src/error.rs`.

const std = @import("std");
import { Files, Pos } from "./files.cp";

/// A byte-offset range `[start, end)` within a file.
pub struct ByteRange {
    pub start: usize = 0;
    pub end: usize = 0;

    pub static fn init(start: usize, end: usize): ByteRange {
        return ByteRange { start: start, end: end };
    }
}

/// A span in a given source file.
pub struct Span {
    /// The byte offset of the start of the span.
    pub from_pos: Pos = Pos.defaultPos();
    /// The byte offset of the end of the span.
    pub to_pos: Pos = Pos.defaultPos();

    /// Construct a span from start and end positions.
    pub static fn init(start_pos: Pos, end_pos: Pos): Span {
        return Span { from_pos: start_pos, to_pos: end_pos };
    }

    /// Create a new span that covers one character at the given offset.
    pub static fn newSingle(pos: Pos): Span {
        return Span {
            from_pos: pos,
            to_pos: Pos {
                file: pos.file,
                offset: pos.offset + 1,
            },
        };
    }

    /// Convert this span into a `ByteRange`.
    pub fn toRange(): ByteRange {
        return ByteRange {
            start: _.from_pos.offset,
            end: _.to_pos.offset,
        };
    }
}

/// Minimal label for diagnostic reporting.
pub struct Label {
    pub file_id: usize = 0;
    pub range: ByteRange = ByteRange {};
    pub is_primary: bool = true;

    /// Construct a primary label for a file and span.
    pub static fn primary(file_id: usize, span: Span): Label {
        return Label {
            file_id: file_id,
            range: span.toRange(),
            is_primary: true,
        };
    }

    /// Construct a secondary label for a file and span.
    pub static fn secondary(file_id: usize, span: Span): Label {
        return Label {
            file_id: file_id,
            range: span.toRange(),
            is_primary: false,
        };
    }
}

/// Minimal diagnostic representation matching `codespan_reporting::diagnostic::Diagnostic`.
pub struct Diagnostic {
    pub message: ([]u8)? = null;
    pub labels: std.ArrayListUnmanaged(Label) = std.ArrayListUnmanaged(Label).empty;
    pub notes: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty;

    /// Create an empty error diagnostic.
    pub static fn initError(): Diagnostic {
        return Diagnostic {};
    }

    /// Free all owned memory in this diagnostic.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (msg := _.message) {
            unsafe { alloc.free(msg); }
            _.message = null;
        }
        _.labels.deinit(alloc);
        for (note of _.notes.items) {
            unsafe { alloc.free(note); }
        }
        _.notes.deinit(alloc);
    }

    /// Set the diagnostic message (takes ownership of an allocated copy).
    pub fn withMessage(*_, alloc: std.mem.Allocator, msg: []const u8): !void {
        if (old := _.message) {
            unsafe { alloc.free(old); }
        }
        _.message = try unsafe { alloc.dupe(u8, msg) };
    }

    /// Append a label to this diagnostic.
    pub fn addLabel(*_, alloc: std.mem.Allocator, label: Label): !void {
        try _.labels.append(alloc, label);
    }

    /// Append a note string to this diagnostic.
    pub fn addNote(*_, alloc: std.mem.Allocator, note: []const u8): !void {
        const dup = try unsafe { alloc.dupe(u8, note) };
        errdefer { unsafe { alloc.free(dup); } }
        try _.notes.append(alloc, dup);
    }
}

/// Kind of error produced by ISLE.
pub enum ErrorKind {
    IoError,
    ParseError,
    TypeError,
    UnreachableError,
    OverlapError,
    RecursionError,
    ShadowedError,
}

/// An error produced by the ISLE compiler.
pub struct IsleError {
    pub kind: ErrorKind = ErrorKind.ParseError;
    /// Primary message or I/O context.
    pub msg: ([]u8)? = null;
    /// Optional underlying I/O error detail string.
    pub io_detail: ([]u8)? = null;
    /// Primary span (for ParseError, TypeError, UnreachableError, RecursionError, or ShadowedError mask).
    pub span: Span = Span {};
    /// Rule spans (for OverlapError or ShadowedError shadowed rules).
    pub spans: std.ArrayListUnmanaged(Span) = std.ArrayListUnmanaged(Span).empty;

    /// Free all heap allocations owned by this error.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (m := _.msg) {
            unsafe { alloc.free(m); }
            _.msg = null;
        }
        if (d := _.io_detail) {
            unsafe { alloc.free(d); }
            _.io_detail = null;
        }
        _.spans.deinit(alloc);
    }

    /// Return the error message slice (empty string if unset).
    pub fn messageText(): []const u8 {
        return _.msg orelse "";
    }

    /// Construct an `IoError`.
    pub static fn ioError(alloc: std.mem.Allocator, context: []const u8, detail: []const u8): !IsleError {
        const m = try unsafe { alloc.dupe(u8, context) };
        errdefer { unsafe { alloc.free(m); } }
        const d = try unsafe { alloc.dupe(u8, detail) };
        return IsleError {
            kind: ErrorKind.IoError,
            msg: m,
            io_detail: d,
        };
    }

    /// Construct a `ParseError`.
    pub static fn parseError(alloc: std.mem.Allocator, msg: []const u8, span: Span): !IsleError {
        return IsleError {
            kind: ErrorKind.ParseError,
            msg: try unsafe { alloc.dupe(u8, msg) },
            span: span,
        };
    }

    /// Construct a `TypeError`.
    pub static fn typeError(alloc: std.mem.Allocator, msg: []const u8, span: Span): !IsleError {
        return IsleError {
            kind: ErrorKind.TypeError,
            msg: try unsafe { alloc.dupe(u8, msg) },
            span: span,
        };
    }

    /// Construct an `UnreachableError`.
    pub static fn unreachableError(alloc: std.mem.Allocator, msg: []const u8, span: Span): !IsleError {
        return IsleError {
            kind: ErrorKind.UnreachableError,
            msg: try unsafe { alloc.dupe(u8, msg) },
            span: span,
        };
    }

    /// Construct an `OverlapError`.
    pub static fn overlapError(alloc: std.mem.Allocator, msg: []const u8, rules: []const Span): !IsleError {
        const m = try unsafe { alloc.dupe(u8, msg) };
        errdefer { unsafe { alloc.free(m); } }
        let list = std.ArrayListUnmanaged(Span).empty;
        errdefer list.deinit(alloc);
        try list.appendSlice(alloc, rules);
        return IsleError {
            kind: ErrorKind.OverlapError,
            msg: m,
            spans: list,
        };
    }

    /// Construct a `RecursionError`.
    pub static fn recursionError(alloc: std.mem.Allocator, msg: []const u8, span: Span): !IsleError {
        return IsleError {
            kind: ErrorKind.RecursionError,
            msg: try unsafe { alloc.dupe(u8, msg) },
            span: span,
        };
    }

    /// Construct a `ShadowedError`.
    pub static fn shadowedError(alloc: std.mem.Allocator, shadowed: []const Span, mask: Span): !IsleError {
        let list = std.ArrayListUnmanaged(Span).empty;
        errdefer list.deinit(alloc);
        try list.appendSlice(alloc, shadowed);
        return IsleError {
            kind: ErrorKind.ShadowedError,
            span: mask,
            spans: list,
        };
    }
}

/// A collection of errors from attempting to compile ISLE source files.
pub struct Errors {
    /// The individual errors.
    pub errors: std.ArrayListUnmanaged(IsleError) = std.ArrayListUnmanaged(IsleError).empty;
    /// Optional reference to source files for formatting diagnostics.
    pub files: (*const Files)? = null;

    /// Create an empty `Errors` collection.
    pub static fn empty(): Errors {
        return Errors {};
    }

    /// Create new `Errors` with a files pointer.
    pub static fn new(files: (*const Files)?): Errors {
        return Errors {
            errors: std.ArrayListUnmanaged(IsleError).empty,
            files: files,
        };
    }

    /// Create `Errors` from a single I/O error and context.
    pub static fn fromIo(alloc: std.mem.Allocator, context: []const u8, detail: []const u8): !Errors {
        let errs = Errors.empty();
        errdefer errs.deinit(alloc);
        try errs.push(alloc, try IsleError.ioError(alloc, context, detail));
        return errs;
    }

    /// Free all owned errors.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.errors.items.len) {
            _.errors.items[i].deinit(alloc);
            i += 1;
        }
        _.errors.deinit(alloc);
    }

    /// Push a single error into this collection.
    pub fn push(*_, alloc: std.mem.Allocator, err: IsleError): !void {
        try _.errors.append(alloc, err);
    }

    /// Return `true` if there are no errors.
    pub fn isEmpty(): bool {
        return _.errors.items.len == 0;
    }

    /// Return the number of errors.
    pub fn len(): usize {
        return _.errors.items.len;
    }

    /// Format all errors into a newly allocated human-readable string.
    pub fn format(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        if (_.errors.items.len == 0) {
            return out.toOwnedSlice(alloc);
        }

        for (e of _.errors.items) {
            let diag = Diagnostic.initError();
            defer diag.deinit(alloc);

            const msg_slice = e.messageText();
            switch (e.kind) {
                .IoError => {
                    try diag.withMessage(alloc, msg_slice);
                    if (det := e.io_detail) {
                        if (det.len > 0) {
                            try diag.addNote(alloc, det);
                        }
                    }
                },
                .ParseError => {
                    const m = try std.fmt.allocPrint(alloc, "parse error: {s}", .{msg_slice});
                    defer { unsafe { alloc.free(m); } }
                    try diag.withMessage(alloc, m);
                    try diag.addLabel(alloc, Label.primary(e.span.from_pos.file, e.span));
                },
                .TypeError => {
                    const m = try std.fmt.allocPrint(alloc, "type error: {s}", .{msg_slice});
                    defer { unsafe { alloc.free(m); } }
                    try diag.withMessage(alloc, m);
                    try diag.addLabel(alloc, Label.primary(e.span.from_pos.file, e.span));
                },
                .UnreachableError => {
                    const m = try std.fmt.allocPrint(alloc, "unreachable rule: {s}", .{msg_slice});
                    defer { unsafe { alloc.free(m); } }
                    try diag.withMessage(alloc, m);
                    try diag.addLabel(alloc, Label.primary(e.span.from_pos.file, e.span));
                },
                .OverlapError => {
                    const m = try std.fmt.allocPrint(alloc, "overlap error: {s}", .{msg_slice});
                    defer { unsafe { alloc.free(m); } }
                    try diag.withMessage(alloc, m);
                    if (e.spans.items.len > 0) {
                        try diag.addLabel(alloc, Label.primary(e.spans.items[0].from_pos.file, e.spans.items[0]));
                        let j: usize = 1;
                        while (j < e.spans.items.len) {
                            try diag.addLabel(alloc, Label.secondary(e.spans.items[j].from_pos.file, e.spans.items[j]));
                            j += 1;
                        }
                    }
                },
                .RecursionError => {
                    const m = try std.fmt.allocPrint(alloc, "recursion error: {s}", .{msg_slice});
                    defer { unsafe { alloc.free(m); } }
                    try diag.withMessage(alloc, m);
                    try diag.addLabel(alloc, Label.primary(e.span.from_pos.file, e.span));
                },
                .ShadowedError => {
                    try diag.withMessage(alloc, "more general higher-priority rule shadows other rules");
                    try diag.addLabel(alloc, Label.primary(e.span.from_pos.file, e.span));
                    for (sp of e.spans.items) {
                        try diag.addLabel(alloc, Label.secondary(sp.from_pos.file, sp));
                    }
                },
            }

            try emitDiagnostic(alloc, &out, _.files, &diag);
        }

        if (_.errors.items.len > 1) {
            const summary = try std.fmt.allocPrint(alloc, "found {d} errors\n", .{_.errors.items.len});
            defer { unsafe { alloc.free(summary); } }
            try out.appendSlice(alloc, summary);
        }

        return out.toOwnedSlice(alloc);
    }
}

fn emitDiagnostic(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    files_opt: (*const Files)?,
    diag: *const Diagnostic,
): !void {
    try out.appendSlice(alloc, diag.message orelse "");
    try out.append(alloc, '\n');

    if (files := files_opt) {
        for (label of diag.labels.items) {
            if (label.file_id < files.file_line_maps.items.len) {
                const ends = &files.file_line_maps.items[label.file_id];
                const offset = label.range.start;
                const line0 = ends.line(offset);
                const text = files.fileText(label.file_id) orelse "";
                const start: usize = if (line0 > 0) ends.at(line0 - 1) else 0;
                const end: usize = ends.get(line0) orelse text.len;
                const safe_start = @min(start, text.len);
                const safe_end = @min(@max(end, safe_start), text.len);
                const col = if (offset >= safe_start) (offset - safe_start + 1) else 1;
                const fname = files.fileName(label.file_id) orelse "<unknown>";
                const line_str = try std.fmt.allocPrint(
                    alloc,
                    "{s}:{d}:{d}: {s}",
                    .{ fname, line0 + 1, col, text[safe_start..safe_end] },
                );
                defer { unsafe { alloc.free(line_str); } }
                try out.appendSlice(alloc, line_str);
                if (safe_end == safe_start or text[safe_end - 1] != '\n') {
                    try out.append(alloc, '\n');
                }
            }
        }
    }

    for (note of diag.notes.items) {
        try out.appendSlice(alloc, note);
        try out.append(alloc, '\n');
    }
    try out.append(alloc, '\n');
}

/// Builder for constructing `Errors`.
pub struct ErrorsBuilder {
    pub inner: Errors = Errors.empty();

    /// Start building an `Errors` object.
    pub static fn new(): ErrorsBuilder {
        return ErrorsBuilder { inner: Errors.empty() };
    }

    /// Attach a files arena to the builder.
    pub fn withFiles(*_, files: *const Files): *ErrorsBuilder {
        _.inner.files = files;
        return _;
    }

    /// Add a single error to the builder.
    pub fn addError(*_, alloc: std.mem.Allocator, err: IsleError): !void {
        try _.inner.push(alloc, err);
    }

    /// Finalize and return the built `Errors` object.
    pub fn build(*_): Errors {
        const res = _.inner;
        _.inner = Errors.empty();
        return res;
    }
}
