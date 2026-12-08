// KaTeX TeXbook Rule 18 Superscript & Subscript Geometry Assembly
// Ported from src/functions/utils/assembleSupSub.ts and src/functions/supsub.ts
const std = @import("std");
import { Options } from "./options.cp";
import { Style } from "./style.cp";
import { DomPool, NO_DOM } from "./domTree.cp";
import { makeVList, VListChild } from "./buildCommon.cp";
import { maxF64 } from "./utils.cp";

pub struct SupSubMetrics {
    supShift: f64 = 0.0,
    subShift: f64 = 0.0,
    supKern: f64 = 0.0,
    subKern: f64 = 0.0,
    hasSup: bool = false,
    hasSub: bool = false,
}

/// Compute exact TeXbook Rule 18a-18f vertical shifts for superscript and subscript boxes.
pub fn computeSupSubMetrics(
    baseHeight: f64,
    baseDepth: f64,
    baseItalic: f64,
    isCharBox: bool,
    supHeight: f64,
    supDepth: f64,
    hasSup: bool,
    subHeight: f64,
    subDepth: f64,
    hasSub: bool,
    options: Options,
): SupSubMetrics {
    * = supHeight;
    * = subDepth;
    const fm = options.fontMetrics();
    const style = options.style;
    const supOpts = options.havingStyle(style.sup());
    const subOpts = options.havingStyle(style.sub());

    // Rule 18a: initial shifts from base box
    let supShift: f64 = 0.0;
    let subShift: f64 = 0.0;
    if (!isCharBox) {
        const supRatio = supOpts.sizeMultiplier / options.sizeMultiplier;
        const subRatio = subOpts.sizeMultiplier / options.sizeMultiplier;
        supShift = baseHeight - supOpts.fontMetrics().supDrop * supRatio;
        subShift = baseDepth + subOpts.fontMetrics().subDrop * subRatio;
    }

    // Rule 18c: minimum superscript shift
    const minSupShift = if (style.cramped)
        fm.sup3
    else if (style.isDisplay())
        fm.sup1
    else
        fm.sup2;

    if (hasSup && !hasSub) {
        // Superscript only (Rule 18c)
        supShift = maxF64(maxF64(supShift, minSupShift), supDepth + 0.25 * fm.xHeight);
    } else if (!hasSup && hasSub) {
        // Subscript only (Rule 18b)
        subShift = maxF64(maxF64(subShift, fm.sub1), subHeight - 0.8 * fm.xHeight);
    } else if (hasSup && hasSub) {
        // Both superscript and subscript (Rules 18c, 18d, 18e)
        supShift = maxF64(maxF64(supShift, minSupShift), supDepth + 0.25 * fm.xHeight);
        subShift = maxF64(subShift, fm.sub2);

        const ruleWidth = fm.defaultRuleThickness;
        const maxWidth = 4.0 * ruleWidth;

        // Ensure minimum clearance of 4 * defaultRuleThickness between sup bottom and sub top
        if ((supShift - supDepth) - (subHeight - subShift) < maxWidth) {
            subShift = maxWidth - (supShift - supDepth) + subHeight;
            const psi = 0.8 * fm.xHeight - (supShift - supDepth);
            if (psi > 0.0) {
                supShift += psi;
                subShift -= psi;
            }
        }
    }

    return SupSubMetrics{
        supShift: supShift,
        subShift: subShift,
        supKern: baseItalic,
        subKern: if (hasSup) -baseItalic else 0.0,
        hasSup: hasSup,
        hasSub: hasSub,
    };
}

/// Assemble a centered limits stack (used for `\sum`, `\prod`, `\lim`, `\overbrace`, `\underbrace`).
pub fn assembleLimitsStack(
    dom: *DomPool,
    baseDom: u32,
    supDom: u32,
    subDom: u32,
    baseItalic: f64,
    options: Options,
): !u32 {
    const fm = options.fontMetrics();
    const baseH = dom.get(baseDom).height;
    const baseD = dom.get(baseDom).depth;

    let vChildren = std.ArrayListUnmanaged(VListChild).empty;
    defer vChildren.deinit(dom.allocator);

    if (subDom != NO_DOM) {
        const subH = dom.get(subDom).height;
        const subGap = maxF64(fm.bigOpSpacing2, fm.bigOpSpacing4 - subH);
        try vChildren.append(dom.allocator, VListChild{
            domId: subDom,
            shift: baseD + subGap + subH,
            marginLeft: -baseItalic / 2.0,
        });
    }

    try vChildren.append(dom.allocator, VListChild{
        domId: baseDom,
        shift: 0.0,
    });

    if (supDom != NO_DOM) {
        const supD = dom.get(supDom).depth;
        const supGap = maxF64(fm.bigOpSpacing1, fm.bigOpSpacing3 - supD);
        try vChildren.append(dom.allocator, VListChild{
            domId: supDom,
            shift: -(baseH + supGap + supD),
            marginLeft: baseItalic / 2.0,
        });
    }

    const vlist = try makeVList(dom, vChildren.items);
    const classes: [2][]const u8 = ["mop", "op-limits"];
    const kids: [1]u32 = [vlist];
    const spanId = try dom.makeSpan(&classes, &kids);
    dom.sizeElementFromChildren(spanId);
    return spanId;
}

/// Assemble a side-positioned superscript/subscript DOM span using TeXbook Rule 18 metrics.
pub fn assembleSideSupSub(
    dom: *DomPool,
    supDom: u32,
    subDom: u32,
    metrics: SupSubMetrics,
): !u32 {
    let vChildren = std.ArrayListUnmanaged(VListChild).empty;
    defer vChildren.deinit(dom.allocator);

    if (subDom != NO_DOM && metrics.hasSub) {
        try vChildren.append(dom.allocator, VListChild{
            domId: subDom,
            shift: metrics.subShift,
            marginLeft: metrics.subKern,
        });
    }
    if (supDom != NO_DOM && metrics.hasSup) {
        try vChildren.append(dom.allocator, VListChild{
            domId: supDom,
            shift: -metrics.supShift,
        });
    }

    const vlist = try makeVList(dom, vChildren.items);
    const classes: [1][]const u8 = ["msupsub"];
    const kids: [1]u32 = [vlist];
    const spanId = try dom.makeSpan(&classes, &kids);
    dom.sizeElementFromChildren(spanId);
    return spanId;
}
