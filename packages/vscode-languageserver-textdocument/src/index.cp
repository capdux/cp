// Source: npm/vscode-languageserver-textdocument@1.0.16 (https://github.com/Microsoft/vscode-languageserver-node, MIT) | Upstream LOC: 298 -> CP LOC: 522 (175.2%)

const std = @import("std");

/// A tagging type for string properties that are actually URIs.
pub const DocumentUri = []const u8;

/// Errors returned by `TextDocument` operations.
pub const TextDocumentError = error{
    UnknownChangeEvent,
    OverlappingEdit,
    OutOfMemory,
};

/// ASCII Carriage Return (`\r`, 13).
pub const CHAR_CODE_CR: u8 = 13;
/// ASCII Line Feed (`\n`, 10).
pub const CHAR_CODE_LF: u8 = 10;

/// Position in a text document expressed as zero-based line and character offset.
pub struct Position {
    /// Line position in a document (zero-based).
    pub line: i64,
    /// Character offset on a line in a document (zero-based).
    pub character: i64,

    pub static fn init(line: i64, character: i64) -> Position {
        return Position{ .line = line, .character = character };
    }
}

/// A range in a text document expressed as (zero-based) start and end positions.
pub struct Range {
    /// The range's start position.
    pub start: Position,
    /// The range's end position.
    pub end: Position,

    pub static fn init(start: Position, end: Position) -> Range {
        return Range{ .start = start, .end = end };
    }
}

/// A text edit applicable to a text document.
pub struct TextEdit {
    /// The range of the text document to be manipulated.
    pub range: Range,
    /// The string to be inserted. For delete operations use an empty string.
    pub newText: []const u8,

    pub static fn init(range: Range, new_text: []const u8) -> TextEdit {
        return TextEdit{ .range = range, .newText = new_text };
    }
}

/// An event describing a change to a text document.
/// If `range` and `rangeLength` are omitted (`null`), `text` is the full content of the document.
pub struct TextDocumentContentChangeEvent {
    /// The range of the document that changed (present for incremental changes).
    pub range: Range?,
    /// The optional length of the range that got replaced (deprecated).
    pub rangeLength: usize?,
    /// The new text for the provided range or whole document.
    pub text: []const u8,
    /// Internal validity flag so malformed events can be represented and rejected.
    pub valid: bool,

    pub static fn incremental(range: Range, text: []const u8) -> TextDocumentContentChangeEvent {
        return TextDocumentContentChangeEvent{
            .range = range,
            .rangeLength = null,
            .text = text,
            .valid = true,
        };
    }

    pub static fn incrementalWithLength(
        range: Range,
        range_length: usize,
        text: []const u8,
    ) -> TextDocumentContentChangeEvent {
        return TextDocumentContentChangeEvent{
            .range = range,
            .rangeLength = range_length,
            .text = text,
            .valid = true,
        };
    }

    pub static fn full(text: []const u8) -> TextDocumentContentChangeEvent {
        return TextDocumentContentChangeEvent{
            .range = null,
            .rangeLength = null,
            .text = text,
            .valid = true,
        };
    }
}

/// Check if a byte is an end-of-line character (`\r` or `\n`).
pub fn isEOL(ch: u8) -> bool {
    return ch == CHAR_CODE_CR or ch == CHAR_CODE_LF;
}

/// Return a range with `start <= end`, swapping `start` and `end` if reversed.
pub fn getWellformedRange(range: Range) -> Range {
    const s = range.start;
    const e = range.end;
    if (s.line > e.line or (s.line == e.line and s.character > e.character)) {
        return Range{ .start = e, .end = s };
    }
    return range;
}

/// Return a `TextEdit` whose range is guaranteed to be well-formed (`start <= end`).
pub fn getWellformedEdit(text_edit: TextEdit) -> TextEdit {
    const r = getWellformedRange(text_edit.range);
    return TextEdit{ .range = r, .newText = text_edit.newText };
}

