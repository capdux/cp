// Pure CP port of jsPDF 4.2.1 font registry, text width/splitting, CSS font-face resolution, and TrueType (SFNT) table parser.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { JsPdfError } from "./types.cp";
import {
    StandardFontMetrics,
    CharWidthEntry,
    KerningPair,
} from "./standardFontsMetricsA.cp";
import {
    getStandardFontMetrics,
    lookupCharWidth,
    lookupKerning,
    encodeWinAnsi,
} from "./standardFontsMetricsB.cp";

/// Font encoding modes supported by jsPDF.
pub enum FontEncoding {
    StandardEncoding,
    WinAnsiEncoding,
    MacRomanEncoding,
    IdentityH,

    pub fn asPdfName(): []const u8 {
        return switch (_) {
            .StandardEncoding => "StandardEncoding",
            .WinAnsiEncoding => "WinAnsiEncoding",
            .MacRomanEncoding => "MacRomanEncoding",
            .IdentityH => "Identity-H",
        };
    }

    pub static fn fromString(s: []const u8): FontEncoding {
        if (std.ascii.eqlIgnoreCase(s, "WinAnsiEncoding")) return .WinAnsiEncoding;
        if (std.ascii.eqlIgnoreCase(s, "MacRomanEncoding")) return .MacRomanEncoding;
        if (std.ascii.eqlIgnoreCase(s, "Identity-H")) return .IdentityH;
        return .StandardEncoding;
    }
}

/// Registered PDF font entry matching jsPDF's internal font object.
pub struct PdfFont {
    id: []u8,
    postscript_name: []u8,
    font_name: []u8,
    font_style: []u8,
    font_weight: u16 = 400,
    encoding: FontEncoding = FontEncoding.WinAnsiEncoding,
    is_standard_font: bool = true,
    is_used: bool = false,
    object_number: u32 = 0,
    metrics: StandardFontMetrics? = null,
    /// Optional custom TrueType metadata when loaded from TTF bytes.
    ttf_units_per_em: u16 = 1000,
    ttf_ascent: i16 = 800,
    ttf_descent: i16 = -200,
    ttf_bbox: [4]i16 = [ 0, -200, 1000, 800 ],
    ttf_italic_angle: f64 = 0.0,
    ttf_cap_height: i16 = 700,
    ttf_flags: u32 = 32,
    ttf_vfs_name: []u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.id.len > 0) unsafe { alloc.free(_.id); }
        if (_.postscript_name.len > 0) unsafe { alloc.free(_.postscript_name); }
        if (_.font_name.len > 0) unsafe { alloc.free(_.font_name); }
        if (_.font_style.len > 0) unsafe { alloc.free(_.font_style); }
        if (_.ttf_vfs_name.len > 0) unsafe { alloc.free(_.ttf_vfs_name); }
    }
}

/// Standard 14 font descriptor for initial registration.
pub struct StandardFontDef {
    postscript_name: []const u8,
    family: []const u8,
    style: []const u8,
    weight: u16,
    encoding: FontEncoding,
}

