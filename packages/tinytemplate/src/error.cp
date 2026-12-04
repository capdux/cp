// Source: crates.io/tinytemplate (https://github.com/bheisler/TinyTemplate)
// Error types and source location diagnostics for TinyTemplate (1:1 parity with `error.rs`).

import { writeStr, writeU64 } from "cap:fmt";

/// Enum representing the category of error that TinyTemplate can encounter.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TinyErrorKind {
    /// No error (sentinel for default-initialized error slots).
    None,
    /// Template syntax or structural parse error with line and column numbers.
    ParseError,
    /// Runtime template rendering error (missing path, non-iterable value, etc.).
    RenderError,
    /// Context serialization/conversion error.
    SerdeError,
    /// Generic message error (e.g., unknown top-level template or unprintable value).
    GenericError,
    /// Output formatting or buffer capacity error.
    StdFormatError,
    /// Error propagated from a `{{ call sub_template with path }}` invocation.
    CalledTemplateError,
    /// Error propagated from a custom `{ value | formatter }` invocation.
    CalledFormatterError,
}

/// 1-based line and 0-based column offset within a template source string.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct SourceOffset {
    /// 1-based line number where the error occurred.
    pub line: usize = 1,
    /// 0-based column offset within the line.
    pub column: usize = 0,
}

/// Computes the `(line, column)` location of `byte_offset` within `source`.
/// Mirrors `tinytemplate::error::get_offset`.
pub fn getOffset(source: []const u8, byte_offset: usize): SourceOffset {
    const limit = if (byte_offset <= source.len) byte_offset else source.len;
    let line: usize = 1;
    let column: usize = 0;
    let i: usize = 0;
    while (i < limit) : (i += 1) {
        if (source[i] == ('\n' as u8)) {
            line += 1;
            column = 0;
        } else {
            column += 1;
        }
    }
    return SourceOffset{
        line: line,
        column: column,
    };
}

/// Structured error value returned by TinyTemplate compilation and rendering operations.
/// Mirrors `tinytemplate::error::Error`.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct TinyError {
    /// Discriminant identifying the error variant.
    pub kind: TinyErrorKind = TinyErrorKind.None,
    /// Human-readable error reason message.
    pub msg: []const u8 = "",
    /// Name of the called sub-template or formatter (for `CalledTemplateError` / `CalledFormatterError`).
    pub name: []const u8 = "",
    /// 1-based source line number (0 if not applicable).
    pub line: usize = 0,
    /// 0-based source column number (0 if not applicable).
    pub column: usize = 0,
    /// Nested error kind when wrapping a called template or formatter failure.
    pub inner_kind: TinyErrorKind = TinyErrorKind.None,

    /// Returns true if this value represents an error (`kind != TinyErrorKind.None`).
    pub fn isErr(): bool {
        return _.kind != TinyErrorKind.None;
    }

    /// Formats a full human-readable diagnostic message into `out`, returning bytes written.
    pub fn formatInto(out: []u8): usize {
        let pos: usize = 0;
        if (_.kind == TinyErrorKind.ParseError) {
            pos = appendClipped(out, pos, "Failed to parse the template (line ");
            pos = appendUsizeClipped(out, pos, _.line);
            pos = appendClipped(out, pos, ", column ");
            pos = appendUsizeClipped(out, pos, _.column);
            pos = appendClipped(out, pos, "). Reason: ");
            pos = appendClipped(out, pos, _.msg);
            return pos;
        }
        if (_.kind == TinyErrorKind.RenderError) {
            pos = appendClipped(out, pos, "Encountered rendering error on line ");
            pos = appendUsizeClipped(out, pos, _.line);
            pos = appendClipped(out, pos, ", column ");
            pos = appendUsizeClipped(out, pos, _.column);
            pos = appendClipped(out, pos, ". Reason: ");
            pos = appendClipped(out, pos, _.msg);
            return pos;
        }
        if (_.kind == TinyErrorKind.SerdeError) {
            pos = appendClipped(out, pos, "Unexpected serde error while converting the context. Error: ");
            pos = appendClipped(out, pos, _.msg);
            return pos;
        }
        if (_.kind == TinyErrorKind.GenericError) {
            return appendClipped(out, pos, _.msg);
        }
        if (_.kind == TinyErrorKind.StdFormatError) {
            pos = appendClipped(out, pos, "Unexpected formatting error: ");
            pos = appendClipped(out, pos, _.msg);
            return pos;
        }
        if (_.kind == TinyErrorKind.CalledTemplateError) {
            pos = appendClipped(out, pos, "Call to sub-template \"");
            pos = appendClipped(out, pos, _.name);
            pos = appendClipped(out, pos, "\" on line ");
            pos = appendUsizeClipped(out, pos, _.line);
            pos = appendClipped(out, pos, ", column ");
            pos = appendUsizeClipped(out, pos, _.column);
            pos = appendClipped(out, pos, " failed. Reason: ");
            pos = appendClipped(out, pos, _.msg);
            return pos;
        }
        if (_.kind == TinyErrorKind.CalledFormatterError) {
            pos = appendClipped(out, pos, "Call to value formatter \"");
            pos = appendClipped(out, pos, _.name);
            pos = appendClipped(out, pos, "\" on line ");
            pos = appendUsizeClipped(out, pos, _.line);
            pos = appendClipped(out, pos, ", column ");
            pos = appendUsizeClipped(out, pos, _.column);
            pos = appendClipped(out, pos, " failed. Reason: ");
            pos = appendClipped(out, pos, _.msg);
            return pos;
        }
        return 0;
    }
}

