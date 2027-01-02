import { ManagedVec } from "cap:col";
// Copyright 2024 the Parley Authors
// SPDX-License-Identifier: Apache-2.0 OR MIT
//
// Source: /data/dev/capsurf/vendor/parley/fontique/src/charmap.rs, /data/dev/capsurf/vendor/parley/fontique/src/attributes.rs, /data/dev/capsurf/vendor/parley/fontique/src/collection/query.rs
// Pure CP UnicodeRangeSet, Charmap (Format 0/4/6/10/12/13 + MacRoman + Symbol U+F000 fallback),
// Font Synthesis descriptor, FontAttributes, and QueryStatus / FontQueryConfig state.

import { GenericFamily, FontStyle, FontWeight, FontWidth } from "./style.cp";
import { FallbackKey, ScriptTag } from "./fontique_matching.cp";

/// Inclusive range of Unicode scalar values (`start..=end`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct UnicodeRange {
    start: u32 = 0,
    end: u32 = 0,

    /// Creates a new inclusive Unicode range from `start` to `end`.
    pub static fn new(start: u32, end: u32): UnicodeRange {
        return UnicodeRange{ start: start, end: end };
    }

    /// Returns `true` if the range is empty (`start > end`).
    pub fn isEmpty(): bool {
        return _.start > _.end;
    }

    /// Returns `true` if the given codepoint lies within `[start, end]`.
    pub fn contains(codepoint: u32): bool {
        return codepoint >= _.start && codepoint <= _.end;
    }

    /// Returns the number of codepoints covered by this range.
    pub fn len(): u32 {
        if (_.start > _.end) return 0;
        return (_.end - _.start) + 1;
    }
}

/// A set of Unicode codepoints, see `FontiqueFontInfoOverride.unicode_range`.
///
/// Stores sorted, merged inclusive codepoint ranges for `@font-face unicode-range`
/// with cached `min` and `max` bounds to reject out-of-range codepoints quickly.
pub struct UnicodeRangeSet {
    ranges: ManagedVec<UnicodeRange> = ManagedVec<UnicodeRange>.init(std.heap.page_allocator),
    /// The first codepoint of `ranges` (1 if empty).
    min: u32 = 1,
    /// The last codepoint of `ranges` (0 if empty).
    max: u32 = 0,

    /// Creates a set of codepoints in the given ranges.
    ///
    /// These ranges may overlap and be in any order; empty ranges are ignored
    /// and overlapping or adjacent ranges are merged.
    pub static fn initFromRanges(alloc: std.mem.Allocator, raw: []const UnicodeRange): UnicodeRangeSet! {
        let out = UnicodeRangeSet{ ranges: ManagedVec<UnicodeRange>.init(alloc) };
        if (raw.len == 0) return out;

        let tmp = ManagedVec<UnicodeRange>.init(alloc);
        for (r of raw) {
            if (r.start <= r.end) {
                tmp.push(r)?;
            }
        }
        if (tmp.items.len == 0) return out;

        // Insertion sort by (start, end)
        let i: usize = 1;
        while (i < tmp.items.len) : (i += 1) {
            const key = tmp.items[i];
            let j = i;
            while (j > 0 && (tmp.items[j - 1].start > key.start ||
                (tmp.items[j - 1].start == key.start && tmp.items[j - 1].end > key.end))) : (j -= 1)
            {
                tmp.items[j] = tmp.items[j - 1];
            }
            tmp.items[j] = key;
        }

        // Merge overlapping and adjacent ranges
        out.ranges.push(tmp.items[0])?;
        i = 1;
        while (i < tmp.items.len) : (i += 1) {
            const cur = tmp.items[i];
            const last_idx = out.ranges.items.len - 1;
            const prev_end = out.ranges.items[last_idx].end;
            const limit: u32 = if (prev_end == 0xFFFFFFFF) 0xFFFFFFFF else prev_end + 1;
            if (cur.start <= limit) {
                if (cur.end > prev_end) {
                    out.ranges.items[last_idx].end = cur.end;
                }
            } else {
                out.ranges.push(cur)?;
            }
        }
        out.min = out.ranges.items[0].start;
        out.max = out.ranges.items[out.ranges.items.len - 1].end;
        return out;
    }

