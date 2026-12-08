// Source: crates.io/color-spantrace@0.3.0 (https://github.com/eyre-rs/eyre, MIT OR Apache-2.0) | Upstream LOC: 379 -> CP LOC: 433 (114.2%)
// A library for colorizing SpanTrace objects in the style of color-backtrace.
// Pure CP port of crates.io/color-spantrace@0.3.0.

const std = @import("std");
import { ThemeColor, stripAnsiCodes } from "../../color-eyre/src/index.cp";
import { exists, readFileSync } from "cap:fs";

/// Error set for color-spantrace theme installation.
pub const InstallThemeError = error {
    ThemeAlreadySet,
};

/// Return the standard error message for InstallThemeError.
pub fn installThemeErrorMessage(): []const u8 {
    return "could not set the provided `Theme` globally as another was already set";
}

/// Map a ThemeColor to its ANSI SGR foreground code.
fn fgCodeOf(color: ThemeColor): u8 {
    return switch (color) {
        .none => 39,
        .black => 30,
        .red => 31,
        .green => 32,
        .yellow => 33,
        .blue => 34,
        .magenta => 35,
        .cyan => 36,
        .white => 37,
        .bright_black => 90,
        .bright_red => 91,
        .bright_green => 92,
        .bright_yellow => 93,
        .bright_blue => 94,
        .bright_magenta => 95,
        .bright_cyan => 96,
        .bright_white => 97,
    };
}

/// Text style combining foreground ANSI color and SGR attributes, backed by color-eyre ThemeColor.
pub struct Style {
    fg: ThemeColor?,
    is_bold: bool,
    is_dimmed: bool,
    is_italic: bool,
    is_underline: bool,

    pub static fn new(): Style {
        return Style { fg: null, is_bold: false, is_dimmed: false, is_italic: false, is_underline: false };
    }

    pub fn purple(): Style {
        return Style { fg: ThemeColor.magenta, is_bold: _.is_bold, is_dimmed: _.is_dimmed, is_italic: _.is_italic, is_underline: _.is_underline };
    }

    pub fn white(): Style {
        return Style { fg: ThemeColor.white, is_bold: _.is_bold, is_dimmed: _.is_dimmed, is_italic: _.is_italic, is_underline: _.is_underline };
    }

    pub fn red(): Style {
        return Style { fg: ThemeColor.red, is_bold: _.is_bold, is_dimmed: _.is_dimmed, is_italic: _.is_italic, is_underline: _.is_underline };
    }

    pub fn blue(): Style {
        return Style { fg: ThemeColor.blue, is_bold: _.is_bold, is_dimmed: _.is_dimmed, is_italic: _.is_italic, is_underline: _.is_underline };
    }

    pub fn brightRed(): Style {
        return Style { fg: ThemeColor.bright_red, is_bold: _.is_bold, is_dimmed: _.is_dimmed, is_italic: _.is_italic, is_underline: _.is_underline };
    }

    pub fn brightCyan(): Style {
        return Style { fg: ThemeColor.bright_cyan, is_bold: _.is_bold, is_dimmed: _.is_dimmed, is_italic: _.is_italic, is_underline: _.is_underline };
    }

    pub fn fgColor(color: ThemeColor): Style {
        return Style { fg: color, is_bold: _.is_bold, is_dimmed: _.is_dimmed, is_italic: _.is_italic, is_underline: _.is_underline };
    }

    pub fn bold(): Style {
        return Style { fg: _.fg, is_bold: true, is_dimmed: _.is_dimmed, is_italic: _.is_italic, is_underline: _.is_underline };
    }

    pub fn dimmed(): Style {
        return Style { fg: _.fg, is_bold: _.is_bold, is_dimmed: true, is_italic: _.is_italic, is_underline: _.is_underline };
    }

    pub fn italic(): Style {
        return Style { fg: _.fg, is_bold: _.is_bold, is_dimmed: _.is_dimmed, is_italic: true, is_underline: _.is_underline };
    }

