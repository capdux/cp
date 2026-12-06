// Type definitions for CP

export fn isCharToHandle(ch: u8): bool;
export class Options {
    newLine: &[]u8,
    indentNumberOfSpaces: usize,
    useTabs: bool,
    useSingleQuote: bool,
}

export class IndentationState {
    current: f64,
    queued: f64?,
    queued_only_if_not_block: bool?,
}

export class SpacesAndTabsCount {
    spaces_count: usize,
    tabs_count: usize,
}

export class ArrayIndexAndLocalIndex {
    index: usize,
    local_index: usize,
}

export fn escapeForWithinString(allocator: std.mem.Allocator, str: &[]u8, quote_kind: u8): ![]u8;
export fn getStringFromStrOrFunc(direct_text: (&[]u8)?, provider: StrProviderFn?): &[]u8;
export fn isRegExStart(current_char: u8, past_char: u8?, past_past_char: u8?): bool;
export fn getIndentationText(allocator: std.mem.Allocator, use_tabs: bool, number_spaces: usize): ![]u8;
export fn getSpacesAndTabsCount(str: &[]u8): SpacesAndTabsCount;
export fn isOnlySpacesOrTabs(str: &[]u8): bool;
export class CodeBlockWriter {
    allocator: std.mem.Allocator,
    _indentation_text: []u8,
    _new_line: &[]u8,
    _use_tabs: bool,
    _quote_char: u8,
    _indent_number_of_spaces: usize,
    _current_indentation: f64,
    _queued_indentation: f64?,
    _queued_only_if_not_block: bool?,
    _length: usize,
    _new_line_on_next_write: bool,
    _current_comment_char: CommentChar?,
    _string_char_stack: std.ArrayListUnmanaged(u8),
    _is_in_reg_ex: bool,
    _is_on_first_line_of_block: bool,
    _texts: std.ArrayListUnmanaged([]u8),
    fn init(allocator: std.mem.Allocator, opts: Options): !CodeBlockWriter;
    fn deinit(_: auto);
    fn getOptions(): Options;
    fn queueIndentationLevel(_: auto, count: f64): &mut CodeBlockWriter ! WriterError;
    fn queueIndentationLevelText(_: auto, text: &[]u8): &mut CodeBlockWriter ! WriterError;
    fn hangingIndent(_: auto, action: WriteActionFn): !&mut CodeBlockWriter;
    fn hangingIndentUnlessBlock(_: auto, action: WriteActionFn): !&mut CodeBlockWriter;
    fn setIndentationLevel(_: auto, count: f64): &mut CodeBlockWriter ! WriterError;
    fn setIndentationLevelText(_: auto, text: &[]u8): &mut CodeBlockWriter ! WriterError;
    fn withIndentationLevel(_: auto, count: f64, action: WriteActionFn): !&mut CodeBlockWriter;
    fn withIndentationLevelText(_: auto, text: &[]u8, action: WriteActionFn): !&mut CodeBlockWriter;
    fn getIndentationLevel(): f64;
    fn block(_: auto, action: WriteActionFn?): !&mut CodeBlockWriter;
    fn inlineBlock(_: auto, action: WriteActionFn?): !&mut CodeBlockWriter;
    fn indent(_: auto, times: usize): !&mut CodeBlockWriter;
    fn indentBlock(_: auto, action: WriteActionFn?): !&mut CodeBlockWriter;
    fn _indentBlockInternal(_: auto, action: WriteActionFn?): !void;
    fn conditionalWriteLine(_: auto, condition: bool, text: &[]u8): !&mut CodeBlockWriter;
    fn conditionalWriteLineFn(_: auto, condition: bool, provider: StrProviderFn): !&mut CodeBlockWriter;
    fn writeLine(_: auto, text: &[]u8): !&mut CodeBlockWriter;
    fn newLineIfLastNot(_: auto): !&mut CodeBlockWriter;
    fn blankLineIfLastNot(_: auto): !&mut CodeBlockWriter;
    fn conditionalBlankLine(_: auto, condition: bool): !&mut CodeBlockWriter;
    fn blankLine(_: auto): !&mut CodeBlockWriter;
    fn conditionalNewLine(_: auto, condition: bool): !&mut CodeBlockWriter;
    fn newLine(_: auto): !&mut CodeBlockWriter;
    fn quote(_: auto, text: (&[]u8)?): !&mut CodeBlockWriter;
    fn spaceIfLastNot(_: auto): !&mut CodeBlockWriter;
    fn space(_: auto, times: usize): !&mut CodeBlockWriter;
    fn tabIfLastNot(_: auto): !&mut CodeBlockWriter;
    fn tab(_: auto, times: usize): !&mut CodeBlockWriter;
    fn conditionalWrite(_: auto, condition: bool, text: &[]u8): !&mut CodeBlockWriter;
    fn conditionalWriteFn(_: auto, condition: bool, provider: StrProviderFn): !&mut CodeBlockWriter;
    fn write(_: auto, text: &[]u8): !&mut CodeBlockWriter;
    fn closeComment(_: auto): !&mut CodeBlockWriter;
    fn unsafeInsert(_: auto, pos: usize, text: &[]u8): &mut CodeBlockWriter ! WriterError;
    fn _getArrayIndexAndLocalIndex(pos: usize): ArrayIndexAndLocalIndex ! WriterError;
    fn getLength(): usize;
    fn isInComment(): bool;
    fn isAtStartOfFirstLineOfBlock(): bool;
    fn isOnFirstLineOfBlock(): bool;
    fn isInString(): bool;
    fn isLastNewLine(): bool;
    fn isLastBlankLine(): bool;
    fn isLastSpace(): bool;
    fn isLastTab(): bool;
    fn getLastChar(): u8?;
    fn endsWith(text: &[]u8): bool;
    fn iterateLastChars(action: ReverseCharCallback): bool?;
    fn iterateLastCharCodes(action: ReverseCharCallback): bool?;
    fn toString(_: auto): !&[]u8;
    fn _writeIndentingNewLines(_: auto, text: &[]u8): !void;
    fn _writeIndividual(_: auto, segment: &[]u8): !void;
    fn _baseWriteNewline(_: auto): !void;
    fn _dequeueQueuedIndentation(_: auto);
    fn _wasLastBlock(): bool;
    fn _updateInternalState(_: auto, str: &[]u8): !void;
    fn _getLastCharCodeWithOffset(offset_arg: usize): u8?;
    fn _writeIndentation(_: auto): !void;
    fn _newLineIfNewLineOnNextWrite(_: auto): !void;
    fn _internalWrite(_: auto, text: &[]u8): !void;
    fn _getIndentationLevelFromNumber(count: f64): f64 ! WriterError;
    fn _getIndentationLevelFromText(text: &[]u8): f64 ! WriterError;
    fn _setIndentationState(_: auto, state: IndentationState);
    fn _getIndentationState(): IndentationState;
}

