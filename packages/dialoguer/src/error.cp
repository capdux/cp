// Error types, result helpers, and terminal Key abstraction + ANSI escape sequence parser
// Ported from crates.io/dialoguer@0.12.1 (src/error.rs + console::Key support)

const std = @import("std");
import { isControl, isDigit } from "cap:ascii";
import { decodeCodepoint, encodeCodepoint } from "cap:utf8";

/// Categorized error kind mirroring `dialoguer::Error` and underlying terminal I/O errors.
pub enum DialoguerErrorKind {
    io_error,
    not_a_terminal,
    empty_items,
    quit_not_allowed,
    unexpected_eof,
    invalid_input,
    editor_failed,
    validation_failed,
    format_error,
    out_of_memory,

    pub fn message(): []const u8 {
        return switch (_) {
            .io_error => "IO error",
            .not_a_terminal => "not a terminal",
            .empty_items => "empty list of items",
            .quit_not_allowed => "quit not allowed in this case",
            .unexpected_eof => "unexpected end of input",
            .invalid_input => "invalid input",
            .editor_failed => "external editor failed",
            .validation_failed => "validation failed",
            .format_error => "formatting error",
            .out_of_memory => "out of memory",
        };
    }

    pub fn isIo(): bool {
        return switch (_) {
            .io_error, .not_a_terminal, .unexpected_eof => true,
            else => false,
        };
    }
}

/// Structured error value with kind and optional human-readable detail.
pub struct DialoguerError {
    kind: DialoguerErrorKind,
    detail: []const u8 = "",

    pub static fn io(detail: []const u8): DialoguerError {
        return DialoguerError{ kind: .io_error, detail: detail };
    }

    pub static fn notATerminal(): DialoguerError {
        return DialoguerError{ kind: .not_a_terminal, detail: "not a terminal" };
    }

    pub static fn emptyItems(prompt_name: []const u8): DialoguerError {
        return DialoguerError{ kind: .empty_items, detail: prompt_name };
    }

    pub static fn quitNotAllowed(): DialoguerError {
        return DialoguerError{ kind: .quit_not_allowed, detail: "Quit not allowed in this case" };
    }

    pub static fn unexpectedEof(): DialoguerError {
        return DialoguerError{ kind: .unexpected_eof, detail: "unexpected end of input" };
    }

    pub static fn invalidInput(detail: []const u8): DialoguerError {
        return DialoguerError{ kind: .invalid_input, detail: detail };
    }

    pub static fn editorFailed(detail: []const u8): DialoguerError {
        return DialoguerError{ kind: .editor_failed, detail: detail };
    }

    pub static fn validationFailed(detail: []const u8): DialoguerError {
        return DialoguerError{ kind: .validation_failed, detail: detail };
    }

    pub static fn formatErr(detail: []const u8): DialoguerError {
        return DialoguerError{ kind: .format_error, detail: detail };
    }

    pub fn display(alloc: std.mem.Allocator): ![]u8 {
        if (_.detail.len == 0) {
            return std.fmt.allocPrint(alloc, "IO error: {s}", .{_.kind.message()});
        }
        return std.fmt.allocPrint(alloc, "{s}: {s}", .{ _.kind.message(), _.detail });
    }
}

/// Generic result container for callers preferring value-based error inspection.
pub fn DialoguerResult(comptime T: type): type {
    return struct {
        ok_value: T? = null,
        err_value: DialoguerError? = null,

        pub static fn ok(val: T): @This() {
            return @This(){ ok_value: val, err_value: null };
        }

        pub static fn fail(err: DialoguerError): @This() {
            return @This(){ ok_value: null, err_value: err };
        }

        pub fn isOk(): bool {
            return _.ok_value != null && _.err_value == null;
        }

        pub fn isErr(): bool {
            return _.err_value != null;
        }

        pub fn unwrap(): !T {
            if (val := _.ok_value) {
                return val;
            }
            if (err := _.err_value) {
                return switch (err.kind) {
                    .not_a_terminal => error.NotATerminal,
                    .empty_items => error.EmptyItems,
                    .quit_not_allowed => error.QuitNotAllowed,
                    .unexpected_eof => error.UnexpectedEof,
                    .invalid_input => error.InvalidInput,
                    .editor_failed => error.EditorFailed,
                    .validation_failed => error.ValidationFailed,
                    .format_error => error.FormatError,
                    .out_of_memory => error.OutOfMemory,
                    .io_error => error.IoError,
                };
            }
            return error.IoError;
        }
    };
}

