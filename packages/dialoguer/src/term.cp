// Terminal I/O abstraction (real TTY + deterministic scripted/mock buffer), ANSI styling helpers,
// and Unicode display-width measurement.
// Ported from console::Term / console::Style usage in crates.io/dialoguer@0.12.1.

const std = @import("std");
import { isControl, isSpace } from "cap:ascii";
import { decodeCodepoint, encodeCodepoint } from "cap:utf8";
import { Key, KeyKind, parseKeyBytes } from "./error.cp";

/// ANSI 16-color terminal palette (self-contained, avoiding Zig 0.17 C-ABI export issues).
pub enum AnsiColor {
    black, red, green, yellow, blue, magenta, cyan, white,
    bright_black, bright_red, bright_green, bright_yellow, bright_blue, bright_magenta, bright_cyan, bright_white,

    pub fn fgCode(): u8 {
        return switch (_) {
            .black => 30, .red => 31, .green => 32, .yellow => 33,
            .blue => 34, .magenta => 35, .cyan => 36, .white => 37,
            .bright_black => 90, .bright_red => 91, .bright_green => 92, .bright_yellow => 93,
            .bright_blue => 94, .bright_magenta => 95, .bright_cyan => 96, .bright_white => 97,
        };
    }

    pub fn bgCode(): u8 {
        return switch (_) {
            .black => 40, .red => 41, .green => 42, .yellow => 43,
            .blue => 44, .magenta => 45, .cyan => 46, .white => 47,
            .bright_black => 100, .bright_red => 101, .bright_green => 102, .bright_yellow => 103,
            .bright_blue => 104, .bright_magenta => 105, .bright_cyan => 106, .bright_white => 107,
        };
    }
}

/// ANSI SGR text style descriptor.
pub struct AnsiStyle {
    fg: AnsiColor? = null,
    bg: AnsiColor? = null,
    bold: bool = false,
    dim: bool = false,
    italic: bool = false,
    underline: bool = false,
    strikethrough: bool = false,

    pub fn isEmpty(): bool {
        return _.fg == null && _.bg == null && !_.bold && !_.dim && !_.italic && !_.underline && !_.strikethrough;
    }

    pub fn writeTo(alloc: std.mem.Allocator, out: *std.ArrayList(u8), text: []const u8): !void {
        if (_.isEmpty()) {
            try out.appendSlice(alloc, text);
            return;
        }
        try out.appendSlice(alloc, "\x1b[");
        let has_param = false;
        if (_.bold) { try appendSgrNum(alloc, out, &has_param, 1); }
        if (_.dim) { try appendSgrNum(alloc, out, &has_param, 2); }
        if (_.italic) { try appendSgrNum(alloc, out, &has_param, 3); }
        if (_.underline) { try appendSgrNum(alloc, out, &has_param, 4); }
        if (_.strikethrough) { try appendSgrNum(alloc, out, &has_param, 9); }
        if (fg_c := _.fg) { try appendSgrNum(alloc, out, &has_param, fg_c.fgCode()); }
        if (bg_c := _.bg) { try appendSgrNum(alloc, out, &has_param, bg_c.bgCode()); }
        try out.append(alloc, 'm');
        try out.appendSlice(alloc, text);
        try out.appendSlice(alloc, "\x1b[0m");
    }
}

fn appendSgrNum(alloc: std.mem.Allocator, out: *std.ArrayList(u8), has_param: *bool, code: u8): !void {
    if (has_param.*) { try out.append(alloc, ';'); }
    has_param.* = true;
    let buf: [8]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "{d}", .{code}) catch return error.FormatError;
    try out.appendSlice(alloc, s);
}

pub fn hasAnsi(src: []const u8): bool {
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        if (src[i] == 0x1B || src[i] == 0x9B) return true;
    }
    return false;
}

fn skipAnsiAt(src: []const u8, pos: usize): usize {
    if (pos >= src.len) return pos;
    let i = pos;
    if (src[i] == 0x1B) {
        i += 1;
        if (i >= src.len) return i;
        if (src[i] == '[') {
            i += 1;
            while (i < src.len && src[i] >= 0x30 && src[i] <= 0x3F) : (i += 1) {}
            while (i < src.len && src[i] >= 0x20 && src[i] <= 0x2F) : (i += 1) {}
            if (i < src.len && src[i] >= 0x40 && src[i] <= 0x7E) i += 1;
            return i;
        }
        return i + 1;
    }
    return i;
}

