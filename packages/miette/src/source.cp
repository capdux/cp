// SourceCode implementations: NamedSource, StringSource, ByteSliceSource,
// SourceCode unified facade, LineIndex, and context-aware span reading.
// Ported from crates.io/miette@7.6.0 (src/named_source.rs, src/source_impls.rs).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { isCharBoundary, floorCharBoundary, decodeCodepoint, isValidUtf8 as utf8IsValid } from "cap:utf8";
import { SourceOffset, SourceSpan, MietteSpanContents, SourceCodeError, LineCol } from "./protocol.cp";

/// Detailed location of a byte offset inside a source buffer.
pub struct SourceLocation {
    /// 0-indexed line number.
    pub line: usize,
    /// 0-indexed column number (in bytes from start of line).
    pub column: usize,
    /// 1-indexed line number for display.
    pub line_1based: usize,
    /// 1-indexed column number (in Unicode codepoints) for display.
    pub column_1based: usize,
    /// Absolute byte offset in source.
    pub byte_offset: usize,
}

/// Precomputed line-start index enabling O(log N) offset-to-line lookup and
/// fast line slicing on large source files.
pub struct LineIndex {
    /// Byte offset of the start of each line (always starts with 0).
    pub line_starts: ManagedVec<usize>,
    /// Total byte length of the indexed source.
    pub source_len: usize,

    /// Build a `LineIndex` for `input`.
    pub static fn build(alloc: std.mem.Allocator, input: []const u8): LineIndex! {
        let starts = ManagedVec<usize>.init(alloc);
        try starts.push(0);
        let i: usize = 0;
        while (i < input.len) {
            const b = input[i];
            if (b == '\r') {
                if (i + 1 < input.len && input[i + 1] == '\n') {
                    i += 2;
                } else {
                    i += 1;
                }
                if (i < input.len) {
                    try starts.push(i);
                }
            } else if (b == '\n') {
                i += 1;
                if (i < input.len) {
                    try starts.push(i);
                }
            } else {
                i += 1;
            }
        }
        return LineIndex {
            line_starts: starts,
            source_len: input.len,
        };
    }

    /// Release memory owned by this `LineIndex`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.line_starts.deinit();
    }

    /// Number of lines in the indexed source.
    pub fn lineCount(): usize {
        return _.line_starts.items.len;
    }

    /// 0-indexed line number containing `byte_offset` via binary search.
    pub fn lineForOffset(byte_offset: usize): usize {
        const items = _.line_starts.items;
        if (items.len == 0) return 0;
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo + 1 < hi) {
            const mid = lo + (hi - lo) / 2;
            if (items[mid] <= byte_offset) {
                lo = mid;
            } else {
                hi = mid;
            }
        }
        return lo;
    }

    /// Byte range `[start, end)` of the 0-indexed `line_idx` (including line ending).
    pub fn lineRange(line_idx: usize): SourceSpan? {
        const items = _.line_starts.items;
        if (line_idx >= items.len) return null;
        const start = items[line_idx];
        const end = if (line_idx + 1 < items.len) items[line_idx + 1] else _.source_len;
        return SourceSpan.fromRange(start, end);
    }

    /// Slice of `input` for 0-indexed `line_idx` with trailing `\r` / `\n` stripped.
    pub fn lineText(input: []const u8, line_idx: usize): ([]const u8)? {
        const rng = _.lineRange(line_idx) orelse return null;
        let end = if (rng.end() > input.len) input.len else rng.end();
        const start = if (rng.offset() > end) end else rng.offset();
        if (end > start && input[end - 1] == '\n') {
            end -= 1;
        }
        if (end > start && input[end - 1] == '\r') {
            end -= 1;
        }
        return input[start..end];
    }

    /// Resolve full `SourceLocation` for `byte_offset` in `input`.
    pub fn locationAt(input: []const u8, byte_offset: usize): SourceLocation {
        const clamped = if (byte_offset > input.len) input.len else byte_offset;
        const line_idx = _.lineForOffset(clamped);
        const line_start = if (line_idx < _.line_starts.items.len) _.line_starts.items[line_idx] else 0;
        const col_bytes = if (clamped >= line_start) clamped - line_start else 0;
        let col_chars: usize = 0;
        let pos: usize = line_start;
        while (pos < clamped) {
            const d = decodeCodepoint(input, pos);
            pos += if (d.len > 0) d.len else 1;
            col_chars += 1;
        }
        return SourceLocation {
            line: line_idx,
            column: col_bytes,
            line_1based: line_idx + 1,
            column_1based: col_chars + 1,
            byte_offset: clamped,
        };
    }
}

