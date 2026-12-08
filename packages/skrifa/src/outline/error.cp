// Error types for outline scaling, hinting, and drawing.
//
// Ported from `skrifa::outline::error` (crates.io/skrifa@0.50.0).

const std = @import("std");
import { GlyphId } from "../../../font-types/src/index.cp";

// ============================================================================
// DrawError
// ============================================================================

/// Error set returned when loading, hinting, or drawing a glyph outline.
pub const DrawError = error{
    /// Requested glyph was not found in the font.
    GlyphNotFound,
    /// Font does not contain a supported outline table (`glyf`, `CFF`, `CFF2`, `VARC`).
    NoSources,
    /// Insufficient caller-provided memory buffer.
    InsufficientMemory,
    /// Exceeded maximum recursion depth in composite glyphs or subroutines.
    RecursionLimitExceeded,
    /// Invalid or corrupt table data encountered while reading.
    ReadError,
    /// Error during PostScript CFF/CFF2 charstring evaluation.
    CharStringError,
    /// Error during TrueType hinting bytecode execution.
    HintError,
    /// Invalid `HintingInstance` (font mismatch or incompatible format).
    InvalidHintingInstance,
    /// Invalid variation coordinates or blend state.
    InvalidVariation,
    /// Invalid subfont index in a CFF/CFF2 font.
    InvalidSubfont,
    /// Cycle detected in composite glyph or VARC graph.
    CycleDetected,
    /// Out of memory during dynamic allocation.
    OutOfMemory,
};

// ============================================================================
// HintError
// ============================================================================

/// Detailed error set for TrueType bytecode hinting VM execution.
pub const HintError = error{
    /// Value stack underflow (popped from empty stack).
    ValueStackUnderflow,
    /// Value stack overflow (exceeded `maxStackElements`).
    ValueStackOverflow,
    /// Call stack underflow (`ENDF` without active `CALL`/`LOOPCALL`).
    CallStackUnderflow,
    /// Call stack overflow (exceeded max nesting depth).
    CallStackOverflow,
    /// Invalid jump target or program counter out of bounds.
    InvalidJump,
    /// Unmatched `IF`/`ELSE`/`EIF` block.
    UnmatchedConditional,
    /// Division by zero in arithmetic instruction.
    DivisionByZero,
    /// Invalid point index in twilight or glyph zone.
    InvalidPointIndex,
    /// Invalid contour index in glyph zone.
    InvalidContourIndex,
    /// Invalid zone index (must be 0 = twilight or 1 = glyph).
    InvalidZoneIndex,
    /// Invalid CVT (Control Value Table) index.
    InvalidCvtIndex,
    /// Invalid storage area index.
    InvalidStorageIndex,
    /// Invalid function (`FDEF`) or instruction (`IDEF`) definition index.
    InvalidDefinitionIndex,
    /// Function or instruction definition not found.
    UndefinedFunction,
    /// Nested `FDEF` or `IDEF` is not permitted.
    NestedDefinition,
    /// Invalid opcode or truncated inline push stream.
    InvalidOpcode,
    /// Execution budget (instruction cycle limit) exceeded.
    ExecutionBudgetExceeded,
    /// Invalid graphics state parameter.
    InvalidGraphicsState,
    /// Out of memory.
    OutOfMemory,
};

// ============================================================================
// Diagnostic Helpers
// ============================================================================

/// Returns a human-readable description for a `DrawError`.
pub fn drawErrorMessage(err: DrawError): []const u8 {
    return switch (err) {
        DrawError.GlyphNotFound => "glyph not found in outline collection",
        DrawError.NoSources => "font contains no supported outline tables",
        DrawError.InsufficientMemory => "insufficient scratch memory for outline scaling",
        DrawError.RecursionLimitExceeded => "composite glyph or subroutine recursion limit exceeded",
        DrawError.ReadError => "malformed font table data",
        DrawError.CharStringError => "PostScript charstring evaluation failed",
        DrawError.HintError => "TrueType hinting program execution failed",
        DrawError.InvalidHintingInstance => "hinting instance does not match font or format",
        DrawError.InvalidVariation => "invalid variation coordinates or delta data",
        DrawError.InvalidSubfont => "invalid CFF/CFF2 subfont index",
        DrawError.CycleDetected => "cycle detected in composite glyph graph",
        DrawError.OutOfMemory => "out of memory",
    };
}

/// Returns a human-readable description for a `HintError`.
pub fn hintErrorMessage(err: HintError): []const u8 {
    return switch (err) {
        HintError.ValueStackUnderflow => "TrueType VM value stack underflow",
        HintError.ValueStackOverflow => "TrueType VM value stack overflow",
        HintError.CallStackUnderflow => "TrueType VM call stack underflow",
        HintError.CallStackOverflow => "TrueType VM call stack overflow",
        HintError.InvalidJump => "TrueType VM jump target out of bounds",
        HintError.UnmatchedConditional => "TrueType VM unmatched IF/ELSE/EIF",
        HintError.DivisionByZero => "TrueType VM division by zero",
        HintError.InvalidPointIndex => "TrueType VM point index out of bounds",
        HintError.InvalidContourIndex => "TrueType VM contour index out of bounds",
        HintError.InvalidZoneIndex => "TrueType VM zone index must be 0 or 1",
        HintError.InvalidCvtIndex => "TrueType VM CVT index out of bounds",
        HintError.InvalidStorageIndex => "TrueType VM storage index out of bounds",
        HintError.InvalidDefinitionIndex => "TrueType VM FDEF/IDEF index out of bounds",
        HintError.UndefinedFunction => "TrueType VM called undefined function",
        HintError.NestedDefinition => "TrueType VM nested FDEF/IDEF not allowed",
        HintError.InvalidOpcode => "TrueType VM invalid or truncated opcode",
        HintError.ExecutionBudgetExceeded => "TrueType VM instruction execution budget exceeded",
        HintError.InvalidGraphicsState => "TrueType VM invalid graphics state",
        HintError.OutOfMemory => "out of memory",
    };
}
