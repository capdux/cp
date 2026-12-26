// OpenType 1.9 GSUB Glyph Shaping Engine.
//
// Implements feature query and glyph stream substitution over `FontRef`'s `GSUB`
// table following OpenType 1.9 lookup ordering semantics:
// - ScriptList resolution (`script` -> `DFLT` -> first script)
// - LangSys resolution (`lang` -> `DefaultLangSys` -> first langSys)
// - RequiredFeatureIndex + active FeatureList lookup collection, deduplicated
//   and sorted strictly ascending by LookupList index
// - Lookup Type 1 (SingleSubst Format 1 & 2)
// - Lookup Type 2 (MultipleSubst Format 1, 1->N)
// - Lookup Type 3 (AlternateSubst Format 1, 1-based `feature.value` clamped)
// - Lookup Type 4 (LigatureSubst Format 1, greedy longest match)
// - Lookup Type 7 (ExtensionSubst Format 1, unwrapped to Type 1/2/3/4)
// - Coverage Format 1 & Format 2 and GDEF-backed LookupFlag filtering

import { ManagedVec } from "cap:col";
import { Tag, GlyphId16 } from "../../../font-types/src/index.cp";
import { FontRef } from "../font_ref.cp";
import { Gdef } from "./gdef.cp";
import {
    SCRIPT_DFLT,
    ScriptList,
    Script,
    LangSys,
    FeatureList,
    LookupList,
    LookupHeader,
    LookupFlag,
} from "./layout_common.cp";
import {
    Gsub,
    GsubLookupType,
    SingleSubst,
    MultipleSubst,
    AlternateSubst,
    LigatureSubst,
    ExtensionSubst,
    ResolvedGsubSubtable,
    gsubLookupTypeFromU16,
} from "./gsub.cp";

/// OpenType feature setting specifying a 4-byte feature `tag` and selector `value`.
/// `value == 0` disables the feature; `value >= 1` enables it (1-based index for AlternateSubst).
pub struct OtFeatureSetting {
    pub tag: Tag;
    pub value: u32 = 1;
}

struct ActiveLookup {
    lookupIndex: u16;
    featureValue: u32;
}

/// Resolve a `Script` table by `script` tag, falling back to `DFLT` and optionally the first script.
fn resolveScript(scriptList: ScriptList, script: Tag, allowFirstFallback: bool): Script? {
    if (s := scriptList.findScript(script) catch null) {
        return s;
    }
    if (!script.eql(SCRIPT_DFLT)) {
        if (dflt := scriptList.findScript(SCRIPT_DFLT) catch null) {
            return dflt;
        }
    }
    if (allowFirstFallback && !scriptList.isEmpty()) {
        return scriptList.getScript(0) catch null;
    }
    return null;
}

/// Resolve a `LangSys` table by optional `lang` tag, falling back to `DefaultLangSys`.
fn resolveLangSys(scriptObj: Script, lang: Tag?): LangSys? {
    if (langTag := lang) {
        if (ls := scriptObj.findLangSys(langTag) catch null) {
            return ls;
        }
    }
    if (dflt := scriptObj.defaultLangSys() catch null) {
        return dflt;
    }
    if (scriptObj.len() > 0) {
        return scriptObj.getLangSys(0) catch null;
    }
    return null;
}

/// Look up the last matching `OtFeatureSetting.value` for `tag` in `features`.
fn findFeatureSettingValue(features: []const OtFeatureSetting, tag: Tag): u32? {
    const target = tag.toU32();
    let i: usize = features.len;
    while (i > 0) {
        i -= 1;
        if (features[i].tag.toU32() == target) {
            return features[i].value;
        }
    }
    return null;
}

/// Sort `ActiveLookup` entries strictly ascending by `lookupIndex` (in-place insertion sort).
fn sortActiveLookups(slice: []ActiveLookup) {
    let i: usize = 1;
    while (i < slice.len) {
        const key = slice[i];
        let j: usize = i;
        while (j > 0 && slice[j - 1].lookupIndex > key.lookupIndex) {
            slice[j] = slice[j - 1];
            j -= 1;
        }
        slice[j] = key;
        i += 1;
    }
}

