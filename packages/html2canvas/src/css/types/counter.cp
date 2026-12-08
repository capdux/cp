// CSS Counter Styles & Counter State (port of css/types/functions/counter.ts)
const std = @import("std");
import { appendCodePointUtf8 } from "../syntax/tokenizer.cp";

pub enum ListStyleType {
    None,
    Disc,
    Circle,
    Square,
    Decimal,
    CjkDecimal,
    DecimalLeadingZero,
    LowerRoman,
    UpperRoman,
    LowerGreek,
    LowerAlpha,
    UpperAlpha,
    ArabicIndic,
    Armenian,
    Bengali,
    Cambodian,
    CjkEarthlyBranch,
    CjkHeavenlyStem,
    CjkIdeographic,
    Devanagari,
    EthiopicNumeric,
    Georgian,
    Gujarati,
    Gurmukhi,
    Hebrew,
    Hiragana,
    HiraganaIroha,
    JapaneseFormal,
    JapaneseInformal,
    Kannada,
    Katakana,
    KatakanaIroha,
    Khmer,
    KoreanHangulFormal,
    KoreanHanjaFormal,
    KoreanHanjaInformal,
    Lao,
    LowerArmenian,
    Malayalam,
    Mongolian,
    Myanmar,
    Oriya,
    Persian,
    SimpChineseFormal,
    SimpChineseInformal,
    Tamil,
    Telugu,
    Thai,
    Tibetan,
    TradChineseFormal,
    TradChineseInformal,
    UpperArmenian,
    DisclosureOpen,
    DisclosureClosed,
}

fn createNumericCounter(alloc: std.mem.Allocator, value: i32, zero_cp: u32, min_digits: usize): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let neg = value < 0;
    let v: u32 = if (neg) (-value) as u32 else value as u32;
    let digits = std.ArrayListUnmanaged(u32).empty;
    defer digits.deinit(alloc);
    if (v == 0) {
        try digits.append(alloc, 0);
    } else {
        while (v > 0) {
            try digits.append(alloc, v % 10);
            v = v / 10;
        }
    }
    if (neg) {
        try out.append(alloc, '-');
    }
    let pad = if (digits.items.len < min_digits) min_digits - digits.items.len else 0;
    let p: usize = 0;
    while (p < pad) {
        try appendCodePointUtf8(alloc, &out, zero_cp);
        p += 1;
    }
    let idx: usize = digits.items.len;
    while (idx > 0) {
        idx -= 1;
        try appendCodePointUtf8(alloc, &out, zero_cp + digits.items[idx]);
    }
    return try out.toOwnedSlice(alloc);
}

fn createAlphabeticCounter(alloc: std.mem.Allocator, value: i32, alphabet: []const u32): ![]u8 {
    if (value <= 0 || alphabet.len == 0) {
        return try createNumericCounter(alloc, value, '0', 1);
    }
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let chars = std.ArrayListUnmanaged(u32).empty;
    defer chars.deinit(alloc);

    let n: u32 = value as u32;
    const base: u32 = alphabet.len as u32;
    while (n > 0) {
        n -= 1;
        const rem: usize = (n % base) as usize;
        try chars.append(alloc, alphabet[rem]);
        n = n / base;
    }
    let i: usize = chars.items.len;
    while (i > 0) {
        i -= 1;
        try appendCodePointUtf8(alloc, &out, chars.items[i]);
    }
    return try out.toOwnedSlice(alloc);
}

struct AdditiveSymbol {
    value: i32,
    glyph: []const u8,
}