/// Core span-reading algorithm ported 1:1 from `miette/src/source_impls.rs::context_info`.
///
/// Extracts the slice of `input` covering `span` plus `context_lines_before` lines before
/// and `context_lines_after` lines after, computing the starting 0-based line, starting
/// 0-based column, and line count.
///
/// Returns `SourceCodeError.OutOfBounds` when `span` extends beyond `input.len`.
pub fn contextInfo(
    input: []const u8,
    span: SourceSpan,
    context_lines_before: usize,
    context_lines_after: usize,
): MietteSpanContents! {
    const span_off = span.offset();
    const span_len = span.len();
    const span_end_inclusive: usize = if (span_off +| span_len > 0) (span_off +| span_len) - 1 else 0;

    // Handle empty input with zero-offset, zero-length span gracefully.
    if (input.len == 0) {
        if (span_off == 0 && span_len == 0) {
            return MietteSpanContents.new(
                input[0..0],
                SourceSpan.fromTuple(0, 0),
                0,
                0,
                0,
            );
        }
        return SourceCodeError.OutOfBounds;
    }

    if (span_off > input.len || span_off +| span_len > input.len) {
        return SourceCodeError.OutOfBounds;
    }

    // Ring buffer for up to `context_lines_before` line starts (heap-free for small N,
    // falls back to scanning if context_lines_before > 64).
    let ring: [64]usize = [0; 64];
    let ring_head: usize = 0;
    let ring_len: usize = 0;
    let ring_cap: usize = if (context_lines_before < 64) context_lines_before else 64;

    let offset: usize = 0;
    let line_count: usize = 0;
    let start_line: usize = 0;
    let start_column: usize = 0;
    let current_line_start: usize = 0;
    let end_lines: usize = 0;
    let post_span: bool = false;
    let post_span_got_newline: bool = false;

    while (offset < input.len) {
        const ch = input[offset];
        if (ch == '\r' || ch == '\n') {
            line_count += 1;
            if (ch == '\r' && offset + 1 < input.len && input[offset + 1] == '\n') {
                offset += 1;
            }
            if (offset < span_off) {
                // Before the start of the span.
                start_column = 0;
                if (ring_cap > 0) {
                    if (ring_len < ring_cap) {
                        const tail = (ring_head + ring_len) % ring_cap;
                        ring[tail] = current_line_start;
                        ring_len += 1;
                    } else {
                        start_line += 1;
                        ring[ring_head] = current_line_start;
                        ring_head = (ring_head + 1) % ring_cap;
                    }
                } else {
                    start_line += 1;
                }
            } else {
                const span_last_before_end: usize = span_off + (if (span_len > 0) span_len - 1 else 0);
                if (offset >= span_last_before_end) {
                    if (post_span) {
                        start_column = 0;
                        if (post_span_got_newline) {
                            end_lines += 1;
                        } else {
                            post_span_got_newline = true;
                        }
                        if (end_lines >= context_lines_after) {
                            offset += 1;
                            break;
                        }
                    }
                }
            }
            current_line_start = offset + 1;
        } else if (offset < span_off) {
            start_column += 1;
        }

        if (offset >= span_end_inclusive) {
            post_span = true;
            if (end_lines >= context_lines_after) {
                if (ch == '\r' || ch == '\n' || context_lines_after == 0) {
                    offset += 1;
                    break;
                }
            }
        }

        offset += 1;
    }

    if (offset >= span_end_inclusive) {
        let starting_offset: usize = 0;
        if (ring_len > 0) {
            starting_offset = ring[ring_head];
        } else if (context_lines_before == 0) {
            starting_offset = span_off;
        } else {
            starting_offset = 0;
        }

        // If span_off was on the very first line or after context_lines_before == 0
        // and we have context_lines_before > 0, snap starting_offset to current_line_start
        // when no previous newline was buffered.
        if (ring_len == 0 && context_lines_before > 0) {
            starting_offset = 0;
        }

        const clamped_end = if (offset > input.len) input.len else offset;
        const clamped_start = if (starting_offset > clamped_end) clamped_end else starting_offset;
        const final_col: usize = if (context_lines_before == 0) start_column else 0;

        // Ensure line_count is accurate for the returned slice.
        let actual_lines: usize = 0;
        let k: usize = clamped_start;
        while (k < clamped_end) {
            if (input[k] == '\n') {
                actual_lines += 1;
            } else if (input[k] == '\r') {
                actual_lines += 1;
                if (k + 1 < clamped_end && input[k + 1] == '\n') {
                    k += 1;
                }
            }
            k += 1;
        }
        if (clamped_end > clamped_start && input[clamped_end - 1] != '\n' && input[clamped_end - 1] != '\r') {
            actual_lines += 1;
        }

        return MietteSpanContents.new(
            input[clamped_start..clamped_end],
            SourceSpan.fromTuple(clamped_start, clamped_end - clamped_start),
            start_line,
            final_col,
            actual_lines,
        );
    }

    return SourceCodeError.OutOfBounds;
}

