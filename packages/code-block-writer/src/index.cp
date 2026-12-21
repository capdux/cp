// Source: npm/code-block-writer@13.0.3 (https://github.com/dsherret/code-block-writer, MIT) | Upstream LOC: 913 -> CP LOC: 1080 (118.3%)

const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Error set returned by `CodeBlockWriter` operations.
pub const WriterError = error{
    /// Passed-in indentation level was less than zero.
    NegativeIndentation,
    /// Provided indentation string contained characters other than spaces or tabs.
    InvalidIndentationString,
    /// Provided `unsafeInsert` position was out of bounds (`> length`).
    PositionOutOfBounds,
    /// Unhandled situation inserting into the internal text buffer array.
    UnhandledInsertSituation,
    /// Memory allocation failed.
    OutOfMemory,
};

/// Comment tracking state for JavaScript / TypeScript code generation.
pub const CommentChar = enum {
    /// Inside a single-line `//` comment.
    Line,
    /// Inside a multi-line `/* ... */` comment.
    Star,
};

/// Character byte constants used by the lexical state machine.
pub const CHARS = struct {
    pub const BACK_SLASH: u8 = '\\';
    pub const FORWARD_SLASH: u8 = '/';
    pub const NEW_LINE: u8 = '\n';
    pub const CARRIAGE_RETURN: u8 = '\r';
    pub const ASTERISK: u8 = '*';
    pub const DOUBLE_QUOTE: u8 = '"';
    pub const SINGLE_QUOTE: u8 = '\'';
    pub const BACK_TICK: u8 = '`';
    pub const OPEN_BRACE: u8 = '{';
    pub const CLOSE_BRACE: u8 = '}';
    pub const DOLLAR_SIGN: u8 = '$';
    pub const SPACE: u8 = ' ';
    pub const TAB: u8 = '\t';
};

/// Returns `true` if `ch` is one of the syntax characters tracked by `_updateInternalState`.
pub fn isCharToHandle(ch: u8): bool {
    return ch == CHARS.BACK_SLASH ||
        ch == CHARS.FORWARD_SLASH ||
        ch == CHARS.NEW_LINE ||
        ch == CHARS.CARRIAGE_RETURN ||
        ch == CHARS.ASTERISK ||
        ch == CHARS.DOUBLE_QUOTE ||
        ch == CHARS.SINGLE_QUOTE ||
        ch == CHARS.BACK_TICK ||
        ch == CHARS.OPEN_BRACE ||
        ch == CHARS.CLOSE_BRACE;
}

/// Configuration options for `CodeBlockWriter`.
pub struct Options {
    /// Newline sequence to emit (defaults to `"\n"`, may also be `"\r\n"`).
    newLine: []const u8 = "\n",
    /// Number of spaces per indentation level when `useTabs` is `false` (defaults to `4`).
    indentNumberOfSpaces: usize = 4,
    /// Whether to use tabs instead of spaces for indentation (defaults to `false`).
    useTabs: bool = false,
    /// Whether `quote()` uses single quotes `'` instead of double quotes `"` (defaults to `false`).
    useSingleQuote: bool = false,
}

/// Snapshot of indentation state saved and restored around scoped indentation blocks.
pub struct IndentationState {
    current: f64,
    queued: f64?,
    queued_only_if_not_block: bool?,
}

/// Counts of space and tab characters in an indentation string.
pub struct SpacesAndTabsCount {
    spaces_count: usize,
    tabs_count: usize,
}

/// Internal lookup result for `unsafeInsert`.
struct ArrayIndexAndLocalIndex {
    index: usize,
    local_index: usize,
}

/// Callback type for block / indentation writer actions.
pub type WriteActionFn = *const fn (*CodeBlockWriter): anyerror!void;

/// Callback type for lazy string providers used by `conditionalWriteFn` / `conditionalWriteLineFn`.
pub type StrProviderFn = *const fn (): []const u8;

/// Callback type for reverse character iteration (`iterateLastChars` / `iterateLastCharCodes`).
pub type ReverseCharCallback = *const fn (u8, usize): bool?;

/// Escapes `str` for inclusion inside a string literal delimited by `quote_kind`
/// (1:1 port of `utils/string_utils.js` `escapeForWithinString`).
/// Caller owns the returned slice and must free it with `allocator.free`.
pub fn escapeForWithinString(allocator: std.mem.Allocator, str: []const u8, quote_kind: u8): ![]u8 {
    let result = OwnedBytes.init(allocator);

    let i: usize = 0;
    while (i < str.len) {
        if (str[i] == quote_kind) {
            try result.appendByte('\\');
        } else if (str[i] == '\r' && i + 1 < str.len && str[i + 1] == '\n') {
            try result.appendSlice("\\r\\n\\");
            i += 1; // skip the \r
        } else if (str[i] == '\n') {
            try result.appendSlice("\\n\\");
        } else if (str[i] == '\\') {
            try result.appendByte('\\');
        }
        try result.appendByte(str[i]);
        i += 1;
    }

    return result.toOwnedSlice();
}

