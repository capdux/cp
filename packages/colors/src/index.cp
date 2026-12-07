// Source: npm/colors@1.4.0 (https://github.com/Marak/colors.js, MIT) | Upstream LOC: 831 -> CP LOC: 776 (93.4%)
const std = @import("std");
import { AnsiColor, hasAnsi, stripAnsi } from "cap:ansi";

export { StylePair, StyleId, NamedStyle, NAMED_STYLES, getStylePair, parseStyleName, fromAnsiColor, wrapStyle, stripColorsAlloc } from "./styles.cp";
export { ColorSupport, EnvEntry, DetectOptions, hasFlag, supportsColorLevel, supportsColor } from "./supports.cp";
export { rainbow, zebra, america, randomColor, trap, ZalgoSize, ZalgoOptions, zalgo } from "./maps.cp";
export { ThemeRule, GENERIC_LOGGING_THEME, applyNamedStyle, applyStyleChain, ThemeRegistry, StyleChain } from "./themes.cp";

import { StyleId, wrapStyle, stripColorsAlloc } from "./styles.cp";
import { america as mapAmerica, rainbow as mapRainbow, randomColor as mapRandom, trap as mapTrap, zalgo as mapZalgo, zebra as mapZebra, ZalgoOptions } from "./maps.cp";
import { ThemeRegistry, ThemeRule, applyNamedStyle } from "./themes.cp";

pub struct Colors {
    enabled: bool;
    themes: ThemeRegistry;

    pub static fn init(alloc: std.mem.Allocator, enabled: bool): Colors {
        return Colors { enabled: enabled, themes: ThemeRegistry.init(alloc) };
    }

    pub fn deinit(*_) {
        _.themes.deinit();
    }

    pub fn enable(*_) { _.enabled = true; }
    pub fn disable(*_) { _.enabled = false; }

    pub fn setTheme(*_, rules: []const ThemeRule): !void {
        try _.themes.setTheme(rules);
    }

    pub fn stylize(alloc: std.mem.Allocator, text: []const u8, style_name: []const u8): ![]u8 {
        return _.themes.apply(alloc, style_name, text, _.enabled);
    }

    pub fn strip(alloc: std.mem.Allocator, text: []const u8): ![]u8 {
        return stripColorsAlloc(alloc, text);
    }

    pub fn stripColors(alloc: std.mem.Allocator, text: []const u8): ![]u8 {
        return stripColorsAlloc(alloc, text);
    }

    pub fn style(alloc: std.mem.Allocator, text: []const u8, id: StyleId): ![]u8 {
        return wrapStyle(alloc, text, id, _.enabled);
    }

    pub fn reset(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .reset); }
    pub fn bold(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .bold); }
    pub fn dim(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .dim); }
    pub fn italic(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .italic); }
    pub fn underline(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .underline); }
    pub fn inverse(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .inverse); }
    pub fn hidden(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .hidden); }
    pub fn strikethrough(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .strikethrough); }

    pub fn black(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .black); }
    pub fn red(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .red); }
    pub fn green(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .green); }
    pub fn yellow(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .yellow); }
    pub fn blue(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .blue); }
    pub fn magenta(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .magenta); }
    pub fn cyan(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .cyan); }
    pub fn white(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .white); }
    pub fn gray(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .gray); }
    pub fn grey(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .grey); }

    pub fn brightRed(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .brightRed); }
    pub fn brightGreen(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .brightGreen); }
    pub fn brightYellow(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .brightYellow); }
    pub fn brightBlue(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .brightBlue); }
    pub fn brightMagenta(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .brightMagenta); }
    pub fn brightCyan(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .brightCyan); }
    pub fn brightWhite(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .brightWhite); }

    pub fn bgBlack(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .bgBlack); }
    pub fn bgRed(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .bgRed); }
    pub fn bgGreen(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .bgGreen); }
    pub fn bgYellow(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .bgYellow); }
    pub fn bgBlue(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .bgBlue); }
    pub fn bgMagenta(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .bgMagenta); }
    pub fn bgCyan(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .bgCyan); }
    pub fn bgWhite(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .bgWhite); }
    pub fn bgGray(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .bgGray); }
    pub fn bgGrey(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return _.style(alloc, text, .bgGrey); }

    pub fn rainbowText(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return mapRainbow(alloc, text, _.enabled); }
    pub fn zebraText(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return mapZebra(alloc, text, _.enabled); }
    pub fn americaText(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return mapAmerica(alloc, text, _.enabled); }
    pub fn randomText(alloc: std.mem.Allocator, text: []const u8, seed: u64): ![]u8 { return mapRandom(alloc, text, seed, _.enabled); }
    pub fn trapText(alloc: std.mem.Allocator, text: []const u8, seed: u64): ![]u8 { return mapTrap(alloc, text, seed); }
    pub fn zalgoText(alloc: std.mem.Allocator, text: []const u8, opts: ZalgoOptions): ![]u8 { return mapZalgo(alloc, text, opts); }
}

// Top-level safe-mode convenience functions (mirrors colors/safe.js)
pub fn strip(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return stripColorsAlloc(alloc, text); }
pub fn stripColors(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return stripColorsAlloc(alloc, text); }
pub fn stylize(alloc: std.mem.Allocator, text: []const u8, style_name: []const u8): ![]u8 { return applyNamedStyle(alloc, text, style_name, true); }
pub fn red(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return wrapStyle(alloc, text, .red, true); }
pub fn green(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return wrapStyle(alloc, text, .green, true); }
pub fn yellow(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return wrapStyle(alloc, text, .yellow, true); }
pub fn blue(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return wrapStyle(alloc, text, .blue, true); }
pub fn magenta(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return wrapStyle(alloc, text, .magenta, true); }
pub fn cyan(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return wrapStyle(alloc, text, .cyan, true); }
pub fn white(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return wrapStyle(alloc, text, .white, true); }
pub fn gray(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return wrapStyle(alloc, text, .gray, true); }
pub fn bold(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return wrapStyle(alloc, text, .bold, true); }
pub fn dim(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return wrapStyle(alloc, text, .dim, true); }
pub fn italic(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return wrapStyle(alloc, text, .italic, true); }
pub fn underline(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return wrapStyle(alloc, text, .underline, true); }
pub fn inverse(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return wrapStyle(alloc, text, .inverse, true); }
pub fn strikethrough(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return wrapStyle(alloc, text, .strikethrough, true); }
pub fn bgRed(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return wrapStyle(alloc, text, .bgRed, true); }
pub fn bgGreen(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return wrapStyle(alloc, text, .bgGreen, true); }
pub fn bgBlue(alloc: std.mem.Allocator, text: []const u8): ![]u8 { return wrapStyle(alloc, text, .bgBlue, true); }
pub fn hasColors(text: []const u8): bool { return hasAnsi(text); }
pub fn stripInto(src: []const u8, dst: []u8): usize { return stripAnsi(src, dst); }
pub fn colorFromAnsi(c: AnsiColor): StyleId { return switch (c) {
    .black => .black, .red => .red, .green => .green, .yellow => .yellow,
    .blue => .blue, .magenta => .magenta, .cyan => .cyan, .white => .white,
    .bright_black => .gray, .bright_red => .brightRed, .bright_green => .brightGreen,
    .bright_yellow => .brightYellow, .bright_blue => .brightBlue, .bright_magenta => .brightMagenta,
    .bright_cyan => .brightCyan, .bright_white => .brightWhite,
}; }
