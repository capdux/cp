// Error types, source spans, debug info, and formatted error display for MiniJinja.
// Ported from `minijinja@3.1.0/src/error.rs` and `minijinja@3.1.0/src/compiler/tokens.rs` (Span).

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { bytesEq } from "cap:bin";

/// Represents a byte/line/column span in a template source string.
/// Mirrors `minijinja::compiler::tokens::Span`.
pub struct Span {
    start_line: u32 = 0,
    start_col: u16 = 0,
    start_offset: u32 = 0,
    end_line: u32 = 0,
    end_col: u16 = 0,
    end_offset: u32 = 0,

    /// Creates a new `Span` from explicit coordinates.
    pub static fn new(
        start_line: u32,
        start_col: u16,
        start_offset: u32,
        end_line: u32,
        end_col: u16,
        end_offset: u32,
    ): Span {
        return Span{
            start_line: start_line,
            start_col: start_col,
            start_offset: start_offset,
            end_line: end_line,
            end_col: end_col,
            end_offset: end_offset,
        };
    }

    /// Creates a zero/empty span.
    pub static fn zero(): Span {
        return Span{};
    }

    /// Creates a span covering a single point at line/col/offset.
    pub static fn point(line: u32, col: u16, offset: u32): Span {
        return Span{
            start_line: line,
            start_col: col,
            start_offset: offset,
            end_line: line,
            end_col: col,
            end_offset: offset,
        };
    }

    /// Returns `true` if this span has zero length and zero start line.
    pub fn isZero(): bool {
        return _.start_line == 0 && _.end_line == 0 && _.start_offset == 0 && _.end_offset == 0;
    }

    /// Merges two spans, returning a span covering from the start of `_` to the end of `other`.
    pub fn merge(other: Span): Span {
        let sl = _.start_line;
        let sc = _.start_col;
        let so = _.start_offset;
        if (other.start_offset < so || (so == 0 && sl == 0)) {
            sl = other.start_line;
            sc = other.start_col;
            so = other.start_offset;
        }
        let el = _.end_line;
        let ec = _.end_col;
        let eo = _.end_offset;
        if (other.end_offset > eo) {
            el = other.end_line;
            ec = other.end_col;
            eo = other.end_offset;
        }
        return Span{
            start_line: sl,
            start_col: sc,
            start_offset: so,
            end_line: el,
            end_col: ec,
            end_offset: eo,
        };
    }

    /// Returns the byte length covered by this span.
    pub fn byteLen(): usize {
        if (_.end_offset >= _.start_offset) {
            return usize(_.end_offset - _.start_offset);
        }
        return 0;
    }

    /// Returns the slice of `source` covered by this span, clamped to bounds.
    pub fn sliceSource(source: []const u8): []const u8 {
        const s = usize(_.start_offset);
        const e = usize(_.end_offset);
        if (s >= source.len || e <= s) return "";
        const clamped_e = if (e > source.len) source.len else e;
        return source[s..clamped_e];
    }

    /// Checks structural equality between two spans.
    pub fn eql(other: Span): bool {
        return _.start_line == other.start_line &&
            _.start_col == other.start_col &&
            _.start_offset == other.start_offset &&
            _.end_line == other.end_line &&
            _.end_col == other.end_col &&
            _.end_offset == other.end_offset;
    }

    /// Formats the span as `line:col-line:col`.
    pub fn formatAlloc(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{d}:{d}-{d}:{d}", .{
            _.start_line,
            _.start_col,
            _.end_line,
            _.end_col,
        });
    }
}