/// Resolves either a direct string slice or a lazy string provider function
/// (1:1 port of `utils/string_utils.js` `getStringFromStrOrFunc`).
pub fn getStringFromStrOrFunc(direct_text: ([]const u8)?, provider: StrProviderFn?): []const u8 {
    if (fn_ptr := provider) {
        return fn_ptr();
    }
    return direct_text ?? "";
}

/// Returns `true` when the character triple indicates the start of a JS regex literal.
pub fn isRegExStart(current_char: u8, past_char: u8?, past_past_char: u8?): bool {
    const p1 = past_char ?? 0;
    const p2 = past_past_char ?? 0;
    return p1 == CHARS.FORWARD_SLASH &&
        current_char != CHARS.FORWARD_SLASH &&
        current_char != CHARS.ASTERISK &&
        p2 != CHARS.ASTERISK &&
        p2 != CHARS.FORWARD_SLASH;
}

/// Allocates the single-level indentation string (`"\t"` or `number_spaces` spaces).
pub fn getIndentationText(allocator: std.mem.Allocator, use_tabs: bool, number_spaces: usize): ![]u8 {
    if (use_tabs) {
        return unsafe { allocator.dupe(u8, "\t") };
    }
    let buf = try unsafe { allocator.alloc(u8, number_spaces) };
    @memset(buf, ' ');
    return buf;
}

/// Counts space and tab characters in `str`.
pub fn getSpacesAndTabsCount(str: []const u8): SpacesAndTabsCount {
    let spaces_count: usize = 0;
    let tabs_count: usize = 0;
    let i: usize = 0;
    while (i < str.len) {
        if (str[i] == CHARS.SPACE) {
            spaces_count += 1;
        } else if (str[i] == CHARS.TAB) {
            tabs_count += 1;
        }
        i += 1;
    }
    return SpacesAndTabsCount{
        spaces_count: spaces_count,
        tabs_count: tabs_count,
    };
}

