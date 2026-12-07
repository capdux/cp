// Source: npm/ansi-html-community@0.0.8 (https://github.com/mahdyar/ansi-html-community, Apache-2.0) | Upstream LOC: 176 -> CP LOC: 194 (110.2%)
const std = @import("std");
import { hasAnsi } from "cap:ansi";
import { isDigit, strEq } from "cap:ascii";

pub struct Colors {
    reset_fg: string = "fff";
    reset_bg: string = "000";
    black: string = "000";
    red: string = "ff0000";
    green: string = "209805";
    yellow: string = "e8bf03";
    blue: string = "0000ff";
    magenta: string = "ff00ff";
    cyan: string = "00ffee";
    lightgrey: string = "f0f0f0";
    darkgrey: string = "888";
}

pub struct ColorOverrides {
    reset_fg: string? = null;
    reset_bg: string? = null;
    black: string? = null;
    red: string? = null;
    green: string? = null;
    yellow: string? = null;
    blue: string? = null;
    magenta: string? = null;
    cyan: string? = null;
    lightgrey: string? = null;
    darkgrey: string? = null;
}

pub const DEFAULT_COLORS: Colors = Colors{};

pub struct AnsiHtml {
    colors: Colors = DEFAULT_COLORS;

    pub static fn init(): AnsiHtml {
        return AnsiHtml{};
    }

    pub fn setColors(*_, overrides: ColorOverrides) {
        let c = DEFAULT_COLORS;
        if (v := overrides.reset_fg) { if (v.len > 0) c.reset_fg = v; }
        if (v := overrides.reset_bg) { if (v.len > 0) c.reset_bg = v; }
        if (v := overrides.black) { if (v.len > 0) c.black = v; }
        if (v := overrides.red) { if (v.len > 0) c.red = v; }
        if (v := overrides.green) { if (v.len > 0) c.green = v; }
        if (v := overrides.yellow) { if (v.len > 0) c.yellow = v; }
        if (v := overrides.blue) { if (v.len > 0) c.blue = v; }
        if (v := overrides.magenta) { if (v.len > 0) c.magenta = v; }
        if (v := overrides.cyan) { if (v.len > 0) c.cyan = v; }
        if (v := overrides.lightgrey) { if (v.len > 0) c.lightgrey = v; }
        if (v := overrides.darkgrey) { if (v.len > 0) c.darkgrey = v; }
        _.colors = c;
    }

    pub fn reset(*_) {
        _.colors = DEFAULT_COLORS;
    }

    fn styleColor(code: u32): string? {
        return switch (code) {
            30, 40 => _.colors.black,
            31, 41 => _.colors.red,
            32, 42 => _.colors.green,
            33, 43 => _.colors.yellow,
            34, 44 => _.colors.blue,
            35, 45 => _.colors.magenta,
            36, 46 => _.colors.cyan,
            37, 47 => _.colors.lightgrey,
            else => null,
        };
    }