    pub fn underline(): Style {
        return Style { fg: _.fg, is_bold: _.is_bold, is_dimmed: _.is_dimmed, is_italic: _.is_italic, is_underline: true };
    }

    pub fn isPlain(): bool {
        return _.fg == null && !_.is_bold && !_.is_dimmed && !_.is_italic && !_.is_underline;
    }

    /// Write text wrapped in ANSI SGR escape sequences to the buffer.
    pub fn writeStyled(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), text: []const u8): !void {
        if (_.isPlain()) {
            try out.appendSlice(alloc, text);
            return;
        }
        try out.appendSlice(alloc, "\x1b[");
        let need_semi = false;
        if (_.is_bold) {
            try out.appendSlice(alloc, "1");
            need_semi = true;
        }
        if (_.is_dimmed) {
            if (need_semi) try out.append(alloc, ';');
            try out.appendSlice(alloc, "2");
            need_semi = true;
        }
        if (_.is_italic) {
            if (need_semi) try out.append(alloc, ';');
            try out.appendSlice(alloc, "3");
            need_semi = true;
        }
        if (_.is_underline) {
            if (need_semi) try out.append(alloc, ';');
            try out.appendSlice(alloc, "4");
            need_semi = true;
        }
        if (color := _.fg) {
            if (need_semi) try out.append(alloc, ';');
            let code_buf: [8]u8 = undefined;
            const code_str = std.fmt.bufPrint(&code_buf, "{d}", .{fgCodeOf(color)}) catch "37";
            try out.appendSlice(alloc, code_str);
        }
        try out.append(alloc, 'm');
        try out.appendSlice(alloc, text);
        try out.appendSlice(alloc, "\x1b[0m");
    }
}

/// Create a blank Style (mirrors `owo_colors::style()`).
pub fn style(): Style {
    return Style.new();
}

/// A struct that represents the color theme used by `color_spantrace`.
pub struct Theme {
    file: Style,
    line_number: Style,
    target: Style,
    fields: Style,
    active_line: Style,

    /// Create a blank theme with no styling.
    pub static fn new(): Theme {
        return Theme {
            file: Style.new(),
            line_number: Style.new(),
            target: Style.new(),
            fields: Style.new(),
            active_line: Style.new(),
        };
    }

    /// A theme for a dark background. This is the default.
    pub static fn dark(): Theme {
        return Theme {
            file: style().purple(),
            line_number: style().purple(),
            active_line: style().white().bold(),
            target: style().brightRed(),
            fields: style().brightCyan(),
        };
    }

    /// A theme for a light background.
    pub static fn light(): Theme {
        return Theme {
            file: style().purple(),
            line_number: style().purple(),
            target: style().red(),
            fields: style().blue(),
            active_line: style().bold(),
        };
    }

    pub fn withFile(s: Style): Theme {
        return Theme { file: s, line_number: _.line_number, target: _.target, fields: _.fields, active_line: _.active_line };
    }

    pub fn withLineNumber(s: Style): Theme {
        return Theme { file: _.file, line_number: s, target: _.target, fields: _.fields, active_line: _.active_line };
    }

    pub fn withTarget(s: Style): Theme {
        return Theme { file: _.file, line_number: _.line_number, target: s, fields: _.fields, active_line: _.active_line };
    }

    pub fn withFields(s: Style): Theme {
        return Theme { file: _.file, line_number: _.line_number, target: _.target, fields: s, active_line: _.active_line };
    }

    pub fn withActiveLine(s: Style): Theme {
        return Theme { file: _.file, line_number: _.line_number, target: _.target, fields: _.fields, active_line: s };
    }
}

let g_theme_installed: bool = false;
let g_theme: Theme = Theme.dark();

/// Sets the global theme. Can only be set once and otherwise fails with `error.ThemeAlreadySet`.
pub fn setTheme(theme: Theme): InstallThemeError!void {
    if (g_theme_installed) return error.ThemeAlreadySet;
    g_theme = theme;
    g_theme_installed = true;
}

