// Graphical theming for miette: Style, RgbColor, RgbColors, ThemeStyles,
// ThemeCharacters, and GraphicalTheme.
// Pure-CP ANSI SGR (16-color, 256-color, 24-bit TrueColor RGB) rendering.
// Ported from crates.io/miette@7.6.0 (src/handlers/theme.rs, src/handler.rs).

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { Severity } from "./protocol.cp";

fn outAppendSlice(alloc: std.mem.Allocator, out: auto, data: []const u8): !void {
    if (@TypeOf(out.*) == OwnedBytes) {
        try out.appendSlice(data);
    } else {
        try out.appendSlice(alloc, data);
    }
}

fn outAppendByte(alloc: std.mem.Allocator, out: auto, b: u8): !void {
    if (@TypeOf(out.*) == OwnedBytes) {
        try out.appendByte(b);
    } else {
        try out.append(alloc, b);
    }
}

/// ANSI SGR reset escape sequence.
pub const ANSI_RESET: []const u8 = "\x1b[0m";

/// Color representation kind for ANSI SGR foreground/background colors.
pub enum SgrColorKind {
    none,
    ansi16,
    ansi256,
    rgb,
}

/// ANSI SGR color value supporting default, 16-color, 256-color palette, and 24-bit RGB.
pub struct SgrColor {
    pub kind: SgrColorKind,
    pub code: u8,
    pub r: u8,
    pub g: u8,
    pub b: u8,

    pub static fn none(): SgrColor {
        return SgrColor { kind: SgrColorKind.none, code: 0, r: 0, g: 0, b: 0 };
    }

    pub static fn ansi16(code: u8): SgrColor {
        return SgrColor { kind: SgrColorKind.ansi16, code: code, r: 0, g: 0, b: 0 };
    }

    pub static fn ansi256(idx: u8): SgrColor {
        return SgrColor { kind: SgrColorKind.ansi256, code: idx, r: 0, g: 0, b: 0 };
    }

    pub static fn rgb(r: u8, g: u8, b: u8): SgrColor {
        return SgrColor { kind: SgrColorKind.rgb, code: 0, r: r, g: g, b: b };
    }
}

/// ANSI SGR text attributes and foreground/background colors.
pub struct SgrStyle {
    pub bold: bool,
    pub dim: bool,
    pub italic: bool,
    pub underline: bool,
    pub inverse: bool,
    pub strikethrough: bool,
    pub fg: SgrColor,
    pub bg: SgrColor,

    pub static fn plain(): SgrStyle {
        return SgrStyle {
            bold: false,
            dim: false,
            italic: false,
            underline: false,
            inverse: false,
            strikethrough: false,
            fg: SgrColor.none(),
            bg: SgrColor.none(),
        };
    }

    pub fn isPlain(): bool {
        return !_.bold && !_.dim && !_.italic && !_.underline &&
            !_.inverse && !_.strikethrough &&
            _.fg.kind == SgrColorKind.none && _.bg.kind == SgrColorKind.none;
    }

    pub fn appendOpen(alloc: std.mem.Allocator, out: auto): !void {
        if (_.isPlain()) return;
        try outAppendSlice(alloc, out, "\x1b[");
        let first = true;
        if (_.bold) { try appendSgrCode(alloc, out, &first, 1); }
        if (_.dim) { try appendSgrCode(alloc, out, &first, 2); }
        if (_.italic) { try appendSgrCode(alloc, out, &first, 3); }
        if (_.underline) { try appendSgrCode(alloc, out, &first, 4); }
        if (_.inverse) { try appendSgrCode(alloc, out, &first, 7); }
        if (_.strikethrough) { try appendSgrCode(alloc, out, &first, 9); }
        switch (_.fg.kind) {
            .none => {},
            .ansi16 => try appendSgrCode(alloc, out, &first, _.fg.code),
            .ansi256 => {
                try appendSgrCode(alloc, out, &first, 38);
                try appendSgrCode(alloc, out, &first, 5);
                try appendSgrCode(alloc, out, &first, _.fg.code);
            },
            .rgb => {
                try appendSgrCode(alloc, out, &first, 38);
                try appendSgrCode(alloc, out, &first, 2);
                try appendSgrCode(alloc, out, &first, _.fg.r);
                try appendSgrCode(alloc, out, &first, _.fg.g);
                try appendSgrCode(alloc, out, &first, _.fg.b);
            },
        }
        switch (_.bg.kind) {
            .none => {},
            .ansi16 => try appendSgrCode(alloc, out, &first, _.bg.code),
            .ansi256 => {
                try appendSgrCode(alloc, out, &first, 48);
                try appendSgrCode(alloc, out, &first, 5);
                try appendSgrCode(alloc, out, &first, _.bg.code);
            },
            .rgb => {
                try appendSgrCode(alloc, out, &first, 48);
                try appendSgrCode(alloc, out, &first, 2);
                try appendSgrCode(alloc, out, &first, _.bg.r);
                try appendSgrCode(alloc, out, &first, _.bg.g);
                try appendSgrCode(alloc, out, &first, _.bg.b);
            },
        }
        try outAppendByte(alloc, out, 'm');
    }
}

