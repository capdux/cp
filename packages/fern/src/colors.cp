// Support for ANSI terminal colors in `fern` log formatting.
// Ported from Rust `fern` v0.7.1 (`src/colors.rs`).
//
// Provides `Color`, `WithFgColor`, and `ColoredLevelConfig` with zero-allocation
// buffer formatting (`\x1B[<code>m<text>\x1B[0m`) matching `colored` crate output.

const std = @import("std");
import { Level } from "./log_types";

/// ANSI terminal foreground/background color palette matching `colored::Color`.
pub enum Color: u8 {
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

    /// Return the ANSI SGR foreground parameter string (e.g. `"31"` for red,
    /// `"91"` for bright red), matching `colored::Color::to_fg_str`.
    pub fn toFgStr(): []const u8 {
        switch (_) {
            .black => return "30",
            .red => return "31",
            .green => return "32",
            .yellow => return "33",
            .blue => return "34",
            .magenta => return "35",
            .cyan => return "36",
            .white => return "37",
            .bright_black => return "90",
            .bright_red => return "91",
            .bright_green => return "92",
            .bright_yellow => return "93",
            .bright_blue => return "94",
            .bright_magenta => return "95",
            .bright_cyan => return "96",
            .bright_white => return "97",
        }
    }

    /// Return the ANSI SGR background parameter string (e.g. `"41"` for red,
    /// `"101"` for bright red).
    pub fn toBgStr(): []const u8 {
        switch (_) {
            .black => return "40",
            .red => return "41",
            .green => return "42",
            .yellow => return "43",
            .blue => return "44",
            .magenta => return "45",
            .cyan => return "46",
            .white => return "47",
            .bright_black => return "100",
            .bright_red => return "101",
            .bright_green => return "102",
            .bright_yellow => return "103",
            .bright_blue => return "104",
            .bright_magenta => return "105",
            .bright_cyan => return "106",
            .bright_white => return "107",
        }
    }

    /// Return `true` if this color is in the high-intensity (bright) range.
    pub fn isBright(): bool {
        switch (_) {
            .bright_black,
            .bright_red,
            .bright_green,
            .bright_yellow,
            .bright_blue,
            .bright_magenta,
            .bright_cyan,
            .bright_white,
            => return true,
            else => return false,
        }
    }

    /// Return the bright counterpart of a standard color (idempotent for bright colors).
    pub fn toBright(): Color {
        switch (_) {
            .black => return .bright_black,
            .red => return .bright_red,
            .green => return .bright_green,
            .yellow => return .bright_yellow,
            .blue => return .bright_blue,
            .magenta => return .bright_magenta,
            .cyan => return .bright_cyan,
            .white => return .bright_white,
            else => return _,
        }
    }

    /// Return the canonical color name.
    pub fn asName(): []const u8 {
        switch (_) {
            .black => return "black",
            .red => return "red",
            .green => return "green",
            .yellow => return "yellow",
            .blue => return "blue",
            .magenta => return "magenta",
            .cyan => return "cyan",
            .white => return "white",
            .bright_black => return "bright_black",
            .bright_red => return "bright_red",
            .bright_green => return "bright_green",
            .bright_yellow => return "bright_yellow",
            .bright_blue => return "bright_blue",
            .bright_magenta => return "bright_magenta",
            .bright_cyan => return "bright_cyan",
            .bright_white => return "bright_white",
        }
    }

