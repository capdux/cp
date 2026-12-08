// Source location calculation and rich debug formatting for MiniJinja.
// Ported from `minijinja@3.1.0/src/debug.rs`.

const std = @import("std");
import { MjError, Span, DebugInfo, appendSourceExcerpt } from "./error.cp";
import { Value } from "./value/value_core.cp";
import { pprintValueAlloc } from "./formatting.cp";

/// 1-based line, 0-based column, and byte offset in a template source string.
pub struct SourceLoc {
    line: u32 = 1,
    col: u16 = 0,
    offset: u32 = 0,

    pub static fn start(): SourceLoc {
        return SourceLoc{ line: 1, col: 0, offset: 0 };
    }

    /// Advances this location across a single byte `b`.
    pub fn advanceByte(*_, b: u8) {
        _.offset += 1;
        if (b == '\n') {
            _.line += 1;
            _.col = 0;
        } else {
            _.col += 1;
        }
    }

    /// Advances this location across a slice of bytes.
    pub fn advanceSlice(*_, s: []const u8) {
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            _.advanceByte(s[i]);
        }
    }

    /// Builds a `Span` starting at `_` and ending at `end_loc`.
    pub fn spanTo(end_loc: SourceLoc): Span {
        return Span.new(_.line, _.col, _.offset, end_loc.line, end_loc.col, end_loc.offset);
    }
}

/// Computes the 1-based line and 0-based column corresponding to `byte_offset` in `source`.
pub fn lineColFromOffset(source: []const u8, byte_offset: usize): SourceLoc {
    let loc = SourceLoc.start();
    const clamped = if (byte_offset > source.len) source.len else byte_offset;
    loc.advanceSlice(source[0..clamped]);
    return loc;
}

/// Extracts the 1-based line `target_line` from `source` (without trailing `\r`/`\n`),
/// or returns `null` if out of range.
pub fn extractSourceLine(source: []const u8, target_line: usize): ([]const u8)? {
    if (target_line == 0) return null;
    let cur: usize = 1;
    let pos: usize = 0;
    while (pos <= source.len) {
        let end = pos;
        while (end < source.len && source[end] != '\n') : (end += 1) {}
        if (cur == target_line) {
            let content_end = end;
            if (content_end > pos && source[content_end - 1] == '\r') {
                content_end -= 1;
            }
            return source[pos..content_end];
        }
        if (end >= source.len) break;
        pos = end + 1;
        cur += 1;
    }
    return null;
}

/// Counts total lines in `source` (1-based; empty string has 1 line).
pub fn countSourceLines(source: []const u8): usize {
    let lines: usize = 1;
    let i: usize = 0;
    while (i < source.len) : (i += 1) {
        if (source[i] == '\n') lines += 1;
    }
    return lines;
}

/// Formats a complete human-readable diagnostic report for `err`, including
/// optional template source snippet and caret highlighting.
pub fn formatErrorReport(alloc: std.mem.Allocator, err: MjError): ([]u8)! {
    return err.displayDetailedAlloc(alloc);
}

/// Formats a diagnostic report when `source` is provided externally.
pub fn formatErrorWithSource(
    alloc: std.mem.Allocator,
    err: MjError,
    source: []const u8,
): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    const head = err.toStringAlloc(alloc)?;
    defer alloc.free(head);
    out.appendSlice(alloc, head)?;

    if (ln := err.line()) {
        out.appendSlice(alloc, "\n")?;
        appendSourceExcerpt(alloc, *out, source, ln, err.span())?;
    }
    return out.toOwnedSlice(alloc);
}

/// Formats a snapshot of named context variables for `{{ debug() }}`.
pub fn formatDebugContextAlloc(
    alloc: std.mem.Allocator,
    template_name: []const u8,
    context_val: Value,
): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    out.appendSlice(alloc, "State {\n    name: \"")?;
    out.appendSlice(alloc, template_name)?;
    out.appendSlice(alloc, "\",\n    context: ")?;
    const pretty = pprintValueAlloc(alloc, context_val)?;
    defer alloc.free(pretty);
    out.appendSlice(alloc, pretty)?;
    out.appendSlice(alloc, ",\n}")?;
    return out.toOwnedSlice(alloc);
}