/// Read a span and expand to full lines plus `context_lines_before` / `context_lines_after`.
/// Unlike raw `contextInfo` when `context_lines_before == 0 && context_lines_after == 0`,
/// this always expands to complete line boundaries for graphical snippet display.
pub fn readSpanFullLines(
    input: []const u8,
    span: SourceSpan,
    context_lines_before: usize,
    context_lines_after: usize,
): MietteSpanContents! {
    const span_off = span.offset();
    const span_len = span.len();
    if (span_off > input.len || span_off +| span_len > input.len) {
        return SourceCodeError.OutOfBounds;
    }
    if (input.len == 0) {
        return MietteSpanContents.new(input[0..0], SourceSpan.fromTuple(0, 0), 0, 0, 0);
    }

    // Find start of the line containing span_off, counting 0-based line number.
    let line_num: usize = 0;
    let line_start: usize = 0;
    let i: usize = 0;
    while (i < span_off) {
        if (input[i] == '\r') {
            line_num += 1;
            if (i + 1 < input.len && input[i + 1] == '\n') {
                i += 2;
            } else {
                i += 1;
            }
            line_start = i;
        } else if (input[i] == '\n') {
            line_num += 1;
            i += 1;
            line_start = i;
        } else {
            i += 1;
        }
    }

    // Walk backward `context_lines_before` lines from `line_start`.
    let snippet_start = line_start;
    let snippet_line = line_num;
    let back_remaining = context_lines_before;
    while (back_remaining > 0 && snippet_start > 0) {
        // Step over previous line terminator.
        let p = snippet_start - 1;
        if (input[p] == '\n' && p > 0 && input[p - 1] == '\r') {
            p -= 1;
        }
        // Scan backward to the start of that previous line.
        while (p > 0 && input[p - 1] != '\n' && input[p - 1] != '\r') {
            p -= 1;
        }
        snippet_start = p;
        if (snippet_line > 0) snippet_line -= 1;
        back_remaining -= 1;
    }

    // Find end of the line containing the end of the span.
    const span_end = if (span_len > 0) span_off + span_len else span_off;
    let end_pos = if (span_end > span_off && span_end > 0 && (input[span_end - 1] == '\n' || input[span_end - 1] == '\r')) span_end else span_end;
    // Advance to the end of the current line (including its newline) if not already at a line break.
    let at_newline_end = span_len > 0 && span_end > 0 && (input[span_end - 1] == '\n' || input[span_end - 1] == '\r');
    if (!at_newline_end) {
        while (end_pos < input.len && input[end_pos] != '\n' && input[end_pos] != '\r') {
            end_pos += 1;
        }
        if (end_pos < input.len) {
            if (input[end_pos] == '\r' && end_pos + 1 < input.len && input[end_pos + 1] == '\n') {
                end_pos += 2;
            } else {
                end_pos += 1;
            }
        }
    }

    // Walk forward `context_lines_after` additional lines.
    let fwd_remaining = context_lines_after;
    while (fwd_remaining > 0 && end_pos < input.len) {
        while (end_pos < input.len && input[end_pos] != '\n' && input[end_pos] != '\r') {
            end_pos += 1;
        }
        if (end_pos < input.len) {
            if (input[end_pos] == '\r' && end_pos + 1 < input.len && input[end_pos + 1] == '\n') {
                end_pos += 2;
            } else {
                end_pos += 1;
            }
        }
        fwd_remaining -= 1;
    }

    // Count total lines in [snippet_start, end_pos).
    let total_lines: usize = 0;
    let k = snippet_start;
    while (k < end_pos) {
        if (input[k] == '\r') {
            total_lines += 1;
            if (k + 1 < end_pos && input[k + 1] == '\n') {
                k += 2;
            } else {
                k += 1;
            }
        } else if (input[k] == '\n') {
            total_lines += 1;
            k += 1;
        } else {
            k += 1;
        }
    }
    if (end_pos > snippet_start && input[end_pos - 1] != '\n' && input[end_pos - 1] != '\r') {
        total_lines += 1;
    }

    return MietteSpanContents.new(
        input[snippet_start..end_pos],
        SourceSpan.fromTuple(snippet_start, end_pos - snippet_start),
        snippet_line,
        0,
        total_lines,
    );
}

