// KaTeX Font Metrics (TeX sigmas, xis, character metrics lookup)
// Ported from src/fontMetrics.ts
const std = @import("std");
import { Mode } from "./types.cp";
import { supportedCodepoint } from "./unicodeScripts.cp";
import { decodeUtf8At } from "./utils.cp";
import { lookupMetricRowA, MetricRow } from "./fontMetricsDataA.cp";
import { lookupMetricRowB } from "./fontMetricsDataB.cp";
import { lookupMetricRowC } from "./fontMetricsDataC.cp";

pub struct CharacterMetrics {
    depth: f64 = 0.0,
    height: f64 = 0.0,
    italic: f64 = 0.0,
    skew: f64 = 0.0,
    width: f64 = 0.0,
}

pub struct FontMetrics {
    cssEmPerMu: f64,
    slant: f64,
    space: f64,
    stretch: f64,
    shrink: f64,
    xHeight: f64,
    quad: f64,
    extraSpace: f64,
    num1: f64,
    num2: f64,
    num3: f64,
    denom1: f64,
    denom2: f64,
    sup1: f64,
    sup2: f64,
    sup3: f64,
    sub1: f64,
    sub2: f64,
    supDrop: f64,
    subDrop: f64,
    delim1: f64,
    delim2: f64,
    axisHeight: f64,
    defaultRuleThickness: f64,
    bigOpSpacing1: f64,
    bigOpSpacing2: f64,
    bigOpSpacing3: f64,
    bigOpSpacing4: f64,
    bigOpSpacing5: f64,
    sqrtRuleThickness: f64,
    ptPerEm: f64,
    doubleRuleSep: f64,
    arrayRuleWidth: f64,
    fboxsep: f64,
    fboxrule: f64,
}

pub const GLOBAL_METRICS: [3]FontMetrics = [
    // Size index 0: textstyle (size >= 5, >= 9pt)
    FontMetrics{
        cssEmPerMu: 1.000 / 18.0,
        slant: 0.250,
        space: 0.000,
        stretch: 0.000,
        shrink: 0.000,
        xHeight: 0.431,
        quad: 1.000,
        extraSpace: 0.000,
        num1: 0.677,
        num2: 0.394,
        num3: 0.444,
        denom1: 0.686,
        denom2: 0.345,
        sup1: 0.413,
        sup2: 0.363,
        sup3: 0.289,
        sub1: 0.150,
        sub2: 0.247,
        supDrop: 0.386,
        subDrop: 0.050,
        delim1: 2.390,
        delim2: 1.010,
        axisHeight: 0.250,
        defaultRuleThickness: 0.04,
        bigOpSpacing1: 0.111,
        bigOpSpacing2: 0.166,
        bigOpSpacing3: 0.2,
        bigOpSpacing4: 0.6,
        bigOpSpacing5: 0.1,
        sqrtRuleThickness: 0.04,
        ptPerEm: 10.0,
        doubleRuleSep: 0.2,
        arrayRuleWidth: 0.04,
        fboxsep: 0.3,
        fboxrule: 0.04,
    },
    // Size index 1: scriptstyle (size 3..4, 7-8pt)
    FontMetrics{
        cssEmPerMu: 1.171 / 18.0,
        slant: 0.250,
        space: 0.000,
        stretch: 0.000,
        shrink: 0.000,
        xHeight: 0.431,
        quad: 1.171,
        extraSpace: 0.000,
        num1: 0.732,
        num2: 0.384,
        num3: 0.471,
        denom1: 0.752,
        denom2: 0.344,
        sup1: 0.503,
        sup2: 0.431,
        sup3: 0.286,
        sub1: 0.143,
        sub2: 0.286,
        supDrop: 0.353,
        subDrop: 0.071,
        delim1: 1.700,
        delim2: 1.157,
        axisHeight: 0.250,
        defaultRuleThickness: 0.049,
        bigOpSpacing1: 0.111,
        bigOpSpacing2: 0.166,
        bigOpSpacing3: 0.2,
        bigOpSpacing4: 0.611,
        bigOpSpacing5: 0.143,
        sqrtRuleThickness: 0.04,
        ptPerEm: 10.0,
        doubleRuleSep: 0.2,
        arrayRuleWidth: 0.04,
        fboxsep: 0.3,
        fboxrule: 0.04,
    },
    // Size index 2: scriptscriptstyle (size 1..2, 5-6pt)
    FontMetrics{
        cssEmPerMu: 1.472 / 18.0,
        slant: 0.250,
        space: 0.000,
        stretch: 0.000,
        shrink: 0.000,
        xHeight: 0.431,
        quad: 1.472,
        extraSpace: 0.000,
        num1: 0.925,
        num2: 0.387,
        num3: 0.504,
        denom1: 1.025,
        denom2: 0.532,
        sup1: 0.504,
        sup2: 0.404,
        sup3: 0.294,
        sub1: 0.200,
        sub2: 0.400,
        supDrop: 0.494,
        subDrop: 0.100,
        delim1: 1.980,
        delim2: 1.420,
        axisHeight: 0.250,
        defaultRuleThickness: 0.049,
        bigOpSpacing1: 0.111,
        bigOpSpacing2: 0.166,
        bigOpSpacing3: 0.2,
        bigOpSpacing4: 0.611,
        bigOpSpacing5: 0.143,
        sqrtRuleThickness: 0.04,
        ptPerEm: 10.0,
        doubleRuleSep: 0.2,
        arrayRuleWidth: 0.04,
        fboxsep: 0.3,
        fboxrule: 0.04,
    },
];

