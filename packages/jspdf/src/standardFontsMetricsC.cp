// Pure CP port of jsPDF 4.2.1 AFM Standard-14 font descriptors, PDFDocEncoding, StandardEncoding, Adobe Glyph List subset, and metrics codec.
const std = @import("std");
import { JsPdfError } from "./types.cp";

/// Complete Adobe Font Metrics (AFM) header descriptor for a Standard 14 PDF font.
pub struct StandardFontAfmDescriptor {
    postscript_name: []const u8,
    full_name: []const u8,
    family_name: []const u8,
    weight: []const u8,
    italic_angle: f64,
    is_fixed_pitch: bool,
    underline_position: i16,
    underline_thickness: i16,
    bbox: [4]i16,
    cap_height: i16,
    x_height: i16,
    ascender: i16,
    descender: i16,
    std_hw: i16,
    std_vw: i16,
    flags: u32,
}

/// Official Adobe AFM descriptors for all 14 Standard PDF Type1 fonts.
pub const STANDARD_14_AFM_DESCRIPTORS: [14]StandardFontAfmDescriptor = [
    .{
        .postscript_name = "Helvetica",
        .full_name = "Helvetica",
        .family_name = "Helvetica",
        .weight = "Medium",
        .italic_angle = 0.0,
        .is_fixed_pitch = false,
        .underline_position = -100,
        .underline_thickness = 50,
        .bbox = [ -166, -225, 1000, 931 ],
        .cap_height = 718,
        .x_height = 523,
        .ascender = 718,
        .descender = -207,
        .std_hw = 76,
        .std_vw = 88,
        .flags = 32,
    },
    .{
        .postscript_name = "Helvetica-Bold",
        .full_name = "Helvetica Bold",
        .family_name = "Helvetica",
        .weight = "Bold",
        .italic_angle = 0.0,
        .is_fixed_pitch = false,
        .underline_position = -100,
        .underline_thickness = 50,
        .bbox = [ -170, -228, 1003, 962 ],
        .cap_height = 718,
        .x_height = 532,
        .ascender = 718,
        .descender = -207,
        .std_hw = 118,
        .std_vw = 140,
        .flags = 262176,
    },
    .{
        .postscript_name = "Helvetica-Oblique",
        .full_name = "Helvetica Oblique",
        .family_name = "Helvetica",
        .weight = "Medium",
        .italic_angle = -12.0,
        .is_fixed_pitch = false,
        .underline_position = -100,
        .underline_thickness = 50,
        .bbox = [ -170, -225, 1116, 931 ],
        .cap_height = 718,
        .x_height = 523,
        .ascender = 718,
        .descender = -207,
        .std_hw = 76,
        .std_vw = 88,
        .flags = 96,
    },
    .{
        .postscript_name = "Helvetica-BoldOblique",
        .full_name = "Helvetica Bold Oblique",
        .family_name = "Helvetica",
        .weight = "Bold",
        .italic_angle = -12.0,
        .is_fixed_pitch = false,
        .underline_position = -100,
        .underline_thickness = 50,
        .bbox = [ -174, -228, 1114, 962 ],
        .cap_height = 718,
        .x_height = 532,
        .ascender = 718,
        .descender = -207,
        .std_hw = 118,
        .std_vw = 140,
        .flags = 262240,
    },
    .{
        .postscript_name = "Times-Roman",
        .full_name = "Times Roman",
        .family_name = "Times",
        .weight = "Roman",
        .italic_angle = 0.0,
        .is_fixed_pitch = false,
        .underline_position = -100,
        .underline_thickness = 50,
        .bbox = [ -168, -218, 1000, 898 ],
        .cap_height = 662,
        .x_height = 450,
        .ascender = 683,
        .descender = -217,
        .std_hw = 28,
        .std_vw = 84,
        .flags = 34,
    },
    .{
        .postscript_name = "Times-Bold",
        .full_name = "Times Bold",
        .family_name = "Times",
        .weight = "Bold",
        .italic_angle = 0.0,
        .is_fixed_pitch = false,
        .underline_position = -100,
        .underline_thickness = 50,
        .bbox = [ -168, -218, 1000, 935 ],
        .cap_height = 676,
        .x_height = 461,
        .ascender = 683,
        .descender = -217,
        .std_hw = 44,
        .std_vw = 139,
        .flags = 262178,
    },
    .{
        .postscript_name = "Times-Italic",
        .full_name = "Times Italic",
        .family_name = "Times",
        .weight = "Roman",
        .italic_angle = -15.5,
        .is_fixed_pitch = false,
        .underline_position = -100,
        .underline_thickness = 50,
        .bbox = [ -169, -217, 1010, 883 ],
        .cap_height = 653,
        .x_height = 441,
        .ascender = 683,
        .descender = -217,
        .std_hw = 32,
        .std_vw = 76,
        .flags = 98,
    },
    .{
        .postscript_name = "Times-BoldItalic",
        .full_name = "Times Bold Italic",
        .family_name = "Times",
        .weight = "Bold",
        .italic_angle = -15.0,
        .is_fixed_pitch = false,
        .underline_position = -100,
        .underline_thickness = 50,
        .bbox = [ -200, -218, 996, 921 ],
        .cap_height = 669,
        .x_height = 462,
        .ascender = 683,
        .descender = -217,
        .std_hw = 42,
        .std_vw = 121,
        .flags = 262242,
    },
    .{
        .postscript_name = "Courier",
        .full_name = "Courier",
        .family_name = "Courier",
        .weight = "Medium",
        .italic_angle = 0.0,
        .is_fixed_pitch = true,
        .underline_position = -100,
        .underline_thickness = 50,
        .bbox = [ -23, -250, 715, 805 ],
        .cap_height = 562,
        .x_height = 426,
        .ascender = 629,
        .descender = -157,
        .std_hw = 51,
        .std_vw = 51,
        .flags = 33,
    },
    .{
        .postscript_name = "Courier-Bold",
        .full_name = "Courier Bold",
        .family_name = "Courier",
        .weight = "Bold",
        .italic_angle = 0.0,
        .is_fixed_pitch = true,
        .underline_position = -100,
        .underline_thickness = 50,
        .bbox = [ -113, -250, 749, 801 ],
        .cap_height = 562,
        .x_height = 439,
        .ascender = 629,
        .descender = -157,
        .std_hw = 84,
        .std_vw = 106,
        .flags = 262177,
    },
    .{
        .postscript_name = "Courier-Oblique",
        .full_name = "Courier Oblique",
        .family_name = "Courier",
        .weight = "Medium",
        .italic_angle = -12.0,
        .is_fixed_pitch = true,
        .underline_position = -100,
        .underline_thickness = 50,
        .bbox = [ -27, -250, 849, 805 ],
        .cap_height = 562,
        .x_height = 426,
        .ascender = 629,
        .descender = -157,
        .std_hw = 51,
        .std_vw = 51,
        .flags = 97,
    },
    .{
        .postscript_name = "Courier-BoldOblique",
        .full_name = "Courier Bold Oblique",
        .family_name = "Courier",
        .weight = "Bold",
        .italic_angle = -12.0,
        .is_fixed_pitch = true,
        .underline_position = -100,
        .underline_thickness = 50,
        .bbox = [ -57, -250, 869, 801 ],
        .cap_height = 562,
        .x_height = 439,
        .ascender = 629,
        .descender = -157,
        .std_hw = 84,
        .std_vw = 106,
        .flags = 262241,
    },
    .{
        .postscript_name = "Symbol",
        .full_name = "Symbol",
        .family_name = "Symbol",
        .weight = "Medium",
        .italic_angle = 0.0,
        .is_fixed_pitch = false,
        .underline_position = -100,
        .underline_thickness = 50,
        .bbox = [ -180, -293, 1090, 1010 ],
        .cap_height = 673,
        .x_height = 500,
        .ascender = 800,
        .descender = -200,
        .std_hw = 92,
        .std_vw = 85,
        .flags = 4,
    },
    .{
        .postscript_name = "ZapfDingbats",
        .full_name = "Zapf Dingbats",
        .family_name = "ZapfDingbats",
        .weight = "Medium",
        .italic_angle = 0.0,
        .is_fixed_pitch = false,
        .underline_position = -100,
        .underline_thickness = 50,
        .bbox = [ -1, -143, 981, 820 ],
        .cap_height = 700,
        .x_height = 500,
        .ascender = 820,
        .descender = -143,
        .std_hw = 28,
        .std_vw = 90,
        .flags = 4,
    },
];

