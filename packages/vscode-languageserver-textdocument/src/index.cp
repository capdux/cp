// Source: npm/vscode-languageserver-textdocument@1.0.16 (https://github.com/Microsoft/vscode-languageserver-node, MIT) | Upstream LOC: 298 -> CP LOC: 307 (103.0%)
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const DocumentUri = []const u8;
pub const TextDocumentError = error{ UnknownChangeEvent, OverlappingEdit, OutOfMemory };
pub const CHAR_CODE_CR: u8 = 13;
pub const CHAR_CODE_LF: u8 = 10;

pub struct Position {
    pub line: i64,
    pub character: i64,
    pub static fn init(line: i64, character: i64) -> Position { return Position{ .line = line, .character = character }; }
}

pub struct Range {
    pub start: Position,
    pub end: Position,
    pub static fn init(start: Position, end: Position) -> Range { return Range{ .start = start, .end = end }; }
}

pub struct TextEdit {
    pub range: Range,
    pub newText: []const u8,
    pub static fn init(range: Range, new_text: []const u8) -> TextEdit { return TextEdit{ .range = range, .newText = new_text }; }
}

pub struct TextDocumentContentChangeEvent {
    pub range: Range?,
    pub rangeLength: usize?,
    pub text: []const u8,
    pub valid: bool,

    pub static fn incremental(range: Range, text: []const u8) -> TextDocumentContentChangeEvent {
        return TextDocumentContentChangeEvent{ .range = range, .rangeLength = null, .text = text, .valid = true };
    }
    pub static fn incrementalWithLength(range: Range, range_length: usize, text: []const u8) -> TextDocumentContentChangeEvent {
        return TextDocumentContentChangeEvent{ .range = range, .rangeLength = range_length, .text = text, .valid = true };
    }
    pub static fn full(text: []const u8) -> TextDocumentContentChangeEvent {
        return TextDocumentContentChangeEvent{ .range = null, .rangeLength = null, .text = text, .valid = true };
    }
}

pub fn isEOL(ch: u8) -> bool { return ch == CHAR_CODE_CR or ch == CHAR_CODE_LF; }

pub fn getWellformedRange(range: Range) -> Range {
    const s = range.start;
    const e = range.end;
    if (s.line > e.line or (s.line == e.line and s.character > e.character)) return Range{ .start = e, .end = s };
    return range;
}

pub fn getWellformedEdit(text_edit: TextEdit) -> TextEdit {
    return TextEdit{ .range = getWellformedRange(text_edit.range), .newText = text_edit.newText };
}

pub fn computeLineOffsets(
    allocator: std.mem.Allocator,
    text: []const u8,
    is_at_line_start: bool,
    text_offset: usize,
) -> TextDocumentError!std.ArrayListUnmanaged(usize) {
    let result: std.ArrayListUnmanaged(usize) = .empty;
    errdefer result.deinit(allocator);
    if (is_at_line_start) try result.append(allocator, text_offset);
    let i: usize = 0;
    while (i < text.len) {
        const ch = text[i];
        if (isEOL(ch)) {
            if (ch == CHAR_CODE_CR and i + 1 < text.len and text[i + 1] == CHAR_CODE_LF) i += 1;
            try result.append(allocator, text_offset + i + 1);
        }
        i += 1;
    }
    return result;
}

fn editLessThan(_: void, a: TextEdit, b: TextEdit) -> bool {
    const diff = a.range.start.line - b.range.start.line;
    return if (diff == 0) a.range.start.character < b.range.start.character else diff < 0;
}

pub fn mergeSortEdits(_: std.mem.Allocator, data: []TextEdit) -> TextDocumentError!void {
    std.sort.insertion(TextEdit, data, {}, editLessThan);
}

pub struct TextDocument {
    allocator: std.mem.Allocator,
    _uri: []u8,
    _languageId: []u8,
    _version: i64,
    _content: []u8,
    _lineOffsets: std.ArrayListUnmanaged(usize)?,