/// Compute line start offsets for `text`, starting at `text_offset`.
/// Mirrors `computeLineOffsets(text, isAtLineStart, textOffset = 0)`.
pub fn computeLineOffsets(
    allocator: std.mem.Allocator,
    text: []const u8,
    is_at_line_start: bool,
    text_offset: usize,
) -> !std.ArrayListUnmanaged(usize) {
    let result: std.ArrayListUnmanaged(usize) = .{};
    errdefer result.deinit(allocator);
    if (is_at_line_start) {
        try result.append(allocator, text_offset);
    }
    let i: usize = 0;
    while (i < text.len) {
        const ch = text[i];
        if (isEOL(ch)) {
            if (ch == CHAR_CODE_CR and i + 1 < text.len and text[i + 1] == CHAR_CODE_LF) {
                i += 1;
            }
            try result.append(allocator, text_offset + i + 1);
        }
        i += 1;
    }
    return result;
}

fn compareTextEdits(a: TextEdit, b: TextEdit) -> i64 {
    const diff = a.range.start.line - b.range.start.line;
    if (diff == 0) {
        return a.range.start.character - b.range.start.character;
    }
    return diff;
}

/// Stable merge sort for `TextEdit` slices (mirrors `mergeSort` in `lib/esm/main.js`).
pub fn mergeSortEdits(allocator: std.mem.Allocator, data: []TextEdit) -> !void {
    if (data.len <= 1) return;
    const p: usize = data.len / 2;
    let left = try allocator.dupe(TextEdit, data[0..p]);
    defer allocator.free(left);
    let right = try allocator.dupe(TextEdit, data[p..]);
    defer allocator.free(right);

    try mergeSortEdits(allocator, left);
    try mergeSortEdits(allocator, right);

    let left_idx: usize = 0;
    let right_idx: usize = 0;
    let i: usize = 0;
    while (left_idx < left.len and right_idx < right.len) {
        const ret = compareTextEdits(left[left_idx], right[right_idx]);
        if (ret <= 0) {
            data[i] = left[left_idx];
            i += 1;
            left_idx += 1;
        } else {
            data[i] = right[right_idx];
            i += 1;
            right_idx += 1;
        }
    }
    while (left_idx < left.len) {
        data[i] = left[left_idx];
        i += 1;
        left_idx += 1;
    }
    while (right_idx < right.len) {
        data[i] = right[right_idx];
        i += 1;
        right_idx += 1;
    }
}

/// A simple text document implementation keeping its content in memory with incremental
/// line-offset maintenance (1:1 port of `FullTextDocument` / `TextDocument`).
pub struct TextDocument {
    allocator: std.mem.Allocator,
    _uri: []u8,
    _languageId: []u8,
    _version: i64,
    _content: []u8,
    _lineOffsets: std.ArrayListUnmanaged(usize)?,

    /// Creates a new text document (mirrors `TextDocument.create`).
    pub static fn create(
        allocator: std.mem.Allocator,
        doc_uri: DocumentUri,
        language_id: []const u8,
        doc_version: i64,
        content: []const u8,
    ) -> !TextDocument {
        const uri_copy = try allocator.dupe(u8, doc_uri);
        errdefer allocator.free(uri_copy);
        const lang_copy = try allocator.dupe(u8, language_id);
        errdefer allocator.free(lang_copy);
        const content_copy = try allocator.dupe(u8, content);
        return TextDocument{
            .allocator = allocator,
            ._uri = uri_copy,
            ._languageId = lang_copy,
            ._version = doc_version,
            ._content = content_copy,
            ._lineOffsets = null,
        };
    }

    /// Release all memory owned by this document.
    pub fn deinit(*_) {
        _.allocator.free(_._uri);
        _.allocator.free(_._languageId);
        _.allocator.free(_._content);
        if (_._lineOffsets != null) {
            let lo = _._lineOffsets.?;
            lo.deinit(_.allocator);
            _._lineOffsets = null;
        }
    }