/// Lookup official AFM descriptor for a Standard 14 PostScript font name.
pub fn getStandardFontAfmDescriptor(postscript_name: []const u8): StandardFontAfmDescriptor? {
    for (desc of STANDARD_14_AFM_DESCRIPTORS) {
        if (std.mem.eql(u8, desc.postscript_name, postscript_name)) return desc;
    }
    return null;
}

/// PDFDocEncoding 256-entry table mapping single byte (0..255) -> Unicode code point (PDF Reference 1.7 Annex D.2).
pub const PDF_DOC_ENCODING_TO_UNICODE: [256]u16 = [
    0x0000, 0x0001, 0x0002, 0x0003, 0x0004, 0x0005, 0x0006, 0x0007,
    0x0008, 0x0009, 0x000A, 0x000B, 0x000C, 0x000D, 0x000E, 0x000F,
    0x0010, 0x0011, 0x0012, 0x0013, 0x0014, 0x0015, 0x0016, 0x0017,
    0x02D8, 0x02C7, 0x02C6, 0x02D9, 0x02DD, 0x02DB, 0x02DA, 0x02DC,
    0x0020, 0x0021, 0x0022, 0x0023, 0x0024, 0x0025, 0x0026, 0x0027,
    0x0028, 0x0029, 0x002A, 0x002B, 0x002C, 0x002D, 0x002E, 0x002F,
    0x0030, 0x0031, 0x0032, 0x0033, 0x0034, 0x0035, 0x0036, 0x0037,
    0x0038, 0x0039, 0x003A, 0x003B, 0x003C, 0x003D, 0x003E, 0x003F,
    0x0040, 0x0041, 0x0042, 0x0043, 0x0044, 0x0045, 0x0046, 0x0047,
    0x0048, 0x0049, 0x004A, 0x004B, 0x004C, 0x004D, 0x004E, 0x004F,
    0x0050, 0x0051, 0x0052, 0x0053, 0x0054, 0x0055, 0x0056, 0x0057,
    0x0058, 0x0059, 0x005A, 0x005B, 0x005C, 0x005D, 0x005E, 0x005F,
    0x0060, 0x0061, 0x0062, 0x0063, 0x0064, 0x0065, 0x0066, 0x0067,
    0x0068, 0x0069, 0x006A, 0x006B, 0x006C, 0x006D, 0x006E, 0x006F,
    0x0070, 0x0071, 0x0072, 0x0073, 0x0074, 0x0075, 0x0076, 0x0077,
    0x0078, 0x0079, 0x007A, 0x007B, 0x007C, 0x007D, 0x007E, 0x0000,
    0x2022, 0x2020, 0x2021, 0x2026, 0x2014, 0x2013, 0x0192, 0x2044,
    0x2039, 0x203A, 0x2212, 0x2030, 0x201E, 0x201C, 0x201D, 0x2018,
    0x2019, 0x201A, 0x2122, 0xFB01, 0xFB02, 0x0141, 0x0152, 0x0160,
    0x0178, 0x017D, 0x0131, 0x0142, 0x0153, 0x0161, 0x017E, 0x0000,
    0x20AC, 0x00A1, 0x00A2, 0x00A3, 0x00A4, 0x00A5, 0x00A6, 0x00A7,
    0x00A8, 0x00A9, 0x00AA, 0x00AB, 0x00AC, 0x0000, 0x00AE, 0x00AF,
    0x00B0, 0x00B1, 0x00B2, 0x00B3, 0x00B4, 0x00B5, 0x00B6, 0x00B7,
    0x00B8, 0x00B9, 0x00BA, 0x00BB, 0x00BC, 0x00BD, 0x00BE, 0x00BF,
    0x00C0, 0x00C1, 0x00C2, 0x00C3, 0x00C4, 0x00C5, 0x00C6, 0x00C7,
    0x00C8, 0x00C9, 0x00CA, 0x00CB, 0x00CC, 0x00CD, 0x00CE, 0x00CF,
    0x00D0, 0x00D1, 0x00D2, 0x00D3, 0x00D4, 0x00D5, 0x00D6, 0x00D7,
    0x00D8, 0x00D9, 0x00DA, 0x00DB, 0x00DC, 0x00DD, 0x00DE, 0x00DF,
    0x00E0, 0x00E1, 0x00E2, 0x00E3, 0x00E4, 0x00E5, 0x00E6, 0x00E7,
    0x00E8, 0x00E9, 0x00EA, 0x00EB, 0x00EC, 0x00ED, 0x00EE, 0x00EF,
    0x00F0, 0x00F1, 0x00F2, 0x00F3, 0x00F4, 0x00F5, 0x00F6, 0x00F7,
    0x00F8, 0x00F9, 0x00FA, 0x00FB, 0x00FC, 0x00FD, 0x00FE, 0x00FF,
];

