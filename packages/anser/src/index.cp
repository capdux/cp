// Source: npm/anser@2.3.6 (https://github.com/IonicaBizau/anser, MIT) | Upstream LOC: 634 -> CP LOC: 876 (138.2%)
// Originally written by @drudru (https://github.com/drudru/ansi_up), MIT, 2011.
const std = @import("std");

/// An entry in the 16-color standard/bright ANSI color table.
pub struct AnsiColorEntry {
    pub color: []const u8,
    pub class_name: []const u8,
}

/// Standard (row 0) and bright (row 1) ANSI color definitions matching `anser@2.3.6`.
pub const ANSI_COLORS: [2][8]AnsiColorEntry = [
    [
        AnsiColorEntry { color: "0, 0, 0", class_name: "ansi-black" },
        AnsiColorEntry { color: "187, 0, 0", class_name: "ansi-red" },
        AnsiColorEntry { color: "0, 187, 0", class_name: "ansi-green" },
        AnsiColorEntry { color: "187, 187, 0", class_name: "ansi-yellow" },
        AnsiColorEntry { color: "0, 0, 187", class_name: "ansi-blue" },
        AnsiColorEntry { color: "187, 0, 187", class_name: "ansi-magenta" },
        AnsiColorEntry { color: "0, 187, 187", class_name: "ansi-cyan" },
        AnsiColorEntry { color: "255,255,255", class_name: "ansi-white" },
    ],
    [
        AnsiColorEntry { color: "85, 85, 85", class_name: "ansi-bright-black" },
        AnsiColorEntry { color: "255, 85, 85", class_name: "ansi-bright-red" },
        AnsiColorEntry { color: "0, 255, 0", class_name: "ansi-bright-green" },
        AnsiColorEntry { color: "255, 255, 85", class_name: "ansi-bright-yellow" },
        AnsiColorEntry { color: "85, 85, 255", class_name: "ansi-bright-blue" },
        AnsiColorEntry { color: "255, 85, 255", class_name: "ansi-bright-magenta" },
        AnsiColorEntry { color: "85, 255, 255", class_name: "ansi-bright-cyan" },
        AnsiColorEntry { color: "255, 255, 255", class_name: "ansi-bright-white" },
    ],
];

/// Options passed to `ansiToHtml`, `ansiToJson`, and `Anser` processing methods.
pub struct AnserOptions {
    /// If `true`, return structured `AnserJsonEntry` chunks.
    pub json: bool = false,
    /// If `true`, emit CSS classes (`ansi-*-fg/bg`) instead of inline `style="..."`.
    pub use_classes: bool = false,
    /// If `true`, filter out empty chunks when returning JSON output.
    pub remove_empty: bool = false,
    /// Set automatically to `true` when the input contains a carriage return `\r`.
    pub clearLine: bool = false,
}

/// Structured representation of a parsed ANSI chunk (mirrors `AnserJsonEntry`).
pub struct AnserJsonEntry {
    /// The text content of this chunk.
    pub content: []u8,
    /// Foreground color (RGB string or CSS class name), or `null`.
    pub fg: ([]u8)? = null,
    /// Background color (RGB string or CSS class name), or `null`.
    pub bg: ([]u8)? = null,
    /// Foreground RGB string when 24-bit truecolor is used with `use_classes: true`.
    pub fg_truecolor: ([]u8)? = null,
    /// Background RGB string when 24-bit truecolor is used with `use_classes: true`.
    pub bg_truecolor: ([]u8)? = null,
    /// `true` if the `reverse` SGR decoration inverted foreground and background.
    pub isInverted: bool = false,
    /// `true` if a carriage return `\r` was detected in the input.
    pub clearLine: bool = false,
    /// The most recently added decoration name, or `null`.
    pub decoration: ([]const u8)? = null,
    /// All active decoration names (`bold`, `dim`, `italic`, `underline`, `blink`, `reverse`, `hidden`, `strikethrough`).
    pub decorations: std.ArrayListUnmanaged([]const u8) = .{},
    /// `true` if ANSI colors or decorations were applied to this chunk.
    pub was_processed: bool = false,

    /// Return `true` if `content` is empty.
    pub fn isEmpty(): bool {
        return _.content.len == 0;
    }

