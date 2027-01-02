import { ManagedVec } from "cap:col";
// Copyright 2024 the Parley Authors
// SPDX-License-Identifier: Apache-2.0 OR MIT
//
// Source: /data/dev/capsurf/vendor/parley/fontique/src/matching.rs, /data/dev/capsurf/vendor/parley/fontique/src/fallback.rs, /data/dev/capsurf/vendor/parley/fontique/src/script.rs
// Pure CP CSS Fonts 4 font matching algorithm (width -> style/oblique 14deg threshold -> weight),
// Unicode Script detection & full 165-script sample table, and Script/Locale canonical fallback map.

import { FontStyle, FontWeight, FontWidth } from "./style.cp";

/// Default CSS Fonts 4 oblique angle in degrees (`14deg`).
pub const DEFAULT_OBLIQUE_ANGLE: f32 = 14.0;

// ============================================================================
// 1. CSS Fonts 4 Font Matching Algorithm (1:1 port of fontique/src/matching.rs)
// ============================================================================

/// Lightweight candidate descriptor fed into the CSS Fonts 4 font matching algorithm.
@[Copy, Clone, PartialEq, Debug, Default]
pub struct FontMatchCandidate {
    index: usize = 0,
    width_pct: i32 = 100,
    style: FontStyle = FontStyle.normal(),
    weight: f32 = 400.0,
    has_slnt: bool = false,

    /// Constructs a `FontMatchCandidate` from typed `FontWidth`, `FontStyle`, and `FontWeight`.
    pub static fn fromAttributes(
        index: usize,
        width: FontWidth,
        style: FontStyle,
        weight: FontWeight,
        has_slnt: bool,
    ): FontMatchCandidate {
        return FontMatchCandidate{
            index: index,
            width_pct: (width.ratio * 100.0) as i32,
            style: style,
            weight: weight.value,
            has_slnt: has_slnt,
        };
    }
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

    let after_width = ManagedVec<FontMatchCandidate>.init(alloc);
    for (c of candidates) {
        if (c.width_pct == use_width) {
            after_width.push(c) catch return candidates[0].index;
        }
    }
    if (after_width.items.len == 0) return candidates[0].index;