/// Kind of terminal key event (mirrors `console::Key`).
pub enum KeyKind {
    unknown,
    unknown_esc_seq,
    arrow_left,
    arrow_right,
    arrow_up,
    arrow_down,
    enter,
    escape,
    backspace,
    home,
    end,
    tab,
    back_tab,
    alt,
    del,
    shift,
    insert,
    page_up,
    page_down,
    char_key,
    eof,
}

/// Terminal key event with optional Unicode scalar value or raw escape sequence payload.
pub struct Key {
    kind: KeyKind,
    codepoint: u32 = 0,
    esc_buf: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0],
    esc_len: u8 = 0,

    pub static fn char(cp: u32): Key { return Key{ kind: .char_key, codepoint: cp }; }
    pub static fn ascii(b: u8): Key { return Key{ kind: .char_key, codepoint: u32(b) }; }
    pub static fn enter(): Key { return Key{ kind: .enter }; }
    pub static fn escape(): Key { return Key{ kind: .escape }; }
    pub static fn backspace(): Key { return Key{ kind: .backspace }; }
    pub static fn tab(): Key { return Key{ kind: .tab }; }
    pub static fn backTab(): Key { return Key{ kind: .back_tab }; }
    pub static fn arrowUp(): Key { return Key{ kind: .arrow_up }; }
    pub static fn arrowDown(): Key { return Key{ kind: .arrow_down }; }
    pub static fn arrowLeft(): Key { return Key{ kind: .arrow_left }; }
    pub static fn arrowRight(): Key { return Key{ kind: .arrow_right }; }
    pub static fn home(): Key { return Key{ kind: .home }; }
    pub static fn end(): Key { return Key{ kind: .end }; }
    pub static fn del(): Key { return Key{ kind: .del }; }
    pub static fn insert(): Key { return Key{ kind: .insert }; }
    pub static fn pageUp(): Key { return Key{ kind: .page_up }; }
    pub static fn pageDown(): Key { return Key{ kind: .page_down }; }
    pub static fn eof(): Key { return Key{ kind: .eof }; }
    pub static fn unknown(): Key { return Key{ kind: .unknown }; }

    pub static fn unknownEscSeq(seq: []const u8): Key {
        let k = Key{ kind: .unknown_esc_seq };
        const n = if (seq.len < 8) seq.len else 8;
        for (i of 0..n) {
            k.esc_buf[i] = seq[i];
        }
        k.esc_len = u8(n);
        return k;
    }

    pub fn isChar(cp: u32): bool {
        return _.kind == .char_key && _.codepoint == cp;
    }

    pub fn isPrintableChar(): bool {
        if (_.kind != .char_key) return false;
        if (_.codepoint <= 0x7F) {
            return !isControl(u8(_.codepoint));
        }
        return _.codepoint <= 0x10FFFF && !(_.codepoint >= 0xD800 && _.codepoint <= 0xDFFF);
    }

    pub fn escSeqSlice(): []const u8 {
        return _.esc_buf[0..usize(_.esc_len)];
    }

    pub fn isUnknownEscChar(ch: u8): bool {
        return _.kind == .unknown_esc_seq && _.esc_len == 1 && _.esc_buf[0] == ch;
    }

    pub fn equals(other: Key): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == .char_key) return _.codepoint == other.codepoint;
        if (_.kind == .unknown_esc_seq) {
            if (_.esc_len != other.esc_len) return false;
            const n = usize(_.esc_len);
            for (i of 0..n) {
                if (_.esc_buf[i] != other.esc_buf[i]) return false;
            }
            return true;
        }
        return true;
    }

    pub fn encodeChar(out: []u8): usize {
        if (_.kind != .char_key) return 0;
        return encodeCodepoint(_.codepoint, out);
    }
}

/// Result of parsing a single key event from a raw terminal byte stream.
pub struct ParsedKey {
    key: Key,
    consumed: usize,
}

