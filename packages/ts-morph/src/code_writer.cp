// CodeBlockWriter: stateful TypeScript code formatter and emitter mirroring npm/code-block-writer.
import { IndentationText, NewLineKind, QuoteKind } from "./syntax_kind.cp";
const std = @import("std");

/// Configuration options for CodeBlockWriter.
pub struct CodeBlockWriterOptions {
    new_line: string = "\n",
    indent_number_of_spaces: usize = 4,
    use_tabs: bool = false,
    use_single_quote: bool = false,

    pub static fn fromSettings(indent: IndentationText, nl: NewLineKind, quote: QuoteKind): CodeBlockWriterOptions {
        return CodeBlockWriterOptions{
            new_line: nl.asStr(),
            indent_number_of_spaces: indent.spaceCount(),
            use_tabs: indent.isTab(),
            use_single_quote: quote == .Single,
        };
    }
}

/// Internal lexer state tracked by CodeBlockWriter as text is written.
pub enum CommentChar {
    None,
    Line,
    Star,
}

/// Stateful code writer supporting indentation, blocks, quotes, escaping, and conditional emission.
pub struct CodeBlockWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty,
    new_line: string = "\n",
    indent_number_of_spaces: usize = 4,
    use_tabs: bool = false,
    use_single_quote: bool = false,
    current_indentation: usize = 0,
    queued_indentation: usize? = null,
    queued_only_if_not_block: bool = false,
    is_on_first_line_of_block: bool = false,
    comment_char: CommentChar = .None,
    string_char: u8? = null,
    is_escaped: bool = false,
    template_brace_depth: usize = 0,

    pub static fn init(alloc: std.mem.Allocator, opts: CodeBlockWriterOptions): CodeBlockWriter {
        return CodeBlockWriter{
            alloc: alloc,
            new_line: if (opts.new_line.len > 0) opts.new_line else "\n",
            indent_number_of_spaces: if (opts.indent_number_of_spaces > 0) opts.indent_number_of_spaces else 4,
            use_tabs: opts.use_tabs,
            use_single_quote: opts.use_single_quote,
        };
    }

    pub static fn initDefault(alloc: std.mem.Allocator): CodeBlockWriter {
        return CodeBlockWriter.init(alloc, CodeBlockWriterOptions{});
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }

    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
        _.current_indentation = 0;
        _.queued_indentation = null;
        _.queued_only_if_not_block = false;
        _.is_on_first_line_of_block = false;
        _.comment_char = .None;
        _.string_char = null;
        _.is_escaped = false;
        _.template_brace_depth = 0;
    }

    pub fn getOptions(): CodeBlockWriterOptions {
        return CodeBlockWriterOptions{
            new_line: _.new_line,
            indent_number_of_spaces: _.indent_number_of_spaces,
            use_tabs: _.use_tabs,
            use_single_quote: _.use_single_quote,
        };
    }

    pub fn getIndentationLevel(): usize {
        return _.current_indentation;
    }

    pub fn setIndentationLevel(*_, level: usize) {
        _.current_indentation = level;
    }

    pub fn queueIndentationLevel(*_, level: usize) {
        _.queued_indentation = level;
        _.queued_only_if_not_block = false;
    }

    pub fn getLength(): usize {
        return _.buf.items.len;
    }

    pub fn getText(): string {
        return _.buf.items;
    }

    pub fn toString(): string {
        return _.buf.items;
    }

    pub fn toOwnedSlice(*_): ![]u8 {
        return try _.buf.toOwnedSlice(_.alloc);
    }

    pub fn isInComment(): bool {
        return _.comment_char != .None;
    }

    pub fn isInString(): bool {
        return _.string_char != null;
    }

    pub fn isAtStartOfFirstLineOfBlock(): bool {
        return _.is_on_first_line_of_block and (_.isLastNewLine() or _.buf.items.len == 0);
    }

    pub fn isLastNewLine(): bool {
        if (_.buf.items.len == 0) return false;
        const last = _.buf.items[_.buf.items.len - 1];
        return last == '\n' or last == '\r';
    }

    pub fn isLastBlankLine(): bool {
        const items = _.buf.items;
        if (items.len < 2) return false;
        let idx = items.len;
        if (idx > 0 and items[idx - 1] == '\n') {
            idx -= 1;
            if (idx > 0 and items[idx - 1] == '\r') idx -= 1;
        } else {
            return false;
        }
        // Skip any horizontal spaces on the trailing line
        while (idx > 0 and (items[idx - 1] == ' ' or items[idx - 1] == '\t')) {
            idx -= 1;
        }
        if (idx == 0) return false;
        return items[idx - 1] == '\n' or items[idx - 1] == '\r';
    }

    pub fn isLastSpace(): bool {
        if (_.buf.items.len == 0) return false;
        return _.buf.items[_.buf.items.len - 1] == ' ';
    }

    pub fn isLastTab(): bool {
        if (_.buf.items.len == 0) return false;
        return _.buf.items[_.buf.items.len - 1] == '\t';
    }

    pub fn getLastChar(): u8? {
        if (_.buf.items.len == 0) return null;
        return _.buf.items[_.buf.items.len - 1];
    }

    pub fn endsWith(suffix: string): bool {
        return std.mem.endsWith(u8, _.buf.items, suffix);
    }

    pub fn getQuoteChar(): u8 {
        return if (_.use_single_quote) '\'' else '"';
    }

    pub fn getQuoteString(): string {
        return if (_.use_single_quote) "'" else "\"";
    }

    /// Write raw indentation for the given level.
    pub fn writeIndent(*_, times: usize): !void {
        let i: usize = 0;
        while (i < times) : (i += 1) {
            if (_.use_tabs) {
                try _.buf.append(_.alloc, '\t');
            } else {
                let s: usize = 0;
                while (s < _.indent_number_of_spaces) : (s += 1) {
                    try _.buf.append(_.alloc, ' ');
                }
            }
        }
    }

    fn writeIndentIfAtLineStart(*_): !void {
        if (_.buf.items.len == 0 or _.isLastNewLine()) {
            const level = if (q := _.queued_indentation) blk: {
                _.queued_indentation = null;
                _.queued_only_if_not_block = false;
                break :blk q;
            } else _.current_indentation;
            if (level > 0) {
                try _.writeIndent(level);
            }
        }
    }

    fn updateStateForChar(*_, ch: u8, prev: u8) {
        if (_.comment_char == .Line) {
            if (ch == '\n') {
                _.comment_char = .None;
            }
            return;
        }
        if (_.comment_char == .Star) {
            if (prev == '*' and ch == '/') {
                _.comment_char = .None;
            }
            return;
        }
        if (sc := _.string_char) {
            if (_.is_escaped) {
                _.is_escaped = false;
                return;
            }
            if (ch == '\\') {
                _.is_escaped = true;
                return;
            }
            if (ch == sc) {
                _.string_char = null;
            }
            return;
        }
        if (prev == '/' and ch == '/') {
            _.comment_char = .Line;
        } else if (prev == '/' and ch == '*') {
            _.comment_char = .Star;
        } else if (ch == '\'' or ch == '"' or ch == '`') {
            _.string_char = ch;
            _.is_escaped = false;
        }
    }

    /// Write text, automatically inserting indentation at the start of every new line.
    pub fn write(*_, text: string): !void {
        if (text.len == 0) return;
        let i: usize = 0;
        while (i < text.len) {
            const ch = text[i];
            if (ch == '\r' and i + 1 < text.len and text[i + 1] == '\n') {
                try _.newLine();
                i += 2;
                continue;
            }
            if (ch == '\n') {
                try _.newLine();
                i += 1;
                continue;
            }
            // Collect run until next newline
            const start = i;
            while (i < text.len and text[i] != '\n' and text[i] != '\r') {
                i += 1;
            }
            const segment = text[start..i];
            if (segment.len > 0) {
                try _.writeIndentIfAtLineStart();
                _.is_on_first_line_of_block = false;
                let prev: u8 = if (_.buf.items.len > 0) _.buf.items[_.buf.items.len - 1] else 0;
                for (c of segment) {
                    _.updateStateForChar(c, prev);
                    prev = c;
                }
                try _.buf.appendSlice(_.alloc, segment);
            }
        }
    }

    /// Write text followed by a newline.
    pub fn writeLine(*_, text: string): !void {
        if (text.len > 0) {
            try _.write(text);
        }
        try _.newLine();
    }

    /// Write a newline sequence.
    pub fn newLine(*_): !void {
        if (_.comment_char == .Line) {
            _.comment_char = .None;
        }
        try _.buf.appendSlice(_.alloc, _.new_line);
    }

    /// Write a newline only if the buffer is non-empty and does not already end with a newline.
    pub fn newLineIfLastNot(*_): !void {
        if (_.buf.items.len > 0 and !_.isLastNewLine()) {
            try _.newLine();
        }
    }

    /// Write a blank line (ensuring two consecutive newlines).
    pub fn blankLine(*_): !void {
        try _.newLineIfLastNot();
        try _.newLine();
    }

    /// Write a blank line only if the buffer does not already end with a blank line.
    pub fn blankLineIfLastNot(*_): !void {
        if (_.buf.items.len == 0) return;
        if (!_.isLastBlankLine()) {
            try _.blankLine();
        }
    }

    /// Write `times` spaces.
    pub fn space(*_, times: usize): !void {
        let i: usize = 0;
        while (i < times) : (i += 1) {
            try _.buf.append(_.alloc, ' ');
        }
    }

    /// Write a single space if the last char is not already a space or newline.
    pub fn spaceIfLastNot(*_): !void {
        if (_.buf.items.len > 0 and !_.isLastSpace() and !_.isLastNewLine() and !_.isLastTab()) {
            try _.buf.append(_.alloc, ' ');
        }
    }

    /// Write `times` tab characters.
    pub fn tab(*_, times: usize): !void {
        let i: usize = 0;
        while (i < times) : (i += 1) {
            try _.buf.append(_.alloc, '\t');
        }
    }

    /// Write a tab if last char is not already a tab.
    pub fn tabIfLastNot(*_): !void {
        if (!_.isLastTab()) {
            try _.buf.append(_.alloc, '\t');
        }
    }

    /// Write a single quote character (respecting `use_single_quote`).
    pub fn quoteChar(*_): !void {
        try _.writeIndentIfAtLineStart();
        const q = _.getQuoteChar();
        const prev: u8 = if (_.buf.items.len > 0) _.buf.items[_.buf.items.len - 1] else 0;
        _.updateStateForChar(q, prev);
        try _.buf.append(_.alloc, q);
    }

    /// Write a quoted and escaped string literal.
    pub fn quote(*_, text: string): !void {
        try _.writeIndentIfAtLineStart();
        const q = _.getQuoteChar();
        try _.buf.append(_.alloc, q);
        for (ch of text) {
            if (ch == q) {
                try _.buf.append(_.alloc, '\\');
                try _.buf.append(_.alloc, q);
            } else if (ch == '\\') {
                try _.buf.appendSlice(_.alloc, "\\\\");
            } else if (ch == '\n') {
                try _.buf.appendSlice(_.alloc, "\\n");
            } else if (ch == '\r') {
                try _.buf.appendSlice(_.alloc, "\\r");
            } else if (ch == '\t') {
                try _.buf.appendSlice(_.alloc, "\\t");
            } else {
                try _.buf.append(_.alloc, ch);
            }
        }
        try _.buf.append(_.alloc, q);
    }

    /// Conditional helpers matching code-block-writer.
    pub fn conditionalWrite(*_, condition: bool, text: string): !void {
        if (condition) try _.write(text);
    }

    pub fn conditionalWriteLine(*_, condition: bool, text: string): !void {
        if (condition) try _.writeLine(text);
    }

    pub fn conditionalNewLine(*_, condition: bool): !void {
        if (condition) try _.newLine();
    }

    pub fn conditionalBlankLine(*_, condition: bool): !void {
        if (condition) try _.blankLine();
    }

    pub fn conditionalSpace(*_, condition: bool): !void {
        if (condition) try _.space(1);
    }

    /// Begin an indented block `{ \n ...` (increments indentation level).
    pub fn openBlock(*_): !void {
        if (_.buf.items.len > 0 and !_.isLastNewLine() and !_.isLastSpace() and !_.isLastTab()) {
            try _.buf.append(_.alloc, ' ');
        }
        try _.write("{");
        try _.newLine();
        _.current_indentation += 1;
        _.is_on_first_line_of_block = true;
    }

    /// Close an indented block `\n }` (decrements indentation level).
    pub fn closeBlock(*_): !void {
        if (_.current_indentation > 0) {
            _.current_indentation -= 1;
        }
        try _.newLineIfLastNot();
        try _.write("}");
        _.is_on_first_line_of_block = false;
    }

    /// Close an indented block and append a trailing suffix (e.g., `;` or `,`).
    pub fn closeBlockWith(*_, suffix: string): !void {
        try _.closeBlock();
        try _.write(suffix);
    }

    /// Begin an inline block `{ ... }` without leading space adjustment.
    pub fn openInlineBlock(*_): !void {
        try _.write("{");
        try _.newLine();
        _.current_indentation += 1;
        _.is_on_first_line_of_block = true;
    }

    /// Increment indentation level by 1.
    pub fn indentPush(*_) {
        _.current_indentation += 1;
    }

    /// Decrement indentation level by 1 (clamped at 0).
    pub fn indentPop(*_) {
        if (_.current_indentation > 0) {
            _.current_indentation -= 1;
        }
    }

    /// Write a string inside an indented block `{ ... }`.
    pub fn writeBlockBody(*_, body: string): !void {
        try _.openBlock();
        if (body.len > 0) {
            try _.write(body);
            try _.newLineIfLastNot();
        }
        try _.closeBlock();
    }

    /// Write a comma-separated list of items.
    pub fn writeSeparated(*_, items: []const string, separator: string): !void {
        let idx: usize = 0;

        while (idx < items.len) : (idx += 1) {

            const item = items[idx];
            if (idx > 0) try _.write(separator);
            try _.write(item);
        }
    }

    /// Write a JSDoc comment block `/** ... */`.
    pub fn writeJsDoc(*_, description: string, tags: []const JsDocTagEntry): !void {
        try _.writeLine("/**");
        if (description.len > 0) {
            let line_it = std.mem.splitScalar(u8, description, '\n');
            while (line := line_it.next()) {
                const trimmed = std.mem.trimEnd(u8, line, "\r");
                if (trimmed.len > 0) {
                    try _.write(" * ");
                    try _.writeLine(trimmed);
                } else {
                    try _.writeLine(" *");
                }
            }
        }
        for (tag of tags) {
            try _.write(" * @");
            try _.write(tag.tag_name);
            if (tag.text.len > 0) {
                try _.write(" ");
                try _.write(tag.text);
            }
            try _.newLine();
        }
        try _.writeLine(" */");
    }

    /// Write a formatted decimal integer.
    pub fn writeInt(*_, val: i64): !void {
        const s = try std.fmt.allocPrint(_.alloc, "{d}", .{val});
        defer _.alloc.free(s);
        try _.write(s);
    }

    /// Write a formatted unsigned integer.
    pub fn writeUint(*_, val: u64): !void {
        const s = try std.fmt.allocPrint(_.alloc, "{d}", .{val});
        defer _.alloc.free(s);
        try _.write(s);
    }

    /// Trim trailing whitespace characters from the buffer.
    pub fn trimEndWhitespace(*_) {
        while (_.buf.items.len > 0) {
            const c = _.buf.items[_.buf.items.len - 1];
            if (c == ' ' or c == '\t' or c == '\n' or c == '\r') {
                _.buf.items.len -= 1;
            } else {
                break;
            }
        }
    }
}