    /// The associated URI for this document.
    pub fn uri() -> DocumentUri {
        return _._uri;
    }

    /// The identifier of the language associated with this document.
    pub fn languageId() -> []const u8 {
        return _._languageId;
    }

    /// The version number of this document.
    pub fn version() -> i64 {
        return _._version;
    }

    /// Get the text of this document, or a substring if `range` is provided.
    pub fn getText(*_, range: Range?) -> ![]const u8 {
        if (r := range) {
            const wf = getWellformedRange(r);
            const start = try _.offsetAt(wf.start);
            const end = try _.offsetAt(wf.end);
            return _._content[start..end];
        }
        return _._content;
    }

    /// Internal helper to clear cached line offsets.
    fn clearLineOffsets(*_) {
        if (_._lineOffsets != null) {
            let lo = _._lineOffsets.?;
            lo.deinit(_.allocator);
            _._lineOffsets = null;
        }
    }

    /// Lazily compute and return the line offsets slice.
    pub fn getLineOffsets(*_) -> ![]usize {
        if (_._lineOffsets == null) {
            _._lineOffsets = try computeLineOffsets(_.allocator, _._content, true, 0);
        }
        return _._lineOffsets.?.items;
    }

    /// Updates this document by applying incremental or full content changes and bumping its version.
    /// Mirrors `FullTextDocument.prototype.update` and `TextDocument.update`.
    pub fn update(*_, changes: []const TextDocumentContentChangeEvent, new_version: i64) -> TextDocumentError!void {
        let ci: usize = 0;
        while (ci < changes.len) {
            const change = changes[ci];
            if (TextDocument.isIncremental(change)) {
                const range = getWellformedRange(change.range.?);
                const start_offset = try _.offsetAt(range.start);
                const end_offset = try _.offsetAt(range.end);

                // Rebuild content: content[0..start_offset] + change.text + content[end_offset..]
                const new_len = start_offset + change.text.len + (_._content.len - end_offset);
                let new_content = try _.allocator.alloc(u8, new_len);
                @memcpy(new_content[0..start_offset], _._content[0..start_offset]);
                @memcpy(new_content[start_offset .. start_offset + change.text.len], change.text);
                @memcpy(new_content[start_offset + change.text.len .. new_len], _._content[end_offset..]);
                _.allocator.free(_._content);
                _._content = new_content;

                const inserted_end_offset = start_offset + change.text.len;
                const crlf_at_start = start_offset > 0 and start_offset < _._content.len and
                    _._content[start_offset - 1] == CHAR_CODE_CR and _._content[start_offset] == CHAR_CODE_LF;
                const crlf_at_end = inserted_end_offset > 0 and inserted_end_offset < _._content.len and
                    _._content[inserted_end_offset - 1] == CHAR_CODE_CR and _._content[inserted_end_offset] == CHAR_CODE_LF;
                if (crlf_at_start or crlf_at_end) {
                    // A CRLF pair across an edit boundary is not included in the inserted text's line offsets.
                    _.clearLineOffsets();
                    ci += 1;
                    continue;
                }

                // Update line offsets incrementally
                const start_line: usize = if (range.start.line > 0) @as(usize, @intCast(range.start.line)) else 0;
                const end_line: usize = if (range.end.line > 0) @as(usize, @intCast(range.end.line)) else 0;
                let added = try computeLineOffsets(_.allocator, change.text, false, start_offset);
                defer added.deinit(_.allocator);

                let lo = _._lineOffsets.?;
                const removed_count = end_line - start_line;
                if (removed_count == added.items.len) {
                    let i: usize = 0;
                    while (i < added.items.len) {
                        lo.items[i + start_line + 1] = added.items[i];
                        i += 1;
                    }
                } else {
                    // Splice: lo[0..start_line+1] + added + lo[end_line+1..]
                    let next_lo: std.ArrayListUnmanaged(usize) = .{};
                    errdefer next_lo.deinit(_.allocator);
                    const prefix_end = if (start_line + 1 <= lo.items.len) start_line + 1 else lo.items.len;
                    try next_lo.appendSlice(_.allocator, lo.items[0..prefix_end]);
                    try next_lo.appendSlice(_.allocator, added.items);
                    if (end_line + 1 < lo.items.len) {
                        try next_lo.appendSlice(_.allocator, lo.items[end_line + 1 ..]);
                    }
                    lo.deinit(_.allocator);
                    lo = next_lo;
                }

                const diff: i64 = @as(i64, @intCast(change.text.len)) - @as(i64, @intCast(end_offset - start_offset));
                if (diff != 0) {
                    let i: usize = start_line + 1 + added.items.len;
                    while (i < lo.items.len) {
                        const cur: i64 = @as(i64, @intCast(lo.items[i]));
                        lo.items[i] = @as(usize, @intCast(cur + diff));
                        i += 1;
                    }
                }
                _._lineOffsets = lo;
            } else if (TextDocument.isFull(change)) {
                const new_content = try _.allocator.dupe(u8, change.text);
                _.allocator.free(_._content);
                _._content = new_content;
                _.clearLineOffsets();
            } else {
                return TextDocumentError.UnknownChangeEvent;
            }
            ci += 1;
        }
        _._version = new_version;
    }