/// Adobe StandardEncoding 256-entry table mapping single byte (0..255) -> Unicode code point.
pub const STANDARD_ENCODING_TO_UNICODE: [256]u16 = [
    0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0020, 0x0021, 0x0022, 0x0023, 0x0024, 0x0025, 0x0026, 0x2019,
    0x0028, 0x0029, 0x002A, 0x002B, 0x002C, 0x002D, 0x002E, 0x002F,
    0x0030, 0x0031, 0x0032, 0x0033, 0x0034, 0x0035, 0x0036, 0x0037,
    0x0038, 0x0039, 0x003A, 0x003B, 0x003C, 0x003D, 0x003E, 0x003F,
    0x0040, 0x0041, 0x0042, 0x0043, 0x0044, 0x0045, 0x0046, 0x0047,
    0x0048, 0x0049, 0x004A, 0x004B, 0x004C, 0x004D, 0x004E, 0x004F,
    0x0050, 0x0051, 0x0052, 0x0053, 0x0054, 0x0055, 0x0056, 0x0057,
    0x0058, 0x0059, 0x005A, 0x005B, 0x005C, 0x005D, 0x005E, 0x005F,
    0x2018, 0x0061, 0x0062, 0x0063, 0x0064, 0x0065, 0x0066, 0x0067,
    0x0068, 0x0069, 0x006A, 0x006B, 0x006C, 0x006D, 0x006E, 0x006F,
    0x0070, 0x0071, 0x0072, 0x0073, 0x0074, 0x0075, 0x0076, 0x0077,
    0x0078, 0x0079, 0x007A, 0x007B, 0x007C, 0x007D, 0x007E, 0x0000,
    0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x00A1, 0x00A2, 0x00A3, 0x2044, 0x00A5, 0x0192, 0x00A7,
    0x00A4, 0x0027, 0x201C, 0x00AB, 0x2039, 0x203A, 0xFB01, 0xFB02,
    0x0000, 0x2013, 0x2020, 0x2021, 0x00B7, 0x0000, 0x00B6, 0x2022,
    0x201A, 0x201E, 0x201D, 0x00BB, 0x2026, 0x2030, 0x0000, 0x00BF,
    0x0000, 0x0060, 0x00B4, 0x02C6, 0x02DC, 0x00AF, 0x02D8, 0x02D9,
    0x00A8, 0x0000, 0x02DA, 0x00B8, 0x0000, 0x02DD, 0x02DB, 0x02C7,
    0x2014, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x00C6, 0x0000, 0x00AA, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0141, 0x00D8, 0x0152, 0x00BA, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x00E6, 0x0000, 0x0000, 0x0000, 0x0131, 0x0000, 0x0000,
    0x0142, 0x00F8, 0x0153, 0x00DF, 0x0000, 0x0000, 0x0000, 0x0000,
];