/// An enum describing all MiniJinja 3.1.0 error kinds.
/// Mirrors `minijinja::ErrorKind`.
pub enum ErrorKind {
    /// A non primitive value was encountered where one was expected.
    NonPrimitive,
    /// A value is not valid for a key in a map.
    NonKey,
    /// An invalid operation was attempted.
    InvalidOperation,
    /// The template has a syntax error.
    SyntaxError,
    /// A template was not found.
    TemplateNotFound,
    /// Too many arguments were passed to a function.
    TooManyArguments,
    /// An expected argument was missing.
    MissingArgument,
    /// A filter is unknown.
    UnknownFilter,
    /// A test is unknown.
    UnknownTest,
    /// A function is unknown.
    UnknownFunction,
    /// An unknown method was called.
    UnknownMethod,
    /// A bad escape sequence in a string was encountered.
    BadEscape,
    /// An operation on an undefined value was attempted.
    UndefinedError,
    /// Not able to serialize this value.
    BadSerialization,
    /// Not able to deserialize this value.
    CannotDeserialize,
    /// An error happened in an include.
    BadInclude,
    /// An error happened in a super block or block evaluation.
    EvalBlock,
    /// Unable to unpack a value.
    CannotUnpack,
    /// Failed writing output.
    WriteFailure,
    /// Engine ran out of fuel.
    OutOfFuel,
    /// Invalid custom delimiters.
    InvalidDelimiter,
    /// An unknown block was called.
    UnknownBlock,
    /// An undeclared variable was referenced.
    UndeclaredVariable,
    /// Bad number of arguments passed to a callable.
    BadNumberOfArguments,
    /// Invalid macro name.
    InvalidMacroName,
    /// Bad call target.
    BadCall,
    /// Invalid state encountered.
    InvalidState,
    /// Internal engine error.
    InternalError,

    /// Returns the human-readable description of the error kind.
    pub fn description(): []const u8 {
        switch (_) {
            .NonPrimitive => return "not a primitive",
            .NonKey => return "not a key type",
            .InvalidOperation => return "invalid operation",
            .SyntaxError => return "syntax error",
            .TemplateNotFound => return "template not found",
            .TooManyArguments => return "too many arguments",
            .MissingArgument => return "missing argument",
            .UnknownFilter => return "unknown filter",
            .UnknownFunction => return "unknown function",
            .UnknownTest => return "unknown test",
            .UnknownMethod => return "unknown method",
            .BadEscape => return "bad string escape",
            .UndefinedError => return "undefined value",
            .BadSerialization => return "could not serialize to value",
            .CannotDeserialize => return "could not deserialize",
            .BadInclude => return "could not render include",
            .EvalBlock => return "could not render block",
            .CannotUnpack => return "not a sequence",
            .WriteFailure => return "failed to write output",
            .OutOfFuel => return "engine ran out of fuel",
            .InvalidDelimiter => return "invalid delimiter",
            .UnknownBlock => return "unknown block",
            .UndeclaredVariable => return "undeclared variable",
            .BadNumberOfArguments => return "bad number of arguments",
            .InvalidMacroName => return "invalid macro name",
            .BadCall => return "invalid call",
            .InvalidState => return "invalid state",
            .InternalError => return "internal error",
        }
    }

    /// Returns the canonical variant name string (e.g. `"SyntaxError"`).
    pub fn variantName(): []const u8 {
        switch (_) {
            .NonPrimitive => return "NonPrimitive",
            .NonKey => return "NonKey",
            .InvalidOperation => return "InvalidOperation",
            .SyntaxError => return "SyntaxError",
            .TemplateNotFound => return "TemplateNotFound",
            .TooManyArguments => return "TooManyArguments",
            .MissingArgument => return "MissingArgument",
            .UnknownFilter => return "UnknownFilter",
            .UnknownFunction => return "UnknownFunction",
            .UnknownTest => return "UnknownTest",
            .UnknownMethod => return "UnknownMethod",
            .BadEscape => return "BadEscape",
            .UndefinedError => return "UndefinedError",
            .BadSerialization => return "BadSerialization",
            .CannotDeserialize => return "CannotDeserialize",
            .BadInclude => return "BadInclude",
            .EvalBlock => return "EvalBlock",
            .CannotUnpack => return "CannotUnpack",
            .WriteFailure => return "WriteFailure",
            .OutOfFuel => return "OutOfFuel",
            .InvalidDelimiter => return "InvalidDelimiter",
            .UnknownBlock => return "UnknownBlock",
            .UndeclaredVariable => return "UndeclaredVariable",
            .BadNumberOfArguments => return "BadNumberOfArguments",
            .InvalidMacroName => return "InvalidMacroName",
            .BadCall => return "BadCall",
            .InvalidState => return "InvalidState",
            .InternalError => return "InternalError",
        }
    }