/// Returns the active global theme, initializing to `Theme.dark()` if unset.
pub fn getOrInitTheme(): Theme {
    if (!g_theme_installed) {
        g_theme = Theme.dark();
        g_theme_installed = true;
    }
    return g_theme;
}

pub fn isThemeSet(): bool {
    return g_theme_installed;
}

pub fn resetTheme() {
    g_theme_installed = false;
    g_theme = Theme.dark();
}

/// Metadata describing a captured span's origin.
pub struct SpanMetadata {
    target: []const u8,
    name: []const u8,
    file: ([]const u8)?,
    line: u32?,
}

/// A single captured span frame in a `SpanTrace`.
pub struct SpanEntry {
    metadata: SpanMetadata,
    fields: []const u8,
}

/// Captured chain of tracing spans (mirrors `tracing_error::SpanTrace`).
pub struct SpanTrace {
    spans: []const SpanEntry,

    pub static fn empty(): SpanTrace {
        return SpanTrace { spans: &.{} };
    }

    pub static fn fromEntries(entries: []const SpanEntry): SpanTrace {
        return SpanTrace { spans: entries };
    }

    pub fn len(): usize {
        return _.spans.len;
    }

    pub fn isEmpty(): bool {
        return _.spans.len == 0;
    }
}

/// Defines how verbose the spantrace output is supposed to be.
pub enum Verbosity: u8 {
    Minimal,
    Medium,
    Full,

    pub static fn libFromEnv(): Verbosity {
        if (v := std.posix.getenv("RUST_LIB_BACKTRACE")) return Verbosity.convertEnv(v);
        if (v := std.posix.getenv("RUST_BACKTRACE")) return Verbosity.convertEnv(v);
        return Verbosity.Minimal;
    }

    pub static fn convertEnv(env_val: ([]const u8)?): Verbosity {
        if (x := env_val) {
            if (std.mem.eql(u8, x, "full")) return Verbosity.Full;
            return Verbosity.Medium;
        }
        return Verbosity.Minimal;
    }
}

struct Frame {
    metadata: SpanMetadata,
    fields: []const u8,
    theme: Theme,

