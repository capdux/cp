// Type definitions for CP

export class Position {
    line: i64,
    character: i64,
    fn init(line: i64, character: i64): Position;
}

export class Range {
    start: Position,
    end: Position,
    fn init(start: Position, end: Position): Range;
}

export class TextEdit {
    range: Range,
    newText: &[]u8,
    fn init(range: Range, new_text: &[]u8): TextEdit;
}

export class TextDocumentContentChangeEvent {
    range: Range?,
    rangeLength: usize?,
    text: &[]u8,
    valid: bool,
    fn incremental(range: Range, text: &[]u8): TextDocumentContentChangeEvent;
    fn incrementalWithLength(range: Range, range_length: usize, text: &[]u8): TextDocumentContentChangeEvent;
    fn full(text: &[]u8): TextDocumentContentChangeEvent;
}

export fn isEOL(ch: u8): bool;
export fn getWellformedRange(range: Range): Range;
export fn getWellformedEdit(text_edit: TextEdit): TextEdit;
export fn computeLineOffsets(allocator: std.mem.Allocator, text: &[]u8, is_at_line_start: bool, text_offset: usize): !std.ArrayListUnmanaged(usize);
export fn compareTextEdits(a: TextEdit, b: TextEdit): i64;
export fn mergeSortEdits(allocator: std.mem.Allocator, data: []TextEdit): !void;
export class TextDocument {
    allocator: std.mem.Allocator,
    _uri: []u8,
    _languageId: []u8,
    _version: i64,
    _content: []u8,
    _lineOffsets: std.ArrayListUnmanaged(usize)?,
    fn create(allocator: std.mem.Allocator, doc_uri: DocumentUri, language_id: &[]u8, doc_version: i64, content: &[]u8): !TextDocument;
    fn deinit(_: auto);
    fn uri(): DocumentUri;
    fn languageId(): &[]u8;
    fn version(): i64;
    fn getText(_: auto, range: Range?): !&[]u8;
    fn clearLineOffsets(_: auto);
    fn getLineOffsets(_: auto): ![]usize;
    fn update(_: auto, changes: &[]TextDocumentContentChangeEvent, new_version: i64): void ! TextDocumentError;
    fn positionAt(_: auto, offset_in: i64): !Position;
    fn offsetAt(_: auto, position: Position): !usize;
    fn getLineRange(_: auto, line: i64): !Range;
    fn getEOLCharacters(_: auto, line: i64): !&[]u8;
    fn ensureBeforeEOL(offset: usize, line_offset: usize): usize;
    fn lineCount(_: auto): !usize;
    fn isIncremental(event: TextDocumentContentChangeEvent): bool;
    fn isFull(event: TextDocumentContentChangeEvent): bool;
    fn applyEdits(allocator: std.mem.Allocator, doc: &mut TextDocument, edits: &[]TextEdit): []u8 ! TextDocumentError;
}

