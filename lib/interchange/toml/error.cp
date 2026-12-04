// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml_parser::error` (`ParseError`, `Expected`, `ErrorSink`, `VecErrorSink`, `NullErrorSink`, `TomlError`).

const std = @import("std");
import { TomlSpan, SpanLineCol } from "./spanned.cp";
import { SourceSpan, Source } from "./source.cp";

/// Compile-time feature gate for `toml_parser` error reporting and recovery sinks.
const FEATURE_TOML_PARSER_ERROR: bool = true;

/// Expected syntax element discriminant mirroring `toml_parser::Expected`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ExpectedKind: u8 {
    /// A specific literal token or punctuation (e.g. `=`, `]`, `}`).
    Literal = 0,
    /// A human-readable grammatical description (e.g. `key`, `value`, `newline`).
    Description = 1,
}

/// An expected token or grammatical construct attached to a `ParseError`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Expected {
    /// Whether `text` is a literal or a description.
    pub kind: ExpectedKind = .Description,
    /// Literal token or grammatical description text.
    pub text: []const u8 = "",

    /// Creates a literal expectation (rendered in backticks/quotes).
    pub static fn literal(lit: []const u8): Expected {
        return Expected{ kind: .Literal, text: lit };
    }

    /// Creates a descriptive expectation (e.g. `"key"`, `"string"`, `"integer"`).
    pub static fn description(desc: []const u8): Expected {
        return Expected{ kind: .Description, text: desc };
    }
}

/// Structured parser diagnostic mirroring `toml_parser::ParseError`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ParseError {
    /// Primary error message describing what went wrong.
    pub description: []const u8 = "parse error",
    /// Enclosing syntactic context span (e.g. the whole string or table header).
    pub context: SourceSpan? = null,
    /// Optional primary expected element.
    pub expected_primary: Expected? = null,
    /// Optional secondary expected element.
    pub expected_secondary: Expected? = null,
    /// Byte span of the unexpected token or character.
    pub unexpected: SourceSpan? = null,

    /// Creates a new `ParseError` with `description`.
    pub static fn new(description: []const u8): ParseError {
        return ParseError{ description: description };
    }

    /// Attaches an enclosing `context` span.
    pub fn withContext(span: SourceSpan): ParseError {
        return ParseError{
            description: _.description,
            context: span,
            expected_primary: _.expected_primary,
            expected_secondary: _.expected_secondary,
            unexpected: _.unexpected,
        };
    }

    /// Attaches the `unexpected` byte span.
    pub fn withUnexpected(span: SourceSpan): ParseError {
        return ParseError{
            description: _.description,
            context: _.context,
            expected_primary: _.expected_primary,
            expected_secondary: _.expected_secondary,
            unexpected: span,
        };
    }

    /// Attaches a single expected item.
    pub fn withExpected(exp: Expected): ParseError {
        return ParseError{
            description: _.description,
            context: _.context,
            expected_primary: exp,
            expected_secondary: _.expected_secondary,
            unexpected: _.unexpected,
        };
    }

    /// Attaches two expected items.
    pub fn withExpectedPair(first: Expected, second: Expected): ParseError {
        return ParseError{
            description: _.description,
            context: _.context,
            expected_primary: first,
            expected_secondary: second,
            unexpected: _.unexpected,
        };
    }

    /// Returns the best available highlight span (`unexpected`, falling back to `context`).
    pub fn primarySpan(): SourceSpan? {
        if (u := _.unexpected) {
            return u;
        }
        return _.context;
    }

    /// Renders this `ParseError` with source context, line numbers, and caret underlines.
    pub fn render(allocator: std.mem.Allocator, source: Source): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .{};
        errdefer out.deinit(allocator);
        try _.writeRendered(allocator, source, &out);
        return try out.toOwnedSlice(allocator);
    }

    /// Appends a formatted diagnostic to `out`.
    pub fn writeRendered(allocator: std.mem.Allocator, source: Source, out: *std.ArrayListUnmanaged(u8)): !void {
        if (sp := _.primarySpan()) {
            let lc = source.lineCol(sp.start);
            let header = try std.fmt.allocPrint(
                allocator,
                "TOML parse error at line {d}, column {d}\n",
                .{ lc.line, lc.column },
            );
            defer allocator.free(header);
            try out.appendSlice(allocator, header);

            let line_str = source.lineText(sp.start);
            let line_num_str = try std.fmt.allocPrint(allocator, "{d}", .{lc.line});
            defer allocator.free(line_num_str);

            try out.appendSlice(allocator, "  |\n");
            try out.appendSlice(allocator, line_num_str);
            try out.appendSlice(allocator, " | ");
            try out.appendSlice(allocator, line_str);
            try out.append(allocator, '\n');

            let pad: usize = 0;
            while (pad < line_num_str.len) {
                try out.append(allocator, ' ');
                pad += 1;
            }
            try out.appendSlice(allocator, " | ");

            let col_pad: usize = 1;
            while (col_pad < lc.column) {
                try out.append(allocator, ' ');
                col_pad += 1;
            }
            let caret_len = sp.len();
            if (caret_len == 0) {
                caret_len = 1;
            }
            let max_carets = if (lc.line_end > sp.start) { lc.line_end - sp.start } else { 1 };
            if (caret_len > max_carets) {
                caret_len = max_carets;
            }
            let c: usize = 0;
            while (c < caret_len) {
                try out.append(allocator, '^');
                c += 1;
            }
            try out.append(allocator, '\n');
        }
        try out.appendSlice(allocator, _.description);
        if (e1 := _.expected_primary) {
            try out.appendSlice(allocator, ", expected ");
            if (e1.kind == .Literal) {
                try out.append(allocator, '`');
                try out.appendSlice(allocator, e1.text);
                try out.append(allocator, '`');
            } else {
                try out.appendSlice(allocator, e1.text);
            }
            if (e2 := _.expected_secondary) {
                try out.appendSlice(allocator, " or ");
                if (e2.kind == .Literal) {
                    try out.append(allocator, '`');
                    try out.appendSlice(allocator, e2.text);
                    try out.append(allocator, '`');
                } else {
                    try out.appendSlice(allocator, e2.text);
                }
            }
        }
        try out.append(allocator, '\n');
    }
}