const UPPER_ROMAN_SYMBOLS: [13]AdditiveSymbol = [
    AdditiveSymbol { value: 1000, glyph: "M" },
    AdditiveSymbol { value: 900, glyph: "CM" },
    AdditiveSymbol { value: 500, glyph: "D" },
    AdditiveSymbol { value: 400, glyph: "CD" },
    AdditiveSymbol { value: 100, glyph: "C" },
    AdditiveSymbol { value: 90, glyph: "XC" },
    AdditiveSymbol { value: 50, glyph: "L" },
    AdditiveSymbol { value: 40, glyph: "XL" },
    AdditiveSymbol { value: 10, glyph: "X" },
    AdditiveSymbol { value: 9, glyph: "IX" },
    AdditiveSymbol { value: 5, glyph: "V" },
    AdditiveSymbol { value: 4, glyph: "IV" },
    AdditiveSymbol { value: 1, glyph: "I" },
];

const LOWER_ROMAN_SYMBOLS: [13]AdditiveSymbol = [
    AdditiveSymbol { value: 1000, glyph: "m" },
    AdditiveSymbol { value: 900, glyph: "cm" },
    AdditiveSymbol { value: 500, glyph: "d" },
    AdditiveSymbol { value: 400, glyph: "cd" },
    AdditiveSymbol { value: 100, glyph: "c" },
    AdditiveSymbol { value: 90, glyph: "xc" },
    AdditiveSymbol { value: 50, glyph: "l" },
    AdditiveSymbol { value: 40, glyph: "xl" },
    AdditiveSymbol { value: 10, glyph: "x" },
    AdditiveSymbol { value: 9, glyph: "ix" },
    AdditiveSymbol { value: 5, glyph: "v" },
    AdditiveSymbol { value: 4, glyph: "iv" },
    AdditiveSymbol { value: 1, glyph: "i" },
];

fn createAdditiveCounter(alloc: std.mem.Allocator, value: i32, min_val: i32, max_val: i32, symbols: []const AdditiveSymbol): ![]u8 {
    if (value < min_val || value > max_val) {
        return try createNumericCounter(alloc, value, '0', 1);
    }
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let rem = value;
    for (sym of symbols) {
        while (rem >= sym.value) {
            try out.appendSlice(alloc, sym.glyph);
            rem -= sym.value;
        }
    }
    return try out.toOwnedSlice(alloc);
}

const LOWER_ALPHA: [26]u32 = [
    'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm',
    'n', 'o', 'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'y', 'z',
];

const UPPER_ALPHA: [26]u32 = [
    'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M',
    'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z',
];

const LOWER_GREEK: [24]u32 = [
    0x03B1, 0x03B2, 0x03B3, 0x03B4, 0x03B5, 0x03B6, 0x03B7, 0x03B8,
    0x03B9, 0x03BA, 0x03BB, 0x03BC, 0x03BD, 0x03BE, 0x03BF, 0x03C0,
    0x03C1, 0x03C3, 0x03C4, 0x03C5, 0x03C6, 0x03C7, 0x03C8, 0x03C9,
];

const CJK_DECIMAL_DIGITS: [10]u32 = [
    0x3007, 0x4E00, 0x4E8C, 0x4E09, 0x56DB, 0x4E94, 0x516D, 0x4E03, 0x516B, 0x4E5D,
];

const CJK_EARTHLY_BRANCH: [12]u32 = [
    0x5B50, 0x4E11, 0x5BC5, 0x536F, 0x8FB0, 0x5DF3, 0x5348, 0x672A, 0x7533, 0x9149, 0x620C, 0x4EA5,
];

const CJK_HEAVENLY_STEM: [10]u32 = [
    0x7532, 0x4E59, 0x4E19, 0x4E01, 0x620A, 0x5DF1, 0x5E9A, 0x8F9B, 0x58EC, 0x7678,
];

fn createCjkDecimal(alloc: std.mem.Allocator, value: i32): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let neg = value < 0;
    let v: u32 = if (neg) (-value) as u32 else value as u32;
    let digits = std.ArrayListUnmanaged(u32).empty;
    defer digits.deinit(alloc);
    if (v == 0) {
        try digits.append(alloc, 0);
    } else {
        while (v > 0) {
            try digits.append(alloc, v % 10);
            v = v / 10;
        }
    }
    if (neg) try out.append(alloc, '-');
    let idx = digits.items.len;
    while (idx > 0) {
        idx -= 1;
        try appendCodePointUtf8(alloc, &out, CJK_DECIMAL_DIGITS[digits.items[idx]]);
    }
    return try out.toOwnedSlice(alloc);
}