/// Returns `true` if `str` is empty or contains only ASCII spaces and tabs (`/^[ \t]*$/`).
pub fn isOnlySpacesOrTabs(str: []const u8): bool {
    let i: usize = 0;
    while (i < str.len) {
        if (str[i] != CHARS.SPACE && str[i] != CHARS.TAB) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Code writer that assists with formatting and visualizing blocks of JavaScript or TypeScript code.
/// 1:1 port of `code-block-writer@13.0.3` (`CodeBlockWriter`).
pub struct CodeBlockWriter {
    allocator: std.mem.Allocator,
    _indentation_text: []u8,
    _new_line: []const u8,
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
    // An array of strings is used rather than a single string for fast append and unsafeInsert.
    _texts: std.ArrayListUnmanaged([]u8),

    /// Constructor.
    /// Initializes a new `CodeBlockWriter` with the provided `Options`.
    pub static fn init(allocator: std.mem.Allocator, opts: Options): !CodeBlockWriter {
        const nl = if (opts.newLine.len > 0) opts.newLine else "\n";
        const spaces = if (opts.indentNumberOfSpaces > 0) opts.indentNumberOfSpaces else 4;
        const indent_text = try getIndentationText(allocator, opts.useTabs, spaces);
        return CodeBlockWriter{
            allocator: allocator,
            _indentation_text: indent_text,
            _new_line: nl,
            _use_tabs: opts.useTabs,
            _quote_char: if (opts.useSingleQuote) CHARS.SINGLE_QUOTE else CHARS.DOUBLE_QUOTE,
            _indent_number_of_spaces: spaces,
            _current_indentation: 0.0,
            _queued_indentation: null,
            _queued_only_if_not_block: null,
            _length: 0,
            _new_line_on_next_write: false,
            _current_comment_char: null,
            _string_char_stack: .empty,
            _is_in_reg_ex: false,
            _is_on_first_line_of_block: true,
            _texts: .empty,
        };
    }

    /// Frees all internal buffers owned by this writer.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_._indentation_text); }
        let i: usize = 0;
        while (i < _._texts.items.len) {
            unsafe { _.allocator.free(_._texts.items[i]); }
            i += 1;
        }
        _._texts.deinit(_.allocator);
        _._string_char_stack.deinit(_.allocator);
    }

    /// Gets the writer options.
    pub fn getOptions(): Options {
        return Options{
            indentNumberOfSpaces: _._indent_number_of_spaces,
            newLine: _._new_line,
            useTabs: _._use_tabs,
            useSingleQuote: _._quote_char == CHARS.SINGLE_QUOTE,
        };
    }

    /// Queues the indentation level for the next line using a numeric level.
    pub fn queueIndentationLevel(*_, count: f64): WriterError!*CodeBlockWriter {
        _._queued_indentation = try _._getIndentationLevelFromNumber(count);
        _._queued_only_if_not_block = null;
        return _;
    }

    /// Queues the indentation level for the next line using a whitespace string.
    pub fn queueIndentationLevelText(*_, text: []const u8): WriterError!*CodeBlockWriter {
        _._queued_indentation = try _._getIndentationLevelFromText(text);
        _._queued_only_if_not_block = null;
        return _;
    }

    /// Writes the text within the provided action with hanging indentation.
    pub fn hangingIndent(*_, action: WriteActionFn): !*CodeBlockWriter {
        const prev = _._getIndentationState();
        * = try _.queueIndentationLevel(_.getIndentationLevel() + 1.0);
        defer _._setIndentationState(prev);
        try action(_);
        return _;
    }

    /// Writes the text within the provided action with hanging indentation unless writing a block.
    pub fn hangingIndentUnlessBlock(*_, action: WriteActionFn): !*CodeBlockWriter {
        const prev = _._getIndentationState();
        * = try _.queueIndentationLevel(_.getIndentationLevel() + 1.0);
        _._queued_only_if_not_block = true;
        defer _._setIndentationState(prev);
        try action(_);
        return _;
    }

    /// Sets the current indentation level from a numeric level.
    pub fn setIndentationLevel(*_, count: f64): WriterError!*CodeBlockWriter {
        _._current_indentation = try _._getIndentationLevelFromNumber(count);
        return _;
    }

    /// Sets the current indentation level from a whitespace string.
    pub fn setIndentationLevelText(*_, text: []const u8): WriterError!*CodeBlockWriter {
        _._current_indentation = try _._getIndentationLevelFromText(text);
        return _;
    }

    /// Executes `action` with a temporary numeric indentation level, restoring the previous state afterward.
    pub fn withIndentationLevel(*_, count: f64, action: WriteActionFn): !*CodeBlockWriter {
        const prev = _._getIndentationState();
        * = try _.setIndentationLevel(count);
        defer _._setIndentationState(prev);
        try action(_);
        return _;
    }

    /// Executes `action` with a temporary string indentation level, restoring the previous state afterward.
    pub fn withIndentationLevelText(*_, text: []const u8, action: WriteActionFn): !*CodeBlockWriter {
        const prev = _._getIndentationState();
        * = try _.setIndentationLevelText(text);
        defer _._setIndentationState(prev);
        try action(_);
        return _;
    }

    /// Gets the current indentation level.
    pub fn getIndentationLevel(): f64 {
        return _._current_indentation;
    }

    /// Writes a block using braces, preceded by a space when appropriate and followed by a deferred newline.
    pub fn block(*_, action: WriteActionFn?): !*CodeBlockWriter {
        try _._newLineIfNewLineOnNextWrite();
        if (_.getLength() > 0 && !_.isLastNewLine()) {
            * = try _.spaceIfLastNot();
        }
        * = try _.inlineBlock(action);
        _._new_line_on_next_write = true;
        return _;
    }

    /// Writes an inline block with braces (`{ ... }`).
    pub fn inlineBlock(*_, action: WriteActionFn?): !*CodeBlockWriter {
        try _._newLineIfNewLineOnNextWrite();
        * = try _.write("{");
        try _._indentBlockInternal(action);
        * = try _.newLineIfLastNot();
        * = try _.write("}");
        return _;
    }

    /// Writes indentation `times` times at the current position.
    pub fn indent(*_, times: usize): !*CodeBlockWriter {
        try _._newLineIfNewLineOnNextWrite();
        if (times == 0) return _;
        const buf = try unsafe { _.allocator.alloc(u8, _._indentation_text.len * times) };
        defer { unsafe { _.allocator.free(buf); } }
        let i: usize = 0;
        while (i < times) {
            const start = i * _._indentation_text.len;
            @memcpy(buf[start .. start + _._indentation_text.len], _._indentation_text);
            i += 1;
        }
        return try _.write(buf);
    }

    /// Indents the lines written inside `action` by one indentation level.
    pub fn indentBlock(*_, action: WriteActionFn?): !*CodeBlockWriter {
        try _._indentBlockInternal(action);
        if (!_.isLastNewLine()) {
            _._new_line_on_next_write = true;
        }
        return _;
    }

    /// Internal helper shared by `inlineBlock` and `indentBlock`.
    fn _indentBlockInternal(*_, action: WriteActionFn?): !void {
        if (_.getLastChar() != null) {
            * = try _.newLineIfLastNot();
        }
        _._current_indentation += 1.0;
        _._is_on_first_line_of_block = true;
        if (act := action) {
            try act(_);
        }
        _._is_on_first_line_of_block = false;
        _._current_indentation = _._current_indentation - 1.0;
        if (_._current_indentation < 0.0) {
            _._current_indentation = 0.0;
        }
    }

    /// Writes a line of text if `condition` is true.
    pub fn conditionalWriteLine(*_, condition: bool, text: []const u8): !*CodeBlockWriter {
        if (condition) {
            * = try _.writeLine(text);
        }
        return _;
    }

    /// Writes a line of text from a lazy provider if `condition` is true.
    pub fn conditionalWriteLineFn(*_, condition: bool, provider: StrProviderFn): !*CodeBlockWriter {
        if (condition) {
            * = try _.writeLine(provider());
        }
        return _;
    }

    /// Writes a line of text followed by a newline.
    pub fn writeLine(*_, text: []const u8): !*CodeBlockWriter {
        try _._newLineIfNewLineOnNextWrite();
        if (_.getLastChar() != null) {
            * = try _.newLineIfLastNot();
        }
        try _._writeIndentingNewLines(text);
        * = try _.newLine();
        return _;
    }

    /// Writes a newline if the last written character was not a newline.
    pub fn newLineIfLastNot(*_): !*CodeBlockWriter {
        try _._newLineIfNewLineOnNextWrite();
        if (!_.isLastNewLine()) {
            * = try _.newLine();
        }
        return _;
    }

    /// Writes a blank line if the last written text was not already a blank line.
    pub fn blankLineIfLastNot(*_): !*CodeBlockWriter {
        if (!_.isLastBlankLine()) {
            * = try _.blankLine();
        }
        return _;
    }

    /// Writes a blank line if `condition` is true.
    pub fn conditionalBlankLine(*_, condition: bool): !*CodeBlockWriter {
        if (condition) {
            * = try _.blankLine();
        }
        return _;
    }

    /// Writes a blank line.
    pub fn blankLine(*_): !*CodeBlockWriter {
        * = try _.newLineIfLastNot();
        return try _.newLine();
    }

    /// Writes a newline if `condition` is true.
    pub fn conditionalNewLine(*_, condition: bool): !*CodeBlockWriter {
        if (condition) {
            * = try _.newLine();
        }
        return _;
    }

    /// Writes a newline.
    pub fn newLine(*_): !*CodeBlockWriter {
        _._new_line_on_next_write = false;
        try _._baseWriteNewline();
        return _;
    }

    /// Writes a quote character, or writes `text` escaped and surrounded by quote characters.
    pub fn quote(*_, text: ([]const u8)?): !*CodeBlockWriter {
        try _._newLineIfNewLineOnNextWrite();
        if (t := text) {
            const escaped = try escapeForWithinString(_.allocator, t, _._quote_char);
            defer { unsafe { _.allocator.free(escaped); } }
            const quoted = try std.fmt.allocPrint(_.allocator, "{c}{s}{c}", .{ _._quote_char, escaped, _._quote_char });
            defer { unsafe { _.allocator.free(quoted); } }
            try _._writeIndentingNewLines(quoted);
        } else {
            const single: [1]u8 = [_._quote_char];
            try _._writeIndentingNewLines(single[0..]);
        }
        return _;
    }

    /// Writes a space if the last character was not a space.
    pub fn spaceIfLastNot(*_): !*CodeBlockWriter {
        try _._newLineIfNewLineOnNextWrite();
        if (!_.isLastSpace()) {
            try _._writeIndentingNewLines(" ");
        }
        return _;
    }

    /// Writes `times` space characters.
    pub fn space(*_, times: usize): !*CodeBlockWriter {
        try _._newLineIfNewLineOnNextWrite();
        if (times == 0) return _;
        let buf = try unsafe { _.allocator.alloc(u8, times) };
        defer { unsafe { _.allocator.free(buf); } }
        @memset(buf, ' ');
        try _._writeIndentingNewLines(buf);
        return _;
    }

    /// Writes a tab if the last character was not a tab.
    pub fn tabIfLastNot(*_): !*CodeBlockWriter {
        try _._newLineIfNewLineOnNextWrite();
        if (!_.isLastTab()) {
            try _._writeIndentingNewLines("\t");
        }
        return _;
    }

    /// Writes `times` tab characters.
    pub fn tab(*_, times: usize): !*CodeBlockWriter {
        try _._newLineIfNewLineOnNextWrite();
        if (times == 0) return _;
        let buf = try unsafe { _.allocator.alloc(u8, times) };
        defer { unsafe { _.allocator.free(buf); } }
        @memset(buf, '\t');
        try _._writeIndentingNewLines(buf);
        return _;
    }

    /// Writes `text` if `condition` is true.
    pub fn conditionalWrite(*_, condition: bool, text: []const u8): !*CodeBlockWriter {
        if (condition) {
            * = try _.write(text);
        }
        return _;
    }

    /// Writes text from a lazy provider if `condition` is true.
    pub fn conditionalWriteFn(*_, condition: bool, provider: StrProviderFn): !*CodeBlockWriter {
        if (condition) {
            * = try _.write(provider());
        }
        return _;
    }

    /// Writes the provided text.
    pub fn write(*_, text: []const u8): !*CodeBlockWriter {
        try _._newLineIfNewLineOnNextWrite();
        try _._writeIndentingNewLines(text);
        return _;
    }

    /// Writes text to exit a comment if currently inside a comment.
    pub fn closeComment(*_): !*CodeBlockWriter {
        if (comment_char := _._current_comment_char) {
            switch (comment_char) {
                .Line => {
                    * = try _.newLine();
                },
                .Star => {
                    if (!_.isLastNewLine()) {
                        * = try _.spaceIfLastNot();
                    }
                    * = try _.write("*/");
                },
            }
        }
        return _;
    }

    /// Inserts text at the provided byte position.
    ///
    /// This method is "unsafe" because it won't update the lexical state of the writer
    /// unless inserting at the end position.
    pub fn unsafeInsert(*_, pos: usize, text: []const u8): WriterError!*CodeBlockWriter {
        const text_length = _._length;
        if (pos > text_length) {
            return WriterError.PositionOutOfBounds;
        }
        if (pos == text_length) {
            return _.write(text) catch return WriterError.OutOfMemory;
        }
        if (text.len == 0) {
            return _;
        }

        const loc = try _._getArrayIndexAndLocalIndex(pos);
        const target_item = _._texts.items[loc.index];

        if (loc.local_index == 0) {
            const dup = try unsafe { _.allocator.dupe(u8, text) };
            errdefer { unsafe { _.allocator.free(dup); } }
            try _._texts.insert(_.allocator, loc.index, dup);
        } else if (loc.local_index == target_item.len) {
            const dup = try unsafe { _.allocator.dupe(u8, text) };
            errdefer { unsafe { _.allocator.free(dup); } }
            try _._texts.insert(_.allocator, loc.index + 1, dup);
        } else {
            const start_text = try unsafe { _.allocator.dupe(u8, target_item[0..loc.local_index]) };
            errdefer { unsafe { _.allocator.free(start_text); } }
            const mid_text = try unsafe { _.allocator.dupe(u8, text) };
            errdefer { unsafe { _.allocator.free(mid_text); } }
            const end_text = try unsafe { _.allocator.dupe(u8, target_item[loc.local_index..]) };
            errdefer { unsafe { _.allocator.free(end_text); } }

            unsafe { _.allocator.free(target_item); }
            _._texts.items[loc.index] = start_text;
            try _._texts.insert(_.allocator, loc.index + 1, mid_text);
            try _._texts.insert(_.allocator, loc.index + 2, end_text);
        }

        _._length += text.len;
        return _;
    }

    /// Internal lookup for `unsafeInsert`: biased toward fast front/back scans.
    fn _getArrayIndexAndLocalIndex(pos: usize): WriterError!ArrayIndexAndLocalIndex {
        const text_length = _._length;
        if (pos < text_length / 2) {
            // Start searching from the front
            let end_pos: usize = 0;
            let i: usize = 0;
            while (i < _._texts.items.len) {
                const item_len = _._texts.items[i].len;
                const start_pos = end_pos;
                end_pos += item_len;
                if (end_pos >= pos) {
                    return ArrayIndexAndLocalIndex{
                        index: i,
                        local_index: pos - start_pos,
                    };
                }
                i += 1;
            }
        } else {
            // Start searching from the back
            let start_pos: usize = text_length;
            let i: usize = _._texts.items.len;
            while (i > 0) {
                i -= 1;
                const item_len = _._texts.items[i].len;
                start_pos -= item_len;
                if (start_pos <= pos) {
                    return ArrayIndexAndLocalIndex{
                        index: i,
                        local_index: pos - start_pos,
                    };
                }
            }
        }
        return WriterError.UnhandledInsertSituation;
    }

    /// Gets the length of the string in the writer.
    pub fn getLength(): usize {
        return _._length;
    }

    /// Gets if the writer is currently in a comment.
    pub fn isInComment(): bool {
        return _._current_comment_char != null;
    }

    /// Gets if the writer is currently at the start of the first line of the text, block, or indentation block.
    pub fn isAtStartOfFirstLineOfBlock(): bool {
        return _.isOnFirstLineOfBlock() && (_.isLastNewLine() || _.getLastChar() == null);
    }

    /// Gets if the writer is currently on the first line of the text, block, or indentation block.
    pub fn isOnFirstLineOfBlock(): bool {
        return _._is_on_first_line_of_block;
    }

    /// Gets if the writer is currently in a string literal.
    pub fn isInString(): bool {
        const n = _._string_char_stack.items.len;
        return n > 0 && _._string_char_stack.items[n - 1] != CHARS.OPEN_BRACE;
    }

    /// Gets if the last char written was a newline (`\n` or `\r`).
    pub fn isLastNewLine(): bool {
        if (last_char := _.getLastChar()) {
            return last_char == CHARS.NEW_LINE || last_char == CHARS.CARRIAGE_RETURN;
        }
        return false;
    }

    /// Gets if the last chars written were for a blank line.
    pub fn isLastBlankLine(): bool {
        let found_count: usize = 0;
        let i: usize = _._texts.items.len;
        while (i > 0) {
            i -= 1;
            const current_text = _._texts.items[i];
            let j: usize = current_text.len;
            while (j > 0) {
                j -= 1;
                const current_char = current_text[j];
                if (current_char == CHARS.NEW_LINE) {
                    found_count += 1;
                    if (found_count == 2) {
                        return true;
                    }
                } else if (current_char != CHARS.CARRIAGE_RETURN) {
                    return false;
                }
            }
        }
        return false;
    }

    /// Gets if the last char written was a space.
    pub fn isLastSpace(): bool {
        if (last_char := _.getLastChar()) {
            return last_char == CHARS.SPACE;
        }
        return false;
    }

    /// Gets if the last char written was a tab.
    pub fn isLastTab(): bool {
        if (last_char := _.getLastChar()) {
            return last_char == CHARS.TAB;
        }
        return false;
    }

    /// Gets the last char written, or `null` if empty.
    pub fn getLastChar(): u8? {
        return _._getLastCharCodeWithOffset(0);
    }

    /// Gets if the writer ends with the provided text.
    pub fn endsWith(text: []const u8): bool {
        if (text.len == 0) return true;
        if (text.len > _._length) return false;
        let idx: usize = _._length;
        let i: usize = _._texts.items.len;
        while (i > 0) {
            i -= 1;
            const current_text = _._texts.items[i];
            let j: usize = current_text.len;
            while (j > 0) {
                j -= 1;
                idx -= 1;
                const offset = _._length - idx;
                const text_index = text.len - offset;
                if (text[text_index] != current_text[j]) {
                    return false;
                }
                if (text_index == 0) {
                    return true;
                }
            }
        }
        return false;
    }

    /// Iterates over the writer characters in reverse order until `action` returns a non-null result.
    pub fn iterateLastChars(action: ReverseCharCallback): bool? {
        return _.iterateLastCharCodes(action);
    }

    /// Iterates over the writer character codes in reverse order until `action` returns a non-null result.
    pub fn iterateLastCharCodes(action: ReverseCharCallback): bool? {
        let index: usize = _._length;
        let i: usize = _._texts.items.len;
        while (i > 0) {
            i -= 1;
            const current_text = _._texts.items[i];
            let j: usize = current_text.len;
            while (j > 0) {
                j -= 1;
                index -= 1;
                if (res := action(current_text[j], index)) {
                    return res;
                }
            }
        }
        return null;
    }

    /// Gets the writer's full accumulated text, compacting internal chunks if necessary.
    /// Returned slice is owned by the writer and remains valid until the next mutation or `deinit()`.
    pub fn toString(*_): ![]const u8 {
        if (_._texts.items.len == 0) {
            return "";
        }
        if (_._texts.items.len > 1) {
            let joined = try unsafe { _.allocator.alloc(u8, _._length) };
            let offset: usize = 0;
            let i: usize = 0;
            while (i < _._texts.items.len) {
                const chunk = _._texts.items[i];
                @memcpy(joined[offset .. offset + chunk.len], chunk);
                offset += chunk.len;
                unsafe { _.allocator.free(chunk); }
                i += 1;
            }
            _._texts.clearRetainingCapacity();
            try _._texts.append(_.allocator, joined);
        }
        return _._texts.items[0];
    }

    /// Splits `text` on `\r?\n`, writing newlines and indenting each non-empty line.
    fn _writeIndentingNewLines(*_, text: []const u8): !void {
        if (text.len == 0) {
            try _._writeIndividual("");
            return;
        }
        let line_start: usize = 0;
        let i: usize = 0;
        let part_idx: usize = 0;
        while (i <= text.len) {
            let is_eol = false;
            let skip: usize = 0;
            if (i == text.len) {
                is_eol = true;
            } else if (text[i] == '\r' && i + 1 < text.len && text[i + 1] == '\n') {
                is_eol = true;
                skip = 2;
            } else if (text[i] == '\n') {
                is_eol = true;
                skip = 1;
            }

            if (is_eol) {
                if (part_idx > 0) {
                    try _._baseWriteNewline();
                }
                const segment = text[line_start..i];
                if (segment.len > 0) {
                    try _._writeIndividual(segment);
                }
                part_idx += 1;
                if (i == text.len) break;
                i += skip;
                line_start = i;
            } else {
                i += 1;
            }
        }
    }

    /// Writes a single line segment, inserting indentation when at the start of a line outside a string.
    fn _writeIndividual(*_, segment: []const u8): !void {
        if (!_.isInString()) {
            const is_at_start_of_line = _.isLastNewLine() || _.getLastChar() == null;
            if (is_at_start_of_line) {
                try _._writeIndentation();
            }
        }
        try _._updateInternalState(segment);
        try _._internalWrite(segment);
    }

    /// Writes the configured newline sequence and updates comment/string/indentation state.
    fn _baseWriteNewline(*_): !void {
        if (cc := _._current_comment_char) {
            if (cc == .Line) {
                _._current_comment_char = null;
            }
        }
        if (_._string_char_stack.items.len > 0) {
            const last_str_char = _._string_char_stack.items[_._string_char_stack.items.len - 1];
            const prev_code = _._getLastCharCodeWithOffset(0) ?? 0;
            if ((last_str_char == CHARS.DOUBLE_QUOTE || last_str_char == CHARS.SINGLE_QUOTE) && prev_code != CHARS.BACK_SLASH) {
                * = _._string_char_stack.pop();
            }
        }
        try _._internalWrite(_._new_line);
        _._is_on_first_line_of_block = false;
        _._dequeueQueuedIndentation();
    }

    /// Applies any queued hanging indentation after a newline is written.
    fn _dequeueQueuedIndentation(*_) {
        const queued = _._queued_indentation ?? return;
        const only_if_not_block = _._queued_only_if_not_block ?? false;
        if (only_if_not_block && _._wasLastBlock()) {
            _._queued_indentation = null;
            _._queued_only_if_not_block = null;
        } else {
            _._current_indentation = queued;
            _._queued_indentation = null;
        }
    }

    /// Checks whether the character immediately preceding the last newline was `{`.
    fn _wasLastBlock(): bool {
        let found_new_line = false;
        let i: usize = _._texts.items.len;
        while (i > 0) {
            i -= 1;
            const current_text = _._texts.items[i];
            let j: usize = current_text.len;
            while (j > 0) {
                j -= 1;
                const ch = current_text[j];
                if (ch == CHARS.NEW_LINE) {
                    if (found_new_line) {
                        return false;
                    }
                    found_new_line = true;
                } else if (ch == CHARS.CARRIAGE_RETURN) {
                    continue;
                } else if (ch == CHARS.OPEN_BRACE) {
                    return true;
                } else {
                    return false;
                }
            }
        }
        return false;
    }

    /// Scans `str` to update regex, comment, and string/template-literal lexical state.
    fn _updateInternalState(*_, str: []const u8): !void {
        let i: usize = 0;
        while (i < str.len) {
            const current_char = str[i];
            if (!isCharToHandle(current_char)) {
                i += 1;
                continue;
            }
            const past_char: u8? = if (i == 0) _._getLastCharCodeWithOffset(0) else str[i - 1];
            const past_past_char: u8? = if (i == 0)
                _._getLastCharCodeWithOffset(1)
            else if (i == 1)
                _._getLastCharCodeWithOffset(0)
            else
                str[i - 2];

            // Handle regex
            if (_._is_in_reg_ex) {
                const p1 = past_char ?? 0;
                const p2 = past_past_char ?? 0;
                if ((p1 == CHARS.FORWARD_SLASH && p2 != CHARS.BACK_SLASH) || p1 == CHARS.NEW_LINE) {
                    _._is_in_reg_ex = false;
                } else {
                    i += 1;
                    continue;
                }
            } else if (!_.isInString() && !_.isInComment() && isRegExStart(current_char, past_char, past_past_char)) {
                _._is_in_reg_ex = true;
                i += 1;
                continue;
            }

            // Handle comments
            if (!_.isInString()) {
                const p1 = past_char ?? 0;
                if (_._current_comment_char == null && p1 == CHARS.FORWARD_SLASH && current_char == CHARS.FORWARD_SLASH) {
                    _._current_comment_char = .Line;
                } else if (_._current_comment_char == null && p1 == CHARS.FORWARD_SLASH && current_char == CHARS.ASTERISK) {
                    _._current_comment_char = .Star;
                } else if (_._current_comment_char == .Star && p1 == CHARS.ASTERISK && current_char == CHARS.FORWARD_SLASH) {
                    _._current_comment_char = null;
                }
            }
            if (_.isInComment()) {
                i += 1;
                continue;
            }

            // Handle strings and template expressions
            const stack_len = _._string_char_stack.items.len;
            const last_str_char: u8? = if (stack_len == 0) null else _._string_char_stack.items[stack_len - 1];
            const p1 = past_char ?? 0;
            const p2 = past_past_char ?? 0;

            if (p1 != CHARS.BACK_SLASH &&
                (current_char == CHARS.DOUBLE_QUOTE || current_char == CHARS.SINGLE_QUOTE || current_char == CHARS.BACK_TICK))
            {
                if (last_str_char == current_char) {
                    * = _._string_char_stack.pop();
                } else if (last_str_char == CHARS.OPEN_BRACE || last_str_char == null) {
                    try _._string_char_stack.append(_.allocator, current_char);
                }
            } else if (p2 != CHARS.BACK_SLASH && p1 == CHARS.DOLLAR_SIGN &&
                current_char == CHARS.OPEN_BRACE && last_str_char == CHARS.BACK_TICK)
            {
                try _._string_char_stack.append(_.allocator, current_char);
            } else if (current_char == CHARS.CLOSE_BRACE && last_str_char == CHARS.OPEN_BRACE) {
                * = _._string_char_stack.pop();
            }

            i += 1;
        }
    }

    /// Returns the character byte at `offset` positions back from the end of the buffer.
    pub fn _getLastCharCodeWithOffset(offset_arg: usize): u8? {
        if (offset_arg >= _._length) {
            return null;
        }
        let offset = offset_arg;
        let i: usize = _._texts.items.len;
        while (i > 0) {
            i -= 1;
            const current_text = _._texts.items[i];
            if (offset >= current_text.len) {
                offset -= current_text.len;
            } else {
                return current_text[current_text.len - 1 - offset];
            }
        }
        return null;
    }

    /// Writes the current indentation (including fractional levels) to the internal buffer.
    fn _writeIndentation(*_): !void {
        const floored_f = @floor(_._current_indentation);
        const floored: usize = @as(usize, @intFromFloat(floored_f));
        if (floored > 0) {
            let buf = try unsafe { _.allocator.alloc(u8, _._indentation_text.len * floored) };
            defer { unsafe { _.allocator.free(buf); } }
            let k: usize = 0;
            while (k < floored) {
                const start = k * _._indentation_text.len;
                @memcpy(buf[start .. start + _._indentation_text.len], _._indentation_text);
                k += 1;
            }
            try _._internalWrite(buf);
        }

        const overflow = _._current_indentation - floored_f;
        if (_._use_tabs) {
            if (overflow > 0.5) {
                try _._internalWrite(_._indentation_text);
            }
        } else if (overflow > 0.0) {
            const portion_f = @round(@as(f64, @floatFromInt(_._indentation_text.len)) * overflow);
            const portion: usize = @as(usize, @intFromFloat(portion_f));
            if (portion > 0 && portion <= _._indentation_text.len) {
                try _._internalWrite(_._indentation_text[0..portion]);
            }
        }
    }

    /// Emits a deferred newline if `_new_line_on_next_write` is set.
    fn _newLineIfNewLineOnNextWrite(*_): !void {
        if (!_._new_line_on_next_write) {
            return;
        }
        _._new_line_on_next_write = false;
        * = try _.newLine();
    }

    /// Appends a non-empty copy of `text` to `_texts` and increments `_length`.
    fn _internalWrite(*_, text: []const u8): !void {
        if (text.len == 0) {
            return;
        }
        const dup = try unsafe { _.allocator.dupe(u8, text) };
        errdefer { unsafe { _.allocator.free(dup); } }
        try _._texts.append(_.allocator, dup);
        _._length += text.len;
    }

    /// Validates a numeric indentation level argument.
    fn _getIndentationLevelFromNumber(count: f64): WriterError!f64 {
        if (count < 0.0) {
            return WriterError.NegativeIndentation;
        }
        return count;
    }

    /// Parses and validates a whitespace string indentation level argument.
    fn _getIndentationLevelFromText(text: []const u8): WriterError!f64 {
        if (!isOnlySpacesOrTabs(text)) {
            return WriterError.InvalidIndentationString;
        }
        const counts = getSpacesAndTabsCount(text);
        const tabs_f: f64 = @as(f64, @floatFromInt(counts.tabs_count));
        const spaces_f: f64 = @as(f64, @floatFromInt(counts.spaces_count));
        const per_indent: f64 = @as(f64, @floatFromInt(_._indent_number_of_spaces));
        return tabs_f + spaces_f / per_indent;
    }

    /// Restores a previously saved indentation state snapshot.
    fn _setIndentationState(*_, state: IndentationState) {
        _._current_indentation = state.current;
        _._queued_indentation = state.queued;
        _._queued_only_if_not_block = state.queued_only_if_not_block;
    }

    /// Captures a snapshot of the current indentation state.
    fn _getIndentationState(): IndentationState {
        return IndentationState{
            current: _._current_indentation,
            queued: _._queued_indentation,
            queued_only_if_not_block: _._queued_only_if_not_block,
        };
    }
}
