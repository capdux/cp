// Source: 1:1 port from vendor/parley/fontique/src/{charmap.rs, source_cache.rs, collection/query.rs}
// Pure CP UnicodeRangeSet, Charmap (Format 0/4/6/10/12 + MacRoman + Symbol U+F000 fallback),
// Font Synthesis descriptor, and QueryStatus / FontQuery state.

import { GenericFamily, FontStyle, FontWeight, FontWidth } from "./style.cp";
import { FallbackKey, ScriptTag } from "./fontique_matching.cp";

pub struct UnicodeRange {
    start: u32 = 0,
    end: u32 = 0,
}

/// Sorted, merged set of inclusive Unicode codepoint ranges for `@font-face unicode-range`.
pub struct UnicodeRangeSet {
    ranges: std.ArrayList(UnicodeRange) = .empty,
    min: u32 = 1,
    max: u32 = 0,

    pub static fn initFromRanges(alloc: std.mem.Allocator, raw: []const UnicodeRange): UnicodeRangeSet! {
        let out = UnicodeRangeSet{};
        if (raw.len == 0) return out;

        let tmp: std.ArrayList(UnicodeRange) = .empty;
        defer tmp.deinit(alloc);
        for (r of raw) {
            if (r.start <= r.end) {
                tmp.append(alloc, r)?;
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
        out.ranges.append(alloc, tmp.items[0])?;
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
                out.ranges.append(alloc, cur)?;
            }
        }
        out.min = out.ranges.items[0].start;
        out.max = out.ranges.items[out.ranges.items.len - 1].end;
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.ranges.deinit(alloc);
    }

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

/// Metadata pointing to the best OpenType `cmap` subtable inside a font file.
pub struct CharmapIndex {
    subtable_offset: u32 = 0,
    format: u16 = 0,
    is_symbol: bool = false,
    is_mac_roman: bool = false,

    /// Locate the best `cmap` subtable (preferring Format 12 > Format 4 > Format 6 > Format 0).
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
        if (_.format == 12) {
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
                    return start_gid + (cp - start_char);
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
            return _.mapRaw(font_data, 0xF000 + c);
        }
        return null;
    }
}

/// Synthesis suggestions for faux bold / faux oblique rendering.
pub struct Synthesis {
    embolden: bool = false,
    skew: f32 = 0.0,

    pub static fn default(): Synthesis {
        return Synthesis{};
    }

    pub fn isSynthesized(): bool {
        return _.embolden || _.skew != 0.0;
    }
}

pub enum QueryStatus: u8 {
    Continue = 0,
    Stop = 1,
}

pub struct FontAttributes {
    width: FontWidth = FontWidth.fromRatio(1.0),
    style: FontStyle = FontStyle.normal(),
    weight: FontWeight = FontWeight.new(400.0),

    pub static fn default(): FontAttributes {
        return FontAttributes{};
    }
}

/// Cached font query parameters aligned with `fontique::Query`.
pub struct FontQueryConfig {
    attributes: FontAttributes = FontAttributes.default(),
    fallback_key: FallbackKey = FallbackKey.fromScript(ScriptTag.fromStr("Latn")),
    synthesize_style: bool = true,
}
