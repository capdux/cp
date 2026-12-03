// Source: 1:1 port from vendor/parley/fontique/src/{matching.rs, fallback.rs, script.rs}
// Pure CP CSS Fonts 4 font matching algorithm (width -> style/oblique 14deg threshold -> weight),
// Unicode Script detection & sample table, and Script/Locale canonical fallback map.

import { FontStyle, FontWeight, FontWidth } from "./style.cp";

pub const DEFAULT_OBLIQUE_ANGLE: f32 = 14.0;

// ============================================================================
// 1. CSS Fonts 4 Font Matching Algorithm (1:1 port of fontique/src/matching.rs)
// ============================================================================

pub struct FontMatchCandidate {
    index: usize = 0,
    width_pct: i32 = 100,
    style: FontStyle = FontStyle.normal(),
    weight: f32 = 400.0,
    has_slnt: bool = false,
}

fn obliqueAngleOf(st: FontStyle): f32? {
    return switch (st) {
        .Oblique => |deg| deg,
        else => null,
    };
}

fn findBestWidth(candidates: []const FontMatchCandidate, target_width: i32): i32 {
    let i: usize = 0;
    while (i < candidates.len) : (i += 1) {
        if (candidates[i].width_pct == target_width) return target_width;
    }

    let best = candidates[0].width_pct;
    let found = false;
    if (target_width <= 100) {
        // Below desired width in descending order
        i = 0;
        while (i < candidates.len) : (i += 1) {
            const w = candidates[i].width_pct;
            if (w < target_width) {
                if (!found || w > best) {
                    best = w;
                    found = true;
                }
            }
        }
        if (found) return best;
        // Above desired width in ascending order
        i = 0;
        while (i < candidates.len) : (i += 1) {
            const w = candidates[i].width_pct;
            if (w > target_width) {
                if (!found || w < best) {
                    best = w;
                    found = true;
                }
            }
        }
        return best;
    } else {
        // Above desired width in ascending order
        i = 0;
        while (i < candidates.len) : (i += 1) {
            const w = candidates[i].width_pct;
            if (w > target_width) {
                if (!found || w < best) {
                    best = w;
                    found = true;
                }
            }
        }
        if (found) return best;
        // Below desired width in descending order
        i = 0;
        while (i < candidates.len) : (i += 1) {
            const w = candidates[i].width_pct;
            if (w < target_width) {
                if (!found || w > best) {
                    best = w;
                    found = true;
                }
            }
        }
        return best;
    }
}

fn findMinObliqueGe(cands: []const FontMatchCandidate, min_deg: f32): FontStyle? {
    let found = false;
    let best_deg: f32 = 0.0;
    let best_st = FontStyle.normal();
    for (c of cands) {
        if (deg := obliqueAngleOf(c.style)) {
            if (deg >= min_deg && (!found || deg < best_deg)) {
                found = true;
                best_deg = deg;
                best_st = c.style;
            }
        }
    }
    return if (found) best_st else null;
}

fn findMaxObliqueGtLt(cands: []const FontMatchCandidate, lo_excl: f32, hi_excl: f32): FontStyle? {
    let found = false;
    let best_deg: f32 = 0.0;
    let best_st = FontStyle.normal();
    for (c of cands) {
        if (deg := obliqueAngleOf(c.style)) {
            if (deg > lo_excl && deg < hi_excl && (!found || deg > best_deg)) {
                found = true;
                best_deg = deg;
                best_st = c.style;
            }
        }
    }
    return if (found) best_st else null;
}

fn findMinObliqueGtLt(cands: []const FontMatchCandidate, lo_excl: f32, hi_excl: f32): FontStyle? {
    let found = false;
    let best_deg: f32 = 0.0;
    let best_st = FontStyle.normal();
    for (c of cands) {
        if (deg := obliqueAngleOf(c.style)) {
            if (deg > lo_excl && deg < hi_excl && (!found || deg < best_deg)) {
                found = true;
                best_deg = deg;
                best_st = c.style;
            }
        }
    }
    return if (found) best_st else null;
}