    /// Returns `true` if this error kind is recoverable or user-caused at runtime.
    pub fn isRuntimeError(): bool {
        switch (_) {
            .SyntaxError, .InvalidDelimiter, .BadEscape => return false,
            else => return true,
        }
    }

    /// Returns `true` if this error kind is related to undefined variable handling.
    pub fn isUndefinedError(): bool {
        return _ == ErrorKind.UndefinedError || _ == ErrorKind.UndeclaredVariable;
    }
}

/// Captures diagnostic context attached to a template error when debug mode is enabled.
pub struct DebugInfo {
    template_source: ([]const u8)? = null,
    referenced_locals: ManagedVec<DebugLocal> = ManagedVec<DebugLocal>.init(std.heap.page_allocator),
    owned_source: bool = false,

    /// Creates an empty `DebugInfo`.
    pub static fn empty(): DebugInfo {
        return DebugInfo{};
    }

    /// Creates a `DebugInfo` referencing an existing source slice.
    pub static fn fromSource(src: []const u8): DebugInfo {
        return DebugInfo{
            template_source: src,
            referenced_locals: ManagedVec<DebugLocal>.init(std.heap.page_allocator),
            owned_source: false,
        };
    }

    /// Creates a `DebugInfo` owning a duplicated copy of `src`.
    pub static fn fromSourceOwned(alloc: std.mem.Allocator, src: []const u8): DebugInfo! {
        const copy = unsafe { alloc.dupe(u8, src) }?;
        return DebugInfo{
            template_source: copy,
            referenced_locals: ManagedVec<DebugLocal>.init(alloc),
            owned_source: true,
        };
    }

    /// Records a referenced local variable name and formatted value representation.
    pub fn addLocal(*_, alloc: std.mem.Allocator, name: []const u8, value_repr: []const u8)! {
        const name_copy = unsafe { alloc.dupe(u8, name) }?;
        errdefer { unsafe { alloc.free(name_copy); } }
        const val_copy = unsafe { alloc.dupe(u8, value_repr) }?;
        errdefer { unsafe { alloc.free(val_copy); } }
        if (_.referenced_locals.buf.len == 0) _.referenced_locals.alloc = alloc;
        _.referenced_locals.push(DebugLocal{
            name: name_copy,
            value_repr: val_copy,
        })?;
    }

    /// Returns the source string if attached.
    pub fn source(): ([]const u8)? {
        return _.template_source;
    }

    /// Returns the number of recorded local variables.
    pub fn localCount(): usize {
        return _.referenced_locals.items.len;
    }

    /// Clones this `DebugInfo` using `alloc`.
    pub fn clone(alloc: std.mem.Allocator): DebugInfo! {
        let out = DebugInfo{};
        if (src := _.template_source) {
            out.template_source = unsafe { alloc.dupe(u8, src) }?;
            out.owned_source = true;
        }
        let i: usize = 0;
        while (i < _.referenced_locals.items.len) : (i += 1) {
            const loc = _.referenced_locals.items[i];
            out.addLocal(alloc, loc.name, loc.value_repr)?;
        }
        return out;
    }