/// Sink trait receiving recovered `ParseError`s during lexing, decoding, and parsing (`toml_parser::ErrorSink`).
pub trait ErrorSink {
    /// Reports a `ParseError` to the sink.
    fn reportError(*_, err: ParseError);

    /// Returns the number of errors reported so far.
    fn errorCount(): usize;
}

/// Error sink that collects every recovered `ParseError` into a dynamic list.
pub struct VecErrorSink {
    /// Allocator owning `errors`.
    pub allocator: std.mem.Allocator,
    /// Collected parse errors in source order.
    pub errors: std.ArrayListUnmanaged(ParseError) = .{},

    /// Creates a new empty `VecErrorSink`.
    pub static fn init(allocator: std.mem.Allocator): VecErrorSink {
        return VecErrorSink{
            allocator: allocator,
            errors: .{},
        };
    }

    /// Frees the collected error buffer.
    pub fn deinit(*_) {
        _.errors.deinit(_.allocator);
    }

    /// Clears all collected errors while retaining capacity.
    pub fn clear(*_) {
        _.errors.clearRetainingCapacity();
    }

    /// Returns `true` if no errors were recorded.
    pub fn isEmpty(): bool {
        return _.errors.items.len == 0;
    }

    /// Returns the slice of recorded errors.
    pub fn items(): []const ParseError {
        return _.errors.items;
    }

    /// Returns the first recorded error, if any.
    pub fn first(): ParseError? {
        if (_.errors.items.len == 0) {
            return null;
        }
        return _.errors.items[0];
    }

    /// Records `err` into the sink (ignoring OOM by dropping only on allocation failure).
    pub fn push(*_, err: ParseError) {
        _.errors.append(_.allocator, err) catch {};
    }
}

impl ErrorSink for VecErrorSink {
    pub fn reportError(*_, err: ParseError) {
        _.push(err);
    }

    pub fn errorCount(): usize {
        return _.errors.items.len;
    }
}

/// Error sink that discards all errors (useful for best-effort syntax recovery or probing).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct NullErrorSink {
    /// Count of discarded errors.
    pub discarded: usize = 0,

    /// Creates a new `NullErrorSink`.
    pub static fn new(): NullErrorSink {
        return NullErrorSink{ discarded: 0 };
    }
}

impl ErrorSink for NullErrorSink {
    pub fn reportError(*_, err: ParseError) {
        * = err;
        _.discarded += 1;
    }

    pub fn errorCount(): usize {
        return _.discarded;
    }
}

/// Error sink that retains only the first error encountered (fail-fast mode).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct FirstErrorSink {
    /// First error observed, if any.
    pub first_err: ParseError? = null,
    /// Total number of errors observed.
    pub total_count: usize = 0,

    /// Creates a new `FirstErrorSink`.
    pub static fn new(): FirstErrorSink {
        return FirstErrorSink{ first_err: null, total_count: 0 };
    }

    /// Returns `true` if any error has been reported.
    pub fn hasError(): bool {
        return _.first_err != null;
    }
}

impl ErrorSink for FirstErrorSink {
    pub fn reportError(*_, err: ParseError) {
        if (_.first_err == null) {
            _.first_err = err;
        }
        _.total_count += 1;
    }

    pub fn errorCount(): usize {
        return _.total_count;
    }
}

/// High-level TOML error type mirroring `toml_edit::TomlError` / `toml::de::Error`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TomlError {
    /// Short error message.
    pub message: []const u8 = "TOML error",
    /// Optional byte span in the original TOML source.
    pub span: TomlSpan? = null,
    /// 1-based line number (if known).
    pub line: usize = 0,
    /// 1-based column number (if known).
    pub column: usize = 0,

    /// Constructs a `TomlError` from a message and optional span.
    pub static fn new(message: []const u8, span: TomlSpan?): TomlError {
        return TomlError{
            message: message,
            span: span,
            line: 0,
            column: 0,
        };
    }

    /// Constructs a `TomlError` from a `ParseError` and `Source`.
    pub static fn fromParseError(err: ParseError, source: Source): TomlError {
        if (sp := err.primarySpan()) {
            let lc = source.lineCol(sp.start);
            return TomlError{
                message: err.description,
                span: sp.toTomlSpan(),
                line: lc.line,
                column: lc.column,
            };
        }
        return TomlError{
            message: err.description,
            span: null,
            line: 0,
            column: 0,
        };
    }

    /// Constructs a custom error with no span.
    pub static fn custom(message: []const u8): TomlError {
        return TomlError{ message: message };
    }

    /// Returns the human-readable error message.
    pub fn getMessage(): []const u8 {
        return _.message;
    }

    /// Returns the optional byte span.
    pub fn getSpan(): TomlSpan? {
        return _.span;
    }

    /// Formats the error with line/column information if available.
    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        if (_.line > 0) {
            return try std.fmt.allocPrint(
                allocator,
                "TOML error at line {d}, column {d}: {s}",
                .{ _.line, _.column, _.message },
            );
        }
        return try std.fmt.allocPrint(allocator, "TOML error: {s}", .{_.message});
    }
}