fn findMaxObliqueLe(cands: []const FontMatchCandidate, max_deg: f32): FontStyle? {
    let found = false;
    let best_deg: f32 = 0.0;
    let best_st = FontStyle.normal();
    for (c of cands) {
        if (deg := obliqueAngleOf(c.style)) {
            if (deg <= max_deg && (!found || deg > best_deg)) {
                found = true;
                best_deg = deg;
                best_st = c.style;
            }
        }
    }
    return if (found) best_st else null;
}

fn findMaxObliqueLt(cands: []const FontMatchCandidate, max_deg: f32): FontStyle? {
    let found = false;
    let best_deg: f32 = 0.0;
    let best_st = FontStyle.normal();
    for (c of cands) {
        if (deg := obliqueAngleOf(c.style)) {
            if (deg < max_deg && (!found || deg > best_deg)) {
                found = true;
                best_deg = deg;
                best_st = c.style;
            }
        }
    }
    return if (found) best_st else null;
}

fn hasStyleCandidate(cands: []const FontMatchCandidate, target: FontStyle): bool {
    for (c of cands) {
        if (c.style.eql(target)) return true;
    }
    return false;
}

fn hasSlntAxis(cands: []const FontMatchCandidate): bool {
    for (c of cands) {
        if (c.has_slnt) return true;
    }
    return false;
}

fn resolveBestStyle(cands: []const FontMatchCandidate, style: FontStyle, synthesize_style: bool): FontStyle {
    if (hasStyleCandidate(cands, style)) return style;

    if (style.eql(FontStyle.italic())) {
        if (s := findMinObliqueGe(cands, DEFAULT_OBLIQUE_ANGLE)) return s;
        if (s := findMaxObliqueGtLt(cands, 0.0, DEFAULT_OBLIQUE_ANGLE)) return s;
        if (s := findMaxObliqueLt(cands, 0.0)) return s;
        return cands[0].style;
    }

    if (angle := obliqueAngleOf(style)) {
        if (angle >= DEFAULT_OBLIQUE_ANGLE) {
            if (s := findMinObliqueGe(cands, angle)) return s;
            if (s := findMaxObliqueGtLt(cands, 0.0, angle)) return s;
            if (synthesize_style) {
                if (hasSlntAxis(cands)) return style;
                return if (hasStyleCandidate(cands, FontStyle.normal())) FontStyle.normal() else cands[0].style;
            }
            if (hasStyleCandidate(cands, FontStyle.italic())) return FontStyle.italic();
            if (s := findMaxObliqueLe(cands, 0.0)) return s;
            return cands[0].style;
        } else if (angle >= 0.0) {
            if (s := findMaxObliqueGtLt(cands, 0.0, angle)) return s;
            if (s := findMinObliqueGe(cands, angle)) return s;
            if (synthesize_style) {
                if (hasSlntAxis(cands)) return style;
                return if (hasStyleCandidate(cands, FontStyle.normal())) FontStyle.normal() else cands[0].style;
            }
            if (hasStyleCandidate(cands, FontStyle.italic())) return FontStyle.italic();
            if (s := findMaxObliqueLe(cands, 0.0)) return s;
            return cands[0].style;
        } else if (angle > -DEFAULT_OBLIQUE_ANGLE) {
            if (s := findMinObliqueGtLt(cands, angle, 0.0)) return s;
            if (s := findMaxObliqueLe(cands, angle)) return s;
            if (synthesize_style) {
                if (hasSlntAxis(cands)) return style;
                return if (hasStyleCandidate(cands, FontStyle.normal())) FontStyle.normal() else cands[0].style;
            }
            if (hasStyleCandidate(cands, FontStyle.italic())) return FontStyle.italic();
            if (s := findMinObliqueGe(cands, 0.0)) return s;
            return cands[0].style;
        } else {
            if (s := findMaxObliqueLe(cands, angle)) return s;
            if (s := findMinObliqueGtLt(cands, angle, 0.0)) return s;
            if (synthesize_style) {
                if (hasSlntAxis(cands)) return style;
                return if (hasStyleCandidate(cands, FontStyle.normal())) FontStyle.normal() else cands[0].style;
            }
            if (hasStyleCandidate(cands, FontStyle.italic())) return FontStyle.italic();
            if (s := findMinObliqueGe(cands, 0.0)) return s;
            return cands[0].style;
        }
    }

    // Normal style fallback
    if (s := findMinObliqueGe(cands, 0.0)) return s;
    if (hasStyleCandidate(cands, FontStyle.italic())) return FontStyle.italic();
    if (s := findMaxObliqueLt(cands, 0.0)) return s;
    return cands[0].style;
}