    const use_style = resolveBestStyle(after_width.items, style, synthesize_style);
    let after_style = ManagedVec<FontMatchCandidate>.init(alloc);
    for (c of after_width.items) {
        if (c.style.eql(use_style)) {
            after_style.push(c) catch return after_width.items[0].index;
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

/// Four-byte ISO 15924 Unicode script tag (e.g. `"Latn"`, `"Hani"`, `"Arab"`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct ScriptTag {
    bytes: [4]u8 = ['Z', 'y', 'y', 'y'],

    /// Creates a `ScriptTag` from a 4-byte ASCII slice, defaulting to `"Zyyy"` if shorter.
    pub static fn fromStr(s: []const u8): ScriptTag {
        if (s.len < 4) return ScriptTag{};
        return ScriptTag{ bytes: [s[0], s[1], s[2], s[3]] };
    }

    /// Creates a `ScriptTag` directly from a 4-byte array.
    pub static fn fromBytes(b: [4]u8): ScriptTag {
        return ScriptTag{ bytes: b };
    }

    /// Returns the raw 4-byte ISO 15924 tag array.
    pub fn toBytes(): [4]u8 {
        return _.bytes;
    }

    /// Returns `true` if two `ScriptTag` values have identical bytes.
    pub fn eql(other: ScriptTag): bool {
        return _.bytes[0] == other.bytes[0] &&
            _.bytes[1] == other.bytes[1] &&
            _.bytes[2] == other.bytes[2] &&
            _.bytes[3] == other.bytes[3];
    }

    /// Packs the 4 tag bytes into a big-endian `u32` for lexicographical comparison.
    pub fn toU32(): u32 {
        return ((_.bytes[0] as u32) << 24) |
            ((_.bytes[1] as u32) << 16) |
            ((_.bytes[2] as u32) << 8) |
            (_.bytes[3] as u32);
    }

    /// Compares two `ScriptTag` values lexicographically (`-1`, `0`, or `1`).
    pub fn cmp(other: ScriptTag): i32 {
        const a = _.toU32();
        const b = other.toU32();
        if (a < b) return -1;
        if (a > b) return 1;
        return 0;
    }

    /// Returns `true` if this tag represents the Common script (`"Zyyy"`).
    pub fn isCommon(): bool {
        return _.eql(ScriptTag.fromStr("Zyyy"));
    }

    /// Returns `true` if this tag represents the Inherited script (`"Zinh"`).
    pub fn isInherited(): bool {
        return _.eql(ScriptTag.fromStr("Zinh"));
    }

    /// Returns a UTF-8 string containing sample characters for this script, if known.
    pub fn sample(): ([]const u8)? {
        return scriptSampleText(_);
    }
}

/// Entry mapping a 4-byte ISO 15924 script tag to its representative sample string.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ScriptSampleEntry {
    tag: [4]u8 = ['Z', 'y', 'y', 'y'],
    sample: []const u8 = "",

    /// Returns the `ScriptTag` associated with this sample entry.
    pub fn script(): ScriptTag {
        return ScriptTag{ bytes: _.tag };
    }
}

/// Sorted mapping of all 161 Unicode scripts to representative sample text
/// (1:1 port of `fontique/src/script.rs::SCRIPT_SAMPLES`).
pub const SCRIPT_SAMPLES: [161]ScriptSampleEntry = [
    ScriptSampleEntry{ tag: ['A', 'd', 'l', 'm'], sample: "𞤀𞤁𞤂𞤃𞤄𞤅𞤆𞤇𞤈𞤉𞤊𞤋𞤌𞤍𞤎𞤏" },
    ScriptSampleEntry{ tag: ['A', 'g', 'h', 'b'], sample: "𐔰𐔱𐔲𐔳𐔴𐔵𐔶𐔷𐔸𐔹𐔺𐔻𐔼𐔽𐔾𐔿" },
    ScriptSampleEntry{ tag: ['A', 'h', 'o', 'm'], sample: "𑜀𑜁𑜂𑜃𑜄𑜅𑜆𑜇𑜈𑜉𑜊𑜋𑜌𑜍𑜎𑜏" },
    ScriptSampleEntry{ tag: ['A', 'r', 'a', 'b'], sample: "؀؁؂؃؄؆؇؈؉؊؋؍؎؏ؐؑ" },
    ScriptSampleEntry{ tag: ['A', 'r', 'm', 'i'], sample: "𐡀𐡁𐡂𐡃𐡄𐡅𐡆𐡇𐡈𐡉𐡊𐡋𐡌𐡍𐡎𐡏" },
    ScriptSampleEntry{ tag: ['A', 'r', 'm', 'n'], sample: "ԱԲԳԴԵԶԷԸԹԺԻԼԽԾԿՀ" },
    ScriptSampleEntry{ tag: ['A', 'v', 's', 't'], sample: "𐬀𐬁𐬂𐬃𐬄𐬅𐬆𐬇𐬈𐬉𐬊𐬋𐬌𐬍𐬎𐬏" },
    ScriptSampleEntry{ tag: ['B', 'a', 'l', 'i'], sample: "ᬀᬁᬂᬃᬄᬅᬆᬇᬈᬉᬊᬋᬌᬍᬎᬏ" },
    ScriptSampleEntry{ tag: ['B', 'a', 'm', 'u'], sample: "ꚠꚡꚢꚣꚤꚥꚦꚧꚨꚩꚪꚫꚬꚭꚮꚯ" },
    ScriptSampleEntry{ tag: ['B', 'a', 's', 's'], sample: "𖫐𖫑𖫒𖫓𖫔𖫕𖫖𖫗𖫘𖫙𖫚𖫛𖫜𖫝𖫞𖫟" },
    ScriptSampleEntry{ tag: ['B', 'a', 't', 'k'], sample: "ᯀᯁᯂᯃᯄᯅᯆᯇᯈᯉᯊᯋᯌᯍᯎᯏ" },
    ScriptSampleEntry{ tag: ['B', 'e', 'n', 'g'], sample: "ঀঁংঃঅআইঈউঊঋঌএঐওঔ" },
    ScriptSampleEntry{ tag: ['B', 'h', 'k', 's'], sample: "𑰀𑰁𑰂𑰃𑰄𑰅𑰆𑰇𑰈𑰊𑰋𑰌𑰍𑰎𑰏𑰐" },
    ScriptSampleEntry{ tag: ['B', 'o', 'p', 'o'], sample: "˪˫ㄅㄆㄇㄈㄉㄊㄋㄌㄍㄎㄏㄐㄑㄒ" },
    ScriptSampleEntry{ tag: ['B', 'r', 'a', 'h'], sample: "𑀀𑀁𑀂𑀃𑀄𑀅𑀆𑀇𑀈𑀉𑀊𑀋𑀌𑀍𑀎𑀏" },
    ScriptSampleEntry{ tag: ['B', 'r', 'a', 'i'], sample: "⠀⠁⠂⠃⠄⠅⠆⠇⠈⠉⠊⠋⠌⠍⠎⠏" },
    ScriptSampleEntry{ tag: ['B', 'u', 'g', 'i'], sample: "ᨀᨁᨂᨃᨄᨅᨆᨇᨈᨉᨊᨋᨌᨍᨎᨏ" },
    ScriptSampleEntry{ tag: ['B', 'u', 'h', 'd'], sample: "ᝀᝁᝂᝃᝄᝅᝆᝇᝈᝉᝊᝋᝌᝍᝎᝏ" },
    ScriptSampleEntry{ tag: ['C', 'a', 'k', 'm'], sample: "𑄀𑄁𑄂𑄃𑄄𑄅𑄆𑄇𑄈𑄉𑄊𑄋𑄌𑄍𑄎𑄏" },
    ScriptSampleEntry{ tag: ['C', 'a', 'n', 's'], sample: "᐀ᐁᐂᐃᐄᐅᐆᐇᐈᐉᐊᐋᐌᐍᐎᐏ" },
    ScriptSampleEntry{ tag: ['C', 'a', 'r', 'i'], sample: "𐊠𐊡𐊢𐊣𐊤𐊥𐊦𐊧𐊨𐊩𐊪𐊫𐊬𐊭𐊮𐊯" },
    ScriptSampleEntry{ tag: ['C', 'h', 'a', 'm'], sample: "ꨀꨁꨂꨃꨄꨅꨆꨇꨈꨉꨊꨋꨌꨍꨎꨏ" },
    ScriptSampleEntry{ tag: ['C', 'h', 'e', 'r'], sample: "ᎠᎡᎢᎣᎤᎥᎦᎧᎨᎩᎪᎫᎬᎭᎮᎯ" },
    ScriptSampleEntry{ tag: ['C', 'h', 'r', 's'], sample: "𐾰𐾱𐾲𐾳𐾴𐾵𐾶𐾷𐾸𐾹𐾺𐾻𐾼𐾽𐾾𐾿" },
    ScriptSampleEntry{ tag: ['C', 'o', 'p', 't'], sample: "ϢϣϤϥϦϧϨϩϪϫϬϭϮϯⲀⲁ" },
    ScriptSampleEntry{ tag: ['C', 'p', 'm', 'n'], sample: "𒾐𒾑𒾒𒾓𒾔𒾕𒾖𒾗𒾘𒾙𒾚𒾛𒾜𒾝𒾞𒾟" },
    ScriptSampleEntry{ tag: ['C', 'p', 'r', 't'], sample: "𐠀𐠁𐠂𐠃𐠄𐠅𐠈𐠊𐠋𐠌𐠍𐠎𐠏𐠐𐠑𐠒" },
    ScriptSampleEntry{ tag: ['C', 'y', 'r', 'l'], sample: "ЀЁЂЃЄЅІЇЈЉЊЋЌЍЎЏ" },
    ScriptSampleEntry{ tag: ['D', 'e', 'v', 'a'], sample: "ऀँंःऄअआइईउऊऋऌऍऎए" },
    ScriptSampleEntry{ tag: ['D', 'i', 'a', 'k'], sample: "𑤀𑤁𑤂𑤃𑤄𑤅𑤆𑤉𑤌𑤍𑤎𑤏𑤐𑤑𑤒𑤓" },
    ScriptSampleEntry{ tag: ['D', 'o', 'g', 'r'], sample: "𑠀𑠁𑠂𑠃𑠄𑠅𑠆𑠇𑠈𑠉𑠊𑠋𑠌𑠍𑠎𑠏" },
    ScriptSampleEntry{ tag: ['D', 's', 'r', 't'], sample: "𐐀𐐁𐐂𐐃𐐄𐐅𐐆𐐇𐐈𐐉𐐊𐐋𐐌𐐍𐐎𐐏" },
    ScriptSampleEntry{ tag: ['D', 'u', 'p', 'l'], sample: "𛰀𛰁𛰂𛰃𛰄𛰅𛰆𛰇𛰈𛰉𛰊𛰋𛰌𛰍𛰎𛰏" },
    ScriptSampleEntry{ tag: ['E', 'g', 'y', 'p'], sample: "𓀀𓀁𓀂𓀃𓀄𓀅𓀆𓀇𓀈𓀉𓀊𓀋𓀌𓀍𓀎𓀏" },
    ScriptSampleEntry{ tag: ['E', 'l', 'b', 'a'], sample: "𐔀𐔁𐔂𐔃𐔄𐔅𐔆𐔇𐔈𐔉𐔊𐔋𐔌𐔍𐔎𐔏" },
    ScriptSampleEntry{ tag: ['E', 'l', 'y', 'm'], sample: "𐿠𐿡𐿢𐿣𐿤𐿥𐿦𐿧𐿨𐿩𐿪𐿫𐿬𐿭𐿮𐿯" },
    ScriptSampleEntry{ tag: ['E', 't', 'h', 'i'], sample: "ሀሁሂሃሄህሆሇለሉሊላሌልሎሏ" },
    ScriptSampleEntry{ tag: ['G', 'e', 'o', 'r'], sample: "ႠႡႢႣႤႥႦႧႨႩႪႫႬႭႮႯ" },
    ScriptSampleEntry{ tag: ['G', 'l', 'a', 'g'], sample: "ⰀⰁⰂⰃⰄⰅⰆⰇⰈⰉⰊⰋⰌⰍⰎⰏ" },
    ScriptSampleEntry{ tag: ['G', 'o', 'n', 'g'], sample: "𑵠𑵡𑵢𑵣𑵤𑵥𑵧𑵨𑵪𑵫𑵬𑵭𑵮𑵯𑵰𑵱" },
    ScriptSampleEntry{ tag: ['G', 'o', 'n', 'm'], sample: "𑴀𑴁𑴂𑴃𑴄𑴅𑴆𑴈𑴉𑴋𑴌𑴍𑴎𑴏𑴐𑴑" },
    ScriptSampleEntry{ tag: ['G', 'o', 't', 'h'], sample: "𐌰𐌱𐌲𐌳𐌴𐌵𐌶𐌷𐌸𐌹𐌺𐌻𐌼𐌽𐌾𐌿" },
    ScriptSampleEntry{ tag: ['G', 'r', 'a', 'n'], sample: "𑌀𑌁𑌂𑌃𑌅𑌆𑌇𑌈𑌉𑌊𑌋𑌌𑌏𑌐𑌓𑌔" },
    ScriptSampleEntry{ tag: ['G', 'r', 'e', 'k'], sample: "ͰͱͲͳ͵ͶͷͺͻͼͽͿ΄ΆΈΉ" },
    ScriptSampleEntry{ tag: ['G', 'u', 'j', 'r'], sample: "ઁંઃઅઆઇઈઉઊઋઌઍએઐઑઓ" },
    ScriptSampleEntry{ tag: ['G', 'u', 'r', 'u'], sample: "ਁਂਃਅਆਇਈਉਊਏਐਓਔਕਖਗ" },
    ScriptSampleEntry{ tag: ['H', 'a', 'n', 'g'], sample: "가" },
    ScriptSampleEntry{ tag: ['H', 'a', 'n', 'i'], sample: "今" },
    ScriptSampleEntry{ tag: ['H', 'a', 'n', 'o'], sample: "ᜠᜡᜢᜣᜤᜥᜦᜧᜨᜩᜪᜫᜬᜭᜮᜯ" },
    ScriptSampleEntry{ tag: ['H', 'a', 't', 'r'], sample: "𐣠𐣡𐣢𐣣𐣤𐣥𐣦𐣧𐣨𐣩𐣪𐣫𐣬𐣭𐣮𐣯" },
    ScriptSampleEntry{ tag: ['H', 'e', 'b', 'r'], sample: "֑֖֛֚֒֓֔֕֗֘֙֜֝֞֟֠" },
    ScriptSampleEntry{ tag: ['H', 'i', 'r', 'a'], sample: "ぁあぃいぅうぇえぉおかがきぎくぐ" },
    ScriptSampleEntry{ tag: ['H', 'l', 'u', 'w'], sample: "𔐀𔐁𔐂𔐃𔐄𔐅𔐆𔐇𔐈𔐉𔐊𔐋𔐌𔐍𔐎𔐏" },
    ScriptSampleEntry{ tag: ['H', 'm', 'n', 'g'], sample: "𖬀𖬁𖬂𖬃𖬄𖬅𖬆𖬇𖬈𖬉𖬊𖬋𖬌𖬍𖬎𖬏" },
    ScriptSampleEntry{ tag: ['H', 'm', 'n', 'p'], sample: "𞄀𞄁𞄂𞄃𞄄𞄅𞄆𞄇𞄈𞄉𞄊𞄋𞄌𞄍𞄎𞄏" },
    ScriptSampleEntry{ tag: ['H', 'u', 'n', 'g'], sample: "𐲀𐲁𐲂𐲃𐲄𐲅𐲆𐲇𐲈𐲉𐲊𐲋𐲌𐲍𐲎𐲏" },
    ScriptSampleEntry{ tag: ['I', 't', 'a', 'l'], sample: "𐌀𐌁𐌂𐌃𐌄𐌅𐌆𐌇𐌈𐌉𐌊𐌋𐌌𐌍𐌎𐌏" },
    ScriptSampleEntry{ tag: ['J', 'a', 'v', 'a'], sample: "ꦀꦁꦂꦃꦄꦅꦆꦇꦈꦉꦊꦋꦌꦍꦎꦏ" },
    ScriptSampleEntry{ tag: ['K', 'a', 'l', 'i'], sample: "꤀꤁꤂꤃꤄꤅꤆꤇꤈꤉ꤊꤋꤌꤍꤎꤏ" },
    ScriptSampleEntry{ tag: ['K', 'a', 'n', 'a'], sample: "ァアィイゥウェエォオカガキギクグ" },
    ScriptSampleEntry{ tag: ['K', 'a', 'w', 'i'], sample: "𑼀𑼁𑼂𑼃𑼄𑼅𑼆𑼇𑼈𑼉𑼊𑼋𑼌𑼍𑼎𑼏" },
    ScriptSampleEntry{ tag: ['K', 'h', 'a', 'r'], sample: "𐨀𐨁𐨂𐨃𐨅𐨆𐨌𐨍𐨎𐨏𐨐𐨑𐨒𐨓𐨕𐨖" },
    ScriptSampleEntry{ tag: ['K', 'h', 'm', 'r'], sample: "កខគឃងចឆជឈញដឋឌឍណត" },
    ScriptSampleEntry{ tag: ['K', 'h', 'o', 'j'], sample: "𑈀𑈁𑈂𑈃𑈄𑈅𑈆𑈇𑈈𑈉𑈊𑈋𑈌𑈍𑈎𑈏" },
    ScriptSampleEntry{ tag: ['K', 'i', 't', 's'], sample: "𖿤𘬀𘬁𘬂𘬃𘬄𘬅𘬆𘬇𘬈𘬉𘬊𘬋𘬌𘬍𘬎" },
    ScriptSampleEntry{ tag: ['K', 'n', 'd', 'a'], sample: "ಀಁಂಃ಄ಅಆಇಈಉಊಋಌಎಏಐ" },
    ScriptSampleEntry{ tag: ['K', 't', 'h', 'i'], sample: "𑂀𑂁𑂂𑂃𑂄𑂅𑂆𑂇𑂈𑂉𑂊𑂋𑂌𑂍𑂎𑂏" },
    ScriptSampleEntry{ tag: ['L', 'a', 'n', 'a'], sample: "ᨠᨡᨢᨣᨤᨥᨦᨧᨨᨩᨪᨫᨬᨭᨮᨯ" },
    ScriptSampleEntry{ tag: ['L', 'a', 'o', 'o'], sample: "ກຂຄຆງຈຉຊຌຍຎຏຐຑຒຓ" },
    ScriptSampleEntry{ tag: ['L', 'a', 't', 'n'], sample: "abcdefgABCDEFG" },
    ScriptSampleEntry{ tag: ['L', 'e', 'p', 'c'], sample: "ᰀᰁᰂᰃᰄᰅᰆᰇᰈᰉᰊᰋᰌᰍᰎᰏ" },
    ScriptSampleEntry{ tag: ['L', 'i', 'm', 'b'], sample: "ᤀᤁᤂᤃᤄᤅᤆᤇᤈᤉᤊᤋᤌᤍᤎᤏ" },
    ScriptSampleEntry{ tag: ['L', 'i', 'n', 'a'], sample: "𐘀𐘁𐘂𐘃𐘄𐘅𐘆𐘇𐘈𐘉𐘊𐘋𐘌𐘍𐘎𐘏" },
    ScriptSampleEntry{ tag: ['L', 'i', 'n', 'b'], sample: "𐀀𐀁𐀂𐀃𐀄𐀅𐀆𐀇𐀈𐀉𐀊𐀋𐀍𐀎𐀏𐀐" },
    ScriptSampleEntry{ tag: ['L', 'i', 's', 'u'], sample: "ꓐꓑꓒꓓꓔꓕꓖꓗꓘꓙꓚꓛꓜꓝꓞꓟ" },
    ScriptSampleEntry{ tag: ['L', 'y', 'c', 'i'], sample: "𐊀𐊁𐊂𐊃𐊄𐊅𐊆𐊇𐊈𐊉𐊊𐊋𐊌𐊍𐊎𐊏" },
    ScriptSampleEntry{ tag: ['L', 'y', 'd', 'i'], sample: "𐤠𐤡𐤢𐤣𐤤𐤥𐤦𐤧𐤨𐤩𐤪𐤫𐤬𐤭𐤮𐤯" },
    ScriptSampleEntry{ tag: ['M', 'a', 'h', 'j'], sample: "𑅐𑅑𑅒𑅓𑅔𑅕𑅖𑅗𑅘𑅙𑅚𑅛𑅜𑅝𑅞𑅟" },
    ScriptSampleEntry{ tag: ['M', 'a', 'k', 'a'], sample: "𑻠𑻡𑻢𑻣𑻤𑻥𑻦𑻧𑻨𑻩𑻪𑻫𑻬𑻭𑻮𑻯" },
    ScriptSampleEntry{ tag: ['M', 'a', 'n', 'd'], sample: "ࡀࡁࡂࡃࡄࡅࡆࡇࡈࡉࡊࡋࡌࡍࡎࡏ" },
    ScriptSampleEntry{ tag: ['M', 'a', 'n', 'i'], sample: "𐫀𐫁𐫂𐫃𐫄𐫅𐫆𐫇𐫈𐫉𐫊𐫋𐫌𐫍𐫎𐫏" },
    ScriptSampleEntry{ tag: ['M', 'a', 'r', 'c'], sample: "𑱰𑱱𑱲𑱳𑱴𑱵𑱶𑱷𑱸𑱹𑱺𑱻𑱼𑱽𑱾𑱿" },
    ScriptSampleEntry{ tag: ['M', 'e', 'd', 'f'], sample: "𖹀𖹁𖹂𖹃𖹄𖹅𖹆𖹇𖹈𖹉𖹊𖹋𖹌𖹍𖹎𖹏" },
    ScriptSampleEntry{ tag: ['M', 'e', 'n', 'd'], sample: "𞠀𞠁𞠂𞠃𞠄𞠅𞠆𞠇𞠈𞠉𞠊𞠋𞠌𞠍𞠎𞠏" },
    ScriptSampleEntry{ tag: ['M', 'e', 'r', 'c'], sample: "𐦠𐦡𐦢𐦣𐦤𐦥𐦦𐦧𐦨𐦩𐦪𐦫𐦬𐦭𐦮𐦯" },
    ScriptSampleEntry{ tag: ['M', 'e', 'r', 'o'], sample: "𐦀𐦁𐦂𐦃𐦄𐦅𐦆𐦇𐦈𐦉𐦊𐦋𐦌𐦍𐦎𐦏" },
    ScriptSampleEntry{ tag: ['M', 'l', 'y', 'm'], sample: "ഀഁംഃഄഅആഇഈഉഊഋഌഎഏഐ" },
    ScriptSampleEntry{ tag: ['M', 'o', 'd', 'i'], sample: "𑘀𑘁𑘂𑘃𑘄𑘅𑘆𑘇𑘈𑘉𑘊𑘋𑘌𑘍𑘎𑘏" },
    ScriptSampleEntry{ tag: ['M', 'o', 'n', 'g'], sample: "᠀᠁᠄᠆᠇᠈᠉᠊᠋᠌᠍᠎᠏᠐᠑᠒" },
    ScriptSampleEntry{ tag: ['M', 'r', 'o', 'o'], sample: "𖩀𖩁𖩂𖩃𖩄𖩅𖩆𖩇𖩈𖩉𖩊𖩋𖩌𖩍𖩎𖩏" },
    ScriptSampleEntry{ tag: ['M', 't', 'e', 'i'], sample: "ꫠꫡꫢꫣꫤꫥꫦꫧꫨꫩꫪꫫꫬꫭꫮꫯ" },
    ScriptSampleEntry{ tag: ['M', 'u', 'l', 't'], sample: "𑊀𑊁𑊂𑊃𑊄𑊅𑊆𑊈𑊊𑊋𑊌𑊍𑊏𑊐𑊑𑊒" },
    ScriptSampleEntry{ tag: ['M', 'y', 'm', 'r'], sample: "ကခဂဃငစဆဇဈဉညဋဌဍဎဏ" },
    ScriptSampleEntry{ tag: ['N', 'a', 'g', 'm'], sample: "𞓐𞓑𞓒𞓓𞓔𞓕𞓖𞓗𞓘𞓙𞓚𞓛𞓜𞓝𞓞𞓟" },
    ScriptSampleEntry{ tag: ['N', 'a', 'n', 'd'], sample: "𑦠𑦡𑦢𑦣𑦤𑦥𑦦𑦧𑦪𑦫𑦬𑦭𑦮𑦯𑦰𑦱" },
    ScriptSampleEntry{ tag: ['N', 'a', 'r', 'b'], sample: "𐪀𐪁𐪂𐪃𐪄𐪅𐪆𐪇𐪈𐪉𐪊𐪋𐪌𐪍𐪎𐪏" },
    ScriptSampleEntry{ tag: ['N', 'b', 'a', 't'], sample: "𐢀𐢁𐢂𐢃𐢄𐢅𐢆𐢇𐢈𐢉𐢊𐢋𐢌𐢍𐢎𐢏" },
    ScriptSampleEntry{ tag: ['N', 'e', 'w', 'a'], sample: "𑐀𑐁𑐂𑐃𑐄𑐅𑐆𑐇𑐈𑐉𑐊𑐋𑐌𑐍𑐎𑐏" },
    ScriptSampleEntry{ tag: ['N', 'k', 'o', 'o'], sample: "߀߁߂߃߄߅߆߇߈߉ߊߋߌߍߎߏ" },
    ScriptSampleEntry{ tag: ['N', 's', 'h', 'u'], sample: "𖿡𛅰𛅱𛅲𛅳𛅴𛅵𛅶𛅷𛅸𛅹𛅺𛅻𛅼𛅽𛅾" },
    ScriptSampleEntry{ tag: ['O', 'g', 'a', 'm'], sample: " ᚁᚂᚃᚄᚅᚆᚇᚈᚉᚊᚋᚌᚍᚎᚏ" },
    ScriptSampleEntry{ tag: ['O', 'l', 'c', 'k'], sample: "᱐᱑᱒᱓᱔᱕᱖᱗᱘᱙ᱚᱛᱜᱝᱞᱟ" },
    ScriptSampleEntry{ tag: ['O', 'r', 'k', 'h'], sample: "𐰀𐰁𐰂𐰃𐰄𐰅𐰆𐰇𐰈𐰉𐰊𐰋𐰌𐰍𐰎𐰏" },
    ScriptSampleEntry{ tag: ['O', 'r', 'y', 'a'], sample: "ଁଂଃଅଆଇଈଉଊଋଌଏଐଓଔକ" },
    ScriptSampleEntry{ tag: ['O', 's', 'g', 'e'], sample: "𐒰𐒱𐒲𐒳𐒴𐒵𐒶𐒷𐒸𐒹𐒺𐒻𐒼𐒽𐒾𐒿" },
    ScriptSampleEntry{ tag: ['O', 's', 'm', 'a'], sample: "𐒀𐒁𐒂𐒃𐒄𐒅𐒆𐒇𐒈𐒉𐒊𐒋𐒌𐒍𐒎𐒏" },
    ScriptSampleEntry{ tag: ['O', 'u', 'g', 'r'], sample: "𐽰𐽱𐽲𐽳𐽴𐽵𐽶𐽷𐽸𐽹𐽺𐽻𐽼𐽽𐽾𐽿" },
    ScriptSampleEntry{ tag: ['P', 'a', 'l', 'm'], sample: "𐡠𐡡𐡢𐡣𐡤𐡥𐡦𐡧𐡨𐡩𐡪𐡫𐡬𐡭𐡮𐡯" },
    ScriptSampleEntry{ tag: ['P', 'a', 'u', 'c'], sample: "𑫀𑫁𑫂𑫃𑫄𑫅𑫆𑫇𑫈𑫉𑫊𑫋𑫌𑫍𑫎𑫏" },
    ScriptSampleEntry{ tag: ['P', 'e', 'r', 'm'], sample: "𐍐𐍑𐍒𐍓𐍔𐍕𐍖𐍗𐍘𐍙𐍚𐍛𐍜𐍝𐍞𐍟" },
    ScriptSampleEntry{ tag: ['P', 'h', 'a', 'g'], sample: "ꡀꡁꡂꡃꡄꡅꡆꡇꡈꡉꡊꡋꡌꡍꡎꡏ" },
    ScriptSampleEntry{ tag: ['P', 'h', 'l', 'i'], sample: "𐭠𐭡𐭢𐭣𐭤𐭥𐭦𐭧𐭨𐭩𐭪𐭫𐭬𐭭𐭮𐭯" },
    ScriptSampleEntry{ tag: ['P', 'h', 'l', 'p'], sample: "𐮀𐮁𐮂𐮃𐮄𐮅𐮆𐮇𐮈𐮉𐮊𐮋𐮌𐮍𐮎𐮏" },
    ScriptSampleEntry{ tag: ['P', 'h', 'n', 'x'], sample: "𐤀𐤁𐤂𐤃𐤄𐤅𐤆𐤇𐤈𐤉𐤊𐤋𐤌𐤍𐤎𐤏" },
    ScriptSampleEntry{ tag: ['P', 'l', 'r', 'd'], sample: "𖼀𖼁𖼂𖼃𖼄𖼅𖼆𖼇𖼈𖼉𖼊𖼋𖼌𖼍𖼎𖼏" },
    ScriptSampleEntry{ tag: ['P', 'r', 't', 'i'], sample: "𐭀𐭁𐭂𐭃𐭄𐭅𐭆𐭇𐭈𐭉𐭊𐭋𐭌𐭍𐭎𐭏" },
    ScriptSampleEntry{ tag: ['R', 'j', 'n', 'g'], sample: "ꤰꤱꤲꤳꤴꤵꤶꤷꤸꤹꤺꤻꤼꤽꤾꤿ" },
    ScriptSampleEntry{ tag: ['R', 'o', 'h', 'g'], sample: "𐴀𐴁𐴂𐴃𐴄𐴅𐴆𐴇𐴈𐴉𐴊𐴋𐴌𐴍𐴎𐴏" },
    ScriptSampleEntry{ tag: ['R', 'u', 'n', 'r'], sample: "ᚠᚡᚢᚣᚤᚥᚦᚧᚨᚩᚪᚫᚬᚭᚮᚯ" },
    ScriptSampleEntry{ tag: ['S', 'a', 'm', 'r'], sample: "ࠀࠁࠂࠃࠄࠅࠆࠇࠈࠉࠊࠋࠌࠍࠎࠏ" },
    ScriptSampleEntry{ tag: ['S', 'a', 'r', 'b'], sample: "𐩠𐩡𐩢𐩣𐩤𐩥𐩦𐩧𐩨𐩩𐩪𐩫𐩬𐩭𐩮𐩯" },
    ScriptSampleEntry{ tag: ['S', 'a', 'u', 'r'], sample: "ꢀꢁꢂꢃꢄꢅꢆꢇꢈꢉꢊꢋꢌꢍꢎꢏ" },
    ScriptSampleEntry{ tag: ['S', 'g', 'n', 'w'], sample: "𝠀𝠁𝠂𝠃𝠄𝠅𝠆𝠇𝠈𝠉𝠊𝠋𝠌𝠍𝠎𝠏" },
    ScriptSampleEntry{ tag: ['S', 'h', 'a', 'w'], sample: "𐑐𐑑𐑒𐑓𐑔𐑕𐑖𐑗𐑘𐑙𐑚𐑛𐑜𐑝𐑞𐑟" },
    ScriptSampleEntry{ tag: ['S', 'h', 'r', 'd'], sample: "𑆀𑆁𑆂𑆃𑆄𑆅𑆆𑆇𑆈𑆉𑆊𑆋𑆌𑆍𑆎𑆏" },
    ScriptSampleEntry{ tag: ['S', 'i', 'd', 'd'], sample: "𑖀𑖁𑖂𑖃𑖄𑖅𑖆𑖇𑖈𑖉𑖊𑖋𑖌𑖍𑖎𑖏" },
    ScriptSampleEntry{ tag: ['S', 'i', 'n', 'd'], sample: "𑊰𑊱𑊲𑊳𑊴𑊵𑊶𑊷𑊸𑊹𑊺𑊻𑊼𑊽𑊾𑊿" },
    ScriptSampleEntry{ tag: ['S', 'i', 'n', 'h'], sample: "ඁංඃඅආඇඈඉඊඋඌඍඎඏඐඑ" },
    ScriptSampleEntry{ tag: ['S', 'o', 'g', 'd'], sample: "𐼰𐼱𐼲𐼳𐼴𐼵𐼶𐼷𐼸𐼹𐼺𐼻𐼼𐼽𐼾𐼿" },
    ScriptSampleEntry{ tag: ['S', 'o', 'g', 'o'], sample: "𐼀𐼁𐼂𐼃𐼄𐼅𐼆𐼇𐼈𐼉𐼊𐼋𐼌𐼍𐼎𐼏" },
    ScriptSampleEntry{ tag: ['S', 'o', 'r', 'a'], sample: "𑃐𑃑𑃒𑃓𑃔𑃕𑃖𑃗𑃘𑃙𑃚𑃛𑃜𑃝𑃞𑃟" },
    ScriptSampleEntry{ tag: ['S', 'o', 'y', 'o'], sample: "𑩐𑩑𑩒𑩓𑩔𑩕𑩖𑩗𑩘𑩙𑩚𑩛𑩜𑩝𑩞𑩟" },
    ScriptSampleEntry{ tag: ['S', 'u', 'n', 'd'], sample: "ᮀᮁᮂᮃᮄᮅᮆᮇᮈᮉᮊᮋᮌᮍᮎᮏ" },
    ScriptSampleEntry{ tag: ['S', 'y', 'l', 'o'], sample: "ꠀꠁꠂꠃꠄꠅ꠆ꠇꠈꠉꠊꠋꠌꠍꠎꠏ" },
    ScriptSampleEntry{ tag: ['S', 'y', 'r', 'c'], sample: "܀܁܂܃܄܅܆܇܈܉܊܋܌܍܏ܐ" },
    ScriptSampleEntry{ tag: ['T', 'a', 'g', 'b'], sample: "ᝠᝡᝢᝣᝤᝥᝦᝧᝨᝩᝪᝫᝬᝮᝯᝰ" },
    ScriptSampleEntry{ tag: ['T', 'a', 'k', 'r'], sample: "𑚀𑚁𑚂𑚃𑚄𑚅𑚆𑚇𑚈𑚉𑚊𑚋𑚌𑚍𑚎𑚏" },
    ScriptSampleEntry{ tag: ['T', 'a', 'l', 'e'], sample: "ᥐᥑᥒᥓᥔᥕᥖᥗᥘᥙᥚᥛᥜᥝᥞᥟ" },
    ScriptSampleEntry{ tag: ['T', 'a', 'l', 'u'], sample: "ᦀᦁᦂᦃᦄᦅᦆᦇᦈᦉᦊᦋᦌᦍᦎᦏ" },
    ScriptSampleEntry{ tag: ['T', 'a', 'm', 'l'], sample: "ஂஃஅஆஇஈஉஊஎஏஐஒஓஔகங" },
    ScriptSampleEntry{ tag: ['T', 'a', 'n', 'g'], sample: "𖿠𗀀𗀁𗀂𗀃𗀄𗀅𗀆𗀇𗀈𗀉𗀊𗀋𗀌𗀍𗀎" },
    ScriptSampleEntry{ tag: ['T', 'a', 'v', 't'], sample: "ꪀꪁꪂꪃꪄꪅꪆꪇꪈꪉꪊꪋꪌꪍꪎꪏ" },
    ScriptSampleEntry{ tag: ['T', 'e', 'l', 'u'], sample: "ఀఁంఃఄఅఆఇఈఉఊఋఌఎఏఐ" },
    ScriptSampleEntry{ tag: ['T', 'f', 'n', 'g'], sample: "ⴰⴱⴲⴳⴴⴵⴶⴷⴸⴹⴺⴻⴼⴽⴾⴿ" },
    ScriptSampleEntry{ tag: ['T', 'g', 'l', 'g'], sample: "ᜀᜁᜂᜃᜄᜅᜆᜇᜈᜉᜊᜋᜌᜍᜎᜏ" },
    ScriptSampleEntry{ tag: ['T', 'h', 'a', 'a'], sample: "ހށނރބޅކއވމފދތލގޏ" },
    ScriptSampleEntry{ tag: ['T', 'h', 'a', 'i'], sample: "กขฃคฅฆงจฉชซฌญฎฏฐ" },
    ScriptSampleEntry{ tag: ['T', 'i', 'b', 't'], sample: "ༀ༁༂༃༄༅༆༇༈༉༊་༌།༎༏" },
    ScriptSampleEntry{ tag: ['T', 'i', 'r', 'h'], sample: "𑒀𑒁𑒂𑒃𑒄𑒅𑒆𑒇𑒈𑒉𑒊𑒋𑒌𑒍𑒎𑒏" },
    ScriptSampleEntry{ tag: ['T', 'n', 's', 'a'], sample: "𖩰𖩱𖩲𖩳𖩴𖩵𖩶𖩷𖩸𖩹𖩺𖩻𖩼𖩽𖩾𖩿" },
    ScriptSampleEntry{ tag: ['T', 'o', 't', 'o'], sample: "𞊐𞊑𞊒𞊓𞊔𞊕𞊖𞊗𞊘𞊙𞊚𞊛𞊜𞊝𞊞𞊟" },
    ScriptSampleEntry{ tag: ['U', 'g', 'a', 'r'], sample: "𐎀𐎁𐎂𐎃𐎄𐎅𐎆𐎇𐎈𐎉𐎊𐎋𐎌𐎍𐎎𐎏" },
    ScriptSampleEntry{ tag: ['V', 'a', 'i', 'i'], sample: "ꔀꔁꔂꔃꔄꔅꔆꔇꔈꔉꔊꔋꔌꔍꔎꔏ" },
    ScriptSampleEntry{ tag: ['V', 'i', 't', 'h'], sample: "𐕰𐕱𐕲𐕳𐕴𐕵𐕶𐕷𐕸𐕹𐕺𐕼𐕽𐕾𐕿𐖀" },
    ScriptSampleEntry{ tag: ['W', 'a', 'r', 'a'], sample: "𑢠𑢡𑢢𑢣𑢤𑢥𑢦𑢧𑢨𑢩𑢪𑢫𑢬𑢭𑢮𑢯" },
    ScriptSampleEntry{ tag: ['W', 'c', 'h', 'o'], sample: "𞋀𞋁𞋂𞋃𞋄𞋅𞋆𞋇𞋈𞋉𞋊𞋋𞋌𞋍𞋎𞋏" },
    ScriptSampleEntry{ tag: ['X', 'p', 'e', 'o'], sample: "𐎠𐎡𐎢𐎣𐎤𐎥𐎦𐎧𐎨𐎩𐎪𐎫𐎬𐎭𐎮𐎯" },
    ScriptSampleEntry{ tag: ['X', 's', 'u', 'x'], sample: "𒀀𒀁𐀂𒀃𒀄𒀅𒀆𒀇𒀈𒀉𒀊𒀋𒀌𒀍𒀎𒀏" },
    ScriptSampleEntry{ tag: ['Y', 'e', 'z', 'i'], sample: "𐺀𐺁𐺂𐺃𐺄𐺅𐺆𐺇𐺈𐺉𐺊𐺋𐺌𐺍𐺎𐺏" },
    ScriptSampleEntry{ tag: ['Y', 'i', 'i', 'i'], sample: "ꀀꀁꀂꀃꀄꀅꀆꀇꀈꀉꀊꀋꀌꀍꀎꀏ" },
    ScriptSampleEntry{ tag: ['Z', 'a', 'n', 'b'], sample: "𑨀𑨁𑨂𑨃𑨄𑨅𑨆𑨇𑨈𑨉𑨊𑨋𑨌𑨍𑨎𑨏" },
];

/// Returns the complete sorted table mapping Unicode scripts to sample strings.
pub fn allScriptSamples(): []const ScriptSampleEntry {
    return &SCRIPT_SAMPLES;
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

/// Returns a sample string containing representative characters for `script`
/// using binary search over `SCRIPT_SAMPLES` (matching `fontique/src/script.rs`).
pub fn scriptSampleText(script: ScriptTag): ([]const u8)? {
    const target = script.toU32();
    let lo: usize = 0;
    let hi: usize = SCRIPT_SAMPLES.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const entry = SCRIPT_SAMPLES[mid];
        const key = ScriptTag{ bytes: entry.tag }.toU32();
        if (key < target) {
            lo = mid + 1;
        } else if (key > target) {
            hi = mid;
        } else {
            return entry.sample;
        }
    }
    return null;
}

// ============================================================================
// 3. Script/Locale Fallback Map (1:1 port of fontique/src/fallback.rs)
// ============================================================================

/// Result of canonicalizing a `(script, language, region, script_hint)` tuple
/// for font fallback lookup.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct CanonicalLocaleResult {
    /// `true` if the locale is the default language/region for the script.
    is_default: bool = true,
    /// `true` if fontique tracks fallback mappings for this script/locale pair.
    is_tracked: bool = true,
    /// Canonical BCP-47 locale tag, or empty if unspecified/untracked.
    locale: []const u8 = "",
}