pub struct ExtraCharMapping {
    fromCode: u32,
    toCode: u32,
}

const EXTRA_CHAR_MAP: [70]ExtraCharMapping = [
    // Latin-1
    ExtraCharMapping{ fromCode: 0x00C5, toCode: 'A' },
    ExtraCharMapping{ fromCode: 0x00D0, toCode: 'D' },
    ExtraCharMapping{ fromCode: 0x00DE, toCode: 'o' },
    ExtraCharMapping{ fromCode: 0x00E5, toCode: 'a' },
    ExtraCharMapping{ fromCode: 0x00F0, toCode: 'd' },
    ExtraCharMapping{ fromCode: 0x00FE, toCode: 'o' },
    // Cyrillic uppercase
    ExtraCharMapping{ fromCode: 0x0410, toCode: 'A' },
    ExtraCharMapping{ fromCode: 0x0411, toCode: 'B' },
    ExtraCharMapping{ fromCode: 0x0412, toCode: 'B' },
    ExtraCharMapping{ fromCode: 0x0413, toCode: 'F' },
    ExtraCharMapping{ fromCode: 0x0414, toCode: 'A' },
    ExtraCharMapping{ fromCode: 0x0415, toCode: 'E' },
    ExtraCharMapping{ fromCode: 0x0416, toCode: 'K' },
    ExtraCharMapping{ fromCode: 0x0417, toCode: '3' },
    ExtraCharMapping{ fromCode: 0x0418, toCode: 'N' },
    ExtraCharMapping{ fromCode: 0x0419, toCode: 'N' },
    ExtraCharMapping{ fromCode: 0x041A, toCode: 'K' },
    ExtraCharMapping{ fromCode: 0x041B, toCode: 'N' },
    ExtraCharMapping{ fromCode: 0x041C, toCode: 'M' },
    ExtraCharMapping{ fromCode: 0x041D, toCode: 'H' },
    ExtraCharMapping{ fromCode: 0x041E, toCode: 'O' },
    ExtraCharMapping{ fromCode: 0x041F, toCode: 'N' },
    ExtraCharMapping{ fromCode: 0x0420, toCode: 'P' },
    ExtraCharMapping{ fromCode: 0x0421, toCode: 'C' },
    ExtraCharMapping{ fromCode: 0x0422, toCode: 'T' },
    ExtraCharMapping{ fromCode: 0x0423, toCode: 'y' },
    ExtraCharMapping{ fromCode: 0x0424, toCode: 'O' },
    ExtraCharMapping{ fromCode: 0x0425, toCode: 'X' },
    ExtraCharMapping{ fromCode: 0x0426, toCode: 'U' },
    ExtraCharMapping{ fromCode: 0x0427, toCode: 'h' },
    ExtraCharMapping{ fromCode: 0x0428, toCode: 'W' },
    ExtraCharMapping{ fromCode: 0x0429, toCode: 'W' },
    ExtraCharMapping{ fromCode: 0x042A, toCode: 'B' },
    ExtraCharMapping{ fromCode: 0x042B, toCode: 'X' },
    ExtraCharMapping{ fromCode: 0x042C, toCode: 'B' },
    ExtraCharMapping{ fromCode: 0x042D, toCode: '3' },
    ExtraCharMapping{ fromCode: 0x042E, toCode: 'X' },
    ExtraCharMapping{ fromCode: 0x042F, toCode: 'R' },
    // Cyrillic lowercase
    ExtraCharMapping{ fromCode: 0x0430, toCode: 'a' },
    ExtraCharMapping{ fromCode: 0x0431, toCode: 'b' },
    ExtraCharMapping{ fromCode: 0x0432, toCode: 'a' },
    ExtraCharMapping{ fromCode: 0x0433, toCode: 'r' },
    ExtraCharMapping{ fromCode: 0x0434, toCode: 'y' },
    ExtraCharMapping{ fromCode: 0x0435, toCode: 'e' },
    ExtraCharMapping{ fromCode: 0x0436, toCode: 'm' },
    ExtraCharMapping{ fromCode: 0x0437, toCode: 'e' },
    ExtraCharMapping{ fromCode: 0x0438, toCode: 'n' },
    ExtraCharMapping{ fromCode: 0x0439, toCode: 'n' },
    ExtraCharMapping{ fromCode: 0x043A, toCode: 'n' },
    ExtraCharMapping{ fromCode: 0x043B, toCode: 'n' },
    ExtraCharMapping{ fromCode: 0x043C, toCode: 'm' },
    ExtraCharMapping{ fromCode: 0x043D, toCode: 'n' },
    ExtraCharMapping{ fromCode: 0x043E, toCode: 'o' },
    ExtraCharMapping{ fromCode: 0x043F, toCode: 'n' },
    ExtraCharMapping{ fromCode: 0x0440, toCode: 'p' },
    ExtraCharMapping{ fromCode: 0x0441, toCode: 'c' },
    ExtraCharMapping{ fromCode: 0x0442, toCode: 'o' },
    ExtraCharMapping{ fromCode: 0x0443, toCode: 'y' },
    ExtraCharMapping{ fromCode: 0x0444, toCode: 'b' },
    ExtraCharMapping{ fromCode: 0x0445, toCode: 'x' },
    ExtraCharMapping{ fromCode: 0x0446, toCode: 'n' },
    ExtraCharMapping{ fromCode: 0x0447, toCode: 'n' },
    ExtraCharMapping{ fromCode: 0x0448, toCode: 'w' },
    ExtraCharMapping{ fromCode: 0x0449, toCode: 'w' },
    ExtraCharMapping{ fromCode: 0x044A, toCode: 'a' },
    ExtraCharMapping{ fromCode: 0x044B, toCode: 'm' },
    ExtraCharMapping{ fromCode: 0x044C, toCode: 'a' },
    ExtraCharMapping{ fromCode: 0x044D, toCode: 'e' },
    ExtraCharMapping{ fromCode: 0x044E, toCode: 'm' },
    ExtraCharMapping{ fromCode: 0x044F, toCode: 'r' },
];

