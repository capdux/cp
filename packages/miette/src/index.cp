// Source: crates.io/miette@7.6.0 (https://github.com/zkat/miette, Apache-2.0) | Upstream LOC: 8529 -> CP LOC: 7303 (85.6%)

// Pure CP port of crates.io/miette@7.6.0 — fancy diagnostic reporting library & protocol.
// Provides Severity, SourceOffset, SourceSpan, LabeledSpan, MietteSpanContents,
// NamedSource, StringSource, ByteSliceSource, SourceCode, LineIndex, MietteDiagnostic,
// MietteError, DiagnosticChain, Chain, Report, WrapErr, Context, IntoDiagnostic,
// GraphicalTheme, ThemeCharacters, ThemeStyles, Style, RgbColor, RgbColors,
// Highlighter, BlankHighlighter, SyntectHighlighter, HighlightTheme, LanguageKind,
// GraphicalReportHandler, NarratableReportHandler, JSONReportHandler, DebugReportHandler,
// MietteHandler, MietteHandlerOpts, setHook, and PanicHook.

const std = @import("std");

// Core protocol types
export {
    ByteOffset,
    MIETTE_VERSION,
    Severity,
    LineCol,
    SourceOffset,
    SourceSpan,
    LabeledSpan,
    MietteSpanContents,
    SpanContents,
    SourceCodeError,
    MietteErrorKind,
    MietteError,
    SourceCodeTrait,
    Diagnostic,
} from "./protocol.cp";

// SourceCode implementations & line/span indexing
export {
    SourceLocation,
    LineIndex,
    contextInfo,
    readSpanFullLines,
    StringSource,
    ByteSliceSource,
    NamedSource,
    SourceCodeKind,
    SourceCode,
    ceilCharBoundary,
    snapCharBoundary,
    countLines,
    extractLineText,
} from "./source.cp";

// Runtime diagnostics & cause/related iterators
export {
    MietteDiagnostic,
    CauseEntryKind,
    CauseEntry,
    DiagnosticChain,
    CauseIter,
    Chain,
    RelatedIter,
    diagnostic,
    errorDiagnostic,
    warningDiagnostic,
    adviceDiagnostic,
} from "./diagnostic.cp";

// Graphical theming & ANSI/RGB styles
export {
    ANSI_RESET,
    RgbColors,
    RgbColor,
    Style,
    ThemeStyles,
    ThemeCharacters,
    GraphicalTheme,
} from "./theme.cp";

// Syntax highlighting
export {
    TokenKind,
    StyledSpan,
    LanguageKind,
    HighlightTheme,
    BlankHighlighter,
    SyntectHighlighter,
    SyntectHighlighterState,
    HighlighterKind,
    Highlighter,
    HighlighterState,
} from "./highlighter.cp";

// Graphical report handler & wrapping
export {
    LinkStyle,
    WordSeparator,
    WordSplitter,
    WrapOptions,
    GraphicalReportHandler,
    visibleDisplayWidth,
} from "./graphical.cp";

// Non-graphical report handlers (Narratable, JSON, Debug)
export {
    NarratableReportHandler,
    appendJsonEscaped,
    JSONReportHandler,
    DebugReportHandler,
} from "./handlers.cp";

// Report wrapper, handler options, hooks & panic support
export {
    ReportHandlerKind,
    MietteHandler,
    MietteHandlerOpts,
    InstallError,
    INSTALL_ERROR_MSG,
    ErrorHookFn,
    setHook,
    setHandlerHook,
    isHookInstalled,
    resetHook,
    captureHandler,
    PanicLocation,
    PanicHook,
    setPanicHook,
    isPanicHookInstalled,
    Report,
    ErrReport,
    WrapErr,
    Context,
    IntoDiagnostic,
    miette,
    bail,
} from "./report.cp";

import { MietteDiagnostic } from "./diagnostic.cp";
import { GraphicalReportHandler } from "./graphical.cp";
import { NarratableReportHandler, JSONReportHandler, DebugReportHandler } from "./handlers.cp";
import { GraphicalTheme } from "./theme.cp";

/// Package version constant.
pub const VERSION: []const u8 = "7.6.0";

/// Convenience: render a `MietteDiagnostic` with the default Unicode `GraphicalReportHandler`.
pub fn renderGraphical(alloc: std.mem.Allocator, diag: *const MietteDiagnostic): ([]u8)! {
    const h = GraphicalReportHandler.new();
    return h.renderReport(alloc, diag);
}

/// Convenience: render a `MietteDiagnostic` with a monochrome ASCII `GraphicalReportHandler`.
pub fn renderGraphicalAscii(alloc: std.mem.Allocator, diag: *const MietteDiagnostic): ([]u8)! {
    const h = GraphicalReportHandler.newThemed(GraphicalTheme.none());
    return h.renderReport(alloc, diag);
}

/// Convenience: render a `MietteDiagnostic` with a `NarratableReportHandler`.
pub fn renderNarratable(alloc: std.mem.Allocator, diag: *const MietteDiagnostic): ([]u8)! {
    const h = NarratableReportHandler.new();
    return h.renderReport(alloc, diag);
}

/// Convenience: render a `MietteDiagnostic` with a `JSONReportHandler`.
pub fn renderJson(alloc: std.mem.Allocator, diag: *const MietteDiagnostic): ([]u8)! {
    const h = JSONReportHandler.new();
    return h.renderReport(alloc, diag);
}

/// Convenience: render a `MietteDiagnostic` with a `DebugReportHandler`.
pub fn renderDebug(alloc: std.mem.Allocator, diag: *const MietteDiagnostic): ([]u8)! {
    const h = DebugReportHandler.new();
    return h.renderReport(alloc, diag);
}