    fn print(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), i: u32): !void {
        try _.printHeader(alloc, out, i);
        try _.printFields(alloc, out);
        try _.printSourceLocation(alloc, out);
    }

    fn printHeader(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), i: u32): !void {
        let num_buf: [16]u8 = undefined;
        const num_str = std.fmt.bufPrint(&num_buf, "{d:>2}: ", .{i}) catch " 0: ";
        try out.appendSlice(alloc, num_str);
        try _.theme.target.writeStyled(alloc, out, _.metadata.target);
        try _.theme.target.writeStyled(alloc, out, "::");
        try _.theme.target.writeStyled(alloc, out, _.metadata.name);
    }

    fn printFields(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        if (_.fields.len > 0) {
            try out.appendSlice(alloc, " with ");
            try _.theme.fields.writeStyled(alloc, out, _.fields);
        }
    }

    fn printSourceLocation(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        if (file := _.metadata.file) {
            try out.appendSlice(alloc, "\n    at ");
            try _.theme.file.writeStyled(alloc, out, file);
            try out.append(alloc, ':');
            if (ln := _.metadata.line) {
                let ln_buf: [16]u8 = undefined;
                const ln_str = std.fmt.bufPrint(&ln_buf, "{d}", .{ln}) catch "?";
                try _.theme.line_number.writeStyled(alloc, out, ln_str);
            } else {
                try _.theme.line_number.writeStyled(alloc, out, "<unknown line>");
            }
        } else {
            try out.appendSlice(alloc, "\n    at <unknown source file>");
        }
    }

    fn printSourceIfAvail(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        const lineno = _.metadata.line orelse return;
        const filename = _.metadata.file orelse return;
        if (lineno == 0) return;

        if (!exists(filename)) return;
        const content = readFileSync(filename);
        if (content.len == 0) return;

        const offset: u32 = if (lineno - 1 < 2) (lineno - 1) else 2;
        const start_line: u32 = lineno - offset;
        let cur_line_no: u32 = 1;
        let printed: u32 = 0;

        let line_buf = std.ArrayListUnmanaged(u8).empty;
        defer line_buf.deinit(alloc);

        let it = std.mem.splitScalar(u8, content, '\n');
        while (raw_line := it.next()) {
            if (cur_line_no >= start_line && printed < 5) {
                const clean_line = if (raw_line.len > 0 && raw_line[raw_line.len - 1] == '\r') raw_line[0 .. raw_line.len - 1] else raw_line;
                if (cur_line_no == lineno) {
                    line_buf.clearRetainingCapacity();
                    let num_buf: [16]u8 = undefined;
                    const num_str = std.fmt.bufPrint(&num_buf, "{d:>8} > ", .{cur_line_no}) catch "       0 > ";
                    try line_buf.appendSlice(alloc, num_str);
                    try line_buf.appendSlice(alloc, clean_line);
                    try out.append(alloc, '\n');
                    try _.theme.active_line.writeStyled(alloc, out, line_buf.items);
                } else {
                    let num_buf: [24]u8 = undefined;
                    const num_str = std.fmt.bufPrint(&num_buf, "\n{d:>8} │ ", .{cur_line_no}) catch "\n       0 │ ";
                    try out.appendSlice(alloc, num_str);
                    try out.appendSlice(alloc, clean_line);
                }
                printed += 1;
            }
            if (printed >= 5) break;
            cur_line_no += 1;
        }
    }
}

/// Formatter wrapper for displaying a `SpanTrace` with ANSI colors and optional source snippets.
pub struct ColorSpanTrace {
    span_trace: SpanTrace,
    theme: Theme,

    pub fn format(alloc: std.mem.Allocator): ![]u8 {
        return _.formatWithVerbosity(alloc, Verbosity.libFromEnv());
    }

    pub fn formatWithVerbosity(alloc: std.mem.Allocator, verbosity: Verbosity): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        try _.writeTo(alloc, &out, verbosity);
        return out.toOwnedSlice(alloc);
    }

    pub fn writeTo(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), verbosity: Verbosity): !void {
        let i: usize = 0;
        while (i < 34) {
            try out.appendSlice(alloc, "━");
            i += 1;
        }
        try out.appendSlice(alloc, " SPANTRACE ");
        i = 0;
        while (i < 35) {
            try out.appendSlice(alloc, "━");
            i += 1;
        }
        try out.appendSlice(alloc, "\n\n");

        let span_idx: u32 = 0;
        for (entry of _.span_trace.spans) {
            const frame = Frame { metadata: entry.metadata, fields: entry.fields, theme: _.theme };
            if (span_idx > 0) try out.append(alloc, '\n');
            try frame.print(alloc, out, span_idx);
            if (verbosity == Verbosity.Full) try frame.printSourceIfAvail(alloc, out);
            span_idx += 1;
        }
    }
}

/// Display a `SpanTrace` with colors and source using the global theme.
pub fn colorize(span_trace: SpanTrace): ColorSpanTrace {
    return ColorSpanTrace { span_trace: span_trace, theme: getOrInitTheme() };
}

/// Display a `SpanTrace` with an explicit `Theme` without touching global state.
pub fn colorizeWithTheme(span_trace: SpanTrace, theme: Theme): ColorSpanTrace {
    return ColorSpanTrace { span_trace: span_trace, theme: theme };
}

/// Strip ANSI escape codes from a formatted spantrace (via color-eyre).
pub fn stripColor(alloc: std.mem.Allocator, text: []const u8): ![]u8 {
    return stripAnsiCodes(alloc, text);
}
