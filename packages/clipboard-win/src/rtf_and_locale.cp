// clipboard_win::rtf_and_locale — Rich Text Format (CF_RTF) codec and Windows LCID/CodePage mapping
const std = @import("std");
import { ClipboardError } from "./types.cp";

/// Common Windows Locale Identifiers (LCID) used in `CF_LOCALE`.
pub const LCID_EN_US: u32 = 0x0409;
pub const LCID_EN_GB: u32 = 0x0809;
pub const LCID_ZH_CN: u32 = 0x0804;
pub const LCID_ZH_TW: u32 = 0x0404;
pub const LCID_JA_JP: u32 = 0x0411;
pub const LCID_KO_KR: u32 = 0x0412;
pub const LCID_DE_DE: u32 = 0x0407;
pub const LCID_FR_FR: u32 = 0x040C;
pub const LCID_ES_ES: u32 = 0x0C0A;
pub const LCID_RU_RU: u32 = 0x0419;

/// Common Windows ANSI/OEM/Unicode code page identifiers.
pub const CP_ACP: u32 = 0;
pub const CP_OEMCP: u32 = 1;
pub const CP_SHIFT_JIS: u32 = 932;
pub const CP_GBK: u32 = 936;
pub const CP_EUC_KR: u32 = 949;
pub const CP_BIG5: u32 = 950;
pub const CP_WINDOWS_1251: u32 = 1251;
pub const CP_WINDOWS_1252: u32 = 1252;
pub const CP_UTF8: u32 = 65001;

/// Metadata describing a Windows locale and its associated ANSI code page.
pub struct LocaleInfo {
    pub lcid: u32,
    pub tag: []const u8,
    pub ansi_codepage: u32,

    pub static fn fromLcid(lcid: u32): LocaleInfo {
        return switch (lcid) {
            LCID_EN_US => .{ .lcid = lcid, .tag = "en-US", .ansi_codepage = CP_WINDOWS_1252 },
            LCID_EN_GB => .{ .lcid = lcid, .tag = "en-GB", .ansi_codepage = CP_WINDOWS_1252 },
            LCID_ZH_CN => .{ .lcid = lcid, .tag = "zh-CN", .ansi_codepage = CP_GBK },
            LCID_ZH_TW => .{ .lcid = lcid, .tag = "zh-TW", .ansi_codepage = CP_BIG5 },
            LCID_JA_JP => .{ .lcid = lcid, .tag = "ja-JP", .ansi_codepage = CP_SHIFT_JIS },
            LCID_KO_KR => .{ .lcid = lcid, .tag = "ko-KR", .ansi_codepage = CP_EUC_KR },
            LCID_DE_DE => .{ .lcid = lcid, .tag = "de-DE", .ansi_codepage = CP_WINDOWS_1252 },
            LCID_FR_FR => .{ .lcid = lcid, .tag = "fr-FR", .ansi_codepage = CP_WINDOWS_1252 },
            LCID_ES_ES => .{ .lcid = lcid, .tag = "es-ES", .ansi_codepage = CP_WINDOWS_1252 },
            LCID_RU_RU => .{ .lcid = lcid, .tag = "ru-RU", .ansi_codepage = CP_WINDOWS_1251 },
            else => .{ .lcid = lcid, .tag = "und", .ansi_codepage = CP_UTF8 },
        };
    }

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(allocator, "{s} (LCID=0x{x:0>4}, CP={d})", .{ _.tag, _.lcid, _.ansi_codepage });
    }
}

/// Check whether a byte slice starts with a valid RTF header (`{\rtf`).
pub fn isValidRtf(data: []const u8): bool {
    return std.mem.startsWith(u8, data, "{\\rtf");
}

/// Encode plain UTF-8 text into a minimal Windows `"Rich Text Format"` (`CF_RTF`) document.
pub fn encodeRtfPlainText(allocator: std.mem.Allocator, text: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, "{\\rtf1\\ansi\\ansicpg1252\\deff0\\nouicompat ");
    let view = std.unicode.Utf8View.init(text) catch return ClipboardError.InvalidUtf8;
    let it = view.iterator();
    while (cp := it.nextCodepoint()) {
        if (cp == '\\') {
            try out.appendSlice(allocator, "\\\\");
        } else if (cp == '{') {
            try out.appendSlice(allocator, "\\{");
        } else if (cp == '}') {
            try out.appendSlice(allocator, "\\}");
        } else if (cp == '\n') {
            try out.appendSlice(allocator, "\\par\n");
        } else if (cp == '\r') {
            continue;
        } else if (cp == '\t') {
            try out.appendSlice(allocator, "\\tab ");
        } else if (cp >= 0x20 and cp <= 0x7E) {
            try out.append(allocator, @intCast(cp));
        } else if (cp <= 0xFFFF) {
            const signed_cp: i32 = if (cp > 32767) @as(i32, @intCast(cp)) - 65536 else @intCast(cp);
            const esc = try std.fmt.allocPrint(allocator, "\\u{d}?", .{signed_cp});
            defer allocator.free(esc);
            try out.appendSlice(allocator, esc);
        } else {
            // Surrogate pair for supplementary Unicode code points
            const adj = cp - 0x10000;
            const hi: i32 = @as(i32, @intCast(0xD800 + (adj >> 10))) - 65536;
            const lo: i32 = @as(i32, @intCast(0xDC00 + (adj & 0x3FF))) - 65536;
            const esc = try std.fmt.allocPrint(allocator, "\\u{d}?\\u{d}?", .{ hi, lo });
            defer allocator.free(esc);
            try out.appendSlice(allocator, esc);
        }
    }
    try out.append(allocator, '}');
    return try out.toOwnedSlice(allocator);
}

/// Extract readable plain text from a simple RTF document by stripping control words and group braces.
pub fn extractRtfPlainText(allocator: std.mem.Allocator, rtf: []const u8): ![]u8 {
    if (!isValidRtf(rtf)) return ClipboardError.InvalidData;
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < rtf.len) {
        const c = rtf[i];
        if (c == '{' or c == '}' or c == '\r' or c == '\n') {
            i += 1;
        } else if (c == '\\' and i + 1 < rtf.len) {
            const next = rtf[i + 1];
            if (next == '\\' or next == '{' or next == '}') {
                try out.append(allocator, next);
                i += 2;
            } else if (std.ascii.isAlphabetic(next)) {
                const start_w = i + 1;
                let end_w = start_w;
                while (end_w < rtf.len and std.ascii.isAlphabetic(rtf[end_w])) : (end_w += 1) {}
                const word = rtf[start_w..end_w];
                // Skip optional numeric parameter
                let p = end_w;
                if (p < rtf.len and rtf[p] == '-') p += 1;
                while (p < rtf.len and std.ascii.isDigit(rtf[p])) : (p += 1) {}
                if (p < rtf.len and rtf[p] == ' ') p += 1;

                if (std.mem.eql(u8, word, "par")) {
                    try out.append(allocator, '\n');
                } else if (std.mem.eql(u8, word, "tab")) {
                    try out.append(allocator, '\t');
                }
                i = p;
            } else {
                i += 2;
            }
        } else {
            try out.append(allocator, c);
            i += 1;
        }
    }
    return try out.toOwnedSlice(allocator);
}
