// Indented, header, footer, and source-snippet writers for color-eyre reports.
// Mirrors crates.io/color-eyre/src/writers.rs and fmt.rs.

const std = @import("std");
import { exists, readFileSync } from "cap:fs";

/// ANSI 16-color palette for color-eyre themes.
pub enum ThemeColor: u8 {
    none,
    black,
    red,
    green,
    yellow,
    blue,
    magenta,
    cyan,
    white,
    bright_black,
    bright_red,
    bright_green,
    bright_yellow,
    bright_blue,
    bright_magenta,
    bright_cyan,
    bright_white,
}

/// Text style combining foreground color and SGR attributes.
pub struct Style {
    fg: ThemeColor,
    bold: bool,
    dimmed: bool,
    italic: bool,
    underline: bool,

    pub static fn plain(): Style {
        return Style {
            fg: ThemeColor.none,
            bold: false,
            dimmed: false,
            italic: false,
            underline: false,
        };
    }

    pub static fn fgColor(c: ThemeColor): Style {
        return Style {
            fg: c,
            bold: false,
            dimmed: false,
            italic: false,
            underline: false,
        };
    }

    pub fn withBold(): Style {
        return Style {
            fg: _.fg,
            bold: true,
            dimmed: _.dimmed,
            italic: _.italic,
            underline: _.underline,
        };
    }

    pub fn withDimmed(): Style {
        return Style {
            fg: _.fg,
            bold: _.bold,
            dimmed: true,
            italic: _.italic,
            underline: _.underline,
        };
    }

    pub fn withItalic(): Style {
        return Style {
            fg: _.fg,
            bold: _.bold,
            dimmed: _.dimmed,
            italic: true,
            underline: _.underline,
        };
    }

    pub fn withUnderline(): Style {
        return Style {
            fg: _.fg,
            bold: _.bold,
            dimmed: _.dimmed,
            italic: _.italic,
            underline: true,
        };
    }

    pub fn isPlain(): bool {
        return _.fg == ThemeColor.none and !_.bold and !_.dimmed and !_.italic and !_.underline;
    }

    /// Write `text` wrapped in ANSI SGR codes when `use_color` is true.
    pub fn writeStyled(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), text: []const u8, use_color: bool): !void {
        if (!use_color or _.isPlain() or text.len == 0) {
            try out.appendSlice(alloc, text);
            return;
        }
        try out.appendSlice(alloc, "\x1b[");
        let first = true;
        if (_.bold) {
            try out.appendSlice(alloc, "1");
            first = false;
        }
        if (_.dimmed) {
            if (!first) { try out.append(alloc, ';'); }
            try out.appendSlice(alloc, "2");
            first = false;
        }
        if (_.italic) {
            if (!first) { try out.append(alloc, ';'); }
            try out.appendSlice(alloc, "3");
            first = false;
        }
        if (_.underline) {
            if (!first) { try out.append(alloc, ';'); }
            try out.appendSlice(alloc, "4");
            first = false;
        }
        if (_.fg != ThemeColor.none) {
            if (!first) { try out.append(alloc, ';'); }
            try out.appendSlice(alloc, colorCode(_.fg));
            first = false;
        }
        try out.append(alloc, 'm');
        try out.appendSlice(alloc, text);
        try out.appendSlice(alloc, "\x1b[0m");
    }
}

fn colorCode(c: ThemeColor): []const u8 {
    switch (c) {
        ThemeColor.none => return "39",
        ThemeColor.black => return "30",
        ThemeColor.red => return "31",
        ThemeColor.green => return "32",
        ThemeColor.yellow => return "33",
        ThemeColor.blue => return "34",
        ThemeColor.magenta => return "35",
        ThemeColor.cyan => return "36",
        ThemeColor.white => return "37",
        ThemeColor.bright_black => return "90",
        ThemeColor.bright_red => return "91",
        ThemeColor.bright_green => return "92",
        ThemeColor.bright_yellow => return "93",
        ThemeColor.bright_blue => return "94",
        ThemeColor.bright_magenta => return "95",
        ThemeColor.bright_cyan => return "96",
        ThemeColor.bright_white => return "97",
    }
}

/// Writer that indents every line with a configurable prefix string.
pub struct IndentedWriter {
    buf: *std.ArrayListUnmanaged(u8),
    indent: []const u8,
    at_line_start: bool,
    skip_first_line: bool,

    pub static fn init(buf: *std.ArrayListUnmanaged(u8), indent: []const u8): IndentedWriter {
        return IndentedWriter {
            buf: buf,
            indent: indent,
            at_line_start: true,
            skip_first_line: false,
        };
    }

    pub static fn initSkipFirst(buf: *std.ArrayListUnmanaged(u8), indent: []const u8): IndentedWriter {
        return IndentedWriter {
            buf: buf,
            indent: indent,
            at_line_start: true,
            skip_first_line: true,
        };
    }

    pub fn writeStr(*_, alloc: std.mem.Allocator, text: []const u8): !void {
        let i: usize = 0;
        while (i < text.len) {
            if (_.at_line_start) {
                if (_.skip_first_line) {
                    _.skip_first_line = false;
                } else {
                    try _.buf.appendSlice(alloc, _.indent);
                }
                _.at_line_start = false;
            }
            const b = text[i];
            try _.buf.append(alloc, b);
            if (b == '\n') {
                _.at_line_start = true;
            }
            i += 1;
        }
    }

    pub fn writeStyled(*_, alloc: std.mem.Allocator, style: Style, text: []const u8, use_color: bool): !void {
        let tmp = std.ArrayListUnmanaged(u8).empty;
        defer tmp.deinit(alloc);
        try style.writeStyled(alloc, &tmp, text, use_color);
        try _.writeStr(alloc, tmp.items);
    }
}