fn appendSgrCode(alloc: std.mem.Allocator, out: auto, first: *bool, val: u8): !void {
    if (!first.*) {
        try outAppendByte(alloc, out, ';');
    }
    first.* = false;
    if (val >= 100) {
        try outAppendByte(alloc, out, '0' + (val / 100));
        try outAppendByte(alloc, out, '0' + ((val / 10) % 10));
        try outAppendByte(alloc, out, '0' + (val % 10));
    } else if (val >= 10) {
        try outAppendByte(alloc, out, '0' + (val / 10));
        try outAppendByte(alloc, out, '0' + (val % 10));
    } else {
        try outAppendByte(alloc, out, '0' + val);
    }
}

/// Settings to control the color format used for graphical rendering.
pub enum RgbColors {
    /// Use RGB colors even if the terminal does not support them.
    Always,
    /// Use RGB colors instead of ANSI if the terminal supports RGB.
    Preferred,
    /// Always use ANSI, regardless of terminal support for RGB (default).
    Never,

    pub static fn defaultValue(): RgbColors {
        return RgbColors.Never;
    }
}

/// 24-bit RGB color helper with alpha blending and luminance utilities.
pub struct RgbColor {
    pub r: u8,
    pub g: u8,
    pub b: u8,

    pub static fn new(r: u8, g: u8, b: u8): RgbColor {
        return RgbColor { r: r, g: g, b: b };
    }

    /// Convert to `cap:ansi` `SgrColor`.
    pub fn toSgrColor(): SgrColor {
        return SgrColor.rgb(_.r, _.g, _.b);
    }

    /// Blend foreground `self` with alpha `alpha` (0..255) over background `bg`.
    pub fn blendOver(bg: RgbColor, alpha: u8): RgbColor {
        if (alpha == 255) return _;
        const a: u32 = @as(u32, alpha);
        const inv: u32 = 255 - a;
        const out_r: u8 = @intCast((@as(u32, _.r) * a + @as(u32, bg.r) * inv) / 255);
        const out_g: u8 = @intCast((@as(u32, _.g) * a + @as(u32, bg.g) * inv) / 255);
        const out_b: u8 = @intCast((@as(u32, _.b) * a + @as(u32, bg.b) * inv) / 255);
        return RgbColor { r: out_r, g: out_g, b: out_b };
    }

    /// Approximate perceived luminance (0..255).
    pub fn luminance(): u8 {
        const lum: u32 = (@as(u32, _.r) * 299 + @as(u32, _.g) * 587 + @as(u32, _.b) * 114) / 1000;
        return @intCast(lum);
    }

    /// Returns true if this color is visually dark.
    pub fn isDark(): bool {
        return _.luminance() < 128;
    }

    pub fn equals(other: RgbColor): bool {
        return _.r == other.r && _.g == other.g && _.b == other.b;
    }
}

/// Terminal text style wrapping `cap:ansi` `SgrStyle` with fluent owo-colors-like builders.
pub struct Style {
    pub sgr: SgrStyle,

    /// Create an empty / plain style (no ANSI codes emitted).
    pub static fn new(): Style {
        return Style { sgr: SgrStyle.plain() };
    }

    /// Wrap an existing `SgrStyle`.
    pub static fn fromSgr(sgr_val: SgrStyle): Style {
        return Style { sgr: sgr_val };
    }

    /// Returns true if no attributes or colors are set.
    pub fn isPlain(): bool {
        return _.sgr.isPlain();
    }

    /// Bold attribute.
    pub fn bold(): Style {
        let res = Style { sgr: _.sgr };
        res.sgr.bold = true;
        return res;
    }

    /// Dimmed / faint attribute.
    pub fn dimmed(): Style {
        let res = Style { sgr: _.sgr };
        res.sgr.dim = true;
        return res;
    }