/// All 14 standard PDF fonts + jsPDF aliases (matching jsPDF `addFonts`).
pub const STANDARD_FONT_DEFS: []const StandardFontDef = &.{
    .{ .postscript_name = "Helvetica", .family = "helvetica", .style = "normal", .weight = 400, .encoding = .WinAnsiEncoding },
    .{ .postscript_name = "Helvetica-Bold", .family = "helvetica", .style = "bold", .weight = 700, .encoding = .WinAnsiEncoding },
    .{ .postscript_name = "Helvetica-Oblique", .family = "helvetica", .style = "italic", .weight = 400, .encoding = .WinAnsiEncoding },
    .{ .postscript_name = "Helvetica-BoldOblique", .family = "helvetica", .style = "bolditalic", .weight = 700, .encoding = .WinAnsiEncoding },
    .{ .postscript_name = "Courier", .family = "courier", .style = "normal", .weight = 400, .encoding = .WinAnsiEncoding },
    .{ .postscript_name = "Courier-Bold", .family = "courier", .style = "bold", .weight = 700, .encoding = .WinAnsiEncoding },
    .{ .postscript_name = "Courier-Oblique", .family = "courier", .style = "italic", .weight = 400, .encoding = .WinAnsiEncoding },
    .{ .postscript_name = "Courier-BoldOblique", .family = "courier", .style = "bolditalic", .weight = 700, .encoding = .WinAnsiEncoding },
    .{ .postscript_name = "Times-Roman", .family = "times", .style = "normal", .weight = 400, .encoding = .WinAnsiEncoding },
    .{ .postscript_name = "Times-Bold", .family = "times", .style = "bold", .weight = 700, .encoding = .WinAnsiEncoding },
    .{ .postscript_name = "Times-Italic", .family = "times", .style = "italic", .weight = 400, .encoding = .WinAnsiEncoding },
    .{ .postscript_name = "Times-BoldItalic", .family = "times", .style = "bolditalic", .weight = 700, .encoding = .WinAnsiEncoding },
    .{ .postscript_name = "ZapfDingbats", .family = "zapfdingbats", .style = "normal", .weight = 400, .encoding = .StandardEncoding },
    .{ .postscript_name = "Symbol", .family = "symbol", .style = "normal", .weight = 400, .encoding = .StandardEncoding },
};

/// Font registry managing standard 14 PDF fonts and user-added custom fonts.
pub struct FontRegistry {
    fonts: std.ArrayListUnmanaged(PdfFont) = std.ArrayListUnmanaged(PdfFont).empty,
    active_index: usize = 0,
    active_font_size: f64 = 16.0,