/// Complete CSS Fonts 4 font matching algorithm: width -> style -> weight.
/// Returns the best matching candidate index from `candidates`.
pub fn matchFontCandidates(
    alloc: std.mem.Allocator,
    candidates: []const FontMatchCandidate,
    width: FontWidth,
    style: FontStyle,
    weight: FontWeight,
    synthesize_style: bool,
): usize? {
    if (candidates.len == 0) return null;
    if (candidates.len == 1) return candidates[0].index;

    const target_width: i32 = (width.ratio * 100.0) as i32;
    const target_weight: f32 = weight.value;

    const use_width = findBestWidth(candidates, target_width);

    let after_width: std.ArrayList(FontMatchCandidate) = .empty;
    defer after_width.deinit(alloc);
    for (c of candidates) {
        if (c.width_pct == use_width) {
            after_width.append(alloc, c) catch return candidates[0].index;
        }
    }
    if (after_width.items.len == 0) return candidates[0].index;

    const use_style = resolveBestStyle(after_width.items, style, synthesize_style);
    let after_style: std.ArrayList(FontMatchCandidate) = .empty;
    defer after_style.deinit(alloc);
    for (c of after_width.items) {
        if (c.style.eql(use_style)) {
            after_style.append(alloc, c) catch return after_width.items[0].index;
        }
    }
    const pool = if (after_style.items.len > 0) after_style.items else after_width.items;

    // Exact weight match
    for (c of pool) {
        if (c.weight == target_weight) return c.index;
    }

    if (target_weight >= 400.0 && target_weight <= 500.0) {
        // Ascending [target_weight .. 500]
        let found = false;
        let best_w: f32 = 0.0;
        let best_idx: usize = 0;
        for (c of pool) {
            if (c.weight >= target_weight && c.weight <= 500.0 && (!found || c.weight < best_w)) {
                found = true;
                best_w = c.weight;
                best_idx = c.index;
            }
        }
        if (found) return best_idx;

        // Descending < target_weight
        for (c of pool) {
            if (c.weight < target_weight && (!found || c.weight > best_w)) {
                found = true;
                best_w = c.weight;
                best_idx = c.index;
            }
        }
        if (found) return best_idx;

        // Ascending > 500
        for (c of pool) {
            if (c.weight > 500.0 && (!found || c.weight < best_w)) {
                found = true;
                best_w = c.weight;
                best_idx = c.index;
            }
        }
        if (found) return best_idx;
    } else if (target_weight < 400.0) {
        // Descending <= target_weight
        let found = false;
        let best_w: f32 = 0.0;
        let best_idx: usize = 0;
        for (c of pool) {
            if (c.weight <= target_weight && (!found || c.weight > best_w)) {
                found = true;
                best_w = c.weight;
                best_idx = c.index;
            }
        }
        if (found) return best_idx;

        // Ascending > target_weight
        for (c of pool) {
            if (c.weight > target_weight && (!found || c.weight < best_w)) {
                found = true;
                best_w = c.weight;
                best_idx = c.index;
            }
        }
        if (found) return best_idx;
    } else {
        // Ascending >= target_weight
        let found = false;
        let best_w: f32 = 0.0;
        let best_idx: usize = 0;
        for (c of pool) {
            if (c.weight >= target_weight && (!found || c.weight < best_w)) {
                found = true;
                best_w = c.weight;
                best_idx = c.index;
            }
        }
        if (found) return best_idx;

        // Descending < target_weight
        for (c of pool) {
            if (c.weight < target_weight && (!found || c.weight > best_w)) {
                found = true;
                best_w = c.weight;
                best_idx = c.index;
            }
        }
        if (found) return best_idx;
    }

    return pool[0].index;
}