/// Source code backed by a UTF-8 string slice.
pub struct StringSource {
    pub content: []const u8,

    pub static fn new(content: []const u8): StringSource {
        return StringSource { content: content };
    }

    pub fn asStr(): []const u8 {
        return _.content;
    }

    pub fn asBytes(): []const u8 {
        return _.content;
    }

    pub fn len(): usize {
        return _.content.len;
    }

    pub fn isEmpty(): bool {
        return _.content.len == 0;
    }

    pub fn isValidUtf8(): bool {
        return utf8IsValid(_.content);
    }

    /// Read a span with `context_lines_before` and `context_lines_after` context lines.
    pub fn readSpan(
        span: SourceSpan,
        context_lines_before: usize,
        context_lines_after: usize,
    ): MietteSpanContents! {
        return contextInfo(_.content, span, context_lines_before, context_lines_after);
    }

    /// Read a span expanded to full line boundaries plus context lines.
    pub fn readSpanWithContext(
        span: SourceSpan,
        context_lines_before: usize,
        context_lines_after: usize,
    ): MietteSpanContents! {
        return readSpanFullLines(_.content, span, context_lines_before, context_lines_after);
    }

    /// Convert 1-based `(line, col)` to a `SourceOffset`.
    pub fn offsetFromLocation(line: usize, col: usize): SourceOffset {
        return SourceOffset.fromLocation(_.content, line, col);
    }

    /// Convert a byte offset to 1-based `LineCol`.
    pub fn locationFromOffset(byte_offset: usize): LineCol {
        return SourceOffset.new(byte_offset).toLocation(_.content);
    }
}

/// Source code backed by a raw byte slice.
pub struct ByteSliceSource {
    pub bytes: []const u8,

    pub static fn new(bytes: []const u8): ByteSliceSource {
        return ByteSliceSource { bytes: bytes };
    }

    pub fn asBytes(): []const u8 {
        return _.bytes;
    }

    pub fn len(): usize {
        return _.bytes.len;
    }

    pub fn isEmpty(): bool {
        return _.bytes.len == 0;
    }

    /// Read a span with `context_lines_before` and `context_lines_after` context lines.
    pub fn readSpan(
        span: SourceSpan,
        context_lines_before: usize,
        context_lines_after: usize,
    ): MietteSpanContents! {
        return contextInfo(_.bytes, span, context_lines_before, context_lines_after);
    }

    /// Read a span expanded to full line boundaries plus context lines.
    pub fn readSpanWithContext(
        span: SourceSpan,
        context_lines_before: usize,
        context_lines_after: usize,
    ): MietteSpanContents! {
        return readSpanFullLines(_.bytes, span, context_lines_before, context_lines_after);
    }
}

/// Utility struct for attaching a filename and optional language to a `SourceCode`.
/// Ported from `miette::NamedSource`.
pub struct NamedSource {
    pub source_name: []const u8,
    pub content: []const u8,
    pub lang: ([]const u8)?,

    /// Create a new `NamedSource` from a name (e.g. filename) and source text.
    pub static fn new(source_name: []const u8, content: []const u8): NamedSource {
        return NamedSource {
            source_name: source_name,
            content: content,
            lang: null,
        };
    }

    /// Create a new `NamedSource` with an explicit syntax-highlighting language.
    pub static fn newWithLanguage(source_name: []const u8, content: []const u8, language_name: []const u8): NamedSource {
        return NamedSource {
            source_name: source_name,
            content: content,
            lang: language_name,
        };
    }

    /// Gets the name of this `NamedSource`.
    pub fn name(): []const u8 {
        return _.source_name;
    }

    /// Returns the underlying source text.
    pub fn inner(): []const u8 {
        return _.content;
    }

    /// Returns the optional language name.
    pub fn language(): ([]const u8)? {
        return _.lang;
    }