pub fn stripAnsi(src: []const u8, out: []u8): ([]const u8)? {
    let i: usize = 0;
    let w: usize = 0;
    while (i < src.len) {
        if (src[i] == 0x1B) {
            i = skipAnsiAt(src, i);
            continue;
        }
        if (w >= out.len) return null;
        out[w] = src[i];
        w += 1;
        i += 1;
    }
    return out[0..w];
}

/// Styled text object pairing a string with an `AnsiStyle` (mirrors `console::StyledObject<String>`).
pub struct StyledText {
    text: []const u8,
    style: AnsiStyle = AnsiStyle{},
    force_styling: bool = true,

    pub static fn plain(text: []const u8): StyledText { return StyledText{ text: text, style: AnsiStyle{}, force_styling: true }; }
    pub static fn styled(text: []const u8, s: AnsiStyle): StyledText { return StyledText{ text: text, style: s, force_styling: true }; }
    pub fn fg(color: AnsiColor): StyledText { let copy = _.*; copy.style.fg = color; return copy; }
    pub fn bg(color: AnsiColor): StyledText { let copy = _.*; copy.style.bg = color; return copy; }
    pub fn bold(): StyledText { let copy = _.*; copy.style.bold = true; return copy; }
    pub fn dim(): StyledText { let copy = _.*; copy.style.dim = true; return copy; }
    pub fn italic(): StyledText { let copy = _.*; copy.style.italic = true; return copy; }
    pub fn underline(): StyledText { let copy = _.*; copy.style.underline = true; return copy; }
    pub fn withForceStyling(val: bool): StyledText { let copy = _.*; copy.force_styling = val; return copy; }

    /// Appends the styled (or plain, if style is empty or disabled) text into `out`.
    pub fn writeTo(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        if (!_.force_styling || _.style.isEmpty()) {
            try out.appendSlice(alloc, _.text);
            return;
        }
        try writeStyledSlice(alloc, out, _.style, _.text);
    }

    /// Allocates and returns the formatted ANSI string.
    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        try _.writeTo(alloc, &buf);
        return buf.toOwnedSlice(alloc);
    }
}

/// Writes `text` wrapped in SGR escape codes for `style` into `out`.
pub fn writeStyledSlice(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    style: AnsiStyle,
    text: []const u8,
): !void {
    try style.writeTo(alloc, out, text);
}

/// Writes a single Unicode scalar value wrapped in `style` into `out`.
pub fn writeStyledChar(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    style: AnsiStyle,
    cp: u32,
): !void {
    let char_buf: [4]u8 = undefined;
    const len = encodeCodepoint(cp, &char_buf);
    if (len == 0) return;
    try writeStyledSlice(alloc, out, style, char_buf[0..len]);
}

/// Returns the terminal display width (0, 1, or 2 columns) of a single Unicode scalar value.
pub fn charDisplayWidth(cp: u32): usize {
    if (cp == 0) return 0;
    if (cp < 0x20 || (cp >= 0x7F && cp < 0xA0)) return 0;
    // Combining diacritical marks and common zero-width characters
    if ((cp >= 0x0300 && cp <= 0x036F)
        || (cp >= 0x1AB0 && cp <= 0x1AFF)
        || (cp >= 0x1DC0 && cp <= 0x1DFF)
        || (cp >= 0x200B && cp <= 0x200F)
        || (cp >= 0x202A && cp <= 0x202E)
        || (cp >= 0x20D0 && cp <= 0x20FF)
        || (cp >= 0xFE00 && cp <= 0xFE0F)
        || (cp >= 0xFE20 && cp <= 0xFE2F)
        || cp == 0xFEFF)
    {
        return 0;
    }
    // East Asian Wide / Fullwidth ranges & common emoji blocks
    if ((cp >= 0x1100 && cp <= 0x115F)
        || cp == 0x2329
        || cp == 0x232A
        || (cp >= 0x2E80 && cp <= 0x303E)
        || (cp >= 0x3040 && cp <= 0xA4CF)
        || (cp >= 0xAC00 && cp <= 0xD7A3)
        || (cp >= 0xF900 && cp <= 0xFAFF)
        || (cp >= 0xFE10 && cp <= 0xFE19)
        || (cp >= 0xFE30 && cp <= 0xFE6F)
        || (cp >= 0xFF00 && cp <= 0xFF60)
        || (cp >= 0xFFE0 && cp <= 0xFFE6)
        || (cp >= 0x1F300 && cp <= 0x1F9FF)
        || (cp >= 0x20000 && cp <= 0x3FFFD))
    {
        return 2;
    }
    return 1;
}