    /// Releases heap memory owned by this `DebugInfo`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned_source) {
            if (src := _.template_source) {
                unsafe { alloc.free(src); }
            }
        }
        let i: usize = 0;
        while (i < _.referenced_locals.items.len) : (i += 1) {
            unsafe { alloc.free(_.referenced_locals.items[i].name); }
            unsafe { alloc.free(_.referenced_locals.items[i].value_repr); }
        }
        _.referenced_locals.deinit();
        _.template_source = null;
        _.owned_source = false;
    }
}

/// A single local variable snapshot captured in `DebugInfo`.
pub struct DebugLocal {
    name: []const u8 = "",
    value_repr: []const u8 = "",
}

/// Tracks the origin of an undefined value for richer error messages.
pub struct UndefinedOrigin {
    name: []const u8 = "",
    owned: bool = false,

    pub static fn borrowed(name: []const u8): UndefinedOrigin {
        return UndefinedOrigin{ name: name, owned: false };
    }

    pub static fn dupe(alloc: std.mem.Allocator, name: []const u8): UndefinedOrigin! {
        const copy = unsafe { alloc.dupe(u8, name) }?;
        return UndefinedOrigin{ name: copy, owned: true };
    }

    pub fn clone(alloc: std.mem.Allocator): UndefinedOrigin! {
        return UndefinedOrigin.dupe(alloc, _.name);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.name.len > 0) {
            unsafe { alloc.free(_.name); }
        }
        _.name = "";
        _.owned = false;
    }
}

/// Represents a rich MiniJinja template error with kind, detail message, template name,
/// line number, optional source span, optional debug info, and optional cause chain.
/// Mirrors `minijinja::Error`.
pub struct MjError {
    kind_val: ErrorKind = ErrorKind.InvalidOperation,
    detail_val: ([]const u8)? = null,
    detail_owned: bool = false,
    name_val: ([]const u8)? = null,
    name_owned: bool = false,
    lineno: usize = 0,
    span_val: Span? = null,
    debug_info_val: DebugInfo? = null,
    undefined_origin: UndefinedOrigin? = null,
    source_err: *MjError?! = null,

    /// Creates a new `MjError` with the given kind and borrowed static detail string.
    pub static fn new(err_kind: ErrorKind, err_detail: []const u8): MjError {
        return MjError{
            kind_val: err_kind,
            detail_val: if (err_detail.len > 0) err_detail else null,
            detail_owned: false,
        };
    }

    /// Creates a new `MjError` with only a kind and no extra detail message.
    pub static fn newNotFound(tpl_name: []const u8): MjError {
        return MjError{
            kind_val: ErrorKind.TemplateNotFound,
            detail_val: if (tpl_name.len > 0) tpl_name else null,
            detail_owned: false,
        };
    }

    /// Creates a new `MjError` with an allocated copy of `err_detail`.
    pub static fn newOwned(alloc: std.mem.Allocator, err_kind: ErrorKind, err_detail: []const u8): !MjError {
        if (err_detail.len == 0) {
            return MjError{ kind_val: err_kind };
        }
        const copy = unsafe { alloc.dupe(u8, err_detail) }?;
        return MjError{
            kind_val: err_kind,
            detail_val: copy,
            detail_owned: true,
        };
    }

    /// Creates a formatted `MjError` using `std.fmt.allocPrint`.
    pub static fn newFmt(
        alloc: std.mem.Allocator,
        err_kind: ErrorKind,
        comptime fmt: []const u8,
        args: auto,
    ): !MjError {
        const msg = std.fmt.allocPrint(alloc, fmt, args)?;
        return MjError{
            kind_val: err_kind,
            detail_val: msg,
            detail_owned: true,
        };
    }

    /// Creates a syntax error with span and detail message.
    pub static fn syntaxError(err_detail: []const u8, err_span: Span): MjError {
        let e = MjError.new(ErrorKind.SyntaxError, err_detail);
        e.span_val = err_span;
        e.lineno = usize(err_span.start_line);
        return e;
    }