    /// Releases the internal range buffer.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.ranges.deinit();
    }

    /// Returns `true` if the set contains no ranges.
    pub fn isEmpty(): bool {
        return _.ranges.items.len == 0;
    }

    /// Returns the number of merged disjoint ranges in this set.
    pub fn len(): usize {
        return _.ranges.items.len;
    }

    /// Returns the underlying sorted, merged range slice.
    pub fn slice(): []const UnicodeRange {
        return _.ranges.items;
    }

    /// Returns the minimum codepoint covered by this set, or `null` if empty.
    pub fn minCodepoint(): u32? {
        if (_.ranges.items.len == 0) return null;
        return _.min;
    }

    /// Returns the maximum codepoint covered by this set, or `null` if empty.
    pub fn maxCodepoint(): u32? {
        if (_.ranges.items.len == 0) return null;
        return _.max;
    }

    /// Returns `true` if the set contains the given codepoint.
    pub fn contains(codepoint: u32): bool {
        if (codepoint < _.min || codepoint > _.max) return false;
        let lo: usize = 0;
        let hi: usize = _.ranges.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.ranges.items[mid].end < codepoint) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        if (lo < _.ranges.items.len) {
            return _.ranges.items[lo].start <= codepoint;
        }
        return false;
    }
}

/// Mapping table from Mac Roman upper half (`0x80..=0xFF`) to Unicode scalar values.
pub const UNICODE_TO_MAC_ROMAN: [128]u16 = [
    0x00C4, 0x00C5, 0x00C7, 0x00C9, 0x00D1, 0x00D6, 0x00DC, 0x00E1,
    0x00E0, 0x00E2, 0x00E4, 0x00E3, 0x00E5, 0x00E7, 0x00E9, 0x00E8,
    0x00EA, 0x00EB, 0x00ED, 0x00EC, 0x00EE, 0x00EF, 0x00F1, 0x00F3,
    0x00F2, 0x00F4, 0x00F6, 0x00F5, 0x00FA, 0x00F9, 0x00FB, 0x00FC,
    0x2020, 0x00B0, 0x00A2, 0x00A3, 0x00A7, 0x2022, 0x00B6, 0x00DF,
    0x00AE, 0x00A9, 0x2122, 0x00B4, 0x00A8, 0x2260, 0x00C6, 0x00D8,
    0x221E, 0x00B1, 0x2264, 0x2265, 0x00A5, 0x00B5, 0x2202, 0x2211,
    0x220F, 0x03C0, 0x222B, 0x00AA, 0x00BA, 0x03A9, 0x00E6, 0x00F8,
    0x00BF, 0x00A1, 0x00AC, 0x221A, 0x0192, 0x2248, 0x2206, 0x00AB,
    0x00BB, 0x2026, 0x00A0, 0x00C0, 0x00C3, 0x00D5, 0x0152, 0x0153,
    0x2013, 0x2014, 0x201C, 0x201D, 0x2018, 0x2019, 0x00F7, 0x25CA,
    0x00FF, 0x0178, 0x2044, 0x20AC, 0x2039, 0x203A, 0xFB01, 0xFB02,
    0x2021, 0x00B7, 0x201A, 0x201E, 0x2030, 0x00C2, 0x00CA, 0x00C1,
    0x00CB, 0x00C8, 0x00CD, 0x00CE, 0x00CF, 0x00CC, 0x00D3, 0x00D4,
    0xF8FF, 0x00D2, 0x00DA, 0x00DB, 0x00D9, 0x0131, 0x02C6, 0x02DC,
    0x00AF, 0x02D8, 0x02D9, 0x02DA, 0x00B8, 0x02DD, 0x02DB, 0x02C7,
];

/// Converts a Unicode codepoint above ASCII (`> 0x7F`) into its Mac Roman byte value.
/// Returns `0` if the codepoint has no Mac Roman mapping.
pub fn unicodeToMacRoman(cp: u32): u32 {
    if (cp > 0xFFFF) return 0;
    const u = cp as u16;
    let i: usize = 0;
    while (i < UNICODE_TO_MAC_ROMAN.len) : (i += 1) {
        if (UNICODE_TO_MAC_ROMAN[i] == u) {
            return 0x80 + (i as u32);
        }
    }
    return 0;
}

fn cmReadU16BE(data: []const u8, off: usize): u16 {
    if (off + 2 > data.len) return 0;
    return ((data[off] as u16) << 8) | (data[off + 1] as u16);
}