/// Measures the visible terminal column width of `text`, ignoring ANSI escape sequences
/// and accounting for wide East Asian / emoji characters (mirrors `console::measure_text_width`).
pub fn measureTextWidth(text: []const u8): usize {
    if (text.len == 0) return 0;

    if (!hasAnsi(text)) {
        return measurePlainWidth(text);
    }

    // Stack-strip ANSI when small; otherwise scan inline skipping escape sequences
    if (text.len <= 512) {
        let stack_buf: [512]u8 = undefined;
        if (stripped := stripAnsi(text, &stack_buf)) {
            return measurePlainWidth(stripped);
        }
    }

    let i: usize = 0;
    let width: usize = 0;
    while (i < text.len) {
        if (text[i] == 0x1B) {
            i += 1;
            if (i < text.len && text[i] == '[') {
                i += 1;
                while (i < text.len && text[i] >= 0x30 && text[i] <= 0x3F) {
                    i += 1;
                }
                while (i < text.len && text[i] >= 0x20 && text[i] <= 0x2F) {
                    i += 1;
                }
                if (i < text.len && text[i] >= 0x40 && text[i] <= 0x7E) {
                    i += 1;
                }
            } else if (i < text.len) {
                i += 1;
            }
            continue;
        }
        const d = decodeCodepoint(text, i);
        if (d.valid && d.len > 0) {
            width += charDisplayWidth(d.codepoint);
            i += d.len;
        } else {
            i += 1;
        }
    }
    return width;
}

fn measurePlainWidth(text: []const u8): usize {
    let i: usize = 0;
    let width: usize = 0;
    while (i < text.len) {
        if ((text[i] & 0x80) == 0) {
            width += charDisplayWidth(u32(text[i]));
            i += 1;
            continue;
        }
        const d = decodeCodepoint(text, i);
        if (d.valid && d.len > 0) {
            width += charDisplayWidth(d.codepoint);
            i += d.len;
        } else {
            i += 1;
        }
    }
    return width;
}

/// Terminal dimensions in rows and columns.
pub struct TermSize {
    rows: u16,
    cols: u16,

    pub fn equals(other: TermSize): bool {
        return _.rows == other.rows && _.cols == other.cols;
    }
}

/// Output destination for `Term`.
pub enum TermTarget {
    stdout,
    stderr,
    buffered_stdout,
    buffered_stderr,
    mock,
}

/// Terminal abstraction supporting both live TTY I/O and deterministic headless scripted testing.
/// Mirrors the `console::Term` methods consumed by `dialoguer@0.12.1`.
pub struct Term {
    alloc: std.mem.Allocator,
    target: TermTarget,
    size_val: TermSize,
    is_tty: bool,
    cursor_hidden: bool,
    flushed_count: usize,
    clear_line_count: usize,
    clear_last_lines_total: usize,
    out_buf: std.ArrayList(u8),
    key_queue: std.ArrayList(Key),
    key_index: usize,
    line_queue: std.ArrayList([]u8),
    line_index: usize,

    static fn initWith(alloc: std.mem.Allocator, target: TermTarget, rows: u16, cols: u16, is_tty: bool): Term {
        return Term{
            alloc: alloc,
            target: target,
            size_val: TermSize{ rows: rows, cols: cols },
            is_tty: is_tty,
            cursor_hidden: false,
            flushed_count: 0,
            clear_line_count: 0,
            clear_last_lines_total: 0,
            out_buf: std.ArrayList(u8).empty,
            key_queue: std.ArrayList(Key).empty,
            key_index: 0,
            line_queue: std.ArrayList([]u8).empty,
            line_index: 0,
        };
    }