    /// Free all owned buffers inside this entry.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.content);
        if (s := _.fg) alloc.free(s);
        if (s := _.bg) alloc.free(s);
        if (s := _.fg_truecolor) alloc.free(s);
        if (s := _.bg_truecolor) alloc.free(s);
        _.decorations.deinit(alloc);
    }
}

/// Free a slice of `AnserJsonEntry` values returned by `ansiToJson`.
pub fn freeJsonEntries(alloc: std.mem.Allocator, entries: []AnserJsonEntry) {
    let i: usize = 0;
    while (i < entries.len) {
        entries[i].deinit(alloc);
        i += 1;
    }
    alloc.free(entries);
}

/// Replace an optional owned string field, freeing any previous value.
fn setOptString(alloc: std.mem.Allocator, slot: *(([]u8)?), value: ([]const u8)?): !void {
    if (old := slot.*) {
        alloc.free(old);
        slot.* = null;
    }
    if (v := value) {
        slot.* = try alloc.dupe(u8, v);
    }
}

/// Escape `&`, `<`, `>`, and `"` for HTML output (internal implementation).
fn escapeForHtmlImpl(alloc: std.mem.Allocator, txt: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(alloc);

    for (c of txt) {
        switch (c) {
            '&' => try out.appendSlice(alloc, "&amp;"),
            '"' => try out.appendSlice(alloc, "&quot;"),
            '<' => try out.appendSlice(alloc, "&lt;"),
            '>' => try out.appendSlice(alloc, "&gt;"),
            else => try out.append(alloc, c),
        }
    }

    return try out.toOwnedSlice(alloc);
}

/// Return `true` if `c` is an ASCII hexadecimal digit `[0-9A-Fa-f]`.
fn isHexDigit(c: u8): bool {
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f');
}

/// Return `true` if `c` is allowed in the RFC 3986 linkify character class:
/// `[A-Za-z0-9#;/?:@=+$',_.!~*()[\]-]`
fn isLinkChar(c: u8): bool {
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
        return true;
    }
    return switch (c) {
        '#', ';', '/', '?', ':', '@', '=', '+', '$', '\'', ',', '_', '.', '!', '~', '*', '(', ')', '[', ']', '-' => true,
        else => false,
    };
}

/// Replace `http://` and `https://` URLs with `<a href="...">...</a>` tags
/// matching upstream `linkRegex` (internal implementation).
fn linkifyImpl(alloc: std.mem.Allocator, txt: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < txt.len) {
        let prefix_len: usize = 0;
        if (i + 7 <= txt.len && std.mem.eql(u8, txt[i .. i + 7], "http://")) {
            prefix_len = 7;
        } else if (i + 8 <= txt.len && std.mem.eql(u8, txt[i .. i + 8], "https://")) {
            prefix_len = 8;
        }

        if (prefix_len > 0) {
            let j: usize = i + prefix_len;
            while (j < txt.len) {
                if (isLinkChar(txt[j])) {
                    j += 1;
                } else if (j + 5 <= txt.len && std.mem.eql(u8, txt[j .. j + 5], "&amp;")) {
                    j += 5;
                } else if (j + 3 <= txt.len && txt[j] == '%' && isHexDigit(txt[j + 1]) && isHexDigit(txt[j + 2])) {
                    j += 3;
                } else {
                    break;
                }
            }

            if (j > i + prefix_len) {
                const url = txt[i..j];
                try out.appendSlice(alloc, "<a href=\"");
                try out.appendSlice(alloc, url);
                try out.appendSlice(alloc, "\">");
                try out.appendSlice(alloc, url);
                try out.appendSlice(alloc, "</a>");
                i = j;
                continue;
            }
        }

        try out.append(alloc, txt[i]);
        i += 1;
    }

    return try out.toOwnedSlice(alloc);
}

/// Parsed CSI sequence components corresponding to the four capture groups of
/// `/^([!\x3c-\x3f]*)([\d;]*)([\x20-\x2c]*[\x40-\x7e])([\s\S]*)/m`.
struct CsiMatch {
    prefix: []const u8,
    params: []const u8,
    cmd: []const u8,
    rest: []const u8,
}

