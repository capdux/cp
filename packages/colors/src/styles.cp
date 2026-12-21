const std = @import("std");
import { OwnedBytes } from "cap:col";

import { AnsiColor, hasAnsi, stripAnsi } from "cap:ansi";

pub struct StylePair {
    open: []const u8;
    close: []const u8;
}

pub enum StyleId {
    reset,
    bold,
    dim,
    italic,
    underline,
    inverse,
    hidden,
    strikethrough,
    black,
    red,
    green,
    yellow,
    blue,
    magenta,
    cyan,
    white,
    gray,
    grey,
    brightRed,
    brightGreen,
    brightYellow,
    brightBlue,
    brightMagenta,
    brightCyan,
    brightWhite,
    bgBlack,
    bgRed,
    bgGreen,
    bgYellow,
    bgBlue,
    bgMagenta,
    bgCyan,
    bgWhite,
    bgGray,
    bgGrey,
    bgBrightRed,
    bgBrightGreen,
    bgBrightYellow,
    bgBrightBlue,
    bgBrightMagenta,
    bgBrightCyan,
    bgBrightWhite,
    blackBG,
    redBG,
    greenBG,
    yellowBG,
    blueBG,
    magentaBG,
    cyanBG,
    whiteBG,
}

pub fn getStylePair(id: StyleId): StylePair {
    return switch (id) {
        .reset => StylePair { open: "\x1b[0m", close: "\x1b[0m" },
        .bold => StylePair { open: "\x1b[1m", close: "\x1b[22m" },
        .dim => StylePair { open: "\x1b[2m", close: "\x1b[22m" },
        .italic => StylePair { open: "\x1b[3m", close: "\x1b[23m" },
        .underline => StylePair { open: "\x1b[4m", close: "\x1b[24m" },
        .inverse => StylePair { open: "\x1b[7m", close: "\x1b[27m" },
        .hidden => StylePair { open: "\x1b[8m", close: "\x1b[28m" },
        .strikethrough => StylePair { open: "\x1b[9m", close: "\x1b[29m" },
        .black => StylePair { open: "\x1b[30m", close: "\x1b[39m" },
        .red => StylePair { open: "\x1b[31m", close: "\x1b[39m" },
        .green => StylePair { open: "\x1b[32m", close: "\x1b[39m" },
        .yellow => StylePair { open: "\x1b[33m", close: "\x1b[39m" },
        .blue => StylePair { open: "\x1b[34m", close: "\x1b[39m" },
        .magenta => StylePair { open: "\x1b[35m", close: "\x1b[39m" },
        .cyan => StylePair { open: "\x1b[36m", close: "\x1b[39m" },
        .white => StylePair { open: "\x1b[37m", close: "\x1b[39m" },
        .gray, .grey => StylePair { open: "\x1b[90m", close: "\x1b[39m" },
        .brightRed => StylePair { open: "\x1b[91m", close: "\x1b[39m" },
        .brightGreen => StylePair { open: "\x1b[92m", close: "\x1b[39m" },
        .brightYellow => StylePair { open: "\x1b[93m", close: "\x1b[39m" },
        .brightBlue => StylePair { open: "\x1b[94m", close: "\x1b[39m" },
        .brightMagenta => StylePair { open: "\x1b[95m", close: "\x1b[39m" },
        .brightCyan => StylePair { open: "\x1b[96m", close: "\x1b[39m" },
        .brightWhite => StylePair { open: "\x1b[97m", close: "\x1b[39m" },
        .bgBlack, .blackBG => StylePair { open: "\x1b[40m", close: "\x1b[49m" },
        .bgRed, .redBG => StylePair { open: "\x1b[41m", close: "\x1b[49m" },
        .bgGreen, .greenBG => StylePair { open: "\x1b[42m", close: "\x1b[49m" },
        .bgYellow, .yellowBG => StylePair { open: "\x1b[43m", close: "\x1b[49m" },
        .bgBlue, .blueBG => StylePair { open: "\x1b[44m", close: "\x1b[49m" },
        .bgMagenta, .magentaBG => StylePair { open: "\x1b[45m", close: "\x1b[49m" },
        .bgCyan, .cyanBG => StylePair { open: "\x1b[46m", close: "\x1b[49m" },
        .bgWhite, .whiteBG => StylePair { open: "\x1b[47m", close: "\x1b[49m" },
        .bgGray, .bgGrey => StylePair { open: "\x1b[100m", close: "\x1b[49m" },
        .bgBrightRed => StylePair { open: "\x1b[101m", close: "\x1b[49m" },
        .bgBrightGreen => StylePair { open: "\x1b[102m", close: "\x1b[49m" },
        .bgBrightYellow => StylePair { open: "\x1b[103m", close: "\x1b[49m" },
        .bgBrightBlue => StylePair { open: "\x1b[104m", close: "\x1b[49m" },
        .bgBrightMagenta => StylePair { open: "\x1b[105m", close: "\x1b[49m" },
        .bgBrightCyan => StylePair { open: "\x1b[106m", close: "\x1b[49m" },
        .bgBrightWhite => StylePair { open: "\x1b[107m", close: "\x1b[49m" },
    };
}

pub struct NamedStyle { name: []const u8; id: StyleId; }