/// Lightweight JSDoc tag pair used by CodeBlockWriter.writeJsDoc.
pub struct JsDocTagEntry {
    tag_name: string = "",
    text: string = "",
}

/// Standalone helper: escape a string for inclusion inside single or double quotes.
pub fn escapeStringLiteral(alloc: std.mem.Allocator, text: string, quote: QuoteKind): string! {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    const q = quote.toChar();
    for (ch of text) {
        if (ch == q) {
            try out.append(alloc, '\\');
            try out.append(alloc, q);
        } else if (ch == '\\') {
            try out.appendSlice(alloc, "\\\\");
        } else if (ch == '\n') {
            try out.appendSlice(alloc, "\\n");
        } else if (ch == '\r') {
            try out.appendSlice(alloc, "\\r");
        } else if (ch == '\t') {
            try out.appendSlice(alloc, "\\t");
        } else {
            try out.append(alloc, ch);
        }
    }
    return try out.toOwnedSlice(alloc);
}

/// Standalone helper: unescape a TypeScript string literal (stripping surrounding quotes if present).
pub fn unescapeStringLiteral(alloc: std.mem.Allocator, raw: string): string! {
    let inner = raw;
    if (inner.len >= 2) {
        const first = inner[0];
        const last = inner[inner.len - 1];
        if ((first == '\'' and last == '\'') or (first == '"' and last == '"') or (first == '`' and last == '`')) {
            inner = inner[1 .. inner.len - 1];
        }
    }
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < inner.len) {
        if (inner[i] == '\\' and i + 1 < inner.len) {
            const next = inner[i + 1];
            switch (next) {
                'n' => try out.append(alloc, '\n'),
                'r' => try out.append(alloc, '\r'),
                't' => try out.append(alloc, '\t'),
                '\\' => try out.append(alloc, '\\'),
                '\'' => try out.append(alloc, '\''),
                '"' => try out.append(alloc, '"'),
                '`' => try out.append(alloc, '`'),
                '0' => try out.append(alloc, 0),
                else => try out.append(alloc, next),
            }
            i += 2;
        } else {
            try out.append(alloc, inner[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice(alloc);
}