fn createFixedCounter(alloc: std.mem.Allocator, value: i32, table: []const u32): ![]u8 {
    if (value >= 1 && (value as usize) <= table.len) {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        try appendCodePointUtf8(alloc, &out, table[(value - 1) as usize]);
        return try out.toOwnedSlice(alloc);
    }
    return try createNumericCounter(alloc, value, '0', 1);
}

pub fn createCounterText(alloc: std.mem.Allocator, value: i32, style: ListStyleType, append_suffix: bool): ![]u8 {
    const body = switch (style) {
        ListStyleType.None => try alloc.dupe(u8, ""),
        ListStyleType.Disc => try alloc.dupe(u8, "\xE2\x80\xA2"),
        ListStyleType.Circle => try alloc.dupe(u8, "\xE2\x97\xA6"),
        ListStyleType.Square => try alloc.dupe(u8, "\xE2\x97\xBE"),
        ListStyleType.DisclosureOpen => try alloc.dupe(u8, "\xE2\x96\xBE"),
        ListStyleType.DisclosureClosed => try alloc.dupe(u8, "\xE2\x96\xB8"),
        ListStyleType.DecimalLeadingZero => try createNumericCounter(alloc, value, '0', 2),
        ListStyleType.LowerAlpha => try createAlphabeticCounter(alloc, value, &LOWER_ALPHA),
        ListStyleType.UpperAlpha => try createAlphabeticCounter(alloc, value, &UPPER_ALPHA),
        ListStyleType.LowerGreek => try createAlphabeticCounter(alloc, value, &LOWER_GREEK),
        ListStyleType.UpperRoman => try createAdditiveCounter(alloc, value, 1, 3999, &UPPER_ROMAN_SYMBOLS),
        ListStyleType.LowerRoman => try createAdditiveCounter(alloc, value, 1, 3999, &LOWER_ROMAN_SYMBOLS),
        ListStyleType.CjkDecimal => try createCjkDecimal(alloc, value),
        ListStyleType.CjkEarthlyBranch => try createFixedCounter(alloc, value, &CJK_EARTHLY_BRANCH),
        ListStyleType.CjkHeavenlyStem => try createFixedCounter(alloc, value, &CJK_HEAVENLY_STEM),
        ListStyleType.ArabicIndic => try createNumericCounter(alloc, value, 0x0660, 1),
        ListStyleType.Bengali => try createNumericCounter(alloc, value, 0x09E6, 1),
        ListStyleType.Devanagari => try createNumericCounter(alloc, value, 0x0966, 1),
        ListStyleType.Gujarati => try createNumericCounter(alloc, value, 0x0AE6, 1),
        ListStyleType.Gurmukhi => try createNumericCounter(alloc, value, 0x0A66, 1),
        ListStyleType.Kannada => try createNumericCounter(alloc, value, 0x0CE6, 1),
        ListStyleType.Khmer, ListStyleType.Cambodian => try createNumericCounter(alloc, value, 0x17E0, 1),
        ListStyleType.Lao => try createNumericCounter(alloc, value, 0x0ED0, 1),
        ListStyleType.Malayalam => try createNumericCounter(alloc, value, 0x0D66, 1),
        ListStyleType.Mongolian => try createNumericCounter(alloc, value, 0x1810, 1),
        ListStyleType.Myanmar => try createNumericCounter(alloc, value, 0x1040, 1),
        ListStyleType.Oriya => try createNumericCounter(alloc, value, 0x0B66, 1),
        ListStyleType.Persian => try createNumericCounter(alloc, value, 0x06F0, 1),
        ListStyleType.Tamil => try createNumericCounter(alloc, value, 0x0BE6, 1),
        ListStyleType.Telugu => try createNumericCounter(alloc, value, 0x0C66, 1),
        ListStyleType.Thai => try createNumericCounter(alloc, value, 0x0E50, 1),
        ListStyleType.Tibetan => try createNumericCounter(alloc, value, 0x0F20, 1),
        else => try createNumericCounter(alloc, value, '0', 1),
    };
    if (!append_suffix || style == ListStyleType.None) {
        return body;
    }
    defer alloc.free(body);
    const suffix = switch (style) {
        ListStyleType.Disc, ListStyleType.Circle, ListStyleType.Square, ListStyleType.DisclosureOpen, ListStyleType.DisclosureClosed => " ",
        ListStyleType.CjkDecimal, ListStyleType.CjkEarthlyBranch, ListStyleType.CjkHeavenlyStem, ListStyleType.CjkIdeographic => "\xE3\x80\x81",
        else => ". ",
    };
    return try std.fmt.allocPrint(alloc, "{s}{s}", .{ body, suffix });
}