/// Match a CSI command at the start of `text` (after `ESC [` has been stripped).
fn matchCsi(text: []const u8): CsiMatch? {
    let pos: usize = 0;

    // Group 1: [!\x3c-\x3f]*
    const g1_start = pos;
    while (pos < text.len) {
        const b = text[pos];
        if (b == '!' || (b >= 0x3c && b <= 0x3f)) {
            pos += 1;
        } else {
            break;
        }
    }
    const g1_end = pos;

    // Group 2: [\d;]*
    const g2_start = pos;
    while (pos < text.len) {
        const b = text[pos];
        if ((b >= '0' && b <= '9') || b == ';') {
            pos += 1;
        } else {
            break;
        }
    }
    const g2_end = pos;

    // Group 3: [\x20-\x2c]*[\x40-\x7e]
    const g3_start = pos;
    while (pos < text.len) {
        const b = text[pos];
        if (b >= 0x20 && b <= 0x2c) {
            pos += 1;
        } else {
            break;
        }
    }
    if (pos >= text.len) return null;
    const final_byte = text[pos];
    if (final_byte < 0x40 || final_byte > 0x7e) return null;
    pos += 1;
    const g3_end = pos;

    return CsiMatch {
        prefix: text[g1_start..g1_end],
        params: text[g2_start..g2_end],
        cmd: text[g3_start..g3_end],
        rest: text[pos..],
    };
}

/// Parse a base-10 integer prefix like JavaScript `parseInt(str)`, returning `null` if NaN.
fn jsParseInt(s: []const u8): i32? {
    let i: usize = 0;
    while (i < s.len && (s[i] == ' ' || s[i] == '\t')) {
        i += 1;
    }
    if (i >= s.len) return null;
    let neg = false;
    if (s[i] == '-') {
        neg = true;
        i += 1;
    } else if (s[i] == '+') {
        i += 1;
    }
    const start = i;
    let val: i32 = 0;
    while (i < s.len && s[i] >= '0' && s[i] <= '9') {
        val = val * 10 + @as(i32, @intCast(s[i] - '0'));
        i += 1;
    }
    if (i == start) return null;
    return if (neg) -val else val;
}

/// The `Anser` stateful ANSI escape sequence parser and converter.
pub struct Anser {
    pub fg: ([]u8)? = null,
    pub bg: ([]u8)? = null,
    pub fg_truecolor: ([]u8)? = null,
    pub bg_truecolor: ([]u8)? = null,
    pub bright: i32 = 0,
    pub decorations: std.ArrayListUnmanaged([]const u8) = .{},
    pub palette_initialized: bool = false,
    pub palette_colors: [256](([]u8)?) = std.mem.zeroes([256](([]u8)?)),

    /// Create a new `Anser` parser instance.
    pub static fn init(): Anser {
        return Anser {};
    }

    /// Escape `&`, `<`, `>`, and `"` for HTML output.
    pub static fn escapeForHtml(alloc: std.mem.Allocator, txt: []const u8): ![]u8 {
        return try escapeForHtmlImpl(alloc, txt);
    }

    /// Replace URLs in `txt` with HTML `<a>` anchor tags.
    pub static fn linkify(alloc: std.mem.Allocator, txt: []const u8): ![]u8 {
        return try linkifyImpl(alloc, txt);
    }

    /// Convert ANSI-encoded text into HTML `<span>` markup.
    pub static fn ansiToHtml(alloc: std.mem.Allocator, txt: []const u8, options: AnserOptions): ![]u8 {
        let parser = Anser.init();
        defer parser.deinit(alloc);
        return try parser.toHtml(alloc, txt, options);
    }

    /// Convert ANSI-encoded text into an array of structured `AnserJsonEntry` chunks.
    pub static fn ansiToJson(alloc: std.mem.Allocator, txt: []const u8, options: AnserOptions): ![]AnserJsonEntry {
        let parser = Anser.init();
        defer parser.deinit(alloc);
        return try parser.toJson(alloc, txt, options);
    }

    /// Strip ANSI escape sequences and return plain text.
    pub static fn ansiToText(alloc: std.mem.Allocator, txt: []const u8): ![]u8 {
        let parser = Anser.init();
        defer parser.deinit(alloc);
        return try parser.toText(alloc, txt);
    }