/// Canonicalizes a script and BCP-47 locale components into a tracked fallback key
/// (1:1 port of `fontique/src/fallback.rs::canonical_locale`).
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
        if (std.mem.eql(u8, lang, "la") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "la" };
        if (std.mem.eql(u8, lang, "ota") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "ota" };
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
        if (std.mem.eql(u8, lang, "bh") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "bh" };
        if (std.mem.eql(u8, lang, "bho") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "bho" };
        if (std.mem.eql(u8, lang, "brx") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "brx" };
        if (std.mem.eql(u8, lang, "doi") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "doi" };
        if (std.mem.eql(u8, lang, "hne") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "hne" };
        if (std.mem.eql(u8, lang, "kok") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "kok" };
        if (std.mem.eql(u8, lang, "mai") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "mai" };
        if (std.mem.eql(u8, lang, "mr") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "mr" };
        if (std.mem.eql(u8, lang, "bne") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "bne" };
        if (std.mem.eql(u8, lang, "sa") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "sa" };
        if (std.mem.eql(u8, lang, "sat") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "sat" };
        return CanonicalLocaleResult{ is_default: true, is_tracked: false, locale: "" };
    }
    if (script.eql(ScriptTag.fromStr("Ethi"))) {
        if (std.mem.eql(u8, lang, "gez") && region.len == 0) return CanonicalLocaleResult{ is_default: true, is_tracked: true, locale: "gez" };
        if (std.mem.eql(u8, lang, "am") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "am" };
        if (std.mem.eql(u8, lang, "byn") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "byn" };
        if (std.mem.eql(u8, lang, "sid") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "sid" };
        if (std.mem.eql(u8, lang, "ti") && std.mem.eql(u8, region, "ER")) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "ti-ER" };
        if (std.mem.eql(u8, lang, "ti") && std.mem.eql(u8, region, "ET")) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "ti-ET" };
        if (std.mem.eql(u8, lang, "tig") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "tig" };
        if (std.mem.eql(u8, lang, "wal") && region.len == 0) return CanonicalLocaleResult{ is_default: false, is_tracked: true, locale: "wal" };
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

