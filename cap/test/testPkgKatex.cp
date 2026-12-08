const std = @import("std");
import {
    VERSION,
    SettingsOptions,
    Settings,
    UserMacro,
    OutputType,
    StrictMode,
    Style,
    DISPLAY_STYLE,
    TEXT_STYLE,
    SCRIPT_STYLE,
    Options,
    Measurement,
    validUnit,
    calculateSizeWithMetrics,
    makeEm,
    parseMeasurement,
    getCharacterMetrics,
    getGlobalMetrics,
    getSymbol,
    lookupBuiltinMacro,
    Namespace,
    MacroDefinition,
    Lexer,
    wideCharacterFontFromCodepoint,
    scriptFromCodepoint,
    supportedCodepoint,
    renderToString,
    renderToMathML,
    renderToTree,
    parseTree,
    inspectAst,
    astToTex,
    validateTex,
    formatChemicalFormula,
    DEFAULT_DELIMITERS,
    splitAtDelimiters,
    renderMathInText,
    DEFAULT_COPY_DELIMITERS,
    extractFirstTexAnnotation,
    katexHtmlToTex,
    parseCdArrow,
    parseCdDiagram,
    StrictReporter,
    hasUnterminatedComment,
    computeFractionLayout,
    computeRadicalLayout,
    computeSupSubMetrics,
    lookupNamedColor,
    parseHexColor,
    isValidColor,
    lookupMathMLOperator,
    isMathMLFence,
    isMathMLLargeOp,
    analyzeTokens,
    lintTex,
    hasBalancedBraces,
    texCommandToUnicode,
    texToUnicodeText,
} from "katex";

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Version & basic inline/display rendering
    if (!std.mem.eql(u8, VERSION, "0.19.1")) return error.BadVersion;

    const inlineHtml = try renderToString(alloc, "c = \\pm\\sqrt{a^2 + b^2}", SettingsOptions{});
    defer alloc.free(inlineHtml);
    if (std.mem.indexOf(u8, inlineHtml, "katex-html") == null) return error.MissingKatexHtml;
    if (std.mem.indexOf(u8, inlineHtml, "katex-mathml") == null) return error.MissingKatexMathML;
    if (std.mem.indexOf(u8, inlineHtml, "<msqrt>") == null) return error.MissingMsqrt;
    if (std.mem.indexOf(u8, inlineHtml, "<msup>") == null) return error.MissingMsup;

    const dispHtml = try renderToString(alloc, "\\frac{a+b}{c+d}", SettingsOptions{ displayMode: true });
    defer alloc.free(dispHtml);
    if (std.mem.indexOf(u8, dispHtml, "katex-display") == null) return error.MissingDisplayWrapper;
    if (std.mem.indexOf(u8, dispHtml, "mfrac") == null) return error.MissingMfrac;
    if (std.mem.indexOf(u8, dispHtml, "display=\"block\"") == null) return error.MissingBlockAttr;

    // 2. Fractions, binomials, infix \over & \choose, nth roots
    const binomMml = try renderToMathML(alloc, "\\binom{n}{k} + {a \\over b} + \\sqrt[3]{27}", SettingsOptions{});
    defer alloc.free(binomMml);
    if (std.mem.indexOf(u8, binomMml, "linethickness=\"0px\"") == null) return error.MissingBinomNoBar;
    if (std.mem.indexOf(u8, binomMml, "<mroot>") == null) return error.MissingMroot;

    // 3. Big operators with limits, integrals, primes, accents, overline, horizBrace, xArrow, enclose
    const calcHtml = try renderToString(
        alloc,
        "\\sum_{i=1}^{n} i^2 = \\int_0^\\infty f'(x)\\,dx + \\hat{x} + \\overline{z} + \\xrightarrow[a]{b} + \\boxed{E=mc^2}",
        SettingsOptions{ displayMode: true },
    );
    defer alloc.free(calcHtml);
    if (std.mem.indexOf(u8, calcHtml, "op-limits") == null) return error.MissingOpLimits;
    if (std.mem.indexOf(u8, calcHtml, "<munderover>") == null) return error.MissingMunderover;
    if (std.mem.indexOf(u8, calcHtml, "overline-line") == null) return error.MissingOverline;
    if (std.mem.indexOf(u8, calcHtml, "x-arrow") == null) return error.MissingXArrow;
    if (std.mem.indexOf(u8, calcHtml, "fbox") == null) return error.MissingFbox;

    // 4. Delimiters (\left/\right, \Big) & Environments (pmatrix, cases, array)
    const matHtml = try renderToString(
        alloc,
        "\\left(\\begin{pmatrix} a & b \\\\ c & d \\end{pmatrix}\\right) + \\begin{cases} 1 & x > 0 \\\\ 0 & x \\le 0 \\end{cases}",
        SettingsOptions{},
    );
    defer alloc.free(matHtml);
    if (std.mem.indexOf(u8, matHtml, "mtable") == null) return error.MissingMtable;
    if (std.mem.indexOf(u8, matHtml, "<mtable>") == null) return error.MissingMathMLTable;
    if (std.mem.indexOf(u8, matHtml, "<mtr>") == null) return error.MissingMathMLRow;

    // 5. Fonts, colors, text mode, sizing, styling
    const styledHtml = try renderToString(
        alloc,
        "\\textcolor{red}{\\mathbf{A}} + \\mathbb{R} + \\text{hello world} + \\Large x",
        SettingsOptions{},
    );
    defer alloc.free(styledHtml);
    if (std.mem.indexOf(u8, styledHtml, "color:red") == null) return error.MissingRedColor;
    if (std.mem.indexOf(u8, styledHtml, "mathcolor=\"red\"") == null) return error.MissingMathColor;
    if (std.mem.indexOf(u8, styledHtml, "size8") == null) return error.MissingLargeSize;

    // 6. Custom macros & built-in macros (\RR, \implies, \newcommand)
    const customMacros: [1]UserMacro = [
        UserMacro{ name: "\\RR", expansion: "\\mathbb{R}" },
    ];
    const macroHtml = try renderToString(
        alloc,
        "\\newcommand{\\sq}[1]{#1^2}\\sq{x} \\in \\RR \\implies y",
        SettingsOptions{ macros: &customMacros },
    );
    defer alloc.free(macroHtml);
    if (std.mem.indexOf(u8, macroHtml, "<msup>") == null) return error.MacroExpansionFailed;
    if (std.mem.indexOf(u8, macroHtml, "double-struck") == null) return error.UserMacroFailed;

    // 7. Error handling: throwOnError: false returns .katex-error fallback
    const errHtml = try renderToString(
        alloc,
        "\\unknowncommand{x}",
        SettingsOptions{ throwOnError: false, errorColor: "#ff0000" },
    );
    defer alloc.free(errHtml);
    if (std.mem.indexOf(u8, errHtml, "katex-error") == null) return error.MissingErrorFallback;
    if (std.mem.indexOf(u8, errHtml, "#ff0000") == null) return error.MissingErrorColor;
    if (validateTex(alloc, "\\unknowncommand{x}", SettingsOptions{})) return error.ExpectedInvalidTex;
    if (!validateTex(alloc, "\\frac{1}{2}", SettingsOptions{})) return error.ExpectedValidTex;

    // 8. renderToTree & parseTree + inspectAst + astToTex
    let treeMarkup = try renderToTree(alloc, "x^2 + \\frac{1}{\\sqrt{y}}", SettingsOptions{});
    defer treeMarkup.deinit(alloc);
    if (treeMarkup.html.len == 0 || treeMarkup.mathml.len == 0 || treeMarkup.combined.len == 0) {
        return error.EmptyTreeMarkup;
    }

    let parsed = try parseTree(alloc, "\\frac{a}{b} + \\sqrt{c} + x^2", SettingsOptions{});
    defer parsed.deinit();
    const stats = inspectAst(&parsed.pool, parsed.roots);
    if (stats.fracCount != 1 || stats.sqrtCount != 1 || stats.supSubCount != 1) {
        return error.BadAstStats;
    }
    const serialized = try astToTex(alloc, &parsed.pool, parsed.roots);
    defer alloc.free(serialized);
    if (std.mem.indexOf(u8, serialized, "\\frac") == null) return error.BadAstSerialize;

    // 9. Authentic KaTeX Font Metrics, Symbols, Macros, Unicode & Wide Characters
    const mA = getCharacterMetrics("A", "Main-Regular", .math) orelse return error.MissingMetricA;
    if (mA.height < 0.68 || mA.height > 0.69) return error.BadMetricAHeight;
    const mAms = getCharacterMetrics("A", "AMS-Regular", .math) orelse return error.MissingMetricAms;
    if (mAms.width < 0.72 || mAms.width > 0.73) return error.BadMetricAmsWidth;
    const gm = getGlobalMetrics(6);
    if (gm.axisHeight != 0.250 || gm.ptPerEm != 10.0) return error.BadGlobalMetrics;

    const symAlpha = getSymbol(.math, "\\alpha") orelse return error.MissingAlphaSymbol;
    if (!std.mem.eql(u8, symAlpha.replace, "\xce\xb1")) return error.BadAlphaReplace;
    if (lookupBuiltinMacro("\\implies") == null) return error.MissingImpliesMacro;

    const wc = try wideCharacterFontFromCodepoint(0x1D400); // Bold A
    if (!std.mem.eql(u8, wc.mathClass, "mathbf")) return error.BadWideChar;
    if (!supportedCodepoint(0x4E2D)) return error.ExpectedCjkSupported;
    const cjkScript = scriptFromCodepoint(0x4E2D) orelse return error.MissingCjkScript;
    if (!std.mem.eql(u8, cjkScript, "cjk")) return error.BadCjkScript;

    // 10. Style, Options, Units, Namespace
    if (!DISPLAY_STYLE.fracNum().isText()) return error.BadStyleFracNum;
    if (!TEXT_STYLE.sup().isScript()) return error.BadStyleSup;
    if (!SCRIPT_STYLE.isTight()) return error.BadStyleTight;

    const opts0 = Options.forDisplay(1000.0, 0.04);
    const optsSub = opts0.havingStyle(opts0.style.sub());
    if (optsSub.size != 3) return error.BadSubSize;

    if (!validUnit("em") || !validUnit("pt") || !validUnit("mu") || validUnit("zz")) {
        return error.BadValidUnit;
    }
    const meas = parseMeasurement("1.5em") orelse return error.BadParseMeasurement;
    if (meas.number != 1.5) return error.BadMeasurementNumber;
    const emStr = try makeEm(alloc, 0.2500);
    defer alloc.free(emStr);
    if (!std.mem.eql(u8, emStr, "0.25em")) return error.BadMakeEm;
    const szEm = try calculateSizeWithMetrics(Measurement{ number: 10.0, unit: "pt" }, 10.0, 0.431, 1.0, 1.0, 100.0);
    if (szEm < 0.999 || szEm > 1.001) return error.BadCalcSize;

    let ns = Namespace.init(alloc, false);
    defer ns.deinit();
    try ns.set("\\foo", MacroDefinition.fromString("outer"), false);
    try ns.beginGroup();
    try ns.set("\\foo", MacroDefinition.fromString("inner"), false);
    if (!std.mem.eql(u8, ns.get("\\foo").?.text, "inner")) return error.BadNsInner;
    try ns.endGroup();
    if (!std.mem.eql(u8, ns.get("\\foo").?.text, "outer")) return error.BadNsRestore;

    // 11. Auto-render & Copy-TeX roundtrip
    const segs = try splitAtDelimiters(alloc, "Inline $x+1$ and display $$y^2$$ end", &DEFAULT_DELIMITERS);
    defer alloc.free(segs);
    if (segs.len != 5) return error.BadAutoRenderSplit;
    if (segs[1].kind != .math || segs[1].display || !std.mem.eql(u8, segs[1].data, "x+1")) {
        return error.BadInlineSegment;
    }
    if (segs[3].kind != .math || !segs[3].display || !std.mem.eql(u8, segs[3].data, "y^2")) {
        return error.BadDisplaySegment;
    }
    const renderedProse = try renderMathInText(alloc, "Value: $a+b$", &DEFAULT_DELIMITERS, SettingsOptions{});
    defer alloc.free(renderedProse);
    if (std.mem.indexOf(u8, renderedProse, "Value: ") == null) return error.BadRenderMathInText;

    const extracted = (try extractFirstTexAnnotation(alloc, inlineHtml)) orelse return error.MissingAnnotation;
    defer alloc.free(extracted);
    if (!std.mem.eql(u8, extracted, "c = \\pm\\sqrt{a^2 + b^2}")) return error.BadCopyTexExtract;
    const restoredTex = try katexHtmlToTex(alloc, dispHtml, DEFAULT_COPY_DELIMITERS);
    defer alloc.free(restoredTex);
    if (!std.mem.eql(u8, restoredTex, "$$\\frac{a+b}{c+d}$$")) return error.BadCopyTexRestore;

    // 12. CD environment, StrictReporter, LayoutMetrics, ColorTable, MathML Dict, Linter, Chemistry, UnicodeMap
    const cdArrow = parseCdArrow("@>f>g>", 0);
    if (cdArrow.dir != .right || !std.mem.eql(u8, cdArrow.labelAboveOrLeft, "f") || !std.mem.eql(u8, cdArrow.labelBelowOrRight, "g")) {
        return error.BadCdArrow;
    }
    let cdDiag = try parseCdDiagram(alloc, "A @>f>> B \\\\ @VVgV @VVhV \\\\ C @>k>> D");
    defer cdDiag.deinit();
    if (cdDiag.rowCount() != 3) return error.BadCdDiagramRows;

    let reporter = StrictReporter.init(alloc, .warn);
    defer reporter.deinit();
    try reporter.report(.commentAtEnd, "unterminated comment", 5);
    if (reporter.warningCount() != 1) return error.BadStrictWarnCount;
    if (!hasUnterminatedComment("x + y % comment")) return error.BadCommentCheck;

    const fracLay = computeFractionLayout(0.69, 0.0, 0.69, 0.0, true, null, opts0);
    if (fracLay.ruleWidth < 0.039 || fracLay.totalHeight <= 1.0) return error.BadFracLayout;
    const radLay = computeRadicalLayout(0.7, 0.2, opts0);
    if (radLay.minHeight <= 0.9) return error.BadRadLayout;
    const ssMetrics = computeSupSubMetrics(0.7, 0.0, 0.0, true, 0.6, 0.0, true, 0.6, 0.0, true, opts0);
    if (!ssMetrics.hasSup || !ssMetrics.hasSub || ssMetrics.supShift <= 0.0) return error.BadSupSubMetrics;

    if (!isValidColor("#ff8800") || !isValidColor("cornflowerblue") || isValidColor("notacolor123")) {
        return error.BadColorValidation;
    }
    const rgb = parseHexColor("#1a2b3c") orelse return error.BadParseHex;
    if (rgb.r != 0x1a || rgb.g != 0x2b || rgb.b != 0x3c) return error.BadRgbValues;
    if (lookupNamedColor("Crimson") == null) return error.MissingCrimson;

    if (!isMathMLFence("(") || !isMathMLLargeOp("\xe2\x88\x91") || lookupMathMLOperator("+") == null) {
        return error.BadMathMLDict;
    }

    const tokStats = try analyzeTokens(alloc, "\\frac{a^2}{b_1}");
    if (tokStats.openBraces != 2 || tokStats.closeBraces != 2 || tokStats.superscripts != 1 || tokStats.subscripts != 1) {
        return error.BadTokenStats;
    }
    if (!(try hasBalancedBraces(alloc, "{a{b}c}")) || (try hasBalancedBraces(alloc, "{a{b}"))) {
        return error.BadBraceBalance;
    }
    const lintIssues = try lintTex(alloc, "\\left( x");
    defer alloc.free(lintIssues);
    if (lintIssues.len == 0) return error.ExpectedLintIssue;

    const chemTex = try formatChemicalFormula(alloc, "H2O -> H+ + OH-");
    defer alloc.free(chemTex);
    if (std.mem.indexOf(u8, chemTex, "\\rightarrow") == null) return error.BadChemFormula;

    if (texCommandToUnicode("\\alpha") == null) return error.BadTexToUni;
    const uniText = try texToUnicodeText(alloc, "\\alpha + \\beta \\leq \\infty");
    defer alloc.free(uniText);
    if (std.mem.indexOf(u8, uniText, "\xe2\x88\x9e") == null) return error.BadTexToUniText;

    std.debug.print("testPkgKatex: all checks passed!\n", .{});
}