pub const NAMED_STYLES: [50]NamedStyle = [
    NamedStyle { name: "reset", id: .reset }, NamedStyle { name: "bold", id: .bold },
    NamedStyle { name: "dim", id: .dim }, NamedStyle { name: "italic", id: .italic },
    NamedStyle { name: "underline", id: .underline }, NamedStyle { name: "inverse", id: .inverse },
    NamedStyle { name: "hidden", id: .hidden }, NamedStyle { name: "strikethrough", id: .strikethrough },
    NamedStyle { name: "black", id: .black }, NamedStyle { name: "red", id: .red },
    NamedStyle { name: "green", id: .green }, NamedStyle { name: "yellow", id: .yellow },
    NamedStyle { name: "blue", id: .blue }, NamedStyle { name: "magenta", id: .magenta },
    NamedStyle { name: "cyan", id: .cyan }, NamedStyle { name: "white", id: .white },
    NamedStyle { name: "gray", id: .gray }, NamedStyle { name: "grey", id: .grey },
    NamedStyle { name: "brightRed", id: .brightRed }, NamedStyle { name: "brightGreen", id: .brightGreen },
    NamedStyle { name: "brightYellow", id: .brightYellow }, NamedStyle { name: "brightBlue", id: .brightBlue },
    NamedStyle { name: "brightMagenta", id: .brightMagenta }, NamedStyle { name: "brightCyan", id: .brightCyan },
    NamedStyle { name: "brightWhite", id: .brightWhite }, NamedStyle { name: "bgBlack", id: .bgBlack },
    NamedStyle { name: "bgRed", id: .bgRed }, NamedStyle { name: "bgGreen", id: .bgGreen },
    NamedStyle { name: "bgYellow", id: .bgYellow }, NamedStyle { name: "bgBlue", id: .bgBlue },
    NamedStyle { name: "bgMagenta", id: .bgMagenta }, NamedStyle { name: "bgCyan", id: .bgCyan },
    NamedStyle { name: "bgWhite", id: .bgWhite }, NamedStyle { name: "bgGray", id: .bgGray },
    NamedStyle { name: "bgGrey", id: .bgGrey }, NamedStyle { name: "bgBrightRed", id: .bgBrightRed },
    NamedStyle { name: "bgBrightGreen", id: .bgBrightGreen }, NamedStyle { name: "bgBrightYellow", id: .bgBrightYellow },
    NamedStyle { name: "bgBrightBlue", id: .bgBrightBlue }, NamedStyle { name: "bgBrightMagenta", id: .bgBrightMagenta },
    NamedStyle { name: "bgBrightCyan", id: .bgBrightCyan }, NamedStyle { name: "bgBrightWhite", id: .bgBrightWhite },
    NamedStyle { name: "blackBG", id: .blackBG }, NamedStyle { name: "redBG", id: .redBG },
    NamedStyle { name: "greenBG", id: .greenBG }, NamedStyle { name: "yellowBG", id: .yellowBG },
    NamedStyle { name: "blueBG", id: .blueBG }, NamedStyle { name: "magentaBG", id: .magentaBG },
    NamedStyle { name: "cyanBG", id: .cyanBG }, NamedStyle { name: "whiteBG", id: .whiteBG },
];

pub fn parseStyleName(name: []const u8): StyleId? {
    for (entry of NAMED_STYLES) {
        if (std.mem.eql(u8, entry.name, name)) return entry.id;
    }
    return null;
}

pub fn fromAnsiColor(color: AnsiColor): StyleId {
    return switch (color) {
        .black => .black, .red => .red, .green => .green, .yellow => .yellow,
        .blue => .blue, .magenta => .magenta, .cyan => .cyan, .white => .white,
        .bright_black => .gray, .bright_red => .brightRed, .bright_green => .brightGreen,
        .bright_yellow => .brightYellow, .bright_blue => .brightBlue, .bright_magenta => .brightMagenta,
        .bright_cyan => .brightCyan, .bright_white => .brightWhite,
    };
}

pub fn wrapStyle(alloc: std.mem.Allocator, text: []const u8, id: StyleId, enabled: bool): ![]u8 {
    if (!enabled) return try unsafe { alloc.dupe(u8, text) };
    const pair = getStylePair(id);
    let out = OwnedBytes.init(alloc);
    try out.appendSlice(pair.open);
    let i: usize = 0;
    while (i < text.len) {
        if (text[i] == '\r' || text[i] == '\n') {
            try out.appendSlice(pair.close);
            while (i < text.len && (text[i] == '\r' || text[i] == '\n')) {
                try out.appendByte(text[i]);
                i += 1;
            }
            try out.appendSlice(pair.open);
            continue;
        }
        if (pair.close.len > 0 && std.mem.startsWith(u8, text[i..], pair.close)) {
            try out.appendSlice(pair.open);
            i += pair.close.len;
            continue;
        }
        try out.appendByte(text[i]);
        i += 1;
    }
    try out.appendSlice(pair.close);
    return out.toOwnedSlice();
}

pub fn stripColorsAlloc(alloc: std.mem.Allocator, text: []const u8): ![]u8 {
    if (!hasAnsi(text)) return try unsafe { alloc.dupe(u8, text) };
    let buf = try unsafe { alloc.alloc(u8, text.len) };
    if (stripped := stripAnsi(text, buf)) {
        if (stripped.len == text.len) return buf;
        const trimmed = try unsafe { alloc.dupe(u8, stripped) };
        unsafe { alloc.free(buf); }
        return trimmed;
    }
    return buf;
}