    /// Converts a zero-based offset to a `Position`.
    pub fn positionAt(*_, offset_in: i64) -> !Position {
        let clamped: usize = 0;
        if (offset_in > 0) {
            const u_off: usize = @as(usize, @intCast(offset_in));
            clamped = if (u_off < _._content.len) u_off else _._content.len;
        }
        const line_offsets = try _.getLineOffsets();
        let low: usize = 0;
        let high: usize = line_offsets.len;
        if (high == 0) {
            return Position{ .line = 0, .character = @as(i64, @intCast(clamped)) };
        }
        while (low < high) {
            const mid = (low + high) / 2;
            if (line_offsets[mid] > clamped) {
                high = mid;
            } else {
                low = mid + 1;
            }
        }
        const line = low - 1;
        const adj = _.ensureBeforeEOL(clamped, line_offsets[line]);
        return Position{
            .line = @as(i64, @intCast(line)),
            .character = @as(i64, @intCast(adj - line_offsets[line])),
        };
    }

    /// Converts a `Position` to a zero-based byte offset.
    pub fn offsetAt(*_, position: Position) -> !usize {
        const line_offsets = try _.getLineOffsets();
        if (position.line < 0) {
            return 0;
        }
        const line_idx: usize = @as(usize, @intCast(position.line));
        if (line_idx >= line_offsets.len) {
            return _._content.len;
        }
        const line_offset = line_offsets[line_idx];
        if (position.character <= 0) {
            return line_offset;
        }
        const next_line_offset = if (line_idx + 1 < line_offsets.len) line_offsets[line_idx + 1] else _._content.len;
        const char_u: usize = @as(usize, @intCast(position.character));
        const candidate = line_offset + char_u;
        const bounded = if (candidate < next_line_offset) candidate else next_line_offset;
        return _.ensureBeforeEOL(bounded, line_offset);
    }