/// Deduplicate a sorted `ManagedVec<ActiveLookup>` by `lookupIndex`, preserving the largest non-zero value.
fn dedupSortedLookups(lookups: *ManagedVec<ActiveLookup>): void! {
    const n = lookups.length();
    if (n <= 1) return;
    let slice = lookups.asMutSlice();
    let writeIdx: usize = 0;
    let readIdx: usize = 1;
    while (readIdx < n) {
        if (slice[readIdx].lookupIndex == slice[writeIdx].lookupIndex) {
            if (slice[readIdx].featureValue > slice[writeIdx].featureValue) {
                slice[writeIdx].featureValue = slice[readIdx].featureValue;
            }
        } else {
            writeIdx += 1;
            slice[writeIdx] = slice[readIdx];
        }
        readIdx += 1;
    }
    const newLen = writeIdx + 1;
    while (lookups.length() > newLen) {
        * = lookups.pop();
    }
}

/// Append all lookup indices from `featureIdx` into `activeLookups`.
fn collectFeatureLookupIndices(
    featureList: FeatureList,
    featureIdx: u16,
    featureValue: u32,
    activeLookups: *ManagedVec<ActiveLookup>,
): void! {
    const feat = featureList.getFeature(@as(usize, featureIdx)) catch return;
    let j: usize = 0;
    while (j < feat.len()) {
        if (lIdx := feat.getLookupIndex(j)) {
            activeLookups.push(ActiveLookup {
                lookupIndex: lIdx,
                featureValue: featureValue,
            })?;
        }
        j += 1;
    }
}

/// Evaluate whether `gid` should be ignored under `flag` and optional `Gdef`.
fn shouldIgnoreGlyph(gdef: Gdef?, flag: LookupFlag, markFilteringSet: u16?, gid: u16): bool {
    if (flag.bits == 0) return false;
    if (gdefVal := gdef) {
        return gdefVal.shouldSkipGlyph(GlyphId16.new(gid), flag, markFilteringSet);
    }
    return false;
}

/// Resolve a GSUB lookup subtable, unwrapping Type 7 `ExtensionSubst` into its target lookup type.
fn resolveSubtableUnwrapped(lookup: LookupHeader, subtableIndex: usize): ResolvedGsubSubtable? {
    const rawSub = lookup.subtableData(subtableIndex) catch return null;
    const baseType = gsubLookupTypeFromU16(lookup.lookupType) orelse return null;
    if (baseType == GsubLookupType.Extension) {
        const ext = ExtensionSubst.read(rawSub) catch return null;
        const innerType = ext.lookupType() orelse return null;
        const innerData = ext.extensionData() catch return null;
        return ResolvedGsubSubtable {
            lookupType: innerType,
            data: innerData,
        };
    }
    return ResolvedGsubSubtable {
        lookupType: baseType,
        data: rawSub,
    };
}