// ============================================================================
// 2. Unicode Script Tag & Detection (aligned with fontique/src/script.rs)
// ============================================================================

pub struct ScriptTag {
    bytes: [4]u8 = ['Z', 'y', 'y', 'y'],

    pub static fn fromStr(s: []const u8): ScriptTag {
        if (s.len < 4) return ScriptTag{};
        return ScriptTag{ bytes: [s[0], s[1], s[2], s[3]] };
    }

    pub fn eql(other: ScriptTag): bool {
        return _.bytes[0] == other.bytes[0] &&
            _.bytes[1] == other.bytes[1] &&
            _.bytes[2] == other.bytes[2] &&
            _.bytes[3] == other.bytes[3];
    }

    pub fn toU32(): u32 {
        return ((_.bytes[0] as u32) << 24) |
            ((_.bytes[1] as u32) << 16) |
            ((_.bytes[2] as u32) << 8) |
            (_.bytes[3] as u32);
    }
}

/// Detect ISO 15924 script tag for a Unicode codepoint (covers all major scripts).
pub fn detectScriptForCodepoint(cp: u32): ScriptTag {
    if ((cp >= 0x0041 && cp <= 0x005A) || (cp >= 0x0061 && cp <= 0x007A) ||
        (cp >= 0x00C0 && cp <= 0x024F) || (cp >= 0x1E00 && cp <= 0x1EFF))
    {
        return ScriptTag.fromStr("Latn");
    }
    if (cp >= 0x0370 && cp <= 0x03FF) return ScriptTag.fromStr("Grek");
    if (cp >= 0x0400 && cp <= 0x052F) return ScriptTag.fromStr("Cyrl");
    if (cp >= 0x0530 && cp <= 0x058F) return ScriptTag.fromStr("Armn");
    if (cp >= 0x0590 && cp <= 0x05FF) return ScriptTag.fromStr("Hebr");
    if ((cp >= 0x0600 && cp <= 0x06FF) || (cp >= 0x0750 && cp <= 0x077F) ||
        (cp >= 0x08A0 && cp <= 0x08FF) || (cp >= 0xFB50 && cp <= 0xFDFF) ||
        (cp >= 0xFE70 && cp <= 0xFEFF))
    {
        return ScriptTag.fromStr("Arab");
    }
    if (cp >= 0x0700 && cp <= 0x074F) return ScriptTag.fromStr("Syrc");
    if (cp >= 0x0780 && cp <= 0x07BF) return ScriptTag.fromStr("Thaa");
    if (cp >= 0x0900 && cp <= 0x097F) return ScriptTag.fromStr("Deva");
    if (cp >= 0x0980 && cp <= 0x09FF) return ScriptTag.fromStr("Beng");
    if (cp >= 0x0A00 && cp <= 0x0A7F) return ScriptTag.fromStr("Guru");
    if (cp >= 0x0A80 && cp <= 0x0AFF) return ScriptTag.fromStr("Gujr");
    if (cp >= 0x0B00 && cp <= 0x0B7F) return ScriptTag.fromStr("Orya");
    if (cp >= 0x0B80 && cp <= 0x0BFF) return ScriptTag.fromStr("Taml");
    if (cp >= 0x0C00 && cp <= 0x0C7F) return ScriptTag.fromStr("Telu");
    if (cp >= 0x0C80 && cp <= 0x0CFF) return ScriptTag.fromStr("Knda");
    if (cp >= 0x0D00 && cp <= 0x0D7F) return ScriptTag.fromStr("Mlym");
    if (cp >= 0x0D80 && cp <= 0x0DFF) return ScriptTag.fromStr("Sinh");
    if (cp >= 0x0E00 && cp <= 0x0E7F) return ScriptTag.fromStr("Thai");
    if (cp >= 0x0E80 && cp <= 0x0EFF) return ScriptTag.fromStr("Laoo");
    if (cp >= 0x0F00 && cp <= 0x0FFF) return ScriptTag.fromStr("Tibt");
    if (cp >= 0x1000 && cp <= 0x109F) return ScriptTag.fromStr("Mymr");
    if (cp >= 0x10A0 && cp <= 0x10FF) return ScriptTag.fromStr("Geor");
    if ((cp >= 0x1100 && cp <= 0x11FF) || (cp >= 0x3130 && cp <= 0x318F) ||
        (cp >= 0xAC00 && cp <= 0xD7AF))
    {
        return ScriptTag.fromStr("Hang");
    }
    if (cp >= 0x1200 && cp <= 0x137F) return ScriptTag.fromStr("Ethi");
    if (cp >= 0x1780 && cp <= 0x17FF) return ScriptTag.fromStr("Khmr");
    if (cp >= 0x1800 && cp <= 0x18AF) return ScriptTag.fromStr("Mong");
    if (cp >= 0x3040 && cp <= 0x309F) return ScriptTag.fromStr("Hira");
    if (cp >= 0x30A0 && cp <= 0x30FF) return ScriptTag.fromStr("Kana");
    if (cp >= 0x3100 && cp <= 0x312F) return ScriptTag.fromStr("Bopo");
    if ((cp >= 0x3400 && cp <= 0x4DBF) || (cp >= 0x4E00 && cp <= 0x9FFF) ||
        (cp >= 0xF900 && cp <= 0xFAFF) || (cp >= 0x20000 && cp <= 0x2EBEF))
    {
        return ScriptTag.fromStr("Hani");
    }
    return ScriptTag.fromStr("Zyyy");
}