    /// Creates an owned syntax error with span and formatted detail.
    pub static fn syntaxErrorOwned(
        alloc: std.mem.Allocator,
        err_detail: []const u8,
        err_span: Span,
    ): !MjError {
        let e = MjError.newOwned(alloc, ErrorKind.SyntaxError, err_detail)?;
        e.span_val = err_span;
        e.lineno = usize(err_span.start_line);
        return e;
    }

    /// Creates an `InvalidOperation` error.
    pub static fn invalidOperation(err_detail: []const u8): MjError {
        return MjError.new(ErrorKind.InvalidOperation, err_detail);
    }

    /// Creates an `UndefinedError` error.
    pub static fn undefinedError(err_detail: []const u8): MjError {
        return MjError.new(ErrorKind.UndefinedError, err_detail);
    }

    /// Creates an `OutOfFuel` error.
    pub static fn outOfFuel(): MjError {
        return MjError.new(ErrorKind.OutOfFuel, "engine ran out of fuel");
    }

    /// Creates a `MissingArgument` error.
    pub static fn missingArgument(err_detail: []const u8): MjError {
        return MjError.new(ErrorKind.MissingArgument, err_detail);
    }

    /// Creates a `TooManyArguments` error.
    pub static fn tooManyArguments(err_detail: []const u8): MjError {
        return MjError.new(ErrorKind.TooManyArguments, err_detail);
    }

    /// Creates an `UnknownFilter` error.
    pub static fn unknownFilter(alloc: std.mem.Allocator, sym_name: []const u8): !MjError {
        return MjError.newFmt(alloc, ErrorKind.UnknownFilter, "filter '{s}' is unknown", .{sym_name});
    }

    /// Creates an `UnknownTest` error.
    pub static fn unknownTest(alloc: std.mem.Allocator, sym_name: []const u8): !MjError {
        return MjError.newFmt(alloc, ErrorKind.UnknownTest, "test '{s}' is unknown", .{sym_name});
    }

    /// Creates an `UnknownFunction` error.
    pub static fn unknownFunction(alloc: std.mem.Allocator, sym_name: []const u8): !MjError {
        return MjError.newFmt(alloc, ErrorKind.UnknownFunction, "function '{s}' is unknown", .{sym_name});
    }

    /// Creates an `UnknownMethod` error.
    pub static fn unknownMethod(alloc: std.mem.Allocator, obj_type: []const u8, method: []const u8): !MjError {
        return MjError.newFmt(alloc, ErrorKind.UnknownMethod, "{s} has no method named '{s}'", .{ obj_type, method });
    }

    /// Creates an `UnknownBlock` error.
    pub static fn unknownBlock(alloc: std.mem.Allocator, blk_name: []const u8): !MjError {
        return MjError.newFmt(alloc, ErrorKind.UnknownBlock, "block '{s}' not found", .{blk_name});
    }

    /// Creates a `TemplateNotFound` error.
    pub static fn templateNotFound(alloc: std.mem.Allocator, tpl_name: []const u8): !MjError {
        return MjError.newFmt(alloc, ErrorKind.TemplateNotFound, "template '{s}' does not exist", .{tpl_name});
    }

    /// Returns the `ErrorKind` of this error.
    pub fn kind(): ErrorKind {
        return _.kind_val;
    }

    /// Returns the detail message, if any.
    pub fn detail(): ([]const u8)? {
        return _.detail_val;
    }

    /// Returns the template name where the error occurred, if known.
    pub fn name(): ([]const u8)? {
        return _.name_val;
    }

    /// Returns the 1-based line number where the error occurred, if known.
    pub fn line(): usize? {
        if (_.lineno > 0) return _.lineno;
        if (sp := _.span_val) {
            if (sp.start_line > 0) return usize(sp.start_line);
        }
        return null;
    }

    /// Returns the source span if available.
    pub fn span(): Span? {
        return _.span_val;
    }