fn cmReadU32BE(data: []const u8, off: usize): u32 {
    if (off + 4 > data.len) return 0;
    return ((data[off] as u32) << 24) |
        ((data[off + 1] as u32) << 16) |
        ((data[off + 2] as u32) << 8) |
        (data[off + 3] as u32);
}

/// Metadata for constructing a character map from font data.
///
/// Points to the best OpenType `cmap` subtable inside a font file.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct CharmapIndex {
    subtable_offset: u32 = 0,
    format: u16 = 0,
    is_symbol: bool = false,
    is_mac_roman: bool = false,

    /// Locate the best `cmap` subtable (preferring Format 12 > Format 13 > Format 10 > Format 4 > Format 6 > Format 0).
    pub static fn scanFont(font_data: []const u8): CharmapIndex? {
        if (font_data.len < 12) return null;
        const num_tables = cmReadU16BE(font_data, 4) as usize;
        let cmap_off: usize = 0;
        let found_cmap = false;
        let t: usize = 0;
        while (t < num_tables) : (t += 1) {
            const rec_off = 12 + t * 16;
            if (rec_off + 16 > font_data.len) break;
            if (font_data[rec_off] == 'c' && font_data[rec_off + 1] == 'm' &&
                font_data[rec_off + 2] == 'a' && font_data[rec_off + 3] == 'p')
            {
                cmap_off = cmReadU32BE(font_data, rec_off + 8) as usize;
                found_cmap = true;
                break;
            }
        }
        if (!found_cmap || cmap_off + 4 > font_data.len) return null;

        const num_subtables = cmReadU16BE(font_data, cmap_off + 2) as usize;
        let best_score: i32 = -1;
        let best = CharmapIndex{};

        let i: usize = 0;
        while (i < num_subtables) : (i += 1) {
            const rec = cmap_off + 4 + i * 8;
            if (rec + 8 > font_data.len) break;
            const plat_id = cmReadU16BE(font_data, rec);
            const enc_id = cmReadU16BE(font_data, rec + 2);
            const rel_off = cmReadU32BE(font_data, rec + 4) as usize;
            const abs_off = cmap_off + rel_off;
            if (abs_off + 2 > font_data.len) continue;
            const fmt = cmReadU16BE(font_data, abs_off);

            let score: i32 = 0;
            const is_sym = (plat_id == 3 && enc_id == 0);
            const is_mac = (plat_id == 1 && enc_id == 0);
            if (fmt == 12 && (plat_id == 0 || (plat_id == 3 && enc_id == 10))) {
                score = 100;
            } else if (fmt == 13 && (plat_id == 0 || (plat_id == 3 && enc_id == 10))) {
                score = 95;
            } else if (fmt == 10 && (plat_id == 0 || (plat_id == 3 && enc_id == 10))) {
                score = 90;
            } else if (fmt == 4 && (plat_id == 0 || (plat_id == 3 && enc_id == 1))) {
                score = 80;
            } else if (fmt == 4 && is_sym) {
                score = 60;
            } else if (fmt == 6) {
                score = 40;
            } else if (fmt == 0 && is_mac) {
                score = 20;
            } else {
                continue;
            }

            if (score > best_score) {
                best_score = score;
                best = CharmapIndex{
                    subtable_offset: abs_off as u32,
                    format: fmt,
                    is_symbol: is_sym,
                    is_mac_roman: is_mac,
                };
            }
        }
        if (best_score < 0) return null;
        return best;
    }

    /// Returns the byte offset of the selected `cmap` subtable within the font data.
    pub fn subtableOffset(): u32 {
        return _.subtable_offset;
    }

    /// Returns the OpenType `cmap` subtable format number (0, 4, 6, 10, 12, or 13).
    pub fn formatCode(): u16 {
        return _.format;
    }

    /// Returns `true` if the selected subtable uses Windows Symbol encoding (platform 3, encoding 0).
    pub fn isSymbol(): bool {
        return _.is_symbol;
    }

    /// Returns `true` if the selected subtable uses Macintosh Roman encoding (platform 1, encoding 0).
    pub fn isMacRoman(): bool {
        return _.is_mac_roman;
    }

    /// Creates a character map bound to the given font data buffer.
    pub fn charmap(font_data: []const u8): Charmap? {
        if ((_.subtable_offset as usize) + 2 > font_data.len) return null;
        return Charmap{
            font_data: font_data,
            index: _,
        };
    }

    fn mapRaw(font_data: []const u8, cp: u32): u32? {
        const off = _.subtable_offset as usize;
        if (_.format == 0) {
            if (cp > 255 || off + 6 + (cp as usize) >= font_data.len) return null;
            const gid = font_data[off + 6 + (cp as usize)] as u32;
            return if (gid == 0) null else gid;
        }
        if (_.format == 6) {
            if (off + 10 > font_data.len) return null;
            const first_code = cmReadU16BE(font_data, off + 6) as u32;
            const entry_count = cmReadU16BE(font_data, off + 8) as u32;
            if (cp < first_code || cp >= first_code + entry_count) return null;
            const idx = (cp - first_code) as usize;
            const gid = cmReadU16BE(font_data, off + 10 + idx * 2) as u32;
            return if (gid == 0) null else gid;
        }
        if (_.format == 10) {
            if (off + 20 > font_data.len) return null;
            const start_char_code = cmReadU32BE(font_data, off + 12);
            const num_chars = cmReadU32BE(font_data, off + 16);
            if (cp < start_char_code) return null;
            const idx_u32 = cp - start_char_code;
            if (idx_u32 >= num_chars) return null;
            const g_off = off + 20 + (idx_u32 as usize) * 2;
            if (g_off + 2 > font_data.len) return null;
            const gid = cmReadU16BE(font_data, g_off) as u32;
            return if (gid == 0) null else gid;
        }
        if (_.format == 4) {
            if (cp > 0xFFFF || off + 14 > font_data.len) return null;
            const seg_count_x2 = cmReadU16BE(font_data, off + 6) as usize;
            const seg_count = seg_count_x2 / 2;
            const end_off = off + 14;
            const start_off = end_off + seg_count_x2 + 2;
            const delta_off = start_off + seg_count_x2;
            const range_off = delta_off + seg_count_x2;
            if (range_off + seg_count_x2 > font_data.len) return null;
            const c16 = cp as u16;
            let s: usize = 0;
            while (s < seg_count) : (s += 1) {
                const end_code = cmReadU16BE(font_data, end_off + s * 2);
                if (c16 <= end_code) {
                    const start_code = cmReadU16BE(font_data, start_off + s * 2);
                    if (c16 < start_code) return null;
                    const id_range_pos = range_off + s * 2;
                    const id_range_off = cmReadU16BE(font_data, id_range_pos) as usize;
                    const id_delta = cmReadU16BE(font_data, delta_off + s * 2);
                    let gid16: u16 = 0;
                    if (id_range_off == 0) {
                        gid16 = c16 +% id_delta;
                    } else {
                        const glyph_pos = id_range_pos + id_range_off + ((c16 - start_code) as usize) * 2;
                        if (glyph_pos + 2 > font_data.len) return null;
                        const raw_gid = cmReadU16BE(font_data, glyph_pos);
                        if (raw_gid == 0) return null;
                        gid16 = raw_gid +% id_delta;
                    }
                    return if (gid16 == 0) null else gid16 as u32;
                }
            }
            return null;
        }
        if (_.format == 12 || _.format == 13) {
            if (off + 16 > font_data.len) return null;
            const num_groups = cmReadU32BE(font_data, off + 12) as usize;
            let lo: usize = 0;
            let hi: usize = num_groups;
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2;
                const g_off = off + 16 + mid * 12;
                if (g_off + 12 > font_data.len) return null;
                const start_char = cmReadU32BE(font_data, g_off);
                const end_char = cmReadU32BE(font_data, g_off + 4);
                if (cp < start_char) {
                    hi = mid;
                } else if (cp > end_char) {
                    lo = mid + 1;
                } else {
                    const start_gid = cmReadU32BE(font_data, g_off + 8);
                    // Format 13 maps every codepoint in the group to the same constant glyph ID.
                    if (_.format == 13) {
                        return if (start_gid == 0) null else start_gid;
                    }
                    const gid = start_gid + (cp - start_char);
                    return if (gid == 0) null else gid;
                }
            }
            return null;
        }
        return null;
    }

    /// Map a Unicode codepoint to a glyph ID, applying MacRoman and Symbol U+F000 fallback.
    pub fn mapCodepoint(font_data: []const u8, codepoint: u32): u32? {
        let c = codepoint;
        if (_.is_mac_roman && c > 0x7F) {
            c = unicodeToMacRoman(c);
        }
        if (gid := _.mapRaw(font_data, c)) {
            return gid;
        }
        if (_.is_symbol && c <= 0x00FF) {
            // For symbol-encoded OpenType fonts, duplicate U+F000..U+F0FF at U+0000..U+00FF.
            return _.mapRaw(font_data, 0xF000 + c);
        }
        return null;
    }
}

