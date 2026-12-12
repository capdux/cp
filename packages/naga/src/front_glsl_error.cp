// GLSL Frontend error types, expected token descriptors, and diagnostic formatting.
// Ported from `naga-31.0.1/src/front/glsl/error.rs`.

const std = @import("std");
import { Span, SourceLocation, SpanContext, formatSpannedError, replaceControlChars } from "./span.cp";
import { TokenValue, PreprocessorError } from "./front_glsl_lexer.cp";

/// Error set returned by GLSL frontend parsing & lowering functions.
pub err GlslErr {
    EndOfFile,
    InvalidProfile,
    InvalidVersion,
    InvalidToken,
    NotImplemented,
    UnknownVariable,
    UnknownType,
    UnknownField,
    UnknownLayoutQualifier,
    UnsupportedMatrixInStd140,
    VariableAlreadyDeclared,
    SemanticError,
    PreprocessorError,
    InternalError,
    OutOfMemory,
}

/// One of the expected tokens returned in `GlslErrorKind.InvalidToken`.
/// Mirrors `naga::front::glsl::ExpectedToken`.
pub enum ExpectedToken {
    Token: TokenValue,
    TypeName,
    Identifier,
    IntLiteral,
    FloatLiteral,
    BoolLiteral,
    Eof,

    static fn fromToken(tok: TokenValue): ExpectedToken {
        return .Token(tok);
    }

    fn describe(): string {
        return switch (_) {
            .Token(t) => t.describe(),
            .TypeName => "a type",
            .Identifier => "identifier",
            .IntLiteral => "integer literal",
            .FloatLiteral => "float literal",
            .BoolLiteral => "bool literal",
            .Eof => "end of file",
        };
    }
}

/// Information about the cause of a GLSL parsing or semantic error.
/// Mirrors `naga::front::glsl::ErrorKind`.
pub enum GlslErrorKind {
    /// Encountered an unexpected end of file.
    EndOfFile,
    /// Shader specified an unsupported or invalid GLSL profile.
    InvalidProfile: string,
    /// Shader requested an unsupported or invalid GLSL version.
    InvalidVersion: u64,
    /// Unexpected token encountered during parsing.
    InvalidToken: {
        found: TokenValue,
        expected: []const ExpectedToken,
    },
    /// A GLSL feature is not yet implemented.
    NotImplemented: string,
    /// Reference to an undeclared variable.
    UnknownVariable: string,
    /// Reference to an undeclared type.
    UnknownType: string,
    /// Reference to a non-existent struct member or swizzle field.
    UnknownField: string,
    /// Unknown `layout(...)` qualifier.
    UnknownLayoutQualifier: string,
    /// Unsupported `matCx2` in `std140` layout.
    UnsupportedMatrixWithTwoRowsInStd140: {
        columns: u8,
    },
    /// Unsupported `f16matCxR` in `std140` layout.
    UnsupportedF16MatrixInStd140: {
        columns: u8,
        rows: u8,
    },
    /// Variable already declared in the current scope.
    VariableAlreadyDeclared: string,
    /// General semantic error in GLSL shader.
    SemanticError: string,
    /// Error emitted by the integrated GLSL preprocessor/lexer.
    PreprocessorError: PreprocessorError,
    /// Internal parser invariant failure.
    InternalError: string,

    /// Converts this error kind into a `GlslErr` code.
    fn toErr(): GlslErr {
        return switch (_) {
            .EndOfFile => error.EndOfFile,
            .InvalidProfile => error.InvalidProfile,
            .InvalidVersion => error.InvalidVersion,
            .InvalidToken => error.InvalidToken,
            .NotImplemented => error.NotImplemented,
            .UnknownVariable => error.UnknownVariable,
            .UnknownType => error.UnknownType,
            .UnknownField => error.UnknownField,
            .UnknownLayoutQualifier => error.UnknownLayoutQualifier,
            .UnsupportedMatrixWithTwoRowsInStd140 | .UnsupportedF16MatrixInStd140 => error.UnsupportedMatrixInStd140,
            .VariableAlreadyDeclared => error.VariableAlreadyDeclared,
            .SemanticError => error.SemanticError,
            .PreprocessorError => error.PreprocessorError,
            .InternalError => error.InternalError,
        };
    }

    /// Formats a human-readable diagnostic message into an allocated string.
    fn formatMessage(allocator: std.mem.Allocator): ([]u8)! {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        try _.writeMessage(allocator, &out);
        return out.toOwnedSlice(allocator);
    }