/// Trait providing Rust `std::error::Error::description` / `fmt::Display` parity.
pub trait TinyErrorDisplay {
    /// Returns a short static description for the error variant.
    pub fn description(): []const u8;
}

@cfg(FEATURE_STD)
impl TinyErrorDisplay for TinyError {
    pub fn description(): []const u8 {
        if (_.kind == TinyErrorKind.ParseError) return "ParseError";
        if (_.kind == TinyErrorKind.RenderError) return "RenderError";
        if (_.kind == TinyErrorKind.SerdeError) return "SerdeError";
        if (_.kind == TinyErrorKind.GenericError) return _.msg;
        if (_.kind == TinyErrorKind.StdFormatError) return "StdFormatError";
        if (_.kind == TinyErrorKind.CalledTemplateError) return "CalledTemplateError";
        if (_.kind == TinyErrorKind.CalledFormatterError) return "CalledFormatterError";
        return "Ok";
    }
}

@cfg(!FEATURE_STD)
impl TinyErrorDisplay for TinyError {
    pub fn description(): []const u8 {
        if (_.kind == TinyErrorKind.ParseError) return "ParseError";
        if (_.kind == TinyErrorKind.RenderError) return "RenderError";
        if (_.kind == TinyErrorKind.SerdeError) return "SerdeError";
        if (_.kind == TinyErrorKind.GenericError) return _.msg;
        if (_.kind == TinyErrorKind.StdFormatError) return "StdFormatError";
        if (_.kind == TinyErrorKind.CalledTemplateError) return "CalledTemplateError";
        if (_.kind == TinyErrorKind.CalledFormatterError) return "CalledFormatterError";
        return "Ok";
    }
}

fn appendClipped(out: []u8, pos: usize, data: []const u8): usize {
    if (pos >= out.len) {
        return pos;
    }
    const avail = out.len - pos;
    const to_copy = if (data.len <= avail) data.len else avail;
    return writeStr(data[0..to_copy], out, pos);
}

fn appendUsizeClipped(out: []u8, pos: usize, n: usize): usize {
    let tmp: [32]u8 = undefined;
    const written = writeU64(n as u64, tmp[0..32], 0);
    return appendClipped(out, pos, tmp[0..written]);
}