    /// Italic attribute.
    pub fn italic(): Style {
        let res = Style { sgr: _.sgr };
        res.sgr.italic = true;
        return res;
    }

    /// Underline attribute.
    pub fn underline(): Style {
        let res = Style { sgr: _.sgr };
        res.sgr.underline = true;
        return res;
    }

    /// Strikethrough attribute.
    pub fn strikethrough(): Style {
        let res = Style { sgr: _.sgr };
        res.sgr.strikethrough = true;
        return res;
    }

    /// Inverse / reversed video attribute.
    pub fn reversed(): Style {
        let res = Style { sgr: _.sgr };
        res.sgr.inverse = true;
        return res;
    }

    // Standard ANSI 16 foreground colors (codes 30..37, 90..97)
    pub fn black(): Style {
        let res = Style { sgr: _.sgr };
        res.sgr.fg = SgrColor.ansi16(30);
        return res;
    }

    pub fn red(): Style {
        let res = Style { sgr: _.sgr };
        res.sgr.fg = SgrColor.ansi16(31);
        return res;
    }

    pub fn green(): Style {
        let res = Style { sgr: _.sgr };
        res.sgr.fg = SgrColor.ansi16(32);
        return res;
    }

    pub fn yellow(): Style {
        let res = Style { sgr: _.sgr };
        res.sgr.fg = SgrColor.ansi16(33);
        return res;
    }

    pub fn blue(): Style {
        let res = Style { sgr: _.sgr };
        res.sgr.fg = SgrColor.ansi16(34);
        return res;
    }

    pub fn magenta(): Style {
        let res = Style { sgr: _.sgr };
        res.sgr.fg = SgrColor.ansi16(35);
        return res;
    }

    pub fn cyan(): Style {
        let res = Style { sgr: _.sgr };
        res.sgr.fg = SgrColor.ansi16(36);
        return res;
    }

    pub fn white(): Style {
        let res = Style { sgr: _.sgr };
        res.sgr.fg = SgrColor.ansi16(37);
        return res;
    }

    pub fn brightBlack(): Style {
        let res = Style { sgr: _.sgr };
        res.sgr.fg = SgrColor.ansi16(90);
        return res;
    }

    pub fn brightRed(): Style {
        let res = Style { sgr: _.sgr };
        res.sgr.fg = SgrColor.ansi16(91);
        return res;
    }

    pub fn brightGreen(): Style {
        let res = Style { sgr: _.sgr };
        res.sgr.fg = SgrColor.ansi16(92);
        return res;
    }

    pub fn brightYellow(): Style {
        let res = Style { sgr: _.sgr };
        res.sgr.fg = SgrColor.ansi16(93);
        return res;
    }

    pub fn brightBlue(): Style {
        let res = Style { sgr: _.sgr };
        res.sgr.fg = SgrColor.ansi16(94);
        return res;
    }

    pub fn brightMagenta(): Style {
        let res = Style { sgr: _.sgr };
        res.sgr.fg = SgrColor.ansi16(95);
        return res;
    }

    pub fn brightCyan(): Style {
        let res = Style { sgr: _.sgr };
        res.sgr.fg = SgrColor.ansi16(96);
        return res;
    }

    pub fn brightWhite(): Style {
        let res = Style { sgr: _.sgr };
        res.sgr.fg = SgrColor.ansi16(97);
        return res;
    }

    /// Set 24-bit TrueColor RGB foreground.
    pub fn fgRgb(r: u8, g: u8, b: u8): Style {
        let res = Style { sgr: _.sgr };
        res.sgr.fg = SgrColor.rgb(r, g, b);
        return res;
    }

    /// Set 24-bit TrueColor RGB background.
    pub fn bgRgb(r: u8, g: u8, b: u8): Style {
        let res = Style { sgr: _.sgr };
        res.sgr.bg = SgrColor.rgb(r, g, b);
        return res;
    }

    /// Set 256-color palette foreground.
    pub fn fgAnsi256(idx: u8): Style {
        let res = Style { sgr: _.sgr };
        res.sgr.fg = SgrColor.ansi256(idx);
        return res;
    }

    /// Set 256-color palette background.
    pub fn bgAnsi256(idx: u8): Style {
        let res = Style { sgr: _.sgr };
        res.sgr.bg = SgrColor.ansi256(idx);
        return res;
    }

    /// Set foreground from an `RgbColor`.
    pub fn color(c: RgbColor): Style {
        return _.fgRgb(c.r, c.g, c.b);
    }