/// Describes a selector for fallback families consisting of a `ScriptTag` and optional locale.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FallbackKey {
    script: ScriptTag = ScriptTag{},
    locale: []const u8 = "",
    is_default: bool = true,
    is_tracked: bool = true,

    /// Creates a new fallback key from the given script and BCP-47 locale components.
    pub static fn init(script: ScriptTag, lang: []const u8, region: []const u8, script_hint: []const u8): FallbackKey {
        const res = canonicalizeLocaleForScript(script, lang, region, script_hint);
        return FallbackKey{
            script: script,
            locale: res.locale,
            is_default: res.is_default,
            is_tracked: res.is_tracked,
        };
    }

    /// Creates a default fallback key for `script` with no locale override.
    pub static fn fromScript(script: ScriptTag): FallbackKey {
        return FallbackKey{ script: script, locale: "", is_default: true, is_tracked: true };
    }

    /// Returns the requested script tag.
    pub fn scriptTag(): ScriptTag {
        return _.script;
    }

    /// Returns the requested canonical locale string, or `null` if none.
    pub fn localeStr(): ([]const u8)? {
        if (_.locale.len == 0) return null;
        return _.locale;
    }

    /// Returns `true` if the requested locale is considered the default for the script.
    pub fn isDefault(): bool {
        return _.is_default;
    }

    /// Returns `true` if the requested script and locale pair is tracked for fallback.
    pub fn isTracked(): bool {
        return _.is_tracked;
    }
}