/// Apply one GSUB lookup to `glyphs` using reusable `scratch` buffer.
fn applyLookupToGlyphs(
    lookup: LookupHeader,
    featureValue: u32,
    gdef: Gdef?,
    glyphs: *ManagedVec<u16>,
    scratch: *ManagedVec<u16>,
): void! {
    const input = glyphs.asSlice();
    if (input.len == 0 || lookup.isEmpty()) return;

    scratch.clearRetainingCapacity();
    let changed = false;
    let pos: usize = 0;

    while (pos < input.len) {
        const curGid = input[pos];
        if (shouldIgnoreGlyph(gdef, lookup.lookupFlag, lookup.markFilteringSet, curGid)) {
            scratch.push(curGid)?;
            pos += 1;
            continue;
        }

        const curGlyph = GlyphId16.new(curGid);
        let matched = false;
        let subIdx: usize = 0;

        while (subIdx < lookup.len()) {
            const resolved = resolveSubtableUnwrapped(lookup, subIdx) orelse {
                subIdx += 1;
                continue;
            };

            switch (resolved.lookupType) {
                GsubLookupType.Single => {
                    const single = SingleSubst.read(resolved.data) catch {
                        subIdx += 1;
                        continue;
                    };
                    if (subst := single.substitute(curGlyph)) {
                        scratch.push(subst.raw)?;
                        pos += 1;
                        matched = true;
                        changed = true;
                        break;
                    }
                },
                GsubLookupType.Multiple => {
                    const mult = MultipleSubst.read(resolved.data) catch {
                        subIdx += 1;
                        continue;
                    };
                    const maybeSeq = mult.substituteForGlyph(curGlyph) catch null;
                    if (seq := maybeSeq) {
                        let k: usize = 0;
                        while (k < seq.len()) {
                            if (rep := seq.getGlyph(k)) {
                                scratch.push(rep.raw)?;
                            }
                            k += 1;
                        }
                        pos += 1;
                        matched = true;
                        changed = true;
                        break;
                    }
                },
                GsubLookupType.Alternate => {
                    const alt = AlternateSubst.read(resolved.data) catch {
                        subIdx += 1;
                        continue;
                    };
                    const maybeSet = alt.alternatesForGlyph(curGlyph) catch null;
                    if (altSet := maybeSet) {
                        if (altSet.len() > 0) {
                            let altIdx: usize = if (featureValue > 0) @as(usize, featureValue - 1) else 0;
                            if (altIdx >= altSet.len()) {
                                altIdx = altSet.len() - 1;
                            }
                            if (chosen := altSet.getAlternate(altIdx)) {
                                scratch.push(chosen.raw)?;
                                pos += 1;
                                matched = true;
                                changed = true;
                                break;
                            }
                        }
                    }
                },
                GsubLookupType.Ligature => {
                    const ligSubst = LigatureSubst.read(resolved.data) catch {
                        subIdx += 1;
                        continue;
                    };
                    const maybeLigSet = ligSubst.ligatureSetForGlyph(curGlyph) catch null;
                    if (ligSet := maybeLigSet) {
                        let foundLig = false;
                        let bestCompCount: usize = 0;
                        let bestEndPos: usize = pos + 1;
                        let bestLigGlyph: u16 = curGid;

                        let li: usize = 0;
                        while (li < ligSet.len()) {
                            const lig = ligSet.getLigature(li) catch {
                                li += 1;
                                continue;
                            };
                            const compCount = @as(usize, lig.componentCount);
                            if (compCount > 0 && compCount > bestCompCount) {
                                const tailLen = compCount - 1;
                                let scanPos = pos + 1;
                                let ci: usize = 0;
                                let ok = true;
                                while (ci < tailLen) {
                                    while (scanPos < input.len && shouldIgnoreGlyph(gdef, lookup.lookupFlag, lookup.markFilteringSet, input[scanPos])) {
                                        scanPos += 1;
                                    }
                                    if (scanPos >= input.len) {
                                        ok = false;
                                        break;
                                    }
                                    const expected = lig.data.readGlyphId16(4 + ci * 2) catch {
                                        ok = false;
                                        break;
                                    };
                                    if (input[scanPos] != expected.raw) {
                                        ok = false;
                                        break;
                                    }
                                    scanPos += 1;
                                    ci += 1;
                                }
                                if (ok) {
                                    foundLig = true;
                                    bestCompCount = compCount;
                                    bestEndPos = scanPos;
                                    bestLigGlyph = lig.ligatureGlyph.raw;
                                }
                            }
                            li += 1;
                        }

                        if (foundLig) {
                            scratch.push(bestLigGlyph)?;
                            // Preserve any ignored glyphs (e.g. combining marks) that appeared
                            // between matched ligature components.
                            let keepPos = pos + 1;
                            while (keepPos < bestEndPos) {
                                if (shouldIgnoreGlyph(gdef, lookup.lookupFlag, lookup.markFilteringSet, input[keepPos])) {
                                    scratch.push(input[keepPos])?;
                                }
                                keepPos += 1;
                            }
                            pos = bestEndPos;
                            matched = true;
                            changed = true;
                            break;
                        }
                    }
                },
                else => {},
            }

            subIdx += 1;
        }

        if (!matched) {
            scratch.push(curGid)?;
            pos += 1;
        }
    }

    if (changed) {
        glyphs.clearRetainingCapacity();
        glyphs.appendSlice(scratch.asSlice())?;
    }
}