    /// Parse a color name case-insensitively.
    pub static fn fromName(input: []const u8): Color? {
        if (std.ascii.eqlIgnoreCase(input, "black")) return .black;
        if (std.ascii.eqlIgnoreCase(input, "red")) return .red;
        if (std.ascii.eqlIgnoreCase(input, "green")) return .green;
        if (std.ascii.eqlIgnoreCase(input, "yellow")) return .yellow;
        if (std.ascii.eqlIgnoreCase(input, "blue")) return .blue;
        if (std.ascii.eqlIgnoreCase(input, "magenta")) return .magenta;
        if (std.ascii.eqlIgnoreCase(input, "cyan")) return .cyan;
        if (std.ascii.eqlIgnoreCase(input, "white")) return .white;
        if (std.ascii.eqlIgnoreCase(input, "bright_black") or std.ascii.eqlIgnoreCase(input, "bright black")) return .bright_black;
        if (std.ascii.eqlIgnoreCase(input, "bright_red") or std.ascii.eqlIgnoreCase(input, "bright red")) return .bright_red;
        if (std.ascii.eqlIgnoreCase(input, "bright_green") or std.ascii.eqlIgnoreCase(input, "bright green")) return .bright_green;
        if (std.ascii.eqlIgnoreCase(input, "bright_yellow") or std.ascii.eqlIgnoreCase(input, "bright yellow")) return .bright_yellow;
        if (std.ascii.eqlIgnoreCase(input, "bright_blue") or std.ascii.eqlIgnoreCase(input, "bright blue")) return .bright_blue;
        if (std.ascii.eqlIgnoreCase(input, "bright_magenta") or std.ascii.eqlIgnoreCase(input, "bright magenta")) return .bright_magenta;
        if (std.ascii.eqlIgnoreCase(input, "bright_cyan") or std.ascii.eqlIgnoreCase(input, "bright cyan")) return .bright_cyan;
        if (std.ascii.eqlIgnoreCase(input, "bright_white") or std.ascii.eqlIgnoreCase(input, "bright white")) return .bright_white;
        return null;
    }
}

/// ANSI CSI escape prefix (`\x1B[`) and SGR reset sequence (`\x1B[0m`).
pub const ANSI_ESC_PREFIX: []const u8 = "\x1b[";
pub const ANSI_RESET: []const u8 = "\x1b[0m";

/// Opaque structure representing text data and a foreground ANSI `Color` to
/// display it with.
///
/// Mirrors Rust `fern::colors::WithFgColor<T>`: renders `\x1B[<fg>m<text>\x1B[0m`
/// without heap allocation when formatted into a stack buffer.
pub struct WithFgColor {
    text: []const u8,
    fg_color: Color,

    /// Construct a `WithFgColor` wrapping `text` with `fg_color`.
    pub static fn init(text: []const u8, fg_color: Color): WithFgColor {
        return WithFgColor {
            text: text,
            fg_color: fg_color,
        };
    }

    /// Return the uncolored inner text.
    pub fn rawText(): []const u8 {
        return _.text;
    }

    /// Return the configured foreground color.
    pub fn getColor(): Color {
        return _.fg_color;
    }

    /// Compute the exact byte length of the ANSI-colored output.
    pub fn formattedLen(): usize {
        // "\x1b[" (2) + fg code (2) + "m" (1) + text.len + "\x1b[0m" (4)
        return 2 + _.fg_color.toFgStr().len + 1 + _.text.len + 4;
    }

    /// Format `\x1B[<fg>m<text>\x1B[0m` into `buf` without heap allocation.
    pub fn formatBuf(buf: []u8): ![]const u8 {
        return std.fmt.bufPrint(buf, "\x1b[{s}m{s}\x1b[0m", .{ _.fg_color.toFgStr(), _.text });
    }

    /// Allocate and format `\x1B[<fg>m<text>\x1B[0m`.
    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(alloc, "\x1b[{s}m{s}\x1b[0m", .{ _.fg_color.toFgStr(), _.text });
    }

    /// Append the ANSI-colored text to an `ArrayList(u8)`.
    pub fn appendTo(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        try out.appendSlice(alloc, ANSI_ESC_PREFIX);
        try out.appendSlice(alloc, _.fg_color.toFgStr());
        try out.append(alloc, 'm');
        try out.appendSlice(alloc, _.text);
        try out.appendSlice(alloc, ANSI_RESET);
    }
}