fn lookupMetricRowAll(font: []const u8, code: u32): MetricRow? {
    if (r := lookupMetricRowA(font, code)) return r;
    if (r := lookupMetricRowB(font, code)) {
        return MetricRow{
            code: r.code,
            depth: r.depth,
            height: r.height,
            italic: r.italic,
            skew: r.skew,
            width: r.width,
        };
    }
    if (r := lookupMetricRowC(font, code)) {
        return MetricRow{
            code: r.code,
            depth: r.depth,
            height: r.height,
            italic: r.italic,
            skew: r.skew,
            width: r.width,
        };
    }
    return null;
}

fn lookupExtraChar(cp: u32): u32? {
    for (entry of EXTRA_CHAR_MAP) {
        if (entry.fromCode == cp) return entry.toCode;
    }
    return null;
}

/// Look up character metrics for a given UTF-8 character string, font name, and mode.
pub fn getCharacterMetrics(character: []const u8, font: []const u8, mode: Mode): CharacterMetrics? {
    if (character.len == 0) return null;
    const decoded = decodeUtf8At(character, 0);
    let ch = decoded.codepoint;
    let row = lookupMetricRowAll(font, ch);
    if (row == null) {
        if (mapped := lookupExtraChar(ch)) {
            ch = mapped;
            row = lookupMetricRowAll(font, ch);
        }
    }
    if (row == null && mode == .text) {
        if (supportedCodepoint(ch)) {
            row = lookupMetricRowAll(font, 77); // 'M'
        }
    }
    if (r := row) {
        return CharacterMetrics{
            depth: r.depth,
            height: r.height,
            italic: r.italic,
            skew: r.skew,
            width: r.width,
        };
    }
    return null;
}

/// Get the global TeX font metrics (sigmas and xis) for a given size index (1..11).
pub fn getGlobalMetrics(size: u8): FontMetrics {
    if (size >= 5) return GLOBAL_METRICS[0];
    if (size >= 3) return GLOBAL_METRICS[1];
    return GLOBAL_METRICS[2];
}