/// Mapping from Unicode codepoints to nominal glyph identifiers.
///
/// Mirrors `fontique::Charmap<'a>`, holding a borrowed view over the font bytes
/// together with its resolved `CharmapIndex`.
@[Copy, Clone, Debug]
pub struct Charmap {
    font_data: []const u8 = "",
    index: CharmapIndex = CharmapIndex{},

    /// Returns the nominal glyph identifier for the given Unicode codepoint.
    pub fn map(codepoint: u32): u32? {
        return _.index.mapCodepoint(_.font_data, codepoint);
    }

    /// Returns the underlying `CharmapIndex` metadata.
    pub fn charmapIndex(): CharmapIndex {
        return _.index;
    }
}

/// Synthesis suggestions for faux bold / faux oblique rendering.
@[Copy, Clone, PartialEq, Debug, Default]
pub struct Synthesis {
    /// Indicates that the font should be synthetically emboldened.
    embolden: bool = false,
    /// Slant angle in degrees for synthetic oblique rendering (`0.0` if none).
    skew: f32 = 0.0,

    /// Returns the default (no synthesis) descriptor.
    pub static fn default(): Synthesis {
        return Synthesis{};
    }

    /// Creates a new synthesis descriptor with explicit embolden flag and skew angle.
    pub static fn new(embolden: bool, skew: f32): Synthesis {
        return Synthesis{ embolden: embolden, skew: skew };
    }