    /// Returns the byte offset range `(start, end)` if a span is present.
    pub fn range(): ([2]usize)? {
        if (sp := _.span_val) {
            return [usize(sp.start_offset), usize(sp.end_offset)];
        }
        return null;
    }

    /// Returns the template source from attached `DebugInfo`, if available.
    pub fn templateSource(): ([]const u8)? {
        if (info := _.debug_info_val) {
            return info.source();
        }
        return null;
    }

    /// Sets the template name and line number (borrowing `tpl_name`).
    pub fn setFilenameAndLine(*_, tpl_name: []const u8, line_num: usize) {
        if (!_.name_owned) {
            _.name_val = tpl_name;
        }
        if (_.lineno == 0) {
            _.lineno = line_num;
        }
    }

    /// Sets the template name (owned copy) and line number.
    pub fn setFilenameAndLineOwned(*_, alloc: std.mem.Allocator, tpl_name: []const u8, line_num: usize)! {
        if (_.name_owned) {
            if (old := _.name_val) {
                unsafe { alloc.free(old); }
            }
        }
        _.name_val = unsafe { alloc.dupe(u8, tpl_name) }?;
        _.name_owned = true;
        if (_.lineno == 0) {
            _.lineno = line_num;
        }
    }

    /// Sets the template name and span (borrowing `tpl_name`).
    pub fn setFilenameAndSpan(*_, tpl_name: []const u8, err_span: Span) {
        if (!_.name_owned) {
            _.name_val = tpl_name;
        }
        _.span_val = err_span;
        _.lineno = usize(err_span.start_line);
    }

    /// Sets the template name (owned copy) and span.
    pub fn setFilenameAndSpanOwned(*_, alloc: std.mem.Allocator, tpl_name: []const u8, err_span: Span)! {
        if (_.name_owned) {
            if (old := _.name_val) {
                unsafe { alloc.free(old); }
            }
        }
        _.name_val = unsafe { alloc.dupe(u8, tpl_name) }?;
        _.name_owned = true;
        _.span_val = err_span;
        _.lineno = usize(err_span.start_line);
    }

    /// Sets the detail string to an owned copy.
    pub fn setDetailOwned(*_, alloc: std.mem.Allocator, err_detail: []const u8)! {
        if (_.detail_owned) {
            if (old := _.detail_val) {
                unsafe { alloc.free(old); }
            }
        }
        _.detail_val = unsafe { alloc.dupe(u8, err_detail) }?;
        _.detail_owned = true;
    }

    /// Attaches a `DebugInfo` payload to this error.
    pub fn attachDebugInfo(*_, info: DebugInfo) {
        _.debug_info_val = info;
    }

    /// Attaches basic debug info (template name + source) if not already present.
    pub fn attachBasicDebugInfo(*_, alloc: std.mem.Allocator, tpl_name: []const u8, tpl_source: []const u8)! {
        if (_.name_val == null) {
            _.setFilenameAndLineOwned(alloc, tpl_name, _.lineno)?;
        }
        if (_.debug_info_val == null) {
            _.debug_info_val = DebugInfo.fromSourceOwned(alloc, tpl_source)?;
        }
    }

    /// Attaches a chained source cause error (takes heap ownership of `cause`).
    pub fn setSource(*_, alloc: std.mem.Allocator, cause: MjError)! {
        let ptr = unsafe { alloc.create(MjError) }?;
        ptr.* = cause;
        _.source_err = ptr;
    }

    /// Returns a pointer to the underlying cause error, if any.
    pub fn source(): *MjError?! {
        return _.source_err;
    }

    /// Formats a concise one-line error string (`kind: detail (in name:line)`).
    pub fn toStringAlloc(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);