/// Check whether the font's `GSUB` table declares feature `tag` under `script` (with `DFLT` fallback)
/// and its `DefaultLangSys`.
pub fn hasGsubFeature(font: &FontRef, script: Tag, tag: Tag): bool {
    const gsub = font.gsub() catch return false;
    const scriptList = gsub.scriptList() catch return false;
    const scriptObj = resolveScript(scriptList, script, false) orelse return false;
    const maybeLangSys = scriptObj.defaultLangSys() catch return false;
    const langSys = maybeLangSys orelse return false;
    const featureList = gsub.featureList() catch return false;

    const target = tag.toU32();
    if (reqIdx := langSys.requiredFeatureIndex()) {
        if (reqRec := featureList.getRecord(@as(usize, reqIdx)) catch null) {
            if (reqRec.featureTag.toU32() == target) {
                return true;
            }
        }
    }

    let i: usize = 0;
    while (i < langSys.len()) {
        const featIdx = langSys.getFeatureIndex(i) orelse break;
        if (rec := featureList.getRecord(@as(usize, featIdx)) catch null) {
            if (rec.featureTag.toU32() == target) {
                return true;
            }
        }
        i += 1;
    }
    return false;
}

/// Apply OpenType 1.9 `GSUB` shaping in-place to `glyphs` for the given `script`, optional `lang`,
/// and `features` settings.
pub fn shapeGsubGlyphs(
    alloc: std.mem.Allocator,
    font: &FontRef,
    script: Tag,
    lang: Tag?,
    features: []const OtFeatureSetting,
    glyphs: *ManagedVec<u16>,
): void! {
    if (glyphs.length() == 0) return;

    const gsub = font.gsub() catch return;
    const scriptList = gsub.scriptList() catch return;
    const scriptObj = resolveScript(scriptList, script, true) orelse return;
    const langSys = resolveLangSys(scriptObj, lang) orelse return;
    const featureList = gsub.featureList() catch return;
    const lookupList = gsub.lookupList() catch return;

    let activeLookups = ManagedVec<ActiveLookup>.init(alloc);

    if (reqIdx := langSys.requiredFeatureIndex()) {
        if (reqRec := featureList.getRecord(@as(usize, reqIdx)) catch null) {
            let reqVal: u32 = 1;
            if (overrideVal := findFeatureSettingValue(features, reqRec.featureTag)) {
                reqVal = overrideVal;
            }
            if (reqVal > 0) {
                collectFeatureLookupIndices(featureList, reqIdx, reqVal, *activeLookups)?;
            }
        }
    }

    let i: usize = 0;
    while (i < langSys.len()) {
        const featIdx = langSys.getFeatureIndex(i) orelse break;
        if (rec := featureList.getRecord(@as(usize, featIdx)) catch null) {
            if (val := findFeatureSettingValue(features, rec.featureTag)) {
                if (val > 0) {
                    collectFeatureLookupIndices(featureList, featIdx, val, *activeLookups)?;
                }
            }
        }
        i += 1;
    }

    if (activeLookups.isEmpty()) return;

    sortActiveLookups(activeLookups.asMutSlice());
    dedupSortedLookups(*activeLookups)?;

    const maybeGdef: Gdef? = font.gdef() catch null;
    let scratch = ManagedVec<u16>.init(alloc);

    let li: usize = 0;
    while (li < activeLookups.length()) {
        const active = activeLookups.get(li) orelse break;
        if (lookup := lookupList.getLookup(@as(usize, active.lookupIndex)) catch null) {
            applyLookupToGlyphs(lookup, active.featureValue, maybeGdef, glyphs, *scratch)?;
        }
        li += 1;
    }
}