pub struct CounterEntry {
    pub name: []const u8,
    pub values: std.ArrayListUnmanaged(i32),
}

pub struct CounterState {
    pub entries: std.ArrayListUnmanaged(CounterEntry),
    pub alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator): CounterState {
        return CounterState {
            entries: std.ArrayListUnmanaged(CounterEntry).empty,
            alloc: alloc,
        };
    }

    pub fn deinit(*_) {
        for (e of _.entries.items) {
            _.alloc.free(e.name);
            let mut_vals = e.values;
            mut_vals.deinit(_.alloc);
        }
        _.entries.deinit(_.alloc);
    }

    fn findIndex(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].name, name)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn reset(*_, name: []const u8, value: i32): !void {
        if (idx := _.findIndex(name)) {
            try _.entries.items[idx].values.append(_.alloc, value);
            return;
        }
        let vals = std.ArrayListUnmanaged(i32).empty;
        errdefer vals.deinit(_.alloc);
        try vals.append(_.alloc, value);
        const name_copy = try _.alloc.dupe(u8, name);
        errdefer _.alloc.free(name_copy);
        try _.entries.append(_.alloc, CounterEntry { name: name_copy, values: vals });
    }

    pub fn increment(*_, name: []const u8, delta: i32): !void {
        if (idx := _.findIndex(name)) {
            const len = _.entries.items[idx].values.items.len;
            if (len > 0) {
                _.entries.items[idx].values.items[len - 1] += delta;
            } else {
                try _.entries.items[idx].values.append(_.alloc, delta);
            }
            return;
        }
        try _.reset(name, delta);
    }

    pub fn pop(*_, name: []const u8) {
        if (idx := _.findIndex(name)) {
            if (_.entries.items[idx].values.items.len > 0) {
                * = _.entries.items[idx].values.pop();
            }
        }
    }

    pub fn getCounterValue(name: []const u8): i32 {
        if (idx := _.findIndex(name)) {
            const len = _.entries.items[idx].values.items.len;
            if (len > 0) {
                return _.entries.items[idx].values.items[len - 1];
            }
        }
        return 0;
    }

    pub fn formatCounter(alloc: std.mem.Allocator, name: []const u8, style: ListStyleType): ![]u8 {
        return try createCounterText(alloc, _.getCounterValue(name), style, false);
    }

    pub fn formatCounters(alloc: std.mem.Allocator, name: []const u8, separator: []const u8, style: ListStyleType): ![]u8 {
        if (idx := _.findIndex(name)) {
            const vals = _.entries.items[idx].values.items;
            let out = std.ArrayListUnmanaged(u8).empty;
            errdefer out.deinit(alloc);
            let i: usize = 0;
            while (i < vals.len) {
                if (i > 0) {
                    try out.appendSlice(alloc, separator);
                }
                const part = try createCounterText(alloc, vals[i], style, false);
                defer alloc.free(part);
                try out.appendSlice(alloc, part);
                i += 1;
            }
            return try out.toOwnedSlice(alloc);
        }
        return try alloc.dupe(u8, "");
    }
}