/// PostScript glyph name <-> Unicode code point entry (Adobe Glyph List standard subset).
pub struct AdobeGlyphEntry {
    name: []const u8,
    unicode: u16,
}

pub const ADOBE_GLYPH_LIST: []const AdobeGlyphEntry = &.{
    .{ .name = "space", .unicode = 0x0020 },
    .{ .name = "exclam", .unicode = 0x0021 },
    .{ .name = "quotedbl", .unicode = 0x0022 },
    .{ .name = "numbersign", .unicode = 0x0023 },
    .{ .name = "dollar", .unicode = 0x0024 },
    .{ .name = "percent", .unicode = 0x0025 },
    .{ .name = "ampersand", .unicode = 0x0026 },
    .{ .name = "quotesingle", .unicode = 0x0027 },
    .{ .name = "parenleft", .unicode = 0x0028 },
    .{ .name = "parenright", .unicode = 0x0029 },
    .{ .name = "asterisk", .unicode = 0x002A },
    .{ .name = "plus", .unicode = 0x002B },
    .{ .name = "comma", .unicode = 0x002C },
    .{ .name = "hyphen", .unicode = 0x002D },
    .{ .name = "period", .unicode = 0x002E },
    .{ .name = "slash", .unicode = 0x002F },
    .{ .name = "zero", .unicode = 0x0030 },
    .{ .name = "one", .unicode = 0x0031 },
    .{ .name = "two", .unicode = 0x0032 },
    .{ .name = "three", .unicode = 0x0033 },
    .{ .name = "four", .unicode = 0x0034 },
    .{ .name = "five", .unicode = 0x0035 },
    .{ .name = "six", .unicode = 0x0036 },
    .{ .name = "seven", .unicode = 0x0037 },
    .{ .name = "eight", .unicode = 0x0038 },
    .{ .name = "nine", .unicode = 0x0039 },
    .{ .name = "colon", .unicode = 0x003A },
    .{ .name = "semicolon", .unicode = 0x003B },
    .{ .name = "less", .unicode = 0x003C },
    .{ .name = "equal", .unicode = 0x003D },
    .{ .name = "greater", .unicode = 0x003E },
    .{ .name = "question", .unicode = 0x003F },
    .{ .name = "at", .unicode = 0x0040 },
    .{ .name = "bracketleft", .unicode = 0x005B },
    .{ .name = "backslash", .unicode = 0x005C },
    .{ .name = "bracketright", .unicode = 0x005D },
    .{ .name = "asciicircum", .unicode = 0x005E },
    .{ .name = "underscore", .unicode = 0x005F },
    .{ .name = "grave", .unicode = 0x0060 },
    .{ .name = "braceleft", .unicode = 0x007B },
    .{ .name = "bar", .unicode = 0x007C },
    .{ .name = "braceright", .unicode = 0x007D },
    .{ .name = "asciitilde", .unicode = 0x007E },
    .{ .name = "Euro", .unicode = 0x20AC },
    .{ .name = "bullet", .unicode = 0x2022 },
    .{ .name = "endash", .unicode = 0x2013 },
    .{ .name = "emdash", .unicode = 0x2014 },
    .{ .name = "quoteleft", .unicode = 0x2018 },
    .{ .name = "quoteright", .unicode = 0x2019 },
    .{ .name = "quotedblleft", .unicode = 0x201C },
    .{ .name = "quotedblright", .unicode = 0x201D },
    .{ .name = "ellipsis", .unicode = 0x2026 },
    .{ .name = "trademark", .unicode = 0x2122 },
    .{ .name = "copyright", .unicode = 0x00A9 },
    .{ .name = "registered", .unicode = 0x00AE },
    .{ .name = "degree", .unicode = 0x00B0 },
    .{ .name = "plusminus", .unicode = 0x00B1 },
    .{ .name = "multiply", .unicode = 0x00D7 },
    .{ .name = "divide", .unicode = 0x00F7 },
    .{ .name = "sterling", .unicode = 0x00A3 },
    .{ .name = "yen", .unicode = 0x00A5 },
    .{ .name = "cent", .unicode = 0x00A2 },
    .{ .name = "section", .unicode = 0x00A7 },
    .{ .name = "paragraph", .unicode = 0x00B6 },
    .{ .name = "dagger", .unicode = 0x2020 },
    .{ .name = "daggerdbl", .unicode = 0x2021 },
    .{ .name = "perthousand", .unicode = 0x2030 },
    .{ .name = "OE", .unicode = 0x0152 },
    .{ .name = "oe", .unicode = 0x0153 },
    .{ .name = "AE", .unicode = 0x00C6 },
    .{ .name = "ae", .unicode = 0x00E6 },
    .{ .name = "germandbls", .unicode = 0x00DF },
    .{ .name = "fi", .unicode = 0xFB01 },
    .{ .name = "fl", .unicode = 0xFB02 },
};