    /// Set background from an `RgbColor`.
    pub fn onColor(c: RgbColor): Style {
        return _.bgRgb(c.r, c.g, c.b);
    }

    /// Append opening ANSI SGR sequence to `out` (no-op if plain).
    pub fn writeOpen(alloc: std.mem.Allocator, out: auto): !void {
        try _.sgr.appendOpen(alloc, out);
    }

    /// Append closing ANSI SGR reset sequence to `out` (no-op if plain).
    pub fn writeReset(alloc: std.mem.Allocator, out: auto): !void {
        if (_.sgr.isPlain()) return;
        try outAppendSlice(alloc, out, ANSI_RESET);
    }

    /// Append `text` wrapped in this style's ANSI open/reset sequences into `out`.
    pub fn appendStyled(alloc: std.mem.Allocator, out: auto, text: []const u8): !void {
        if (_.sgr.isPlain() || text.len == 0) {
            try outAppendSlice(alloc, out, text);
            return;
        }
        try _.writeOpen(alloc, out);
        try outAppendSlice(alloc, out, text);
        try _.writeReset(alloc, out);
    }

    /// Allocate and return `text` styled with this `Style`.
    pub fn applyTo(alloc: std.mem.Allocator, text: []const u8): ([]u8)! {
        let out = OwnedBytes.init(alloc);
        try _.appendStyled(alloc, &out, text);
        return out.toOwnedSlice();
    }

    /// Append `count` repetitions of `piece` wrapped in a single styled span.
    pub fn appendRepeated(
        alloc: std.mem.Allocator,
        out: auto,
        piece: []const u8,
        count: usize,
    ): !void {
        if (count == 0 || piece.len == 0) return;
        if (_.sgr.isPlain()) {
            for (i of 0..count) {
                * = i;
                try outAppendSlice(alloc, out, piece);
            }
            return;
        }
        try _.writeOpen(alloc, out);
        for (i of 0..count) {
            * = i;
            try outAppendSlice(alloc, out, piece);
        }
        try _.writeReset(alloc, out);
    }
}

/// Styles for various parts of graphical rendering in `GraphicalReportHandler`.
pub struct ThemeStyles {
    /// Style to apply to things highlighted as "error".
    pub error_style: Style,
    /// Style to apply to things highlighted as "warning".
    pub warning: Style,
    /// Style to apply to things highlighted as "advice".
    pub advice: Style,
    /// Style to apply to the help text.
    pub help: Style,
    /// Style to apply to filenames / links / URLs.
    pub link: Style,
    /// Style to apply to line numbers.
    pub linum: Style,
    /// Fixed-capacity palette of highlight styles cycled across diagnostic labels.
    pub highlights: [8]Style,
    /// Active number of highlight styles in `highlights` (1..=8).
    pub highlight_count: usize,

    /// Nice 24-bit TrueColor RGB palette matching upstream `miette::ThemeStyles::rgb()`.
    pub static fn rgb(): ThemeStyles {
        let hls: [8]Style = [Style.new(); 8];
        hls[0] = Style.new().fgRgb(246, 87, 248);
        hls[1] = Style.new().fgRgb(30, 201, 212);
        hls[2] = Style.new().fgRgb(145, 246, 111);
        return ThemeStyles {
            error_style: Style.new().fgRgb(255, 30, 30),
            warning: Style.new().fgRgb(244, 191, 117),
            advice: Style.new().fgRgb(106, 159, 181),
            help: Style.new().fgRgb(106, 159, 181),
            link: Style.new().fgRgb(92, 157, 255).underline().bold(),
            linum: Style.new().dimmed(),
            highlights: hls,
            highlight_count: 3,
        };
    }

    /// Standard ANSI 16-color styles matching upstream `miette::ThemeStyles::ansi()`.
    pub static fn ansi(): ThemeStyles {
        let hls: [8]Style = [Style.new(); 8];
        hls[0] = Style.new().magenta().bold();
        hls[1] = Style.new().yellow().bold();
        hls[2] = Style.new().green().bold();
        return ThemeStyles {
            error_style: Style.new().red(),
            warning: Style.new().yellow(),
            advice: Style.new().cyan(),
            help: Style.new().cyan(),
            link: Style.new().cyan().underline().bold(),
            linum: Style.new().dimmed(),
            highlights: hls,
            highlight_count: 3,
        };
    }