    /// Free all internal state owned by this `Anser` instance.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (s := _.fg) alloc.free(s);
        if (s := _.bg) alloc.free(s);
        if (s := _.fg_truecolor) alloc.free(s);
        if (s := _.bg_truecolor) alloc.free(s);
        _.decorations.deinit(alloc);
        if (_.palette_initialized) {
            let idx: usize = 0;
            while (idx < 256) {
                if (p := _.palette_colors[idx]) {
                    alloc.free(p);
                    _.palette_colors[idx] = null;
                }
                idx += 1;
            }
            _.palette_initialized = false;
        }
    }

    /// Initialize the 256-color xterm palette (indices 0..15 system colors,
    /// 16..231 6x6x6 RGB cube, 232..255 grayscale ramp).
    pub fn setupPalette(*_, alloc: std.mem.Allocator): !void {
        if (_.palette_initialized) return;

        let idx: usize = 0;

        // Index 0..15: System colors
        let i: usize = 0;
        while (i < 2) {
            let j: usize = 0;
            while (j < 8) {
                _.palette_colors[idx] = try alloc.dupe(u8, ANSI_COLORS[i][j].color);
                idx += 1;
                j += 1;
            }
            i += 1;
        }

        // Index 16..231: RGB 6x6x6
        const levels: [6]u8 = [0, 95, 135, 175, 215, 255];
        let r: usize = 0;
        while (r < 6) {
            let g: usize = 0;
            while (g < 6) {
                let b: usize = 0;
                while (b < 6) {
                    _.palette_colors[idx] = try std.fmt.allocPrint(
                        alloc,
                        "{d}, {d}, {d}",
                        .{ levels[r], levels[g], levels[b] },
                    );
                    idx += 1;
                    b += 1;
                }
                g += 1;
            }
            r += 1;
        }

        // Index 232..255: Grayscale
        let level: u16 = 8;
        let k: usize = 0;
        while (k < 24) {
            _.palette_colors[idx] = try std.fmt.allocPrint(
                alloc,
                "{d}, {d}, {d}",
                .{ level, level, level },
            );
            idx += 1;
            level += 10;
            k += 1;
        }

        _.palette_initialized = true;
    }

    /// Remove the first occurrence of `decoration` from active decorations.
    pub fn removeDecoration(*_, decoration: []const u8) {
        let i: usize = 0;
        while (i < _.decorations.items.len) {
            if (std.mem.eql(u8, _.decorations.items[i], decoration)) {
                * = _.decorations.orderedRemove(i);
                return;
            }
            i += 1;
        }
    }

    /// Convert ANSI input into HTML output on this parser instance.
    pub fn toHtml(*_, alloc: std.mem.Allocator, txt: []const u8, options: AnserOptions): ![]u8 {
        const opts = AnserOptions {
            json: false,
            use_classes: options.use_classes,
            remove_empty: options.remove_empty,
            clearLine: std.mem.indexOfScalar(u8, txt, '\r') != null,
        };
        return try _.processText(alloc, txt, opts, true);
    }

    /// Convert ANSI input into structured `AnserJsonEntry` chunks on this parser instance.
    pub fn toJson(*_, alloc: std.mem.Allocator, txt: []const u8, options: AnserOptions): ![]AnserJsonEntry {
        const opts = AnserOptions {
            json: true,
            use_classes: options.use_classes,
            remove_empty: options.remove_empty,
            clearLine: std.mem.indexOfScalar(u8, txt, '\r') != null,
        };
        return try _.processJson(alloc, txt, opts, true);
    }

    /// Convert ANSI input into plain text (stripping ANSI escape sequences).
    pub fn toText(*_, alloc: std.mem.Allocator, txt: []const u8): ![]u8 {
        const opts = AnserOptions {
            json: false,
            use_classes: false,
            remove_empty: false,
            clearLine: std.mem.indexOfScalar(u8, txt, '\r') != null,
        };
        return try _.processText(alloc, txt, opts, false);
    }

    /// Process input text into a concatenated string (HTML when `markup` is true, plain text when false).
    fn processText(*_, alloc: std.mem.Allocator, txt: []const u8, options: AnserOptions, markup: bool): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .{};
        errdefer out.deinit(alloc);

        let it = std.mem.splitSequence(u8, txt, "\x1b[");
        const first_chunk = it.next() orelse "";
        try out.appendSlice(alloc, first_chunk);

        while (chunk := it.next()) {
            const rendered = try _.processChunkHtml(alloc, chunk, options, markup);
            defer alloc.free(rendered);
            try out.appendSlice(alloc, rendered);
        }

        return try out.toOwnedSlice(alloc);
    }

    /// Process input text into an array of `AnserJsonEntry` chunks.
    fn processJson(*_, alloc: std.mem.Allocator, txt: []const u8, options: AnserOptions, markup: bool): ![]AnserJsonEntry {
        let entries: std.ArrayListUnmanaged(AnserJsonEntry) = .{};
        errdefer {
            let k: usize = 0;
            while (k < entries.items.len) {
                entries.items[k].deinit(alloc);
                k += 1;
            }
            entries.deinit(alloc);
        }

        let it = std.mem.splitSequence(u8, txt, "\x1b[");
        const first_chunk = it.next() orelse "";

        let first = AnserJsonEntry {
            content: try alloc.dupe(u8, first_chunk),
            clearLine: options.clearLine,
        };
        if (!options.remove_empty || !first.isEmpty()) {
            try entries.append(alloc, first);
        } else {
            first.deinit(alloc);
        }

        while (chunk := it.next()) {
            let entry = try _.processChunkJson(alloc, chunk, options, markup);
            try applyReverseDecoration(alloc, &entry, options.use_classes);
            if (!options.remove_empty || !entry.isEmpty()) {
                try entries.append(alloc, entry);
            } else {
                entry.deinit(alloc);
            }
        }

        return try entries.toOwnedSlice(alloc);
    }

    /// Process a single CSI-prefixed chunk into an `AnserJsonEntry`.
    pub fn processChunkJson(*_, alloc: std.mem.Allocator, text: []const u8, options: AnserOptions, markup: bool): !AnserJsonEntry {
        const use_classes = options.use_classes;

        let result = AnserJsonEntry {
            content: try alloc.dupe(u8, text),
            clearLine: options.clearLine,
        };
        errdefer result.deinit(alloc);

        const maybe_match = matchCsi(text);
        if (maybe_match == null) return result;
        const m = maybe_match.?;

        alloc.free(result.content);
        result.content = try alloc.dupe(u8, m.rest);

        // We currently support only "SGR" (Select Graphic Rendition).
        if (m.prefix.len != 0 || !std.mem.eql(u8, m.cmd, "m")) {
            return result;
        }

        if (!markup) {
            return result;
        }

        // Split SGR numeric parameters on ';'
        let nums: std.ArrayListUnmanaged([]const u8) = .{};
        defer nums.deinit(alloc);
        let num_it = std.mem.splitScalar(u8, m.params, ';');
        while (part := num_it.next()) {
            try nums.append(alloc, part);
        }

        let idx: usize = 0;
        while (idx < nums.items.len) {
            const num_str = nums.items[idx];
            idx += 1;
            const parsed = jsParseInt(num_str);

            if (parsed == null || parsed.? == 0) {
                try setOptString(alloc, &_.fg, null);
                try setOptString(alloc, &_.bg, null);
                _.decorations.clearRetainingCapacity();
            } else {
                const num = parsed.?;
                if (num == 1) {
                    try _.decorations.append(alloc, "bold");
                } else if (num == 2) {
                    try _.decorations.append(alloc, "dim");
                } else if (num == 3) {
                    try _.decorations.append(alloc, "italic");
                } else if (num == 4) {
                    try _.decorations.append(alloc, "underline");
                } else if (num == 5) {
                    try _.decorations.append(alloc, "blink");
                } else if (num == 7) {
                    try _.decorations.append(alloc, "reverse");
                } else if (num == 8) {
                    try _.decorations.append(alloc, "hidden");
                } else if (num == 9) {
                    try _.decorations.append(alloc, "strikethrough");
                } else if (num == 21) {
                    _.removeDecoration("bold");
                } else if (num == 22) {
                    _.removeDecoration("bold");
                    _.removeDecoration("dim");
                } else if (num == 23) {
                    _.removeDecoration("italic");
                } else if (num == 24) {
                    _.removeDecoration("underline");
                } else if (num == 25) {
                    _.removeDecoration("blink");
                } else if (num == 27) {
                    _.removeDecoration("reverse");
                } else if (num == 28) {
                    _.removeDecoration("hidden");
                } else if (num == 29) {
                    _.removeDecoration("strikethrough");
                } else if (num == 39) {
                    try setOptString(alloc, &_.fg, null);
                } else if (num == 49) {
                    try setOptString(alloc, &_.bg, null);
                } else if (num >= 30 && num < 38) {
                    const entry = ANSI_COLORS[0][@as(usize, @intCast(num - 30))];
                    try setOptString(alloc, &_.fg, if (use_classes) entry.class_name else entry.color);
                } else if (num >= 90 && num < 98) {
                    const entry = ANSI_COLORS[1][@as(usize, @intCast(num - 90))];
                    try setOptString(alloc, &_.fg, if (use_classes) entry.class_name else entry.color);
                } else if (num >= 40 && num < 48) {
                    const entry = ANSI_COLORS[0][@as(usize, @intCast(num - 40))];
                    try setOptString(alloc, &_.bg, if (use_classes) entry.class_name else entry.color);
                } else if (num >= 100 && num < 108) {
                    const entry = ANSI_COLORS[1][@as(usize, @intCast(num - 100))];
                    try setOptString(alloc, &_.bg, if (use_classes) entry.class_name else entry.color);
                } else if (num == 38 || num == 48) {
                    const is_foreground = (num == 38);
                    if (idx < nums.items.len) {
                        const mode = nums.items[idx];
                        idx += 1;
                        if (std.mem.eql(u8, mode, "5") && idx < nums.items.len) {
                            const p_str = nums.items[idx];
                            idx += 1;
                            if (p_val := jsParseInt(p_str)) {
                                if (p_val >= 0 && p_val <= 255) {
                                    const p_idx = @as(usize, @intCast(p_val));
                                    if (!use_classes) {
                                        if (!_.palette_initialized) {
                                            try _.setupPalette(alloc);
                                        }
                                        const pal = _.palette_colors[p_idx].?;
                                        if (is_foreground) {
                                            try setOptString(alloc, &_.fg, pal);
                                        } else {
                                            try setOptString(alloc, &_.bg, pal);
                                        }
                                    } else {
                                        if (p_idx >= 16) {
                                            const klass = try std.fmt.allocPrint(alloc, "ansi-palette-{d}", .{p_idx});
                                            defer alloc.free(klass);
                                            if (is_foreground) {
                                                try setOptString(alloc, &_.fg, klass);
                                            } else {
                                                try setOptString(alloc, &_.bg, klass);
                                            }
                                        } else {
                                            const row: usize = if (p_idx > 7) 1 else 0;
                                            const klass = ANSI_COLORS[row][p_idx % 8].class_name;
                                            if (is_foreground) {
                                                try setOptString(alloc, &_.fg, klass);
                                            } else {
                                                try setOptString(alloc, &_.bg, klass);
                                            }
                                        }
                                    }
                                }
                            }
                        } else if (std.mem.eql(u8, mode, "2") && idx + 3 <= nums.items.len) {
                            const r_opt = jsParseInt(nums.items[idx]);
                            const g_opt = jsParseInt(nums.items[idx + 1]);
                            const b_opt = jsParseInt(nums.items[idx + 2]);
                            idx += 3;
                            if (r_opt != null && g_opt != null && b_opt != null) {
                                const rv = r_opt.?;
                                const gv = g_opt.?;
                                const bv = b_opt.?;
                                if (rv >= 0 && rv <= 255 && gv >= 0 && gv <= 255 && bv >= 0 && bv <= 255) {
                                    const color = try std.fmt.allocPrint(alloc, "{d}, {d}, {d}", .{ rv, gv, bv });
                                    defer alloc.free(color);
                                    if (!use_classes) {
                                        if (is_foreground) {
                                            try setOptString(alloc, &_.fg, color);
                                        } else {
                                            try setOptString(alloc, &_.bg, color);
                                        }
                                    } else {
                                        if (is_foreground) {
                                            try setOptString(alloc, &_.fg, "ansi-truecolor");
                                            try setOptString(alloc, &_.fg_truecolor, color);
                                        } else {
                                            try setOptString(alloc, &_.bg, "ansi-truecolor");
                                            try setOptString(alloc, &_.bg_truecolor, color);
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        if (_.fg == null && _.bg == null && _.decorations.items.len == 0) {
            return result;
        }

        if (s := _.fg) result.fg = try alloc.dupe(u8, s);
        if (s := _.bg) result.bg = try alloc.dupe(u8, s);
        if (s := _.fg_truecolor) result.fg_truecolor = try alloc.dupe(u8, s);
        if (s := _.bg_truecolor) result.bg_truecolor = try alloc.dupe(u8, s);
        for (d of _.decorations.items) {
            try result.decorations.append(alloc, d);
        }
        if (_.decorations.items.len > 0) {
            result.decoration = _.decorations.items[_.decorations.items.len - 1];
        }
        result.was_processed = true;
        return result;
    }

    /// Process a single chunk into an HTML `<span>` (or raw text if unprocessed).
    pub fn processChunkHtml(*_, alloc: std.mem.Allocator, text: []const u8, options: AnserOptions, markup: bool): ![]u8 {
        let jsonChunk = try _.processChunkJson(alloc, text, options, markup);
        defer jsonChunk.deinit(alloc);

        const use_classes = options.use_classes;
        try applyReverseDecoration(alloc, &jsonChunk, use_classes);

        if (jsonChunk.isEmpty()) {
            return try alloc.dupe(u8, "");
        }
        if (!jsonChunk.was_processed) {
            return try alloc.dupe(u8, jsonChunk.content);
        }

        let colors: std.ArrayListUnmanaged([]u8) = .{};
        defer {
            for (c of colors.items) alloc.free(c);
            colors.deinit(alloc);
        }

        let decs: std.ArrayListUnmanaged([]u8) = .{};
        defer {
            for (d of decs.items) alloc.free(d);
            decs.deinit(alloc);
        }

        let text_decs: std.ArrayListUnmanaged([]const u8) = .{};
        defer text_decs.deinit(alloc);

        let data_attrs: std.ArrayListUnmanaged([]u8) = .{};
        defer {
            for (a of data_attrs.items) alloc.free(a);
            data_attrs.deinit(alloc);
        }

        if (jsonChunk.isInverted) {
            try data_attrs.append(alloc, try alloc.dupe(u8, "data-ansi-is-inverted=\"true\""));
        }

        if (fg := jsonChunk.fg) {
            if (use_classes) {
                try colors.append(alloc, try std.fmt.allocPrint(alloc, "{s}-fg", .{fg}));
                if (tc := jsonChunk.fg_truecolor) {
                    const esc = try escapeForHtmlImpl(alloc, tc);
                    defer alloc.free(esc);
                    try data_attrs.append(alloc, try std.fmt.allocPrint(alloc, "data-ansi-truecolor-fg=\"{s}\"", .{esc}));
                }
            } else {
                try colors.append(alloc, try std.fmt.allocPrint(alloc, "color:rgb({s})", .{fg}));
            }
        }

        if (bg := jsonChunk.bg) {
            if (use_classes) {
                try colors.append(alloc, try std.fmt.allocPrint(alloc, "{s}-bg", .{bg}));
                if (tc := jsonChunk.bg_truecolor) {
                    const esc = try escapeForHtmlImpl(alloc, tc);
                    defer alloc.free(esc);
                    try data_attrs.append(alloc, try std.fmt.allocPrint(alloc, "data-ansi-truecolor-bg=\"{s}\"", .{esc}));
                }
            } else {
                try colors.append(alloc, try std.fmt.allocPrint(alloc, "background-color:rgb({s})", .{bg}));
            }
        }

        for (d of jsonChunk.decorations.items) {
            if (use_classes) {
                try decs.append(alloc, try std.fmt.allocPrint(alloc, "ansi-{s}", .{d}));
            } else if (std.mem.eql(u8, d, "bold")) {
                try decs.append(alloc, try alloc.dupe(u8, "font-weight:bold"));
            } else if (std.mem.eql(u8, d, "dim")) {
                try decs.append(alloc, try alloc.dupe(u8, "opacity:0.5"));
            } else if (std.mem.eql(u8, d, "italic")) {
                try decs.append(alloc, try alloc.dupe(u8, "font-style:italic"));
            } else if (std.mem.eql(u8, d, "hidden")) {
                try decs.append(alloc, try alloc.dupe(u8, "visibility:hidden"));
            } else if (std.mem.eql(u8, d, "strikethrough")) {
                try text_decs.append(alloc, "line-through");
            } else {
                try text_decs.append(alloc, d);
            }
        }

        if (text_decs.items.len > 0) {
            let td_buf: std.ArrayListUnmanaged(u8) = .{};
            defer td_buf.deinit(alloc);
            try td_buf.appendSlice(alloc, "text-decoration:");
            let ti: usize = 0;
            while (ti < text_decs.items.len) {
                if (ti > 0) try td_buf.append(alloc, ' ');
                try td_buf.appendSlice(alloc, text_decs.items[ti]);
                ti += 1;
            }
            try decs.append(alloc, try td_buf.toOwnedSlice(alloc));
        }

        let out: std.ArrayListUnmanaged(u8) = .{};
        errdefer out.deinit(alloc);

        if (use_classes) {
            try out.appendSlice(alloc, "<span class=\"");
        } else {
            try out.appendSlice(alloc, "<span style=\"");
        }

        const sep: u8 = if (use_classes) ' ' else ';';
        let first_item = true;
        for (c of colors.items) {
            if (!first_item) try out.append(alloc, sep);
            try out.appendSlice(alloc, c);
            first_item = false;
        }
        for (d of decs.items) {
            if (!first_item) try out.append(alloc, sep);
            try out.appendSlice(alloc, d);
            first_item = false;
        }
        try out.append(alloc, '"');

        for (attr of data_attrs.items) {
            try out.append(alloc, ' ');
            try out.appendSlice(alloc, attr);
        }

        try out.append(alloc, '>');
        try out.appendSlice(alloc, jsonChunk.content);
        try out.appendSlice(alloc, "</span>");

        return try out.toOwnedSlice(alloc);
    }
}

/// Apply the SGR `reverse` decoration by swapping `fg`/`bg` (and truecolor fields)
/// and removing `"reverse"` from `decorations`.
fn applyReverseDecoration(alloc: std.mem.Allocator, entry: *AnserJsonEntry, use_classes: bool): !void {
    let i: usize = 0;
    while (i < entry.decorations.items.len) {
        if (std.mem.eql(u8, entry.decorations.items[i], "reverse")) {
            if (entry.fg == null) {
                const white = ANSI_COLORS[0][7];
                entry.fg = try alloc.dupe(u8, if (use_classes) white.class_name else white.color);
            }
            if (entry.bg == null) {
                const black = ANSI_COLORS[0][0];
                entry.bg = try alloc.dupe(u8, if (use_classes) black.class_name else black.color);
            }
            const tmp_fg = entry.fg;
            entry.fg = entry.bg;
            entry.bg = tmp_fg;

            const tmp_fg_tc = entry.fg_truecolor;
            entry.fg_truecolor = entry.bg_truecolor;
            entry.bg_truecolor = tmp_fg_tc;

            entry.isInverted = true;
            * = entry.decorations.orderedRemove(i);
        } else {
            i += 1;
        }
    }
}

/// Top-level convenience function mirroring `Anser.escapeForHtml(txt)`.
pub fn escapeForHtml(alloc: std.mem.Allocator, txt: []const u8): ![]u8 {
    return try escapeForHtmlImpl(alloc, txt);
}

/// Top-level convenience function mirroring `Anser.linkify(txt)`.
pub fn linkify(alloc: std.mem.Allocator, txt: []const u8): ![]u8 {
    return try linkifyImpl(alloc, txt);
}

/// Top-level convenience function mirroring `Anser.ansiToHtml(txt, options)`.
pub fn ansiToHtml(alloc: std.mem.Allocator, txt: []const u8, options: AnserOptions): ![]u8 {
    return try Anser.ansiToHtml(alloc, txt, options);
}

/// Top-level convenience function mirroring `Anser.ansiToJson(txt, options)`.
pub fn ansiToJson(alloc: std.mem.Allocator, txt: []const u8, options: AnserOptions): ![]AnserJsonEntry {
    return try Anser.ansiToJson(alloc, txt, options);
}

/// Top-level convenience function mirroring `Anser.ansiToText(txt)`.
pub fn ansiToText(alloc: std.mem.Allocator, txt: []const u8): ![]u8 {
    return try Anser.ansiToText(alloc, txt);
}