    pub static fn create(
        allocator: std.mem.Allocator,
        doc_uri: DocumentUri,
        language_id: []const u8,
        doc_version: i64,
        content: []const u8,
    ) -> !TextDocument {
        const uri_copy = try unsafe { allocator.dupe(u8, doc_uri) };
        errdefer { unsafe { allocator.free(uri_copy); } }
        const lang_copy = try unsafe { allocator.dupe(u8, language_id) };
        errdefer { unsafe { allocator.free(lang_copy); } }
        const content_copy = try unsafe { allocator.dupe(u8, content) };
        return TextDocument{
            .allocator = allocator,
            ._uri = uri_copy,
            ._languageId = lang_copy,
            ._version = doc_version,
            ._content = content_copy,
            ._lineOffsets = null,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_._uri); }
        unsafe { _.allocator.free(_._languageId); }
        unsafe { _.allocator.free(_._content); }
        _.clearLineOffsets();
    }

    pub fn uri() -> DocumentUri { return _._uri; }
    pub fn languageId() -> []const u8 { return _._languageId; }
    pub fn version() -> i64 { return _._version; }

    pub fn getText(*_, range: Range?) -> TextDocumentError![]const u8 {
        if (r := range) {
            const wf = getWellformedRange(r);
            return _._content[try _.offsetAt(wf.start) .. try _.offsetAt(wf.end)];
        }
        return _._content;
    }

    fn clearLineOffsets(*_) {
        if (_._lineOffsets != null) {
            let lo = _._lineOffsets.?;
            lo.deinit(_.allocator);
            _._lineOffsets = null;
        }
    }

    pub fn getLineOffsets(*_) -> TextDocumentError![]usize {
        if (_._lineOffsets == null) _._lineOffsets = try computeLineOffsets(_.allocator, _._content, true, 0);
        return _._lineOffsets.?.items;
    }

    pub fn update(*_, changes: []const TextDocumentContentChangeEvent, new_version: i64) -> TextDocumentError!void {
        for (change of changes) {
            if (TextDocument.isIncremental(change)) {
                const range = getWellformedRange(change.range.?);
                const start_offset = try _.offsetAt(range.start);
                const end_offset = try _.offsetAt(range.end);

                const new_len = start_offset + change.text.len + (_._content.len - end_offset);
                let new_content = try unsafe { _.allocator.alloc(u8, new_len) };
                @memcpy(new_content[0..start_offset], _._content[0..start_offset]);
                @memcpy(new_content[start_offset .. start_offset + change.text.len], change.text);
                @memcpy(new_content[start_offset + change.text.len .. new_len], _._content[end_offset..]);
                unsafe { _.allocator.free(_._content); }
                _._content = new_content;

                const ins_end = start_offset + change.text.len;
                const crlf_start = start_offset > 0 and start_offset < _._content.len and _._content[start_offset - 1] == CHAR_CODE_CR and _._content[start_offset] == CHAR_CODE_LF;
                const crlf_end = ins_end > 0 and ins_end < _._content.len and _._content[ins_end - 1] == CHAR_CODE_CR and _._content[ins_end] == CHAR_CODE_LF;
                if (crlf_start or crlf_end) {
                    _.clearLineOffsets();
                    continue;
                }

                const start_line: usize = if (range.start.line > 0) @as(usize, @intCast(range.start.line)) else 0;
                const end_line: usize = if (range.end.line > 0) @as(usize, @intCast(range.end.line)) else 0;
                let added = try computeLineOffsets(_.allocator, change.text, false, start_offset);
                defer added.deinit(_.allocator);

                let lo = _._lineOffsets.?;
                if (end_line - start_line == added.items.len) {
                    let i: usize = 0;
                    while (i < added.items.len) {
                        lo.items[i + start_line + 1] = added.items[i];
                        i += 1;
                    }
                } else {
                    let next_lo: std.ArrayListUnmanaged(usize) = .empty;
                    errdefer next_lo.deinit(_.allocator);
                    const prefix_end = if (start_line + 1 <= lo.items.len) start_line + 1 else lo.items.len;
                    try next_lo.appendSlice(_.allocator, lo.items[0..prefix_end]);
                    try next_lo.appendSlice(_.allocator, added.items);
                    if (end_line + 1 < lo.items.len) try next_lo.appendSlice(_.allocator, lo.items[end_line + 1 ..]);
                    lo.deinit(_.allocator);
                    lo = next_lo;
                }

                const diff: i64 = @as(i64, @intCast(change.text.len)) - @as(i64, @intCast(end_offset - start_offset));
                if (diff != 0) {
                    let i: usize = start_line + 1 + added.items.len;
                    while (i < lo.items.len) {
                        lo.items[i] = @as(usize, @intCast(@as(i64, @intCast(lo.items[i])) + diff));
                        i += 1;
                    }
                }
                _._lineOffsets = lo;
            } else if (TextDocument.isFull(change)) {
                const new_content = try unsafe { _.allocator.dupe(u8, change.text) };
                unsafe { _.allocator.free(_._content); }
                _._content = new_content;
                _.clearLineOffsets();
            } else {
                return TextDocumentError.UnknownChangeEvent;
            }
        }
        _._version = new_version;
    }

    pub fn positionAt(*_, offset_in: i64) -> !Position {
        let clamped: usize = 0;
        if (offset_in > 0) {
            const u_off: usize = @as(usize, @intCast(offset_in));
            clamped = if (u_off < _._content.len) u_off else _._content.len;
        }
        const line_offsets = try _.getLineOffsets();
        let low: usize = 0;
        let high: usize = line_offsets.len;
        if (high == 0) return Position{ .line = 0, .character = @as(i64, @intCast(clamped)) };
        while (low < high) {
            const mid = (low + high) / 2;
            if (line_offsets[mid] > clamped) high = mid else low = mid + 1;
        }
        const line = low - 1;
        const adj = _.ensureBeforeEOL(clamped, line_offsets[line]);
        return Position{ .line = @as(i64, @intCast(line)), .character = @as(i64, @intCast(adj - line_offsets[line])) };
    }

    pub fn offsetAt(*_, position: Position) -> TextDocumentError!usize {
        const line_offsets = try _.getLineOffsets();
        if (position.line < 0) return 0;
        const line_idx: usize = @as(usize, @intCast(position.line));
        if (line_idx >= line_offsets.len) return _._content.len;
        const line_offset = line_offsets[line_idx];
        if (position.character <= 0) return line_offset;
        const next_off = if (line_idx + 1 < line_offsets.len) line_offsets[line_idx + 1] else _._content.len;
        const cand = line_offset + @as(usize, @intCast(position.character));
        return _.ensureBeforeEOL(if (cand < next_off) cand else next_off, line_offset);
    }

    pub fn getLineRange(*_, line: i64) -> !Range {
        const line_offsets = try _.getLineOffsets();
        if (line < 0) return Range{ .start = Position.init(0, 0), .end = Position.init(0, 0) };
        const line_u: usize = @as(usize, @intCast(line));
        if (line_u >= line_offsets.len) {
            const last = line_offsets.len - 1;
            const last_i: i64 = @as(i64, @intCast(last));
            return Range{ .start = Position.init(last_i, 0), .end = Position.init(last_i, @as(i64, @intCast(_._content.len - line_offsets[last]))) };
        }
        const start_off = line_offsets[line_u];
        const next_off = if (line_u + 1 < line_offsets.len) line_offsets[line_u + 1] else _._content.len;
        const end_off = _.ensureBeforeEOL(next_off, start_off);
        return Range{ .start = Position.init(line, 0), .end = Position.init(line, @as(i64, @intCast(end_off - start_off))) };
    }

    pub fn getEOLCharacters(*_, line: i64) -> ![]const u8 {
        const line_offsets = try _.getLineOffsets();
        if (line < 0) return "";
        const line_u: usize = @as(usize, @intCast(line));
        if (line_u >= line_offsets.len) return "";
        const next_off = if (line_u + 1 < line_offsets.len) line_offsets[line_u + 1] else _._content.len;
        return _._content[_.ensureBeforeEOL(next_off, line_offsets[line_u]) .. next_off];
    }

    pub fn ensureBeforeEOL(offset: usize, line_offset: usize) -> usize {
        let cur = offset;
        while (cur > line_offset and isEOL(_._content[cur - 1])) cur -= 1;
        return cur;
    }

    pub fn lineCount(*_) -> !usize { return (try _.getLineOffsets()).len; }
    pub static fn isIncremental(event: TextDocumentContentChangeEvent) -> bool { return event.valid and event.range != null; }
    pub static fn isFull(event: TextDocumentContentChangeEvent) -> bool { return event.valid and event.range == null and event.rangeLength == null; }

    pub static fn applyEdits(allocator: std.mem.Allocator, doc: *TextDocument, edits: []const TextEdit) -> TextDocumentError![]u8 {
        const text = try doc.getText(null);
        let sorted = try unsafe { allocator.alloc(TextEdit, edits.len) };
        defer { unsafe { allocator.free(sorted); } }
        let idx: usize = 0;
        while (idx < edits.len) {
            sorted[idx] = getWellformedEdit(edits[idx]);
            idx += 1;
        }
        try mergeSortEdits(allocator, sorted);

        let last_off: usize = 0;
        let out = OwnedBytes.init(allocator);
        for (e of sorted) {
            const start_off = try doc.offsetAt(e.range.start);
            if (start_off < last_off) return TextDocumentError.OverlappingEdit;
            if (start_off > last_off) try out.appendSlice(text[last_off..start_off]);
            if (e.newText.len > 0) try out.appendSlice(e.newText);
            last_off = try doc.offsetAt(e.range.end);
        }
        try out.appendSlice(text[last_off..]);
        return out.toOwnedSlice();
    }
}

pub const FullTextDocument = TextDocument;