/// Single script/locale entry stored inside `FallbackMap`.
pub struct FallbackEntry {
    script: ScriptTag = ScriptTag{},
    locale: []const u8 = "",
    is_default: bool = true,
    families: ManagedVec<u32> = ManagedVec<u32>.init(std.heap.page_allocator),

    /// Releases the family ID list held by this entry.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.families.deinit();
    }
}

/// Maps script and language pairs to ordered lists of fallback font family IDs.
pub struct FallbackMap {
    alloc: std.mem.Allocator,
    entries: ManagedVec<FallbackEntry> = ManagedVec<FallbackEntry>.init(std.heap.page_allocator),

    /// Creates an empty `FallbackMap` using the given allocator.
    pub static fn init(alloc: std.mem.Allocator): FallbackMap {
        return FallbackMap{
            alloc: alloc,
            entries: ManagedVec<FallbackEntry>.init(alloc),
        };
    }

    /// Releases all stored fallback entries and family ID lists.
    pub fn deinit(*_) {
        for (*e of _.entries.items) {
            e.deinit(_.alloc);
        }
        _.entries.deinit();
    }

    /// Clears all fallback entries while retaining allocated outer capacity.
    pub fn clear(*_) {
        for (*e of _.entries.items) {
            e.deinit(_.alloc);
        }
        _.entries.clearRetainingCapacity();
    }