/// Sample string for a script tag (matching `fontique/src/script.rs`).
pub fn scriptSampleText(script: ScriptTag): ([]const u8)? {
    if (script.eql(ScriptTag.fromStr("Latn"))) return "abcdefgABCDEFG";
    if (script.eql(ScriptTag.fromStr("Hani"))) return "今";
    if (script.eql(ScriptTag.fromStr("Hang"))) return "가";
    if (script.eql(ScriptTag.fromStr("Hira"))) return "ぁあぃいぅうぇえぉおかがきぎくぐ";
    if (script.eql(ScriptTag.fromStr("Kana"))) return "ァアィイゥウェエォオカガキギクグ";
    if (script.eql(ScriptTag.fromStr("Arab"))) return "ابتثجحخدذرزسشصض";
    if (script.eql(ScriptTag.fromStr("Hebr"))) return "אבגדהוזחטיכלמנסע";
    if (script.eql(ScriptTag.fromStr("Cyrl"))) return "ЀЁЂЃЄЅІЇЈЉЊЋЌЍЎЏ";
    if (script.eql(ScriptTag.fromStr("Grek"))) return "ͰͱͲͳ͵ͶͷͺͻͼͽͿ΄ΆΈΉ";
    if (script.eql(ScriptTag.fromStr("Deva"))) return "ऄअआइईउऊऋऌऍऎए";
    if (script.eql(ScriptTag.fromStr("Beng"))) return "অআইঈউঊঋঌএঐওঔ";
    if (script.eql(ScriptTag.fromStr("Thai"))) return "กขฃคฅฆงจฉชซฌญฎฏฐ";
    if (script.eql(ScriptTag.fromStr("Tibt"))) return "ༀ༁༂༃༄༅༆༇༈༉༊་༌།༎༏";
    if (script.eql(ScriptTag.fromStr("Ethi"))) return "ሀሁሂሃሄህሆሇለሉሊላሌልሎሏ";
    if (script.eql(ScriptTag.fromStr("Geor"))) return "ႠႡႢႣႤႥႦႧႨႩႪႫႬႭႮႯ";
    if (script.eql(ScriptTag.fromStr("Armn"))) return "ԱԲԳԴԵԶԷԸԹԺԻԼԽԾԿՀ";
    if (script.eql(ScriptTag.fromStr("Khmr"))) return "កខគឃងចឆជឈញដឋឌឍណត";
    if (script.eql(ScriptTag.fromStr("Mymr"))) return "ကခဂဃငစဆဇဈဉညဋဌဍဎဏ";
    if (script.eql(ScriptTag.fromStr("Taml"))) return "அஆஇஈஉஊஎஏஐஒஓஔகங";
    if (script.eql(ScriptTag.fromStr("Telu"))) return "అఆఇఈఉఊఋఌఎఏఐ";
    if (script.eql(ScriptTag.fromStr("Knda"))) return "ಅಆಇಈಉಊಋಌಎಏಐ";
    if (script.eql(ScriptTag.fromStr("Mlym"))) return "അആഇഈഉഊഋഌഎഏഐ";
    return null;
}