    /// Creates a live terminal bound to `stderr` (default for dialoguer prompts).
    pub static fn stderr(alloc: std.mem.Allocator): Term {
        return Term.initWith(alloc, .stderr, 24, 80, isFdTty(2));
    }

    /// Creates a live terminal bound to `stdout`.
    pub static fn stdout(alloc: std.mem.Allocator): Term {
        return Term.initWith(alloc, .stdout, 24, 80, isFdTty(1));
    }

    /// Creates a buffered stderr terminal (mirrors `Term::buffered_stderr()`).
    pub static fn bufferedStderr(alloc: std.mem.Allocator): Term {
        return Term.initWith(alloc, .buffered_stderr, 24, 80, true);
    }

    /// Creates a buffered stdout terminal (mirrors `Term::buffered_stdout()`).
    pub static fn bufferedStdout(alloc: std.mem.Allocator): Term {
        return Term.initWith(alloc, .buffered_stdout, 24, 80, true);
    }

    /// Creates a deterministic mock terminal with explicit dimensions for headless testing.
    pub static fn mock(alloc: std.mem.Allocator, rows: u16, cols: u16): Term {
        return Term.initWith(alloc, .mock, rows, cols, true);
    }

    pub fn deinit(*_) {
        _.out_buf.deinit(_.alloc);
        _.key_queue.deinit(_.alloc);
        for (i of 0.._.line_queue.items.len) {
            _.alloc.free(_.line_queue.items[i]);
        }
        _.line_queue.deinit(_.alloc);
    }

    pub fn allocator(): std.mem.Allocator {
        return _.alloc;
    }

    pub fn isTerm(): bool {
        return _.is_tty;
    }

    pub fn setIsTerm(*_, val: bool) {
        _.is_tty = val;
    }

    pub fn size(): TermSize {
        return _.size_val;
    }

    pub fn setSize(*_, rows: u16, cols: u16) {
        _.size_val = TermSize{ rows: rows, cols: cols };
    }

    pub fn isCursorHidden(): bool {
        return _.cursor_hidden;
    }

    pub fn output(): []const u8 {
        return _.out_buf.items;
    }

    pub fn clearOutput(*_) {
        _.out_buf.clearRetainingCapacity();
    }

    pub fn flushCount(): usize {
        return _.flushed_count;
    }

    /// Enqueues a single scripted key event for deterministic testing.
    pub fn pushKey(*_, key: Key): !void {
        try _.key_queue.append(_.alloc, key);
    }

    /// Enqueues multiple scripted key events.
    pub fn pushKeys(*_, keys: []const Key): !void {
        try _.key_queue.appendSlice(_.alloc, keys);
    }

    /// Enqueues a single Unicode character key event.
    pub fn pushChar(*_, cp: u32): !void {
        try _.key_queue.append(_.alloc, Key.char(cp));
    }

    /// Enqueues every UTF-8 character in `text` as individual `Key.char` events.
    pub fn pushText(*_, text: []const u8): !void {
        let i: usize = 0;
        while (i < text.len) {
            const d = decodeCodepoint(text, i);
            if (d.valid && d.len > 0) {
                try _.key_queue.append(_.alloc, Key.char(d.codepoint));
                i += d.len;
            } else {
                i += 1;
            }
        }
    }

    /// Parses raw bytes (including ANSI escape sequences) and enqueues all decoded keys.
    pub fn pushRawBytes(*_, raw: []const u8): !void {
        let pos: usize = 0;
        while (pos < raw.len) {
            const parsed = parseKeyBytes(raw[pos..raw.len]);
            if (parsed.consumed == 0) break;
            try _.key_queue.append(_.alloc, parsed.key);
            pos += parsed.consumed;
        }
    }

    /// Enqueues a scripted line response for `readLine` / `readSecureLine`.
    pub fn pushLine(*_, line: []const u8): !void {
        const dup = try _.alloc.dupe(u8, line);
        errdefer _.alloc.free(dup);
        try _.line_queue.append(_.alloc, dup);
    }