    /// Appends a human-readable diagnostic message into `out`.
    fn writeMessage(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): void! {
        switch (_) {
            .EndOfFile => try out.appendSlice(allocator, "Unexpected end of file"),
            .InvalidProfile(p) => {
                try out.appendSlice(allocator, "Invalid profile: ");
                try out.appendSlice(allocator, p);
            },
            .InvalidVersion(v) => {
                let buf: [64]u8 = undefined;
                const s = std.fmt.bufPrint(&buf, "Invalid version: {d}", [v]) catch "Invalid version";
                try out.appendSlice(allocator, s);
            },
            .InvalidToken { found, expected } => {
                try out.appendSlice(allocator, "Expected ");
                try joinExpectedTokens(allocator, out, expected);
                try out.appendSlice(allocator, ", found ");
                try out.appendSlice(allocator, found.describe());
            },
            .NotImplemented(feat) => {
                try out.appendSlice(allocator, "Not implemented: ");
                try out.appendSlice(allocator, feat);
            },
            .UnknownVariable(sym_name) => {
                try out.appendSlice(allocator, "Unknown variable: ");
                try out.appendSlice(allocator, sym_name);
            },
            .UnknownType(sym_name) => {
                try out.appendSlice(allocator, "Unknown type: ");
                try out.appendSlice(allocator, sym_name);
            },
            .UnknownField(sym_name) => {
                try out.appendSlice(allocator, "Unknown field: ");
                try out.appendSlice(allocator, sym_name);
            },
            .UnknownLayoutQualifier(sym_name) => {
                try out.appendSlice(allocator, "Unknown layout qualifier: ");
                try out.appendSlice(allocator, sym_name);
            },
            .UnsupportedMatrixWithTwoRowsInStd140 { columns } => {
                let buf: [128]u8 = undefined;
                const s = std.fmt.bufPrint(
                    &buf,
                    "unsupported matrix of the form mat{d}x2 in std140 block layout",
                    [columns],
                ) catch "unsupported matCx2 in std140";
                try out.appendSlice(allocator, s);
            },
            .UnsupportedF16MatrixInStd140 { columns, rows } => {
                let buf: [128]u8 = undefined;
                const s = std.fmt.bufPrint(
                    &buf,
                    "unsupported matrix of the form f16mat{d}x{d} in std140 block layout",
                    [columns, rows],
                ) catch "unsupported f16matCxR in std140";
                try out.appendSlice(allocator, s);
            },
            .VariableAlreadyDeclared(sym_name) => {
                try out.appendSlice(allocator, "Variable already declared: ");
                try out.appendSlice(allocator, sym_name);
            },
            .SemanticError(msg) => {
                try out.appendSlice(allocator, msg);
            },
            .PreprocessorError(pe) => {
                try out.appendSlice(allocator, pe.kind.message());
                if (pe.detail.len > 0) {
                    try out.appendSlice(allocator, ": ");
                    try out.appendSlice(allocator, pe.detail);
                }
            },
            .InternalError(msg) => {
                try out.appendSlice(allocator, "Internal error: ");
                try out.appendSlice(allocator, msg);
            },
        }
    }
}

/// Joins a list of `ExpectedToken`s with commas and `" or "`.
pub fn joinExpectedTokens(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    list: []const ExpectedToken,
): void! {
    if (list.len == 0) {
        try out.appendSlice(allocator, "valid token");
        return;
    }
    let i: usize = 0;
    while (i < list.len) {
        try out.appendSlice(allocator, list[i].describe());
        if (i + 1 == list.len) {
            // last element
        } else if (i + 2 == list.len) {
            try out.appendSlice(allocator, " or ");
        } else {
            try out.appendSlice(allocator, ", ");
        }
        i += 1;
    }
}

/// A single GLSL parsing or semantic error paired with its source span.
/// Mirrors `naga::front::glsl::Error`.
pub struct GlslError {
    kind: GlslErrorKind,
    meta: Span,

    static fn new(kind: GlslErrorKind, meta: Span): GlslError {
        return GlslError{
            kind: kind,
            meta: meta,
        };
    }

    static fn semantic(msg: string, meta: Span): GlslError {
        return GlslError{
            kind: .SemanticError(msg),
            meta: meta,
        };
    }

    static fn notImplemented(feat: string, meta: Span): GlslError {
        return GlslError{
            kind: .NotImplemented(feat),
            meta: meta,
        };
    }

    static fn internal(msg: string, meta: Span): GlslError {
        return GlslError{
            kind: .InternalError(msg),
            meta: meta,
        };
    }

    /// Returns the 1-based `SourceLocation` of this error in `source`.
    fn location(source: string): SourceLocation? {
        if (!_.meta.isDefined() && source.len == 0) {
            return null;
        }
        return _.meta.location(source);
    }

    /// Formats this error with source line context.
    fn emitToString(allocator: std.mem.Allocator, source: string): ([]u8)! {
        const msg = try _.kind.formatMessage(allocator);
        defer allocator.free(msg);
        const spans: [1]SpanContext = [SpanContext.new(_.meta, "here")];
        return formatSpannedError(allocator, source, msg, &spans);
    }
}

/// Collection of errors accumulated during GLSL parsing.
/// Mirrors `naga::front::glsl::ParseErrors`.
pub struct ParseErrors {
    errors: std.ArrayListUnmanaged(GlslError) = std.ArrayListUnmanaged(GlslError).empty,

    static fn init(): ParseErrors {
        return ParseErrors{
            errors: std.ArrayListUnmanaged(GlslError).empty,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.errors.deinit(allocator);
    }

    fn push(*_, allocator: std.mem.Allocator, err: GlslError): void! {
        try _.errors.append(allocator, err);
    }

    fn pushSemantic(*_, allocator: std.mem.Allocator, msg: string, meta: Span): void! {
        try _.errors.append(allocator, GlslError.semantic(msg, meta));
    }

    fn isEmpty(): bool {
        return _.errors.items.len == 0;
    }

    fn len(): usize {
        return _.errors.items.len;
    }

    fn slice(): []const GlslError {
        return _.errors.items;
    }

    /// Emits all errors formatted with source snippets into a single string.
    fn emitToString(allocator: std.mem.Allocator, source: string): ([]u8)! {
        return _.emitToStringWithPath(allocator, source, "glsl");
    }

    /// Emits all errors formatted with a custom file path label.
    fn emitToStringWithPath(allocator: std.mem.Allocator, source: string, path: string): ([]u8)! {
        const clean_source = try replaceControlChars(allocator, source);
        defer allocator.free(clean_source);

        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);

        for (err of _.errors.items) {
            try out.appendSlice(allocator, path);
            try out.appendSlice(allocator, ": ");
            const formatted = try err.emitToString(allocator, clean_source);
            defer allocator.free(formatted);
            try out.appendSlice(allocator, formatted);
            try out.append(allocator, '\n');
        }
        return out.toOwnedSlice(allocator);
    }
}