// ============================================================================
// 3. Script/Locale Fallback Map (1:1 port of fontique/src/fallback.rs)
// ============================================================================

pub struct CanonicalLocaleResult {
    is_default: bool = true,
    is_tracked: bool = true,
    locale: []const u8 = "",
}

pub fn canonicalizeLocaleForScript(script: ScriptTag, lang: []const u8, region: []const u8, script_hint: []const u8): CanonicalLocaleResult {
    if (lang.len == 0) {
        return CanonicalLocaleResult{ is_default: true, is_tracked: true, locale: "" };
    }
    if (script.eql(ScriptTag.fromStr("Arab"))) {
        if (std.mem.eql(u8, lang, "ar") && region.len == 0) return CanonicalLocaleResult{ is_default: true, is_tracked: true, locale: "ar" };
        if (std.mem.eql(u8, lang, "ar") && std.mem.eql(u8, region, "IR")) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "ar-IR" };
        if (std.mem.eql(u8, lang, "fa") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "fa" };
        if (std.mem.eql(u8, lang, "ks") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "ks" };
        if (std.mem.eql(u8, lang, "ku") && std.mem.eql(u8, region, "IQ")) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "ku-IQ" };
        if (std.mem.eql(u8, lang, "ku") && std.mem.eql(u8, region, "IR")) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "ku-IR" };
        if (std.mem.eql(u8, lang, "pa") && std.mem.eql(u8, region, "PK")) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "pa-PK" };
        if (std.mem.eql(u8, lang, "ps") && std.mem.eql(u8, region, "AF")) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "ps-AF" };
        if (std.mem.eql(u8, lang, "ps") && std.mem.eql(u8, region, "PK")) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "ps-PK" };
        if (std.mem.eql(u8, lang, "sd") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "sd" };
        if (std.mem.eql(u8, lang, "ug") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "ug" };
        if (std.mem.eql(u8, lang, "ur") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "ur" };
        return CanonicalLocaleResult{ is_default: true, is_tracked: false, locale: "" };
    }
    if (script.eql(ScriptTag.fromStr("Beng"))) {
        if (std.mem.eql(u8, lang, "bn") && region.len == 0) return CanonicalLocaleResult{ is_default: true, is_tracked: true, locale: "bn" };
        if (std.mem.eql(u8, lang, "as") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "as" };
        if (std.mem.eql(u8, lang, "mni") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "mni" };
        return CanonicalLocaleResult{ is_default: true, is_tracked: false, locale: "" };
    }
    if (script.eql(ScriptTag.fromStr("Deva"))) {
        if (std.mem.eql(u8, lang, "hi") && region.len == 0) return CanonicalLocaleResult{ is_default: true, is_tracked: true, locale: "hi" };
        if (std.mem.eql(u8, lang, "mr") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "mr" };
        if (std.mem.eql(u8, lang, "sa") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "sa" };
        if (std.mem.eql(u8, lang, "kok") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "kok" };
        if (std.mem.eql(u8, lang, "mai") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "mai" };
        return CanonicalLocaleResult{ is_default: true, is_tracked: false, locale: "" };
    }
    if (script.eql(ScriptTag.fromStr("Hani"))) {
        if (std.mem.eql(u8, lang, "ja")) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "ja" };
        if (std.mem.eql(u8, lang, "ko")) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "ko" };
        if (std.mem.eql(u8, lang, "zh")) {
            if (std.mem.eql(u8, region, "HK")) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "zh-HK" };
            if (std.mem.eql(u8, region, "TW")) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "zh-TW" };
            if (std.mem.eql(u8, region, "MO")) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "zh-MO" };
            if (std.mem.eql(u8, region, "SG")) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "zh-SG" };
            if (std.mem.eql(u8, script_hint, "Hant")) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "zh-TW" };
            return CanonicalLocaleResult{ is_default: true, is_tracked: true, locale: "zh-CN" };
        }
        return CanonicalLocaleResult{ is_default: true, is_tracked: false, locale: "" };
    }
    if (script.eql(ScriptTag.fromStr("Hebr"))) {
        if (std.mem.eql(u8, lang, "he") && region.len == 0) return CanonicalLocaleResult{ is_default: true, is_tracked: true, locale: "he" };
        if (std.mem.eql(u8, lang, "yi") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "yi" };
        return CanonicalLocaleResult{ is_default: true, is_tracked: false, locale: "" };
    }
    if (script.eql(ScriptTag.fromStr("Tibt"))) {
        if (std.mem.eql(u8, lang, "bo") && region.len == 0) return CanonicalLocaleResult{ is_default: true, is_tracked: true, locale: "bo" };
        if (std.mem.eql(u8, lang, "dz") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "dz" };
        return CanonicalLocaleResult{ is_default: true, is_tracked: false, locale: "" };
    }
    return CanonicalLocaleResult{ is_default: true, is_tracked: false, locale: "" };
}