    pub fn remainingKeys(): usize {
        if (_.key_index >= _.key_queue.items.len) return 0;
        return _.key_queue.items.len - _.key_index;
    }

    pub fn writeStr(*_, s: []const u8): !void {
        if (_.target == .mock || _.target == .buffered_stdout || _.target == .buffered_stderr) {
            try _.out_buf.appendSlice(_.alloc, s);
            return;
        }
        try _.out_buf.appendSlice(_.alloc, s);
    }

    pub fn writeLine(*_, s: []const u8): !void {
        try _.writeStr(s);
        try _.writeStr("\n");
    }

    pub fn flush(*_): !void {
        _.flushed_count += 1;
        if (_.target == .stdout || _.target == .stderr) {
            if (_.out_buf.items.len > 0) {
                const fd: c_int = if (_.target == .stdout) 1 else 2;
                let written: usize = 0;
                while (written < _.out_buf.items.len) {
                    const rem = _.out_buf.items[written.._.out_buf.items.len];
                    const n = std.c.write(fd, rem.ptr, rem.len);
                    if (n < 0) return error.IoError;
                    if (n == 0) break;
                    written += @as(usize, @intCast(n));
                }
                _.out_buf.clearRetainingCapacity();
            }
        }
    }

    pub fn hideCursor(*_): !void {
        _.cursor_hidden = true;
        try _.writeStr("\x1b[?25l");
    }

    pub fn showCursor(*_): !void {
        _.cursor_hidden = false;
        try _.writeStr("\x1b[?25h");
    }

    pub fn clearLine(*_): !void {
        _.clear_line_count += 1;
        try _.writeStr("\r\x1b[2K");
    }

    pub fn clearLastLines(*_, n: usize): !void {
        if (n == 0) return;
        _.clear_last_lines_total += n;
        for (_idx of 0..n) {
            try _.writeStr("\x1b[1A\r\x1b[2K");
        }
    }

    pub fn clearChars(*_, n: usize): !void {
        if (n == 0) return;
        try _.moveCursorLeft(n);
        for (_idx of 0..n) {
            try _.writeStr(" ");
        }
        try _.moveCursorLeft(n);
    }

    pub fn moveCursorUp(*_, n: usize): !void {
        if (n == 0) return;
        let buf: [32]u8 = undefined;
        const seq = std.fmt.bufPrint(&buf, "\x1b[{d}A", .{n}) catch return error.FormatError;
        try _.writeStr(seq);
    }

    pub fn moveCursorDown(*_, n: usize): !void {
        if (n == 0) return;
        let buf: [32]u8 = undefined;
        const seq = std.fmt.bufPrint(&buf, "\x1b[{d}B", .{n}) catch return error.FormatError;
        try _.writeStr(seq);
    }

    pub fn moveCursorRight(*_, n: usize): !void {
        if (n == 0) return;
        let buf: [32]u8 = undefined;
        const seq = std.fmt.bufPrint(&buf, "\x1b[{d}C", .{n}) catch return error.FormatError;
        try _.writeStr(seq);
    }

    pub fn moveCursorLeft(*_, n: usize): !void {
        if (n == 0) return;
        let buf: [32]u8 = undefined;
        const seq = std.fmt.bufPrint(&buf, "\x1b[{d}D", .{n}) catch return error.FormatError;
        try _.writeStr(seq);
    }

    /// Reads the next key event from the scripted key queue (if populated) or stdin.
    pub fn readKey(*_): !Key {
        if (_.key_index < _.key_queue.items.len) {
            const k = _.key_queue.items[_.key_index];
            _.key_index += 1;
            return k;
        }
        if (_.target == .mock || _.target == .buffered_stdout || _.target == .buffered_stderr) {
            return error.UnexpectedEof;
        }
        // Live stdin single-event read
        let raw_buf: [16]u8 = undefined;
        const n = std.c.read(0, &raw_buf, raw_buf.len);
        if (n < 0) return error.IoError;
        if (n == 0) return error.UnexpectedEof;
        const count: usize = @intCast(n);
        const parsed = parseKeyBytes(raw_buf[0..count]);
        return parsed.key;
    }