    /// Return a copy of this `NamedSource` with `language` set for syntax highlighting.
    pub fn withLanguage(language_name: []const u8): NamedSource {
        let res = _.*;
        res.lang = language_name;
        return res;
    }

    /// Byte length of the underlying source.
    pub fn len(): usize {
        return _.content.len;
    }

    /// Returns true if the underlying source is empty.
    pub fn isEmpty(): bool {
        return _.content.len == 0;
    }

    /// Read a span from this `NamedSource` with context lines, attaching `name` and `language`.
    pub fn readSpan(
        span: SourceSpan,
        context_lines_before: usize,
        context_lines_after: usize,
    ): MietteSpanContents! {
        const inner_contents = try contextInfo(_.content, span, context_lines_before, context_lines_after);
        let contents = MietteSpanContents.newNamed(
            _.source_name,
            inner_contents.data(),
            inner_contents.span(),
            inner_contents.line(),
            inner_contents.column(),
            inner_contents.lineCount(),
        );
        if (l := _.lang) {
            contents = contents.withLanguage(l);
        }
        return contents;
    }

    /// Read a span expanded to full line boundaries plus context lines, attaching `name` and `language`.
    pub fn readSpanWithContext(
        span: SourceSpan,
        context_lines_before: usize,
        context_lines_after: usize,
    ): MietteSpanContents! {
        const inner_contents = try readSpanFullLines(_.content, span, context_lines_before, context_lines_after);
        let contents = MietteSpanContents.newNamed(
            _.source_name,
            inner_contents.data(),
            inner_contents.span(),
            inner_contents.line(),
            inner_contents.column(),
            inner_contents.lineCount(),
        );
        if (l := _.lang) {
            contents = contents.withLanguage(l);
        }
        return contents;
    }

    /// Convert to a unified `SourceCode` handle.
    pub fn toSourceCode(): SourceCode {
        return SourceCode.fromNamed(_.*);
    }

    /// Equality comparison.
    pub fn equals(other: NamedSource): bool {
        if (!std.mem.eql(u8, _.source_name, other.source_name)) return false;
        if (!std.mem.eql(u8, _.content, other.content)) return false;
        if (a := _.lang) {
            if (b := other.lang) {
                return std.mem.eql(u8, a, b);
            }
            return false;
        }
        return other.lang == null;
    }
}

/// Discriminant for `SourceCode` unified handle.
pub enum SourceCodeKind {
    String,
    Bytes,
    Named,
}

/// Concrete unified `SourceCode` value usable in diagnostics and report handlers
/// without dynamic heap-allocated trait objects.
pub struct SourceCode {
    pub kind: SourceCodeKind,
    pub data_bytes: []const u8,
    pub source_name: ([]const u8)?,
    pub lang: ([]const u8)?,

    /// Construct a `SourceCode` from a plain UTF-8 string slice.
    pub static fn fromStr(text: []const u8): SourceCode {
        return SourceCode {
            kind: SourceCodeKind.String,
            data_bytes: text,
            source_name: null,
            lang: null,
        };
    }

    /// Construct a `SourceCode` from a `StringSource`.
    pub static fn fromStringSource(src: StringSource): SourceCode {
        return SourceCode.fromStr(src.content);
    }

    /// Construct a `SourceCode` from a raw byte slice.
    pub static fn fromBytes(raw_bytes: []const u8): SourceCode {
        return SourceCode {
            kind: SourceCodeKind.Bytes,
            data_bytes: raw_bytes,
            source_name: null,
            lang: null,
        };
    }

    /// Construct a `SourceCode` from a `ByteSliceSource`.
    pub static fn fromByteSliceSource(src: ByteSliceSource): SourceCode {
        return SourceCode.fromBytes(src.bytes);
    }

    /// Construct a `SourceCode` from a `NamedSource`.
    pub static fn fromNamed(named_src: NamedSource): SourceCode {
        return SourceCode {
            kind: SourceCodeKind.Named,
            data_bytes: named_src.content,
            source_name: named_src.source_name,
            lang: named_src.lang,
        };
    }

    /// Construct a named `SourceCode` directly from filename and text.
    pub static fn named(filename: []const u8, text: []const u8): SourceCode {
        return SourceCode {
            kind: SourceCodeKind.Named,
            data_bytes: text,
            source_name: filename,
            lang: null,
        };
    }