        buf.appendSlice(_.kind_val.description())?;
        if (det := _.detail_val) {
            if (det.len > 0) {
                buf.appendSlice(": ")?;
                buf.appendSlice(det)?;
            }
        }
        if (nm := _.name_val) {
            buf.appendSlice(" (in ")?;
            buf.appendSlice(nm)?;
            if (ln := _.line()) {
                const ln_str = std.fmt.allocPrint(alloc, ":{d}", .{ln})?;
                defer { unsafe { alloc.free(ln_str); } }
                buf.appendSlice(ln_str)?;
            }
            buf.appendByte(')')?;
        } else if (ln := _.line()) {
            const ln_str = std.fmt.allocPrint(alloc, " (at line {d})", .{ln})?;
            defer { unsafe { alloc.free(ln_str); } }
            buf.appendSlice(ln_str)?;
        }
        return buf.toOwnedSlice();
    }

    /// Formats a detailed multi-line display string including source snippet and locals if available.
    pub fn displayDetailedAlloc(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);

        const head = _.toStringAlloc(alloc)?;
        defer { unsafe { alloc.free(head); } }
        buf.appendSlice(head)?;

        if (info := _.debug_info_val) {
            if (src := info.source()) {
                if (ln := _.line()) {
                    buf.appendSlice("\n")?;
                    appendSourceExcerpt(alloc, *buf, src, ln, _.span_val)?;
                }
            }
            if (info.referenced_locals.items.len > 0) {
                buf.appendSlice("\nreferenced variables:")?;
                let i: usize = 0;
                while (i < info.referenced_locals.items.len) : (i += 1) {
                    const loc = info.referenced_locals.items[i];
                    buf.appendSlice("\n    ")?;
                    buf.appendSlice(loc.name)?;
                    buf.appendSlice(": ")?;
                    buf.appendSlice(loc.value_repr)?;
                }
            }
        }

        if (_.source_err != null) {
            unsafe {
                const cause_ptr = _.source_err.?;
                const cause_str = cause_ptr.toStringAlloc(alloc)?;
                defer { unsafe { alloc.free(cause_str); } }
                buf.appendSlice("\ncaused by: ")?;
                buf.appendSlice(cause_str)?;
            }
        }

        return buf.toOwnedSlice();
    }

    /// Deep-clones this error using `alloc`.
    pub fn clone(alloc: std.mem.Allocator): !MjError {
        let out = MjError{
            kind_val: _.kind_val,
            lineno: _.lineno,
            span_val: _.span_val,
        };
        errdefer out.deinit(alloc);
        if (det := _.detail_val) {
            out.detail_val = unsafe { alloc.dupe(u8, det) }?;
            out.detail_owned = true;
        }
        if (nm := _.name_val) {
            out.name_val = unsafe { alloc.dupe(u8, nm) }?;
            out.name_owned = true;
        }
        if (info := _.debug_info_val) {
            out.debug_info_val = info.clone(alloc)?;
        }
        if (orig := _.undefined_origin) {
            out.undefined_origin = orig.clone(alloc)?;
        }
        if (_.source_err != null) {
            unsafe {
                const cloned_cause = _.source_err.?.clone(alloc)?;
                out.setSource(alloc, cloned_cause)?;
            }
        }
        return out;
    }

    /// Frees all heap-owned strings, debug info, and chained causes.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.detail_owned) {
            if (det := _.detail_val) {
                unsafe { alloc.free(det); }
            }
        }
        if (_.name_owned) {
            if (nm := _.name_val) {
                unsafe { alloc.free(nm); }
            }
        }
        if (_.debug_info_val != null) {
            let info = _.debug_info_val.?;
            info.deinit(alloc);
            _.debug_info_val = null;
        }
        if (_.undefined_origin != null) {
            let orig = _.undefined_origin.?;
            orig.deinit(alloc);
            _.undefined_origin = null;
        }
        if (_.source_err != null) {
            unsafe {
                const ptr = _.source_err.?;
                ptr.deinit(alloc);
                unsafe { alloc.destroy(ptr); }
            }
            _.source_err = null;
        }
        _.detail_val = null;
        _.detail_owned = false;
        _.name_val = null;
        _.name_owned = false;
    }
}