pub struct FallbackKey {
    script: ScriptTag = ScriptTag{},
    locale: []const u8 = "",
    is_default: bool = true,
    is_tracked: bool = true,

    pub static fn init(script: ScriptTag, lang: []const u8, region: []const u8, script_hint: []const u8): FallbackKey {
        const res = canonicalizeLocaleForScript(script, lang, region, script_hint);
        return FallbackKey{
            script: script,
            locale: res.locale,
            is_default: res.is_default,
            is_tracked: res.is_tracked,
        };
    }

    pub static fn fromScript(script: ScriptTag): FallbackKey {
        return FallbackKey{ script: script, locale: "", is_default: true, is_tracked: true };
    }
}

pub struct FallbackEntry {
    script: ScriptTag = ScriptTag{},
    locale: []const u8 = "",
    is_default: bool = true,
    families: std.ArrayList(u32) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.families.deinit(alloc);
    }
}

pub struct FallbackMap {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(FallbackEntry) = .empty,

    pub static fn init(alloc: std.mem.Allocator): FallbackMap {
        return FallbackMap{ alloc: alloc };
    }

    pub fn deinit(*_) {
        for (*e of _.entries.items) {
            e.deinit(_.alloc);
        }
        _.entries.deinit(_.alloc);
    }

    fn findEntry(key: FallbackKey): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const e = _.entries.items[i];
            if (!e.script.eql(key.script)) continue;
            if (key.is_default && e.is_default) return i;
            if (!key.is_default && !e.is_default && std.mem.eql(u8, e.locale, key.locale)) return i;
        }
        return null;
    }

    pub fn get(key: FallbackKey): ([]const u32)? {
        if (idx := _.findEntry(key)) {
            return _.entries.items[idx].families.items;
        }
        return null;
    }

    pub fn set(*_, key: FallbackKey, family_ids: []const u32): bool! {
        if (!key.is_tracked) return false;
        if (idx := _.findEntry(key)) {
            _.entries.items[idx].families.clearRetainingCapacity();
            for (fid of family_ids) {
                _.entries.items[idx].families.append(_.alloc, fid)?;
            }
            return true;
        }
        let entry = FallbackEntry{
            script: key.script,
            locale: key.locale,
            is_default: key.is_default,
        };
        for (fid of family_ids) {
            entry.families.append(_.alloc, fid)?;
        }
        _.entries.append(_.alloc, entry)?;
        return true;
    }

    pub fn append(*_, key: FallbackKey, family_ids: []const u32): bool! {
        if (!key.is_tracked) return false;
        if (idx := _.findEntry(key)) {
            for (fid of family_ids) {
                _.entries.items[idx].families.append(_.alloc, fid)?;
            }
            return true;
        }
        return _.set(key, family_ids);
    }
}