/// Configuration specifying the ANSI foreground color for each `Level`.
///
/// Default colors (matching upstream `ColoredLevelConfig::default`):
/// - `err`:   `Color.red`
/// - `warn`:  `Color.yellow`
/// - `info`:  `Color.white`
/// - `debug`: `Color.white`
/// - `trace`: `Color.white`
pub struct ColoredLevelConfig {
    err_color: Color = .red,
    warn_color: Color = .yellow,
    info_color: Color = .white,
    debug_color: Color = .white,
    trace_color: Color = .white,

    /// Create a new `ColoredLevelConfig` with default colors.
    pub static fn init(): ColoredLevelConfig {
        return ColoredLevelConfig {};
    }

    /// Alias for `init()`, matching upstream `ColoredLevelConfig::default()`.
    pub static fn defaultConfig(): ColoredLevelConfig {
        return ColoredLevelConfig {};
    }

    /// Override the `Level.err` color (default: `Color.red`).
    pub fn withError(c: Color): ColoredLevelConfig {
        return ColoredLevelConfig {
            err_color: c,
            warn_color: _.warn_color,
            info_color: _.info_color,
            debug_color: _.debug_color,
            trace_color: _.trace_color,
        };
    }

    /// Override the `Level.warn` color (default: `Color.yellow`).
    pub fn withWarn(c: Color): ColoredLevelConfig {
        return ColoredLevelConfig {
            err_color: _.err_color,
            warn_color: c,
            info_color: _.info_color,
            debug_color: _.debug_color,
            trace_color: _.trace_color,
        };
    }

    /// Override the `Level.info` color (default: `Color.white`).
    pub fn withInfo(c: Color): ColoredLevelConfig {
        return ColoredLevelConfig {
            err_color: _.err_color,
            warn_color: _.warn_color,
            info_color: c,
            debug_color: _.debug_color,
            trace_color: _.trace_color,
        };
    }

    /// Override the `Level.debug` color (default: `Color.white`).
    pub fn withDebug(c: Color): ColoredLevelConfig {
        return ColoredLevelConfig {
            err_color: _.err_color,
            warn_color: _.warn_color,
            info_color: _.info_color,
            debug_color: c,
            trace_color: _.trace_color,
        };
    }

    /// Override the `Level.trace` color (default: `Color.white`).
    pub fn withTrace(c: Color): ColoredLevelConfig {
        return ColoredLevelConfig {
            err_color: _.err_color,
            warn_color: _.warn_color,
            info_color: _.info_color,
            debug_color: _.debug_color,
            trace_color: c,
        };
    }

    /// Retrieve the configured `Color` for `level`.
    pub fn getColor(level: Level): Color {
        switch (level) {
            .err => return _.err_color,
            .warn => return _.warn_color,
            .info => return _.info_color,
            .debug => return _.debug_color,
            .trace => return _.trace_color,
        }
    }

    /// Wrap `level.asStr()` in a `WithFgColor` using the configured color.
    pub fn color(level: Level): WithFgColor {
        return WithFgColor.init(level.asStr(), _.getColor(level));
    }

    /// Wrap arbitrary `text` in a `WithFgColor` using the color configured for `level`.
    pub fn colorText(level: Level, text: []const u8): WithFgColor {
        return WithFgColor.init(text, _.getColor(level));
    }

    /// Format the colored level name directly into stack buffer `buf`.
    pub fn colorLevelBuf(level: Level, buf: []u8): ![]const u8 {
        return _.color(level).formatBuf(buf);
    }

    /// Format the colored level name into a heap-allocated string.
    pub fn colorLevelAlloc(alloc: std.mem.Allocator, level: Level): ![]u8 {
        return _.color(level).formatAlloc(alloc);
    }
}

/// Strip ANSI CSI SGR escape sequences (`\x1B[...m`) from `input`.
pub fn stripAnsiSgr(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == 0x1b and i + 1 < input.len and input[i + 1] == '[') {
            i += 2;
            while (i < input.len and input[i] != 'm') {
                i += 1;
            }
            if (i < input.len and input[i] == 'm') {
                i += 1;
            }
            continue;
        }
        try out.append(alloc, input[i]);
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}