    /// Returns `true` if either emboldening or synthetic skew is requested.
    pub fn isSynthesized(): bool {
        return _.embolden || _.skew != 0.0;
    }

    /// Returns `true` if faux bold synthesis is requested.
    pub fn shouldEmbolden(): bool {
        return _.embolden;
    }

    /// Returns the requested synthetic skew angle in degrees, or `null` if zero.
    pub fn skewAngle(): f32? {
        if (_.skew == 0.0) return null;
        return _.skew;
    }
}

/// Status returned by a font query callback to control iteration.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum QueryStatus: u8 {
    /// Continue searching for further matching fonts.
    Continue = 0,
    /// Stop the query immediately.
    Stop = 1,
}

/// Primary attributes for font matching: `FontWidth`, `FontStyle`, and `FontWeight`.
///
/// These are used to configure a font query (`FontiqueQuery.setAttributes`).
@[Copy, Clone, PartialEq, Debug, Default]
pub struct FontAttributes {
    width: FontWidth = FontWidth.fromRatio(1.0),
    style: FontStyle = FontStyle.normal(),
    weight: FontWeight = FontWeight.new(400.0),

    /// Creates new attributes from the given width, style, and weight.
    pub static fn new(width: FontWidth, style: FontStyle, weight: FontWeight): FontAttributes {
        return FontAttributes{
            width: width,
            style: style,
            weight: weight,
        };
    }

    /// Returns the default font attributes (normal width, normal style, weight 400).
    pub static fn default(): FontAttributes {
        return FontAttributes{};
    }

    /// Formats the attributes as a human-readable summary into `out_buf`.
    pub fn formatDisplay(out_buf: []u8): []const u8 {
        const style_str: []const u8 = switch (_.style) {
            .Normal => "normal",
            .Italic => "italic",
            .Oblique => "oblique",
        };
        const width_pct: i32 = (_.width.ratio * 100.0) as i32;
        const weight_i: i32 = _.weight.value as i32;
        return std.fmt.bufPrint(
            out_buf,
            "width: {d}%, style: {s}, weight: {d}",
            .{ width_pct, style_str, weight_i },
        ) catch "";
    }
}

/// Cached font query parameters aligned with `fontique::Query`.
@[Copy, Clone, PartialEq, Debug]
pub struct FontQueryConfig {
    attributes: FontAttributes = FontAttributes.default(),
    fallback_key: FallbackKey = FallbackKey.fromScript(ScriptTag.fromStr("Latn")),
    synthesize_style: bool = true,

    /// Creates a default query configuration using normal attributes and Latin fallback.
    pub static fn default(): FontQueryConfig {
        return FontQueryConfig{};
    }
}