    pub fn writeOpenTag(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), seq: string): !bool {
        if (strEq(seq, "1")) { try out.appendSlice(alloc, "<span style=\"font-weight:bold;\">"); return true; }
        if (strEq(seq, "2")) { try out.appendSlice(alloc, "<span style=\"opacity:0.5;\">"); return true; }
        if (strEq(seq, "3")) { try out.appendSlice(alloc, "<i>"); return true; }
        if (strEq(seq, "4")) { try out.appendSlice(alloc, "<u>"); return true; }
        if (strEq(seq, "8")) { try out.appendSlice(alloc, "<span style=\"display:none;\">"); return true; }
        if (strEq(seq, "9")) { try out.appendSlice(alloc, "<del>"); return true; }
        if (strEq(seq, "0")) {
            try out.appendSlice(alloc, "<span style=\"font-weight:normal;opacity:1;color:#");
            try out.appendSlice(alloc, _.colors.reset_fg);
            try out.appendSlice(alloc, ";background:#");
            try out.appendSlice(alloc, _.colors.reset_bg);
            try out.appendSlice(alloc, ";\">");
            return true;
        }
        if (strEq(seq, "7")) {
            try out.appendSlice(alloc, "<span style=\"color:#");
            try out.appendSlice(alloc, _.colors.reset_bg);
            try out.appendSlice(alloc, ";background:#");
            try out.appendSlice(alloc, _.colors.reset_fg);
            try out.appendSlice(alloc, ";\">");
            return true;
        }
        if (strEq(seq, "90")) {
            try out.appendSlice(alloc, "<span style=\"color:#");
            try out.appendSlice(alloc, _.colors.darkgrey);
            try out.appendSlice(alloc, ";\">");
            return true;
        }
        const code = std.fmt.parseInt(u32, seq, 10) catch return false;
        if (color := _.styleColor(code)) {
            if (code >= 30 && code <= 37) {
                try out.appendSlice(alloc, "<span style=\"color:#");
            } else {
                try out.appendSlice(alloc, "<span style=\"background:#");
            }
            try out.appendSlice(alloc, color);
            try out.appendSlice(alloc, ";\">");
            return true;
        }
        return false;
    }

    pub static fn closeTag(seq: string): string? {
        if (strEq(seq, "23")) return "</i>";
        if (strEq(seq, "24")) return "</u>";
        if (strEq(seq, "29")) return "</del>";
        if (strEq(seq, "0") || strEq(seq, "21") || strEq(seq, "22") || strEq(seq, "27") ||
            strEq(seq, "28") || strEq(seq, "39") || strEq(seq, "49"))
        {
            return "</span>";
        }
        return null;
    }

    /// Converts text with ANSI color codes to HTML markup.
    pub fn convert(alloc: std.mem.Allocator, text: string): ![]u8 {
        if (!hasAnsi(text)) return alloc.dupe(u8, text);

        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        let ansi_codes: std.ArrayListUnmanaged(string) = .empty;
        defer ansi_codes.deinit(alloc);

        let i: usize = 0;
        while (i < text.len) {
            if (text[i] == 0x1b && i + 2 < text.len && text[i + 1] == '[') {
                let j: usize = i + 2;
                while (j < text.len && isDigit(text[j])) : (j += 1) {}
                if (j > i + 2 && j < text.len && text[j] == 'm') {
                    const seq = text[i + 2 .. j];
                    const already_open = containsSeq(ansi_codes.items, seq);
                    if (already_open && isOpenSeq(seq)) {
                        * = ansi_codes.pop();
                        try out.appendSlice(alloc, "</span>");
                    } else if (try _.writeOpenTag(alloc, &out, seq)) {
                        try ansi_codes.append(alloc, seq);
                    } else if (ct := AnsiHtml.closeTag(seq)) {
                        * = ansi_codes.pop();
                        try out.appendSlice(alloc, ct);
                    }
                    i = j + 1;
                    continue;
                }
            }
            try out.append(alloc, text[i]);
            i += 1;
        }

        for (k of 0..ansi_codes.items.len) {
            * = k;
            try out.appendSlice(alloc, "</span>");
        }
        return out.toOwnedSlice(alloc);
    }
}

fn containsSeq(items: []const string, seq: string): bool {
    for (i of 0..items.len) {
        if (strEq(items[i], seq)) return true;
    }
    return false;
}

fn isOpenSeq(seq: string): bool {
    if (strEq(seq, "0") || strEq(seq, "1") || strEq(seq, "2") || strEq(seq, "3") ||
        strEq(seq, "4") || strEq(seq, "7") || strEq(seq, "8") || strEq(seq, "9") || strEq(seq, "90"))
    {
        return true;
    }
    const code = std.fmt.parseInt(u32, seq, 10) catch return false;
    return (code >= 30 && code <= 37) || (code >= 40 && code <= 47);
}

pub fn ansiHtml(alloc: std.mem.Allocator, text: string): ![]u8 {
    const conv = AnsiHtml.init();
    return conv.convert(alloc, text);
}