/// Constructs a `TinyErrorKind.ParseError` at `byte_offset` in `source`.
pub fn makeParseError(source: []const u8, byte_offset: usize, msg: []const u8): TinyError {
    const off = getOffset(source, byte_offset);
    return TinyError{
        kind: TinyErrorKind.ParseError,
        msg: msg,
        name: "",
        line: off.line,
        column: off.column,
        inner_kind: TinyErrorKind.None,
    };
}

/// Constructs a `TinyErrorKind.RenderError` at `byte_offset` in `source`.
pub fn makeRenderError(source: []const u8, byte_offset: usize, msg: []const u8): TinyError {
    const off = getOffset(source, byte_offset);
    return TinyError{
        kind: TinyErrorKind.RenderError,
        msg: msg,
        name: "",
        line: off.line,
        column: off.column,
        inner_kind: TinyErrorKind.None,
    };
}

/// Constructs a `TinyErrorKind.GenericError` with message `msg`.
pub fn makeGenericError(msg: []const u8): TinyError {
    return TinyError{
        kind: TinyErrorKind.GenericError,
        msg: msg,
        name: "",
        line: 0,
        column: 0,
        inner_kind: TinyErrorKind.None,
    };
}

/// Constructs a `TinyErrorKind.StdFormatError` for buffer overflow or formatting failure.
pub fn makeFormatError(msg: []const u8): TinyError {
    return TinyError{
        kind: TinyErrorKind.StdFormatError,
        msg: msg,
        name: "",
        line: 0,
        column: 0,
        inner_kind: TinyErrorKind.None,
    };
}

/// Error produced when a lookup step cannot be found in the current context object.
pub fn lookupError(source: []const u8, step_offset: usize): TinyError {
    return makeRenderError(source, step_offset, "Failed to find value in context path.");
}

/// Error produced when a value cannot be evaluated for truthiness.
pub fn truthinessError(source: []const u8, step_offset: usize): TinyError {
    return makeRenderError(source, step_offset, "Path produced a value which could not be checked for truthiness.");
}

/// Error produced when attempting to print an array or object value directly.
pub fn unprintableError(): TinyError {
    return makeGenericError("Expected a printable value but found array or object.");
}

/// Error produced when a `{{ for ... }}` loop targets a non-array value.
pub fn notIterableError(source: []const u8, step_offset: usize): TinyError {
    return makeRenderError(source, step_offset, "Expected an array for path but found a non-iterable value.");
}

/// Error produced when `{{ call name with path }}` references an unregistered template.
pub fn unknownTemplateError(source: []const u8, name_offset: usize): TinyError {
    return makeRenderError(source, name_offset, "Tried to call an unknown template.");
}

/// Error produced when `{ path | name }` references an unregistered formatter.
pub fn unknownFormatterError(source: []const u8, name_offset: usize): TinyError {
    return makeRenderError(source, name_offset, "Tried to call an unknown formatter.");
}

/// Wraps an error returned while rendering a sub-template via `{{ call ... }}`.
pub fn calledTemplateError(
    source: []const u8,
    template_name: []const u8,
    name_offset: usize,
    inner: TinyError,
): TinyError {
    const off = getOffset(source, name_offset);
    return TinyError{
        kind: TinyErrorKind.CalledTemplateError,
        msg: inner.msg,
        name: template_name,
        line: off.line,
        column: off.column,
        inner_kind: inner.kind,
    };
}

/// Wraps an error returned while invoking a custom value formatter.
pub fn calledFormatterError(
    source: []const u8,
    formatter_name: []const u8,
    name_offset: usize,
    inner: TinyError,
): TinyError {
    const off = getOffset(source, name_offset);
    return TinyError{
        kind: TinyErrorKind.CalledFormatterError,
        msg: inner.msg,
        name: formatter_name,
        line: off.line,
        column: off.column,
        inner_kind: inner.kind,
    };
}