/// Appends a formatted source code excerpt centered around `target_line` (1-based).
pub fn appendSourceExcerpt(
    alloc: std.mem.Allocator,
    buf: *OwnedBytes,
    source: []const u8,
    target_line: usize,
    span_opt: Span?,
)! {
    const start_line: usize = if (target_line > 2) target_line - 2 else 1;
    const end_line: usize = target_line + 2;

    let cur_line: usize = 1;
    let pos: usize = 0;
    while (pos <= source.len && cur_line <= end_line) {
        let line_end = pos;
        while (line_end < source.len && source[line_end] != '\n') : (line_end += 1) {}
        let content_end = line_end;
        if (content_end > pos && source[content_end - 1] == '\r') {
            content_end -= 1;
        }
        if (cur_line >= start_line && cur_line <= end_line) {
            const marker: []const u8 = if (cur_line == target_line) " > " else "   ";
            const line_str = std.fmt.allocPrint(alloc, "{s}{d: >4} | {s}\n", .{
                marker,
                cur_line,
                source[pos..content_end],
            })?;
            defer { unsafe { alloc.free(line_str); } }
            buf.appendSlice(line_str)?;

            if (cur_line == target_line) {
                if (sp := span_opt) {
                    if (sp.start_line == u32(target_line)) {
                        buf.appendSlice("        | ")?;
                        let c: usize = 0;
                        while (c < usize(sp.start_col)) : (c += 1) {
                            buf.appendByte(' ')?;
                        }
                        let width: usize = 1;
                        if (sp.end_line == sp.start_line && sp.end_col > sp.start_col) {
                            width = usize(sp.end_col - sp.start_col);
                        }
                        let w: usize = 0;
                        while (w < width) : (w += 1) {
                            buf.appendByte('^')?;
                        }
                        buf.appendByte('\n')?;
                    }
                }
            }
        }
        if (line_end >= source.len) break;
        pos = line_end + 1;
        cur_line += 1;
    }
}

/// Checks if two errors have matching kind and optional detail string.
pub fn errorsMatch(a: MjError, b: MjError): bool {
    if (a.kind_val != b.kind_val) return false;
    if (ad := a.detail_val) {
        if (bd := b.detail_val) {
            return bytesEq(ad, bd);
        }
        return false;
    }
    return b.detail_val == null;
}

/// Generic result type pairing a value `T` with a rich MiniJinja `MjError`.
pub fn Result(comptime T: type): type {
    return union(enum) {
        Ok: T,
        Err: MjError,

        pub fn isOk(): bool {
            switch (_) {
                .Ok => return true,
                .Err => return false,
            }
        }

        pub fn isErr(): bool {
            return !_.isOk();
        }

        pub fn unwrap(): T {
            switch (_) {
                .Ok v => return v,
                .Err => @panic("called unwrap() on MiniJinja Result.Err"),
            }
        }

        pub fn unwrapErr(): MjError {
            switch (_) {
                .Ok => @panic("called unwrapErr() on MiniJinja Result.Ok"),
                .Err e => return e,
            }
        }
    };
}

/// Result type for fallible operations that return nothing on success.
pub const UnitResult = union(enum) {
    Ok: u8,
    Err: MjError,

    pub static fn ok(): UnitResult {
        return UnitResult{ .Ok = 0 };
    }

    pub static fn err(e: MjError): UnitResult {
        return UnitResult{ .Err = e };
    }

    pub fn isOk(): bool {
        switch (_) {
            .Ok => return true,
            .Err => return false,
        }
    }

    pub fn isErr(): bool {
        return !_.isOk();
    }

    pub fn unwrapErr(): MjError {
        switch (_) {
            .Ok => @panic("called unwrapErr() on UnitResult.Ok"),
            .Err e => return e,
        }
    }
};