/// Parses one terminal key event (including ANSI CSI / SS3 / Alt escape sequences and UTF-8 scalars)
/// from `bytes[0..]`. Returns the decoded `Key` and number of bytes consumed.
pub fn parseKeyBytes(bytes: []const u8): ParsedKey {
    if (bytes.len == 0) {
        return ParsedKey{ key: Key.eof(), consumed: 0 };
    }

    const b0 = bytes[0];
    if (b0 == '\r' || b0 == '\n') {
        if (b0 == '\r' && bytes.len >= 2 && bytes[1] == '\n') {
            return ParsedKey{ key: Key.enter(), consumed: 2 };
        }
        return ParsedKey{ key: Key.enter(), consumed: 1 };
    }
    if (b0 == '\t') {
        return ParsedKey{ key: Key.tab(), consumed: 1 };
    }
    if (b0 == 0x7F || b0 == 0x08) {
        return ParsedKey{ key: Key.backspace(), consumed: 1 };
    }
    if (b0 == 0x03) {
        // Ctrl-C treated as Escape/interrupt in non-signal contexts
        return ParsedKey{ key: Key.escape(), consumed: 1 };
    }
    if (b0 == 0x1B) {
        return parseEscapeSequence(bytes);
    }

    if ((b0 & 0x80) == 0) {
        return ParsedKey{ key: Key.ascii(b0), consumed: 1 };
    }

    const decoded = decodeCodepoint(bytes, 0);
    if (decoded.valid && decoded.len > 0) {
        return ParsedKey{ key: Key.char(decoded.codepoint), consumed: decoded.len };
    }
    return ParsedKey{ key: Key.unknown(), consumed: 1 };
}

fn parseEscapeSequence(bytes: []const u8): ParsedKey {
    if (bytes.len == 1) {
        return ParsedKey{ key: Key.escape(), consumed: 1 };
    }

    const b1 = bytes[1];
    // CSI sequence: ESC [ ...
    if (b1 == '[') {
        if (bytes.len == 2) {
            return ParsedKey{ key: Key.unknownEscSeq("["), consumed: 2 };
        }
        const b2 = bytes[2];
        switch (b2) {
            'A' => return ParsedKey{ key: Key.arrowUp(), consumed: 3 },
            'B' => return ParsedKey{ key: Key.arrowDown(), consumed: 3 },
            'C' => return ParsedKey{ key: Key.arrowRight(), consumed: 3 },
            'D' => return ParsedKey{ key: Key.arrowLeft(), consumed: 3 },
            'H' => return ParsedKey{ key: Key.home(), consumed: 3 },
            'F' => return ParsedKey{ key: Key.end(), consumed: 3 },
            'Z' => return ParsedKey{ key: Key.backTab(), consumed: 3 },
            else => {},
        }

        // Numeric CSI sequence: ESC [ <digits> ~
        if (isDigit(b2)) {
            let idx: usize = 2;
            let code: usize = 0;
            while (idx < bytes.len && isDigit(bytes[idx])) {
                code = code * 10 + usize(bytes[idx] - '0');
                idx += 1;
            }
            if (idx < bytes.len && bytes[idx] == '~') {
                const consumed = idx + 1;
                switch (code) {
                    1, 7 => return ParsedKey{ key: Key.home(), consumed: consumed },
                    2 => return ParsedKey{ key: Key.insert(), consumed: consumed },
                    3 => return ParsedKey{ key: Key.del(), consumed: consumed },
                    4, 8 => return ParsedKey{ key: Key.end(), consumed: consumed },
                    5 => return ParsedKey{ key: Key.pageUp(), consumed: consumed },
                    6 => return ParsedKey{ key: Key.pageDown(), consumed: consumed },
                    else => return ParsedKey{ key: Key.unknownEscSeq(bytes[1..consumed]), consumed: consumed },
                }
            }
            if (idx < bytes.len) {
                return ParsedKey{ key: Key.unknownEscSeq(bytes[1 .. idx + 1]), consumed: idx + 1 };
            }
            return ParsedKey{ key: Key.unknownEscSeq(bytes[1..idx]), consumed: idx };
        }

        return ParsedKey{ key: Key.unknownEscSeq(bytes[1..3]), consumed: 3 };
    }

    // SS3 sequence: ESC O <final>
    if (b1 == 'O' && bytes.len >= 3) {
        switch (bytes[2]) {
            'A' => return ParsedKey{ key: Key.arrowUp(), consumed: 3 },
            'B' => return ParsedKey{ key: Key.arrowDown(), consumed: 3 },
            'C' => return ParsedKey{ key: Key.arrowRight(), consumed: 3 },
            'D' => return ParsedKey{ key: Key.arrowLeft(), consumed: 3 },
            'H' => return ParsedKey{ key: Key.home(), consumed: 3 },
            'F' => return ParsedKey{ key: Key.end(), consumed: 3 },
            else => return ParsedKey{ key: Key.unknownEscSeq(bytes[1..3]), consumed: 3 },
        }
    }

    // Alt+<char> sequence: ESC <char> (e.g. ESC b / ESC f for word motion in Input)
    return ParsedKey{ key: Key.unknownEscSeq(bytes[1..2]), consumed: 2 };
}