/// Lookup Unicode code point from Adobe PostScript glyph name.
pub fn glyphNameToUnicode(name: []const u8): u16? {
    if (name.len == 1 and ((name[0] >= 'A' and name[0] <= 'Z') or (name[0] >= 'a' and name[0] <= 'z'))) {
        return name[0];
    }
    for (entry of ADOBE_GLYPH_LIST) {
        if (std.mem.eql(u8, entry.name, name)) return entry.unicode;
    }
    return null;
}

/// Encode a signed integer into jsPDF's custom base16-like compressed font metrics format (`k..z` last nibble).
pub fn compressMetricInt(alloc: std.mem.Allocator, value: i32): ![]u8 {
    const hex_chars = "0123456789abcdef";
    const enc_chars = "klmnopqrstuvwxyz";
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);

    let mag: u32 = 0;
    if (value < 0) {
        try out.append(alloc, '-');
        mag = @intCast(-value);
    } else {
        mag = @intCast(value);
    }

    let tmp: [8]u8 = undefined;
    let len: usize = 0;
    if (mag == 0) {
        tmp[0] = 0;
        len = 1;
    } else {
        let v = mag;
        while (v > 0) {
            tmp[len] = @truncate(v & 0x0F);
            v >>= 4;
            len += 1;
        }
    }
    let i = len;
    while (i > 0) {
        i -= 1;
        const nib = tmp[i];
        if (i == 0) {
            try out.append(alloc, enc_chars[nib]);
        } else {
            try out.append(alloc, hex_chars[nib]);
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Decode a single jsPDF compressed metric integer token (`[0-9a-f]*[k-z]`).
pub fn uncompressMetricInt(token: []const u8): !i32 {
    if (token.len == 0) return JsPdfError.InvalidArgument;
    let pos: usize = 0;
    let sign: i32 = 1;
    if (token[0] == '-') {
        sign = -1;
        pos = 1;
    }
    if (pos >= token.len) return JsPdfError.InvalidArgument;
    let val: i32 = 0;
    while (pos < token.len) {
        const c = token[pos];
        let nib: i32 = 0;
        if (c >= '0' and c <= '9') {
            nib = (c - '0') as i32;
        } else if (c >= 'a' and c <= 'f') {
            nib = (c - 'a' + 10) as i32;
        } else if (c >= 'k' and c <= 'z') {
            nib = (c - 'k') as i32;
        } else {
            return JsPdfError.InvalidArgument;
        }
        val = val * 16 + nib;
        pos += 1;
    }
    return val * sign;
}