    /// Return a copy with `language` set.
    pub fn withLanguage(language_name: []const u8): SourceCode {
        let res = _.*;
        res.lang = language_name;
        return res;
    }

    /// Return a copy with `source_name` set.
    pub fn withName(filename: []const u8): SourceCode {
        let res = _.*;
        res.kind = SourceCodeKind.Named;
        res.source_name = filename;
        return res;
    }

    /// Raw bytes of this `SourceCode`.
    pub fn bytes(): []const u8 {
        return _.data_bytes;
    }

    /// Optional filename / source name.
    pub fn name(): ([]const u8)? {
        return _.source_name;
    }

    /// Optional language identifier.
    pub fn language(): ([]const u8)? {
        return _.lang;
    }

    /// Total length in bytes.
    pub fn len(): usize {
        return _.data_bytes.len;
    }

    /// Returns true if the source is empty.
    pub fn isEmpty(): bool {
        return _.data_bytes.len == 0;
    }

    /// Read a span using `contextInfo`, attaching name and language if present.
    pub fn readSpan(
        span: SourceSpan,
        context_lines_before: usize,
        context_lines_after: usize,
    ): MietteSpanContents! {
        let contents = try contextInfo(_.data_bytes, span, context_lines_before, context_lines_after);
        if (n := _.source_name) {
            contents = contents.withName(n);
        }
        if (l := _.lang) {
            contents = contents.withLanguage(l);
        }
        return contents;
    }

    /// Read a span expanded to full line boundaries plus context lines,
    /// attaching name and language if present.
    pub fn readSpanWithContext(
        span: SourceSpan,
        context_lines_before: usize,
        context_lines_after: usize,
    ): MietteSpanContents! {
        let contents = try readSpanFullLines(_.data_bytes, span, context_lines_before, context_lines_after);
        if (n := _.source_name) {
            contents = contents.withName(n);
        }
        if (l := _.lang) {
            contents = contents.withLanguage(l);
        }
        return contents;
    }

    /// Compute the 0-based `(line, column)` of a byte offset in this source.
    pub fn lineColAt(byte_offset: usize): LineCol {
        return SourceOffset.new(byte_offset).toLocation(_.data_bytes);
    }

    /// Compute the byte offset of a 1-based `(line, column)` in this source.
    pub fn offsetAt(line_1based: usize, col_1based: usize): SourceOffset {
        return SourceOffset.fromLocation(_.data_bytes, line_1based, col_1based);
    }
}

/// Find the smallest byte index `>= idx` (clamped to `data.len`) that lies on a UTF-8 char boundary.
pub fn ceilCharBoundary(data: []const u8, idx: usize): usize {
    if (idx >= data.len) return data.len;
    let cur = idx;
    while (cur < data.len && !isCharBoundary(data, cur)) {
        cur += 1;
    }
    return cur;
}

/// Snap a byte index to a UTF-8 boundary: floor if `snap_start` is true, ceil if false.
pub fn snapCharBoundary(data: []const u8, idx: usize, snap_start: bool): usize {
    if (snap_start) {
        return floorCharBoundary(data, idx);
    }
    return ceilCharBoundary(data, idx);
}

/// Count total lines in `input` (supporting LF, CRLF, and CR).
pub fn countLines(input: []const u8): usize {
    if (input.len == 0) return 0;
    let lines: usize = 0;
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '\r') {
            lines += 1;
            if (i + 1 < input.len && input[i + 1] == '\n') {
                i += 2;
            } else {
                i += 1;
            }
        } else if (input[i] == '\n') {
            lines += 1;
            i += 1;
        } else {
            i += 1;
        }
    }
    if (input[input.len - 1] != '\n' && input[input.len - 1] != '\r') {
        lines += 1;
    }
    return lines;
}

/// Extract the text of a 0-indexed line from `input` without trailing `\r` / `\n`.
pub fn extractLineText(input: []const u8, target_line: usize): ([]const u8)? {
    let cur_line: usize = 0;
    let line_start: usize = 0;
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '\r' || input[i] == '\n') {
            if (cur_line == target_line) {
                return input[line_start..i];
            }
            if (input[i] == '\r' && i + 1 < input.len && input[i + 1] == '\n') {
                i += 2;
            } else {
                i += 1;
            }
            cur_line += 1;
            line_start = i;
        } else {
            i += 1;
        }
    }
    if (cur_line == target_line && (line_start < input.len || (target_line == 0 && input.len == 0))) {
        return input[line_start..input.len];
    }
    return null;
}