    /// Reads a full line from the scripted line queue, falling back to key queue until Enter, or stdin.
    pub fn readLine(*_, alloc: std.mem.Allocator): ![]u8 {
        if (_.line_index < _.line_queue.items.len) {
            const line = _.line_queue.items[_.line_index];
            _.line_index += 1;
            return alloc.dupe(u8, line);
        }
        if (_.key_index < _.key_queue.items.len) {
            return _.readLineFromKeys(alloc, "");
        }
        if (_.target == .mock || _.target == .buffered_stdout || _.target == .buffered_stderr) {
            return error.UnexpectedEof;
        }
        return readLiveStdinLine(alloc);
    }

    /// Reads a line pre-populated with `initial_text`.
    pub fn readLineInitialText(*_, alloc: std.mem.Allocator, initial_text: []const u8): ![]u8 {
        if (_.line_index < _.line_queue.items.len) {
            const line = _.line_queue.items[_.line_index];
            _.line_index += 1;
            return alloc.dupe(u8, line);
        }
        if (_.key_index < _.key_queue.items.len) {
            return _.readLineFromKeys(alloc, initial_text);
        }
        if (_.target == .mock || _.target == .buffered_stdout || _.target == .buffered_stderr) {
            return error.UnexpectedEof;
        }
        try _.writeStr(initial_text);
        try _.flush();
        return readLiveStdinLine(alloc);
    }

    /// Reads a password line without echoing characters to output.
    pub fn readSecureLine(*_, alloc: std.mem.Allocator): ![]u8 {
        if (_.line_index < _.line_queue.items.len) {
            const line = _.line_queue.items[_.line_index];
            _.line_index += 1;
            try _.writeLine("");
            return alloc.dupe(u8, line);
        }
        if (_.key_index < _.key_queue.items.len) {
            const result = try _.readLineFromKeys(alloc, "");
            try _.writeLine("");
            return result;
        }
        if (_.target == .mock || _.target == .buffered_stdout || _.target == .buffered_stderr) {
            return error.UnexpectedEof;
        }
        return readLiveStdinLine(alloc);
    }

    fn readLineFromKeys(*_, alloc: std.mem.Allocator, initial_text: []const u8): ![]u8 {
        let chars = std.ArrayList(u32).empty;
        defer chars.deinit(alloc);

        // Seed with initial text
        let init_pos: usize = 0;
        while (init_pos < initial_text.len) {
            const d = decodeCodepoint(initial_text, init_pos);
            if (d.valid && d.len > 0) {
                try chars.append(alloc, d.codepoint);
                init_pos += d.len;
            } else {
                init_pos += 1;
            }
        }

        while (true) {
            const k = try _.readKey();
            switch (k.kind) {
                .enter => break,
                .backspace => {
                    if (chars.items.len > 0) {
                        * = chars.pop();
                    }
                },
                .char_key => {
                    if (k.isPrintableChar()) {
                        try chars.append(alloc, k.codepoint);
                    }
                },
                .eof => break,
                else => {},
            }
        }

        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        let enc: [4]u8 = undefined;
        for (i of 0..chars.items.len) {
            const n = encodeCodepoint(chars.items[i], &enc);
            if (n > 0) {
                try out.appendSlice(alloc, enc[0..n]);
            }
        }
        return out.toOwnedSlice(alloc);
    }
}

fn isFdTty(fd: c_int): bool {
    return std.c.isatty(fd) != 0;
}

fn readLiveStdinLine(alloc: std.mem.Allocator): ![]u8 {
    let buf = std.ArrayList(u8).empty;
    errdefer buf.deinit(alloc);
    let byte_buf: [1]u8 = undefined;
    while (true) {
        const n = std.c.read(0, &byte_buf, 1);
        if (n < 0) return error.IoError;
        if (n == 0) {
            if (buf.items.len == 0) return error.UnexpectedEof;
            break;
        }
        const ch = byte_buf[0];
        if (ch == '\n') break;
        if (ch == '\r') continue;
        try buf.append(alloc, ch);
    }
    return buf.toOwnedSlice(alloc);
}