    /// No styling (monochrome) matching upstream `miette::ThemeStyles::none()`.
    pub static fn none(): ThemeStyles {
        let hls: [8]Style = [Style.new(); 8];
        return ThemeStyles {
            error_style: Style.new(),
            warning: Style.new(),
            advice: Style.new(),
            help: Style.new(),
            link: Style.new(),
            linum: Style.new(),
            highlights: hls,
            highlight_count: 1,
        };
    }

    /// Resolve style for a `Severity` (null defaults to `error_style`).
    pub fn forSeverity(sev: Severity?): Style {
        const resolved = sev orelse Severity.Error;
        switch (resolved) {
            .Error => return _.error_style,
            .Warning => return _.warning,
            .Advice => return _.advice,
        }
    }

    /// Cycle through the highlight palette for label index `idx`.
    pub fn highlightAt(idx: usize): Style {
        const cnt = if (_.highlight_count > 0) _.highlight_count else 1;
        return _.highlights[idx % cnt];
    }

    /// Add a custom highlight style to the palette (up to 8 entries).
    pub fn withHighlight(st: Style): ThemeStyles {
        let res = _.*;
        if (res.highlight_count < 8) {
            res.highlights[res.highlight_count] = st;
            res.highlight_count += 1;
        }
        return res;
    }

    /// Returns true if all styles in this `ThemeStyles` are plain (no color).
    pub fn isMonochrome(): bool {
        if (!_.error_style.isPlain()) return false;
        if (!_.warning.isPlain()) return false;
        if (!_.advice.isPlain()) return false;
        if (!_.help.isPlain()) return false;
        if (!_.link.isPlain()) return false;
        if (!_.linum.isPlain()) return false;
        for (i of 0.._.highlight_count) {
            if (!_.highlights[i].isPlain()) return false;
        }
        return true;
    }
}

/// Characters used when drawing boxes, gutters, underlines, and severity icons
/// in `GraphicalReportHandler`.
/// Each drawing glyph is stored as a UTF-8 slice for direct emission.
pub struct ThemeCharacters {
    pub hbar: []const u8,
    pub vbar: []const u8,
    pub xbar: []const u8,
    pub vbar_break: []const u8,

    pub uarrow: []const u8,
    pub rarrow: []const u8,

    pub ltop: []const u8,
    pub mtop: []const u8,
    pub rtop: []const u8,
    pub lbot: []const u8,
    pub rbot: []const u8,
    pub mbot: []const u8,

    pub lbox: []const u8,
    pub rbox: []const u8,

    pub lcross: []const u8,
    pub rcross: []const u8,

    pub underbar: []const u8,
    pub underline: []const u8,

    pub error_icon: []const u8,
    pub warning_icon: []const u8,
    pub advice_icon: []const u8,

    /// Fancy Unicode box-drawing characters matching upstream `ThemeCharacters::unicode()`.
    pub static fn unicode(): ThemeCharacters {
        return ThemeCharacters {
            hbar: "─",
            vbar: "│",
            xbar: "┼",
            vbar_break: "·",
            uarrow: "▲",
            rarrow: "▶",
            ltop: "╭",
            mtop: "┬",
            rtop: "╮",
            lbot: "╰",
            rbot: "╯",
            mbot: "┴",
            lbox: "[",
            rbox: "]",
            lcross: "├",
            rcross: "┤",
            underbar: "┬",
            underline: "─",
            error_icon: "×",
            warning_icon: "⚠",
            advice_icon: "☞",
        };
    }

    /// Emoji-heavy Unicode characters matching upstream `ThemeCharacters::emoji()`.
    pub static fn emoji(): ThemeCharacters {
        return ThemeCharacters {
            hbar: "─",
            vbar: "│",
            xbar: "┼",
            vbar_break: "·",
            uarrow: "▲",
            rarrow: "▶",
            ltop: "╭",
            mtop: "┬",
            rtop: "╮",
            lbot: "╰",
            rbot: "╯",
            mbot: "┴",
            lbox: "[",
            rbox: "]",
            lcross: "├",
            rcross: "┤",
            underbar: "┬",
            underline: "─",
            error_icon: "💥",
            warning_icon: "⚠️",
            advice_icon: "💡",
        };
    }

    /// ASCII-art graphical elements matching upstream `ThemeCharacters::ascii()`.
    pub static fn ascii(): ThemeCharacters {
        return ThemeCharacters {
            hbar: "-",
            vbar: "|",
            xbar: "+",
            vbar_break: ":",
            uarrow: "^",
            rarrow: ">",
            ltop: ",",
            mtop: "v",
            rtop: ".",
            lbot: "`",
            rbot: "'",
            mbot: "^",
            lbox: "[",
            rbox: "]",
            lcross: "|",
            rcross: "|",
            underbar: "|",
            underline: "^",
            error_icon: "x",
            warning_icon: "!",
            advice_icon: ">",
        };
    }

