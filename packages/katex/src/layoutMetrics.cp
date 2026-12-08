// KaTeX TeXbook Layout Metrics (Rule 11 Radicals, Rule 12 Accents, Rule 15 Fractions, Rule 21 Boxes)
// Ported from src/functions/genfrac.ts, sqrt.ts, accent.ts, enclose.ts
const std = @import("std");
import { Style } from "./style.cp";
import { Options } from "./options.cp";
import { FontMetrics } from "./fontMetrics.cp";
import { maxF64 } from "./utils.cp";

pub struct FractionLayout {
    numShift: f64,
    denomShift: f64,
    ruleWidth: f64,
    axisHeight: f64,
    totalHeight: f64,
    totalDepth: f64,
    delimSize: f64,
}

/// Compute exact TeXbook Rule 15b-15e fraction vertical layout geometry.
pub fn computeFractionLayout(
    numHeight: f64,
    numDepth: f64,
    denomHeight: f64,
    denomDepth: f64,
    hasBarLine: bool,
    explicitBarThickness: f64?,
    options: Options,
): FractionLayout {
    const fm = options.fontMetrics();
    const style = options.style;
    const isDisplay = style.isDisplay();

    const ruleWidth = if (!hasBarLine)
        0.0
    else if (t := explicitBarThickness)
        maxF64(t, options.minRuleThickness)
    else
        maxF64(fm.defaultRuleThickness, options.minRuleThickness);

    const axisHeight = fm.axisHeight;

    // Rule 15b: initial shifts
    let numShift = if (isDisplay)
        fm.num1
    else if (ruleWidth > 0.0)
        fm.num2
    else
        fm.num3;
    let denomShift = if (isDisplay) fm.denom1 else fm.denom2;

    if (ruleWidth == 0.0) {
        // Rule 15c: generalized fraction without bar line (e.g. \binom, \atop)
        const clearance = if (isDisplay) 7.0 * fm.defaultRuleThickness else 3.0 * fm.defaultRuleThickness;
        const delta = (numShift - numDepth) - (denomHeight - denomShift);
        if (delta < clearance) {
            const adj = 0.5 * (clearance - delta);
            numShift += adj;
            denomShift += adj;
        }
    } else {
        // Rule 15d: fraction with bar line
        const clearance = if (isDisplay) 3.0 * ruleWidth else ruleWidth;
        const topBar = axisHeight + 0.5 * ruleWidth;
        const botBar = axisHeight - 0.5 * ruleWidth;

        if (numShift - numDepth - topBar < clearance) {
            numShift = topBar + clearance + numDepth;
        }
        if (botBar - (denomHeight - denomShift) < clearance) {
            denomShift = denomHeight - botBar + clearance;
        }
    }

    const totalHeight = numShift + numHeight;
    const totalDepth = denomShift + denomDepth;
    const delimSize = if (isDisplay) fm.delim1 else fm.delim2;

    return FractionLayout{
        numShift: numShift,
        denomShift: denomShift,
        ruleWidth: ruleWidth,
        axisHeight: axisHeight,
        totalHeight: totalHeight,
        totalDepth: totalDepth,
        delimSize: delimSize,
    };
}

pub struct RadicalLayout {
    theta: f64,
    lineClearance: f64,
    minHeight: f64,
    extraVinculum: f64,
    rootRaiseRatio: f64,
    rootLeftKern: f64,
    rootRightKern: f64,
}

/// Compute exact TeXbook Rule 11 square-root radical layout geometry.
pub fn computeRadicalLayout(
    innerHeight: f64,
    innerDepth: f64,
    options: Options,
): RadicalLayout {
    const fm = options.fontMetrics();
    const extraVinculum = maxF64(0.0, options.minRuleThickness - fm.sqrtRuleThickness);
    const theta = fm.sqrtRuleThickness + extraVinculum;
    const phi = if (options.style.isDisplay()) fm.xHeight else theta;
    const lineClearance = theta + 0.25 * phi;
    const minHeight = innerHeight + innerDepth + lineClearance + theta;

    return RadicalLayout{
        theta: theta,
        lineClearance: lineClearance,
        minHeight: minHeight,
        extraVinculum: extraVinculum,
        rootRaiseRatio: 0.6,
        rootLeftKern: 5.0 / 18.0,
        rootRightKern: -10.0 / 18.0,
    };
}

pub struct AccentLayout {
    clearance: f64,
    skewShift: f64,
    accentRaise: f64,
}

/// Compute exact TeXbook Rule 12 accent positioning geometry.
pub fn computeAccentLayout(
    baseHeight: f64,
    baseSkew: f64,
    baseItalic: f64,
    isStretchy: bool,
    isShifty: bool,
    options: Options,
): AccentLayout {
    const fm = options.fontMetrics();
    const clearance = if (isStretchy)
        baseHeight
    else
        if (baseHeight < fm.xHeight) baseHeight else fm.xHeight;
    const skewShift = if (isShifty) baseSkew else 0.0;
    const accentRaise = baseHeight - clearance;
    * = baseItalic;
    return AccentLayout{
        clearance: clearance,
        skewShift: skewShift,
        accentRaise: accentRaise,
    };
}

pub struct EncloseLayout {
    padding: f64,
    borderWidth: f64,
    totalHeight: f64,
    totalDepth: f64,
}

/// Compute exact LaTeX `\fbox`, `\boxed`, `\colorbox`, `\fcolorbox` box geometry.
pub fn computeEncloseLayout(
    innerHeight: f64,
    innerDepth: f64,
    hasBorder: bool,
    options: Options,
): EncloseLayout {
    const fm = options.fontMetrics();
    const pad = fm.fboxsep;
    const border = if (hasBorder) maxF64(fm.fboxrule, options.minRuleThickness) else 0.0;
    return EncloseLayout{
        padding: pad,
        borderWidth: border,
        totalHeight: innerHeight + pad + border,
        totalDepth: innerDepth + pad + border,
    };
}

pub struct ArrayRowMetrics {
    arstrutHeight: f64,
    arstrutDepth: f64,
    jot: f64,
    doubleRuleSep: f64,
    arrayRuleWidth: f64,
}

/// Compute array/matrix strut height, depth, jot spacing, and rule widths.
pub fn computeArrayMetrics(arraystretch: f64, addJot: bool, options: Options): ArrayRowMetrics {
    const fm = options.fontMetrics();
    const baselineskip = 1.2 * arraystretch;
    const arstrutHeight = 0.7 * baselineskip;
    const arstrutDepth = 0.3 * baselineskip;
    const jot = if (addJot) 0.3 else 0.0;
    return ArrayRowMetrics{
        arstrutHeight: arstrutHeight,
        arstrutDepth: arstrutDepth,
        jot: jot,
        doubleRuleSep: fm.doubleRuleSep,
        arrayRuleWidth: maxF64(fm.arrayRuleWidth, options.minRuleThickness),
    };
}