    /// Returns the number of script/locale fallback entries currently stored.
    pub fn len(): usize {
        return _.entries.items.len;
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

    /// Returns the font fallback family IDs for the given key, or `null` if none registered.
    pub fn get(key: FallbackKey): ([]const u32)? {
        if (idx := _.findEntry(key)) {
            return _.entries.items[idx].families.items;
        }
        return null;
    }

    /// Inserts or replaces the fallback families for the given script and language.
    /// Returns `false` if the script/locale pair is not tracked.
    pub fn set(*_, key: FallbackKey, family_ids: []const u32): bool! {
        if (!key.is_tracked) return false;
        if (idx := _.findEntry(key)) {
            _.entries.items[idx].families.clearRetainingCapacity();
            for (fid of family_ids) {
                _.entries.items[idx].families.push(fid)?;
            }
            return true;
        }
        let entry = FallbackEntry{
            script: key.script,
            locale: key.locale,
            is_default: key.is_default,
            families: ManagedVec<u32>.init(_.alloc),
        };
        for (fid of family_ids) {
            entry.families.push(fid)?;
        }
        _.entries.push(entry)?;
        return true;
    }

    /// Inserts or appends the fallback families for the given script and language.
    /// Returns `false` if the script/locale pair is not tracked.
    pub fn append(*_, key: FallbackKey, family_ids: []const u32): bool! {
        if (!key.is_tracked) return false;
        if (idx := _.findEntry(key)) {
            for (fid of family_ids) {
                _.entries.items[idx].families.push(fid)?;
            }
            return true;
        }
        return _.set(key, family_ids);
    }
}