    /// Resolve severity icon glyph for `sev` (`null` defaults to `error_icon`).
    pub fn iconForSeverity(sev: Severity?): []const u8 {
        const resolved = sev orelse Severity.Error;
        switch (resolved) {
            .Error => return _.error_icon,
            .Warning => return _.warning_icon,
            .Advice => return _.advice_icon,
        }
    }

    /// Equality comparison of all character fields.
    pub fn equals(other: ThemeCharacters): bool {
        return std.mem.eql(u8, _.hbar, other.hbar) &&
            std.mem.eql(u8, _.vbar, other.vbar) &&
            std.mem.eql(u8, _.xbar, other.xbar) &&
            std.mem.eql(u8, _.vbar_break, other.vbar_break) &&
            std.mem.eql(u8, _.uarrow, other.uarrow) &&
            std.mem.eql(u8, _.rarrow, other.rarrow) &&
            std.mem.eql(u8, _.ltop, other.ltop) &&
            std.mem.eql(u8, _.lbot, other.lbot) &&
            std.mem.eql(u8, _.underbar, other.underbar) &&
            std.mem.eql(u8, _.underline, other.underline) &&
            std.mem.eql(u8, _.error_icon, other.error_icon) &&
            std.mem.eql(u8, _.warning_icon, other.warning_icon) &&
            std.mem.eql(u8, _.advice_icon, other.advice_icon);
    }
}

/// Theme used by `GraphicalReportHandler` to render fancy `Diagnostic` reports.
pub struct GraphicalTheme {
    /// Characters used for drawing boxes, arrows, underlines, and icons.
    pub characters: ThemeCharacters,
    /// Styles used for coloring severity headers, line numbers, links, and highlights.
    pub styles: ThemeStyles,

    /// Create a custom `GraphicalTheme` from explicit `characters` and `styles`.
    pub static fn new(chars: ThemeCharacters, style_set: ThemeStyles): GraphicalTheme {
        return GraphicalTheme {
            characters: chars,
            styles: style_set,
        };
    }

    /// ASCII-art graphical drawing with ANSI colors.
    pub static fn ascii(): GraphicalTheme {
        return GraphicalTheme {
            characters: ThemeCharacters.ascii(),
            styles: ThemeStyles.ansi(),
        };
    }

    /// Unicode box-drawing with ANSI colors.
    pub static fn unicode(): GraphicalTheme {
        return GraphicalTheme {
            characters: ThemeCharacters.unicode(),
            styles: ThemeStyles.ansi(),
        };
    }

    /// Unicode box-drawing with 24-bit TrueColor RGB styles.
    pub static fn unicodeRgb(): GraphicalTheme {
        return GraphicalTheme {
            characters: ThemeCharacters.unicode(),
            styles: ThemeStyles.rgb(),
        };
    }

    /// Monochrome Unicode box-drawing (no ANSI color codes).
    pub static fn unicodeNocolor(): GraphicalTheme {
        return GraphicalTheme {
            characters: ThemeCharacters.unicode(),
            styles: ThemeStyles.none(),
        };
    }

    /// Emoji-heavy Unicode drawing with ANSI colors.
    pub static fn emoji(): GraphicalTheme {
        return GraphicalTheme {
            characters: ThemeCharacters.emoji(),
            styles: ThemeStyles.ansi(),
        };
    }

    /// Monochrome ASCII art (no Unicode, no ANSI colors).
    pub static fn none(): GraphicalTheme {
        return GraphicalTheme {
            characters: ThemeCharacters.ascii(),
            styles: ThemeStyles.none(),
        };
    }

    /// Default graphical theme (Unicode + ANSI colors).
    pub static fn defaultTheme(): GraphicalTheme {
        return GraphicalTheme.unicode();
    }

    /// Return a copy of this theme with `characters` replaced.
    pub fn withCharacters(chars: ThemeCharacters): GraphicalTheme {
        let res = _.*;
        res.characters = chars;
        return res;
    }

    /// Return a copy of this theme with `styles` replaced.
    pub fn withStyles(style_set: ThemeStyles): GraphicalTheme {
        let res = _.*;
        res.styles = style_set;
        return res;
    }
}