/// Writer that emits a header prefix only when non-empty body content is written.
pub struct HeaderWriter {
    buf: *std.ArrayListUnmanaged(u8),
    header: []const u8,
    header_written: bool,

    pub static fn init(buf: *std.ArrayListUnmanaged(u8), header: []const u8): HeaderWriter {
        return HeaderWriter {
            buf: buf,
            header: header,
            header_written: false,
        };
    }

    pub fn writeStr(*_, alloc: std.mem.Allocator, text: []const u8): !void {
        if (text.len == 0) {
            return;
        }
        if (!_.header_written) {
            try _.buf.appendSlice(alloc, _.header);
            _.header_written = true;
        }
        try _.buf.appendSlice(alloc, text);
    }

    pub fn wasWritten(): bool {
        return _.header_written;
    }
}

/// Environment diagnostic section (mirrors `EnvSection` in color-eyre).
pub struct EnvSection {
    bt_enabled: bool,
    full_bt: bool,
    span_trace_enabled: bool,
    color_enabled: bool,

    pub static fn detect(): EnvSection {
        let bt = false;
        let full = false;
        if (p := std.c.getenv("RUST_BACKTRACE")) {
            const val = std.mem.span(p);
            if (std.mem.eql(u8, val, "full")) {
                bt = true;
                full = true;
            } else if (val.len > 0 and !std.mem.eql(u8, val, "0")) {
                bt = true;
            }
        }
        let span = true;
        if (p := std.c.getenv("RUST_SPANTRACE")) {
            const val = std.mem.span(p);
            if (std.mem.eql(u8, val, "0")) {
                span = false;
            }
        }
        let color = true;
        if (std.c.getenv("NO_COLOR") != null) {
            color = false;
        }
        return EnvSection {
            bt_enabled: bt,
            full_bt: full,
            span_trace_enabled: span,
            color_enabled: color,
        };
    }

    pub static fn custom(bt_enabled: bool, full_bt: bool, span_trace_enabled: bool, color_enabled: bool): EnvSection {
        return EnvSection {
            bt_enabled: bt_enabled,
            full_bt: full_bt,
            span_trace_enabled: span_trace_enabled,
            color_enabled: color_enabled,
        };
    }

    /// Render the environment hint footer (e.g. `Run with RUST_BACKTRACE=1...`).
    pub fn writeTo(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), style: Style, use_color: bool): !void {
        if (!_.bt_enabled) {
            try style.writeStyled(alloc, out, "Backtrace omitted. Run with RUST_BACKTRACE=1 environment variable to display it.", use_color);
            try out.append(alloc, '\n');
        }
        if (!_.full_bt) {
            try style.writeStyled(alloc, out, "Run with RUST_BACKTRACE=full to include source snippets.", use_color);
            try out.append(alloc, '\n');
        }
        if (_.color_enabled) {
            try style.writeStyled(alloc, out, "Run with COLORBT_SHOW_HIDDEN=1 environment variable to disable frame filtering.", use_color);
            try out.append(alloc, '\n');
        }
    }
}

/// Format a source code snippet around `target_line` (1-indexed) from `file_path`.
/// Emits `context_lines` lines before and after with line-number gutters and `>` marker.
pub fn writeSourceSnippet(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    file_path: []const u8,
    target_line: u32,
    context_lines: u32,
    line_style: Style,
    code_style: Style,
    highlight_style: Style,
    use_color: bool,
): !bool {
    if (target_line == 0 or !exists(file_path)) {
        return false;
    }
    const content = readFileSync(file_path);
    if (content.len == 0) {
        return false;
    }

    const start_line: u32 = if (target_line > context_lines) target_line - context_lines else 1;
    const end_line: u32 = target_line + context_lines;

    let cur_line: u32 = 1;
    let pos: usize = 0;
    let wrote_any = false;
    let num_buf: [32]u8 = undefined;

    while (pos < content.len and cur_line <= end_line) {
        let line_end = pos;
        while (line_end < content.len and content[line_end] != '\n') {
            line_end += 1;
        }
        const line_text = content[pos..line_end];

        if (cur_line >= start_line and cur_line <= end_line) {
            const is_target = (cur_line == target_line);
            const marker = if (is_target) "      > " else "        ";
            if (is_target) {
                try highlight_style.writeStyled(alloc, out, marker, use_color);
            } else {
                try out.appendSlice(alloc, marker);
            }

            const num_str = std.fmt.bufPrint(&num_buf, "{d:>4} │ ", .{cur_line}) catch "   ? │ ";
            try line_style.writeStyled(alloc, out, num_str, use_color);

            if (is_target) {
                try highlight_style.writeStyled(alloc, out, line_text, use_color);
            } else {
                try code_style.writeStyled(alloc, out, line_text, use_color);
            }
            try out.append(alloc, '\n');
            wrote_any = true;
        }

        pos = if (line_end < content.len) line_end + 1 else content.len;
        cur_line += 1;
    }
    return wrote_any;
}

/// Strip all ANSI CSI escape sequences from a formatted report string.
pub fn stripAnsiCodes(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == 0x1b and i + 1 < input.len and input[i + 1] == '[') {
            i += 2;
            while (i < input.len and !(input[i] >= 0x40 and input[i] <= 0x7e)) {
                i += 1;
            }
            if (i < input.len) {
                i += 1;
            }
            continue;
        }
        try out.append(alloc, input[i]);
        i += 1;
    }
    return try out.toOwnedSlice(alloc);
}