    /// Gets the range of the entire line, without any newline characters.
    pub fn getLineRange(*_, line: i64) -> !Range {
        const line_offsets = try _.getLineOffsets();
        if (line < 0) {
            return Range{
                .start = Position{ .line = 0, .character = 0 },
                .end = Position{ .line = 0, .character = 0 },
            };
        }
        const line_u: usize = @as(usize, @intCast(line));
        if (line_u >= line_offsets.len) {
            const last_line = line_offsets.len - 1;
            const last_line_i: i64 = @as(i64, @intCast(last_line));
            const last_char: i64 = @as(i64, @intCast(_._content.len - line_offsets[last_line]));
            return Range{
                .start = Position{ .line = last_line_i, .character = 0 },
                .end = Position{ .line = last_line_i, .character = last_char },
            };
        }
        const start_offset = line_offsets[line_u];
        const next_line_offset = if (line_u + 1 < line_offsets.len) line_offsets[line_u + 1] else _._content.len;
        const end_offset = _.ensureBeforeEOL(next_line_offset, start_offset);
        return Range{
            .start = Position{ .line = line, .character = 0 },
            .end = Position{ .line = line, .character = @as(i64, @intCast(end_offset - start_offset)) },
        };
    }

    /// Gets the end-of-line character(s) for a line (empty string if out of bounds or no trailing EOL).
    pub fn getEOLCharacters(*_, line: i64) -> ![]const u8 {
        const line_offsets = try _.getLineOffsets();
        if (line < 0) return "";
        const line_u: usize = @as(usize, @intCast(line));
        if (line_u >= line_offsets.len) return "";
        const next_line_offset = if (line_u + 1 < line_offsets.len) line_offsets[line_u + 1] else _._content.len;
        const eol_offset = _.ensureBeforeEOL(next_line_offset, line_offsets[line_u]);
        return _._content[eol_offset..next_line_offset];
    }

    /// Step `offset` backward past any EOL characters while staying `>= line_offset`.
    pub fn ensureBeforeEOL(offset: usize, line_offset: usize) -> usize {
        let cur = offset;
        while (cur > line_offset and isEOL(_._content[cur - 1])) {
            cur -= 1;
        }
        return cur;
    }

    /// The number of lines in this document.
    pub fn lineCount(*_) -> !usize {
        const lo = try _.getLineOffsets();
        return lo.len;
    }

    /// Returns `true` if `event` represents an incremental content change.
    pub static fn isIncremental(event: TextDocumentContentChangeEvent) -> bool {
        return event.valid and event.range != null;
    }

    /// Returns `true` if `event` represents a full-document content change.
    pub static fn isFull(event: TextDocumentContentChangeEvent) -> bool {
        return event.valid and event.range == null and event.rangeLength == null;
    }

    /// Apply a list of non-overlapping `TextEdit`s to `doc` and return the resulting text string.
    /// Mirrors `TextDocument.applyEdits(document, edits)`.
    pub static fn applyEdits(
        allocator: std.mem.Allocator,
        doc: *TextDocument,
        edits: []const TextEdit,
    ) -> TextDocumentError![]u8 {
        const text = try doc.getText(null);
        let sorted = try allocator.alloc(TextEdit, edits.len);
        defer allocator.free(sorted);
        let idx: usize = 0;
        while (idx < edits.len) {
            sorted[idx] = getWellformedEdit(edits[idx]);
            idx += 1;
        }
        try mergeSortEdits(allocator, sorted);

        let last_modified_offset: usize = 0;
        let out: std.ArrayListUnmanaged(u8) = .{};
        errdefer out.deinit(allocator);

        let ei: usize = 0;
        while (ei < sorted.len) {
            const e = sorted[ei];
            const start_offset = try doc.offsetAt(e.range.start);
            if (start_offset < last_modified_offset) {
                return TextDocumentError.OverlappingEdit;
            } else if (start_offset > last_modified_offset) {
                try out.appendSlice(allocator, text[last_modified_offset..start_offset]);
            }
            if (e.newText.len > 0) {
                try out.appendSlice(allocator, e.newText);
            }
            last_modified_offset = try doc.offsetAt(e.range.end);
            ei += 1;
        }
        try out.appendSlice(allocator, text[last_modified_offset..]);
        return try out.toOwnedSlice(allocator);
    }
}

/// Alias matching the internal class name `FullTextDocument`.
pub const FullTextDocument = TextDocument;
