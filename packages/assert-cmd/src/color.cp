// Palette and ANSI styling for assert-cmd diagnostics.
// Mirrors crates.io/assert_cmd/src/color.rs.

const std = @import("std");

/// Controls when ANSI color sequences are emitted in assertion diagnostics.
pub enum ColorChoice: u8 {
    auto_detect,
    always,
    never,
}

/// Basic 16-color ANSI foreground palette.
pub enum AnsiColor: u8 {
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

/// SGR text style attributes.
pub struct StyleSpec {
    fg: AnsiColor?,
    bold: bool,
    dim: bool,
    underline: bool,
}

/// ANSI color palette for formatting command output and assertion failures.
pub struct Palette {
    enabled: bool,
    error_style: StyleSpec,
    warn_style: StyleSpec,
    info_style: StyleSpec,
    hint_style: StyleSpec,
    primary_style: StyleSpec,
    secondary_style: StyleSpec,
    expected_style: StyleSpec,
    actual_style: StyleSpec,

    /// Create a palette with colors enabled or disabled.
    pub static fn init(enabled: bool): Palette {
        return Palette {
            enabled: enabled,
            error_style: StyleSpec { fg: AnsiColor.red, bold: true, dim: false, underline: false },
            warn_style: StyleSpec { fg: AnsiColor.yellow, bold: true, dim: false, underline: false },
            info_style: StyleSpec { fg: AnsiColor.cyan, bold: false, dim: false, underline: false },
            hint_style: StyleSpec { fg: AnsiColor.blue, bold: false, dim: true, underline: false },
            primary_style: StyleSpec { fg: AnsiColor.white, bold: true, dim: false, underline: false },
            secondary_style: StyleSpec { fg: AnsiColor.bright_black, bold: false, dim: true, underline: false },
            expected_style: StyleSpec { fg: AnsiColor.green, bold: false, dim: false, underline: false },
            actual_style: StyleSpec { fg: AnsiColor.red, bold: false, dim: false, underline: false },
        };
    }

    /// Create a palette with ANSI colors disabled.
    pub static fn plain(): Palette {
        return Palette.init(false);
    }

    /// Create a palette with ANSI colors enabled.
    pub static fn colored(): Palette {
        return Palette.init(true);
    }

    /// Create a palette based on ColorChoice and environment variables (NO_COLOR, CLICOLOR_FORCE).
    pub static fn fromChoice(choice: ColorChoice): Palette {
        switch (choice) {
            ColorChoice.always => return Palette.colored(),
            ColorChoice.never => return Palette.plain(),
            ColorChoice.auto_detect => return Palette.autoDetect(),
        }
    }

    /// Detect color support from standard environment conventions.
    pub static fn autoDetect(): Palette {
        if (std.c.getenv("NO_COLOR") != null) {
            return Palette.plain();
        }
        if (p := std.c.getenv("CLICOLOR_FORCE")) {
            const force = std.mem.span(p);
            if (force.len > 0 and !std.mem.eql(u8, force, "0")) {
                return Palette.colored();
            }
        }
        if (p := std.c.getenv("CLICOLOR")) {
            const cli = std.mem.span(p);
            if (std.mem.eql(u8, cli, "0")) {
                return Palette.plain();
            }
        }
        return Palette.plain();
    }

    pub fn isEnabled(): bool {
        return _.enabled;
    }

    /// Append a styled string slice to an ArrayListUnmanaged(u8).
    pub fn writeStyled(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), style: StyleSpec, text: []const u8): !void {
        if (!_.enabled or text.len == 0) {
            try out.appendSlice(alloc, text);
            return;
        }
        try out.appendSlice(alloc, "\x1b[");
        let has_code = false;
        if (style.bold) {
            try out.appendSlice(alloc, "1");
            has_code = true;
        }
        if (style.dim) {
            if (has_code) { try out.append(alloc, ';'); }
            try out.appendSlice(alloc, "2");
            has_code = true;
        }
        if (style.underline) {
            if (has_code) { try out.append(alloc, ';'); }
            try out.appendSlice(alloc, "4");
            has_code = true;
        }
        if (fg := style.fg) {
            if (has_code) { try out.append(alloc, ';'); }
            try out.appendSlice(alloc, ansiFgCode(fg));
            has_code = true;
        }
        if (!has_code) {
            try out.append(alloc, '0');
        }
        try out.append(alloc, 'm');
        try out.appendSlice(alloc, text);
        try out.appendSlice(alloc, "\x1b[0m");
    }

    pub fn writeError(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), text: []const u8): !void {
        try _.writeStyled(alloc, out, _.error_style, text);
    }

    pub fn writeWarn(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), text: []const u8): !void {
        try _.writeStyled(alloc, out, _.warn_style, text);
    }

    pub fn writeInfo(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), text: []const u8): !void {
        try _.writeStyled(alloc, out, _.info_style, text);
    }

    pub fn writeHint(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), text: []const u8): !void {
        try _.writeStyled(alloc, out, _.hint_style, text);
    }

    pub fn writePrimary(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), text: []const u8): !void {
        try _.writeStyled(alloc, out, _.primary_style, text);
    }

    pub fn writeSecondary(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), text: []const u8): !void {
        try _.writeStyled(alloc, out, _.secondary_style, text);
    }

    pub fn writeExpected(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), text: []const u8): !void {
        try _.writeStyled(alloc, out, _.expected_style, text);
    }

    pub fn writeActual(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), text: []const u8): !void {
        try _.writeStyled(alloc, out, _.actual_style, text);
    }
}

fn ansiFgCode(c: AnsiColor): []const u8 {
    switch (c) {
        AnsiColor.black => return "30",
        AnsiColor.red => return "31",
        AnsiColor.green => return "32",
        AnsiColor.yellow => return "33",
        AnsiColor.blue => return "34",
        AnsiColor.magenta => return "35",
        AnsiColor.cyan => return "36",
        AnsiColor.white => return "37",
        AnsiColor.bright_black => return "90",
        AnsiColor.bright_red => return "91",
        AnsiColor.bright_green => return "92",
        AnsiColor.bright_yellow => return "93",
        AnsiColor.bright_blue => return "94",
        AnsiColor.bright_magenta => return "95",
        AnsiColor.bright_cyan => return "96",
        AnsiColor.bright_white => return "97",
    }
}

/// Strip ANSI CSI escape sequences from formatted output.
pub fn stripFormatting(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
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
