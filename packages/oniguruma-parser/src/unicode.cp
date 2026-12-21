import { isAscii, isAlpha, isDigit } from "cap:ascii";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub struct UnicodePropertyAlias { alias: []const u8, canonical: []const u8 }

pub const POSIX_CLASSES: [14][]const u8 = [
    "alnum", "alpha", "ascii", "blank", "cntrl", "digit", "graph",
    "lower", "print", "punct", "space", "upper", "word", "xdigit",
];

pub const UNICODE_ALIASES: [36]UnicodePropertyAlias = [
    UnicodePropertyAlias{ alias: "l", canonical: "Letter" }, UnicodePropertyAlias{ alias: "lu", canonical: "Uppercase_Letter" },
    UnicodePropertyAlias{ alias: "ll", canonical: "Lowercase_Letter" }, UnicodePropertyAlias{ alias: "lt", canonical: "Titlecase_Letter" },
    UnicodePropertyAlias{ alias: "lm", canonical: "Modifier_Letter" }, UnicodePropertyAlias{ alias: "lo", canonical: "Other_Letter" },
    UnicodePropertyAlias{ alias: "m", canonical: "Mark" }, UnicodePropertyAlias{ alias: "mn", canonical: "Nonspacing_Mark" },
    UnicodePropertyAlias{ alias: "mc", canonical: "Spacing_Mark" }, UnicodePropertyAlias{ alias: "me", canonical: "Enclosing_Mark" },
    UnicodePropertyAlias{ alias: "n", canonical: "Number" }, UnicodePropertyAlias{ alias: "nd", canonical: "Decimal_Number" },
    UnicodePropertyAlias{ alias: "nl", canonical: "Letter_Number" }, UnicodePropertyAlias{ alias: "no", canonical: "Other_Number" },
    UnicodePropertyAlias{ alias: "p", canonical: "Punctuation" }, UnicodePropertyAlias{ alias: "pc", canonical: "Connector_Punctuation" },
    UnicodePropertyAlias{ alias: "pd", canonical: "Dash_Punctuation" }, UnicodePropertyAlias{ alias: "ps", canonical: "Open_Punctuation" },
    UnicodePropertyAlias{ alias: "pe", canonical: "Close_Punctuation" }, UnicodePropertyAlias{ alias: "pi", canonical: "Initial_Punctuation" },
    UnicodePropertyAlias{ alias: "pf", canonical: "Final_Punctuation" }, UnicodePropertyAlias{ alias: "po", canonical: "Other_Punctuation" },
    UnicodePropertyAlias{ alias: "s", canonical: "Symbol" }, UnicodePropertyAlias{ alias: "sm", canonical: "Math_Symbol" },
    UnicodePropertyAlias{ alias: "sc", canonical: "Currency_Symbol" }, UnicodePropertyAlias{ alias: "sk", canonical: "Modifier_Symbol" },
    UnicodePropertyAlias{ alias: "so", canonical: "Other_Symbol" }, UnicodePropertyAlias{ alias: "z", canonical: "Separator" },
    UnicodePropertyAlias{ alias: "zs", canonical: "Space_Separator" }, UnicodePropertyAlias{ alias: "zl", canonical: "Line_Separator" },
    UnicodePropertyAlias{ alias: "zp", canonical: "Paragraph_Separator" }, UnicodePropertyAlias{ alias: "c", canonical: "Other" },
    UnicodePropertyAlias{ alias: "cc", canonical: "Control" }, UnicodePropertyAlias{ alias: "cf", canonical: "Format" },
    UnicodePropertyAlias{ alias: "cs", canonical: "Surrogate" }, UnicodePropertyAlias{ alias: "co", canonical: "Private_Use" },
];

pub fn isPosixClass(name: []const u8): bool {
    for (p of POSIX_CLASSES) {
        if (std.mem.eql(u8, p, name)) return true;
    }
    return false;
}

pub fn slugifyUnicodeName(alloc: std.mem.Allocator, name: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    for (ch of name) {
        if (ch == '_' || ch == '-' || ch == ' ') continue;
        try out.appendByte(if (ch >= 'A' && ch <= 'Z') ch + 32 else ch);
    }
    return out.toOwnedSlice();
}

pub fn resolveUnicodePropertyAlias(alloc: std.mem.Allocator, name: []const u8): ![]const u8 {
    if (!isAscii(name)) return name;
    const slug = try slugifyUnicodeName(alloc, name);
    defer { unsafe { alloc.free(slug); } }
    for (entry of UNICODE_ALIASES) {
        if (std.mem.eql(u8, entry.alias, slug)) return entry.canonical;
    }
    return name;
}

pub fn shortenUnicodeProperty(alloc: std.mem.Allocator, name: []const u8): ![]const u8 {
    if (!isAscii(name)) return name;
    const slug = try slugifyUnicodeName(alloc, name);
    defer { unsafe { alloc.free(slug); } }
    for (entry of UNICODE_ALIASES) {
        const canon_slug = try slugifyUnicodeName(alloc, entry.canonical);
        defer { unsafe { alloc.free(canon_slug); } }
        if (std.mem.eql(u8, canon_slug, slug)) return entry.alias;
    }
    return name;
}

pub fn isHexDigit(b: u8): bool { return isDigit(b) || (b >= 'a' && b <= 'f') || (b >= 'A' && b <= 'F'); }
pub fn onigHexVal(b: u8): u32 {
    if (b >= '0' && b <= '9') return u32(b - '0');
    if (b >= 'a' && b <= 'f') return u32(b - 'a' + 10);
    if (b >= 'A' && b <= 'F') return u32(b - 'A' + 10);
    return 0;
}
pub fn isWordByte(b: u8): bool { return isAlpha(b) || isDigit(b) || b == '_'; }