    pub static fn init(alloc: std.mem.Allocator): !FontRegistry {
        let reg = FontRegistry{};
        errdefer reg.deinit(alloc);
        for (def of STANDARD_FONT_DEFS) {
            * = try reg.addStandardFont(alloc, def);
        }
        if (reg.fonts.items.len > 0) {
            reg.fonts.items[0].is_used = true;
        }
        return reg;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.fonts.items.len) {
            _.fonts.items[i].deinit(alloc);
            i += 1;
        }
        _.fonts.deinit(alloc);
    }

    fn addStandardFont(*_, alloc: std.mem.Allocator, def: StandardFontDef): !usize {
        const num = _.fonts.items.len + 1;
        const id = try std.fmt.allocPrint(alloc, "F{d}", .{num});
        errdefer { unsafe { alloc.free(id); } }
        const ps = try unsafe { alloc.dupe(u8, def.postscript_name) };
        errdefer { unsafe { alloc.free(ps); } }
        const fam = try unsafe { alloc.dupe(u8, def.family) };
        errdefer { unsafe { alloc.free(fam); } }
        const sty = try unsafe { alloc.dupe(u8, def.style) };
        errdefer { unsafe { alloc.free(sty); } }

        const idx = _.fonts.items.len;
        try _.fonts.append(alloc, .{
            .id = id,
            .postscript_name = ps,
            .font_name = fam,
            .font_style = sty,
            .font_weight = def.weight,
            .encoding = def.encoding,
            .is_standard_font = true,
            .is_used = false,
            .metrics = getStandardFontMetrics(def.postscript_name),
        });
        return idx;
    }

    /// Register a custom font (e.g. from VFS TTF file), returning its PDF resource ID (e.g. "F15").
    pub fn addFont(
        *_,
        alloc: std.mem.Allocator,
        postscript_name: []const u8,
        font_name: []const u8,
        font_style: []const u8,
        font_weight: u16,
        encoding: FontEncoding,
        is_standard: bool,
    ): ![]const u8 {
        const norm_style = normalizeFontStyleName(font_style);
        const num = _.fonts.items.len + 1;
        const id = try std.fmt.allocPrint(alloc, "F{d}", .{num});
        errdefer { unsafe { alloc.free(id); } }
        const ps = try unsafe { alloc.dupe(u8, postscript_name) };
        errdefer { unsafe { alloc.free(ps); } }
        const fam = try unsafe { alloc.dupe(u8, font_name) };
        errdefer { unsafe { alloc.free(fam); } }
        const sty = try unsafe { alloc.dupe(u8, norm_style) };
        errdefer { unsafe { alloc.free(sty); } }

        const idx = _.fonts.items.len;
        try _.fonts.append(alloc, .{
            .id = id,
            .postscript_name = ps,
            .font_name = fam,
            .font_style = sty,
            .font_weight = font_weight,
            .encoding = encoding,
            .is_standard_font = is_standard,
            .is_used = false,
            .metrics = if (is_standard) getStandardFontMetrics(postscript_name) else null,
        });
        return _.fonts.items[idx].id;
    }

    /// Resolve a font by family name and style (supports aliases like "arial" -> "helvetica", "oblique" -> "italic").
    pub fn findFontIndex(font_name: []const u8, font_style: []const u8): usize? {
        const fam = canonicalFontFamily(font_name);
        const sty = normalizeFontStyleName(font_style);
        let i: usize = 0;
        while (i < _.fonts.items.len) {
            const f = _.fonts.items[i];
            if (std.ascii.eqlIgnoreCase(f.font_name, fam) and std.ascii.eqlIgnoreCase(f.font_style, sty)) {
                return i;
            }
            i += 1;
        }
        // Fallback: match postscript_name directly
        i = 0;
        while (i < _.fonts.items.len) {
            if (std.ascii.eqlIgnoreCase(_.fonts.items[i].postscript_name, font_name)) {
                return i;
            }
            i += 1;
        }
        // Fallback: match family with normal style
        i = 0;
        while (i < _.fonts.items.len) {
            const f = _.fonts.items[i];
            if (std.ascii.eqlIgnoreCase(f.font_name, fam) and std.ascii.eqlIgnoreCase(f.font_style, "normal")) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Set active font by name and optional style. Marks the font as used.
    pub fn setFont(*_, font_name: []const u8, font_style: []const u8): bool {
        if (idx := _.findFontIndex(font_name, font_style)) {
            _.active_index = idx;
            _.fonts.items[idx].is_used = true;
            return true;
        }
        return false;
    }

    /// Set active font size in points.
    pub fn setFontSize(*_, size_pt: f64) {
        if (size_pt > 0.0) {
            _.active_font_size = size_pt;
        }
    }

    pub fn getFontSize(): f64 {
        return _.active_font_size;
    }

    pub fn activeFont(): PdfFont {
        return _.fonts.items[_.active_index];
    }

    pub fn activeFontMut(*_): *PdfFont {
        return &_.fonts.items[_.active_index];
    }

    pub fn count(): usize {
        return _.fonts.items.len;
    }

    /// Return a list of registered font family + style strings (caller frees outer slice and each string).
    pub fn getFontList(alloc: std.mem.Allocator): ![][]u8 {
        let out = std.ArrayListUnmanaged([]u8).empty;
        errdefer {
            for (s of out.items) unsafe { alloc.free(s); }
            out.deinit(alloc);
        }
        for (f of _.fonts.items) {
            const entry = try std.fmt.allocPrint(alloc, "{s}:{s}", .{ f.font_name, f.font_style });
            try out.append(alloc, entry);
        }
        return out.toOwnedSlice(alloc);
    }

    /// Compute per-character advance widths (at 1pt font size) with optional kerning.
    pub fn getCharWidthsArray(alloc: std.mem.Allocator, text: []const u8, do_kerning: bool): ![]f64 {
        let out = std.ArrayListUnmanaged(f64).empty;
        errdefer out.deinit(alloc);
        const font = _.activeFont();
        let prev_code: u16 = 0;

        let i: usize = 0;
        while (i < text.len) {
            const seq_len = std.unicode.utf8ByteSequenceLength(text[i]) catch 1;
            const end = @min(i + seq_len, text.len);
            const cp: u21 = std.unicode.utf8Decode(text[i..end]) catch text[i];
            const code: u16 = if (cp <= 0xFFFF) @intCast(cp) else 0;

            let w: f64 = 0.53;
            if (metrics := font.metrics) {
                w = lookupCharWidth(metrics, code);
                if (do_kerning) {
                    w += lookupKerning(metrics, code, prev_code);
                }
            }
            try out.append(alloc, w);
            prev_code = code;
            i = end;
        }
        return out.toOwnedSlice(alloc);
    }

    /// Compute total width of `text` at 1pt font size (jsPDF `getStringUnitWidth`).
    pub fn getStringUnitWidth(text: []const u8, do_kerning: bool): f64 {
        const font = _.activeFont();
        let total: f64 = 0.0;
        let prev_code: u16 = 0;

        let i: usize = 0;
        while (i < text.len) {
            const seq_len = std.unicode.utf8ByteSequenceLength(text[i]) catch 1;
            const end = @min(i + seq_len, text.len);
            const cp: u21 = std.unicode.utf8Decode(text[i..end]) catch text[i];
            const code: u16 = if (cp <= 0xFFFF) @intCast(cp) else 0;

            let w: f64 = 0.53;
            if (metrics := font.metrics) {
                w = lookupCharWidth(metrics, code);
                if (do_kerning) {
                    w += lookupKerning(metrics, code, prev_code);
                }
            }
            total += w;
            prev_code = code;
            i = end;
        }
        return total;
    }

    /// Compute rendered width of `text` in user units (jsPDF `getTextWidth`).
    pub fn getTextWidth(text: []const u8, scale_factor: f64): f64 {
        return _.getStringUnitWidth(text, false) * _.active_font_size / scale_factor;
    }

    /// Word-wrap `text` to fit within `max_width` user units (jsPDF `splitTextToSize`).
    pub fn splitTextToSize(
        alloc: std.mem.Allocator,
        text: []const u8,
        max_width: f64,
        scale_factor: f64,
    ): ![][]u8 {
        let lines = std.ArrayListUnmanaged([]u8).empty;
        errdefer {
            for (l of lines.items) unsafe { alloc.free(l); }
            lines.deinit(alloc);
        }

        if (max_width <= 0.0) {
            const copy = try unsafe { alloc.dupe(u8, text) };
            try lines.append(alloc, copy);
            return lines.toOwnedSlice(alloc);
        }

        const max_unit_len = max_width * scale_factor / _.active_font_size;
        const space_w = _.getStringUnitWidth(" ", false);

        // Split by explicit newlines first
        let para_it = std.mem.splitScalar(u8, text, '\n');
        while (raw_para := para_it.next()) {
            const para = std.mem.trimEnd(u8, raw_para, "\r");
            if (para.len == 0) {
                try lines.append(alloc, try unsafe { alloc.dupe(u8, "") });
                continue;
            }

            let cur_line = std.ArrayListUnmanaged(u8).empty;
            defer cur_line.deinit(alloc);
            let cur_len: f64 = 0.0;

            let word_it = std.mem.splitScalar(u8, para, ' ');
            while (word := word_it.next()) {
                const word_w = _.getStringUnitWidth(word, false);
                if (cur_line.items.len == 0) {
                    if (word_w <= max_unit_len) {
                        try cur_line.appendSlice(alloc, word);
                        cur_len = word_w;
                    } else {
                        // Split overlong word across lines
                        try _.splitLongWordInto(alloc, word, max_unit_len, &lines, &cur_line, &cur_len);
                    }
                } else {
                    if (cur_len + space_w + word_w <= max_unit_len) {
                        try cur_line.append(alloc, ' ');
                        try cur_line.appendSlice(alloc, word);
                        cur_len += space_w + word_w;
                    } else {
                        try lines.append(alloc, try cur_line.toOwnedSlice(alloc));
                        cur_len = 0.0;
                        if (word_w <= max_unit_len) {
                            try cur_line.appendSlice(alloc, word);
                            cur_len = word_w;
                        } else {
                            try _.splitLongWordInto(alloc, word, max_unit_len, &lines, &cur_line, &cur_len);
                        }
                    }
                }
            }

            if (cur_line.items.len > 0) {
                try lines.append(alloc, try cur_line.toOwnedSlice(alloc));
            }
        }

        if (lines.items.len == 0) {
            try lines.append(alloc, try unsafe { alloc.dupe(u8, "") });
        }
        return lines.toOwnedSlice(alloc);
    }

    fn splitLongWordInto(
        alloc: std.mem.Allocator,
        word: []const u8,
        max_unit_len: f64,
        lines: *std.ArrayListUnmanaged([]u8),
        cur_line: *std.ArrayListUnmanaged(u8),
        cur_len: *f64,
    ): !void {
        let i: usize = 0;
        while (i < word.len) {
            const seq_len = std.unicode.utf8ByteSequenceLength(word[i]) catch 1;
            const end = @min(i + seq_len, word.len);
            const ch_slice = word[i..end];
            const ch_w = _.getStringUnitWidth(ch_slice, false);
            if (cur_line.items.len > 0 and cur_len.* + ch_w > max_unit_len) {
                try lines.append(alloc, try cur_line.toOwnedSlice(alloc));
                cur_len.* = 0.0;
            }
            try cur_line.appendSlice(alloc, ch_slice);
            cur_len.* += ch_w;
            i = end;
        }
    }
}

/// Canonicalize common CSS/system font aliases to standard PDF font families.
pub fn canonicalFontFamily(name: []const u8): []const u8 {
    if (std.ascii.eqlIgnoreCase(name, "arial") or
        std.ascii.eqlIgnoreCase(name, "sans-serif") or
        std.ascii.eqlIgnoreCase(name, "helvetica"))
    {
        return "helvetica";
    }
    if (std.ascii.eqlIgnoreCase(name, "times new roman") or
        std.ascii.eqlIgnoreCase(name, "serif") or
        std.ascii.eqlIgnoreCase(name, "times"))
    {
        return "times";
    }
    if (std.ascii.eqlIgnoreCase(name, "courier new") or
        std.ascii.eqlIgnoreCase(name, "monospace") or
        std.ascii.eqlIgnoreCase(name, "courier"))
    {
        return "courier";
    }
    return name;
}

/// Normalize jsPDF font style strings (e.g. "", "regular" -> "normal", "oblique" -> "italic", "boldoblique" -> "bolditalic").
pub fn normalizeFontStyleName(style: []const u8): []const u8 {
    if (style.len == 0 or std.ascii.eqlIgnoreCase(style, "normal") or std.ascii.eqlIgnoreCase(style, "regular")) {
        return "normal";
    }
    if (std.ascii.eqlIgnoreCase(style, "bold") or std.ascii.eqlIgnoreCase(style, "700")) {
        return "bold";
    }
    if (std.ascii.eqlIgnoreCase(style, "italic") or std.ascii.eqlIgnoreCase(style, "oblique")) {
        return "italic";
    }
    if (std.ascii.eqlIgnoreCase(style, "bolditalic") or
        std.ascii.eqlIgnoreCase(style, "boldoblique") or
        std.ascii.eqlIgnoreCase(style, "italicbold"))
    {
        return "bolditalic";
    }
    return style;
}

/// Parse a CSS font-weight token (e.g. "normal", "bold", "100".."900") to numeric weight.
pub fn normalizeFontWeight(weight_str: []const u8): u16 {
    if (std.ascii.eqlIgnoreCase(weight_str, "normal")) return 400;
    if (std.ascii.eqlIgnoreCase(weight_str, "bold")) return 700;
    if (std.ascii.eqlIgnoreCase(weight_str, "lighter")) return 300;
    if (std.ascii.eqlIgnoreCase(weight_str, "bolder")) return 700;
    const n = std.fmt.parseInt(u16, weight_str, 10) catch return 400;
    if (n < 100) return 100;
    if (n > 900) return 900;
    return (n / 100) * 100;
}

/// Parsed CSS shorthand `font` declaration (e.g. `"italic bold 14px Helvetica, Arial, sans-serif"`).
pub struct ParsedCssFont {
    family: []const u8 = "helvetica",
    style: []const u8 = "normal",
    weight: u16 = 400,
    size_px: f64 = 12.0,
}

/// Parse a CSS `font` shorthand string (used by Context2D and HTML layout).
pub fn parseCssFont(css_font: []const u8): ParsedCssFont {
    let res = ParsedCssFont{};
    let is_bold = false;
    let is_italic = false;

    let it = std.mem.tokenizeAny(u8, css_font, " \t");
    while (tok := it.next()) {
        if (std.ascii.eqlIgnoreCase(tok, "italic") or std.ascii.eqlIgnoreCase(tok, "oblique")) {
            is_italic = true;
            continue;
        }
        if (std.ascii.eqlIgnoreCase(tok, "bold") or std.ascii.eqlIgnoreCase(tok, "bolder")) {
            is_bold = true;
            res.weight = 700;
            continue;
        }
        if (std.ascii.eqlIgnoreCase(tok, "normal") or std.ascii.eqlIgnoreCase(tok, "small-caps")) {
            continue;
        }
        // Check for font size with unit (px, pt, em, rem)
        if (tok.len >= 3 and (std.ascii.endsWithIgnoreCase(tok, "px") or std.ascii.endsWithIgnoreCase(tok, "pt"))) {
            const num_str = tok[0 .. tok.len - 2];
            const parsed = std.fmt.parseFloat(f64, num_str) catch 0.0;
            if (parsed > 0.0) {
                if (std.ascii.endsWithIgnoreCase(tok, "pt")) {
                    res.size_px = parsed * 96.0 / 72.0;
                } else {
                    res.size_px = parsed;
                }
                // Remainder after size is font-family list; take first family token
                if (fam_tok := it.next()) {
                    const clean = std.mem.trim(u8, fam_tok, ",\"'");
                    if (clean.len > 0) {
                        res.family = canonicalFontFamily(clean);
                    }
                }
                break;
            }
        }
    }

    if (is_bold and is_italic) {
        res.style = "bolditalic";
    } else if (is_bold) {
        res.style = "bold";
    } else if (is_italic) {
        res.style = "italic";
    } else {
        res.style = "normal";
    }
    return res;
}

// ---------------------------------------------------------------------------
// TrueType / OpenType (SFNT) Table Parser (ported from jsPDF ttfsupport)
// ---------------------------------------------------------------------------

/// Single SFNT table directory entry.
pub struct SfntTableRecord {
    tag: [4]u8,
    checksum: u32,
    offset: u32,
    length: u32,
}

/// Parsed TrueType `head` table fields.
pub struct TtfHeadTable {
    units_per_em: u16,
    x_min: i16,
    y_min: i16,
    x_max: i16,
    y_max: i16,
    mac_style: u16,
    index_to_loc_format: i16,
}

/// Parsed TrueType `hhea` table fields.
pub struct TtfHheaTable {
    ascender: i16,
    descender: i16,
    line_gap: i16,
    advance_width_max: u16,
    number_of_hmetrics: u16,
}

/// Parsed TrueType `maxp` table fields.
pub struct TtfMaxpTable {
    num_glyphs: u16,
}

/// Parsed TrueType `OS/2` table fields.
pub struct TtfOs2Table {
    weight_class: u16,
    width_class: u16,
    fs_type: u16,
    typo_ascender: i16,
    typo_descender: i16,
    cap_height: i16,
}

/// Parsed TrueType `post` table fields.
pub struct TtfPostTable {
    italic_angle: f64,
    underline_position: i16,
    underline_thickness: i16,
    is_fixed_pitch: u32,
}

/// Summary metadata parsed from a TrueType/OpenType binary buffer.
pub struct TtfFontInfo {
    head: TtfHeadTable,
    hhea: TtfHheaTable,
    maxp: TtfMaxpTable,
    os2: TtfOs2Table?,
    post: TtfPostTable?,
    num_tables: u16,
}

fn readU16BE(data: []const u8, pos: usize): !u16 {
    if (pos + 2 > data.len) return JsPdfError.InvalidFont;
    return (@as(u16, data[pos]) << 8) | @as(u16, data[pos + 1]);
}

fn readI16BE(data: []const u8, pos: usize): !i16 {
    const u = try readU16BE(data, pos);
    return @bitCast(u);
}

fn readU32BE(data: []const u8, pos: usize): !u32 {
    if (pos + 4 > data.len) return JsPdfError.InvalidFont;
    return (@as(u32, data[pos]) << 24) |
        (@as(u32, data[pos + 1]) << 16) |
        (@as(u32, data[pos + 2]) << 8) |
        @as(u32, data[pos + 3]);
}

/// Find a specific 4-byte SFNT table record in a TTF/OTF buffer.
pub fn findSfntTable(data: []const u8, tag: *const [4]u8): !SfntTableRecord? {
    if (data.len < 12) return JsPdfError.InvalidFont;
    const num_tables = try readU16BE(data, 4);
    let i: usize = 0;
    while (i < num_tables) {
        const entry_off = 12 + i * 16;
        if (entry_off + 16 > data.len) return JsPdfError.InvalidFont;
        if (std.mem.eql(u8, data[entry_off .. entry_off + 4], tag)) {
            return SfntTableRecord{
                .tag = [ data[entry_off], data[entry_off + 1], data[entry_off + 2], data[entry_off + 3] ],
                .checksum = try readU32BE(data, entry_off + 4),
                .offset = try readU32BE(data, entry_off + 8),
                .length = try readU32BE(data, entry_off + 12),
            };
        }
        i += 1;
    }
    return null;
}

/// Parse core TrueType font tables (`head`, `hhea`, `maxp`, optional `OS/2` and `post`).
pub fn parseTtfInfo(data: []const u8): !TtfFontInfo {
    if (data.len < 12) return JsPdfError.InvalidFont;
    const sfnt_ver = try readU32BE(data, 0);
    // TrueType (0x00010000), OpenType CFF ('OTTO'), Apple ('true')
    if (sfnt_ver != 0x00010000 and sfnt_ver != 0x4F54544F and sfnt_ver != 0x74727565) {
        return JsPdfError.InvalidFont;
    }
    const num_tables = try readU16BE(data, 4);

    const head_rec = (try findSfntTable(data, "head")) orelse return JsPdfError.InvalidFont;
    const h_off: usize = head_rec.offset;
    if (h_off + 54 > data.len) return JsPdfError.InvalidFont;
    const head = TtfHeadTable{
        .units_per_em = try readU16BE(data, h_off + 18),
        .x_min = try readI16BE(data, h_off + 36),
        .y_min = try readI16BE(data, h_off + 38),
        .x_max = try readI16BE(data, h_off + 40),
        .y_max = try readI16BE(data, h_off + 42),
        .mac_style = try readU16BE(data, h_off + 44),
        .index_to_loc_format = try readI16BE(data, h_off + 50),
    };

    const hhea_rec = (try findSfntTable(data, "hhea")) orelse return JsPdfError.InvalidFont;
    const hh_off: usize = hhea_rec.offset;
    if (hh_off + 36 > data.len) return JsPdfError.InvalidFont;
    const hhea = TtfHheaTable{
        .ascender = try readI16BE(data, hh_off + 4),
        .descender = try readI16BE(data, hh_off + 6),
        .line_gap = try readI16BE(data, hh_off + 8),
        .advance_width_max = try readU16BE(data, hh_off + 10),
        .number_of_hmetrics = try readU16BE(data, hh_off + 34),
    };

    const maxp_rec = (try findSfntTable(data, "maxp")) orelse return JsPdfError.InvalidFont;
    const mp_off: usize = maxp_rec.offset;
    if (mp_off + 6 > data.len) return JsPdfError.InvalidFont;
    const maxp = TtfMaxpTable{
        .num_glyphs = try readU16BE(data, mp_off + 4),
    };

    let os2_opt: TtfOs2Table? = null;
    if (os2_rec := try findSfntTable(data, "OS/2")) {
        const o_off: usize = os2_rec.offset;
        if (o_off + 72 <= data.len) {
            const ver = try readU16BE(data, o_off);
            const cap_h: i16 = if (ver >= 2 and o_off + 90 <= data.len) try readI16BE(data, o_off + 88) else hhea.ascender;
            os2_opt = TtfOs2Table{
                .weight_class = try readU16BE(data, o_off + 4),
                .width_class = try readU16BE(data, o_off + 6),
                .fs_type = try readU16BE(data, o_off + 8),
                .typo_ascender = try readI16BE(data, o_off + 68),
                .typo_descender = try readI16BE(data, o_off + 70),
                .cap_height = cap_h,
            };
        }
    }

    let post_opt: TtfPostTable? = null;
    if (post_rec := try findSfntTable(data, "post")) {
        const p_off: usize = post_rec.offset;
        if (p_off + 16 <= data.len) {
            const raw_angle = try readU32BE(data, p_off + 4);
            const signed_angle: i32 = @bitCast(raw_angle);
            post_opt = TtfPostTable{
                .italic_angle = @as(f64, @floatFromInt(signed_angle)) / 65536.0,
                .underline_position = try readI16BE(data, p_off + 8),
                .underline_thickness = try readI16BE(data, p_off + 10),
                .is_fixed_pitch = try readU32BE(data, p_off + 12),
            };
        }
    }

    return .{
        .head = head,
        .hhea = hhea,
        .maxp = maxp,
        .os2 = os2_opt,
        .post = post_opt,
        .num_tables = num_tables,
    };
}

/// Generate a PDF `/ToUnicode` CMap stream for a mapping of CID -> Unicode code points.
pub fn buildToUnicodeCMap(alloc: std.mem.Allocator, codepoints: []const u16): ![]u8 {
    let out = OwnedBytes.init(alloc);
    try out.appendSlice("/CIDInit /ProcSet findresource begin\n");
    try out.appendSlice("12 dict begin\n");
    try out.appendSlice("begincmap\n");
    try out.appendSlice("/CIDSystemInfo << /Registry (Adobe) /Ordering (UCS) /Supplement 0 >> def\n");
    try out.appendSlice("/CMapName /Adobe-Identity-UCS def\n");
    try out.appendSlice("/CMapType 2 def\n");
    try out.appendSlice("1 begincodespacerange\n<0000><FFFF>\nendcodespacerange\n");

    if (codepoints.len > 0) {
        const count = @min(codepoints.len, 100);
        const hdr = try std.fmt.allocPrint(alloc, "{d} beginbfchar\n", .{count});
        defer { unsafe { alloc.free(hdr); } }
        try out.appendSlice(hdr);
        let i: usize = 0;
        while (i < count) {
            const line = try std.fmt.allocPrint(alloc, "<{x:0>4}><{x:0>4}>\n", .{ i + 1, codepoints[i] });
            defer { unsafe { alloc.free(line); } }
            try out.appendSlice(line);
            i += 1;
        }
        try out.appendSlice("endbfchar\n");
    }

    try out.appendSlice("endcmap\n");
    try out.appendSlice("CMapName currentdict /CMap defineresource pop\n");
    try out.appendSlice("end\nend\n");
    return out.toOwnedSlice();
}
